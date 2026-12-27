/* Blood adapter for sound/game_sound.c. Sound policy, looping-sound state
 * machines, audibility/PVS/obstruction calculations and impulse/scripted
 * source construction live in games/halo_blood/sound/game_sound.blood; this
 * file owns the exact C symbols, data/tag/structure/object/host sound calls
 * and the original C fallback remains in #else. */
#include "cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "camera/observer.h"
#include "game/game.h"
#include "game/players.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/object_types.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "units/units.h"
#include "../../sound/game_sound_abi.h"

enum
{
#ifndef HALO_XBOX_CONSOLE
	MAXIMUM_GAME_LOOPING_SOUNDS = HALO_PORT_MAXIMUM_GAME_LOOPING_SOUNDS,
#else
	MAXIMUM_GAME_LOOPING_SOUNDS = 1024,
#endif
};

/* port: a co-op host sends its scripts' sounds to its clients
(port/linux/game/network_coop.c; the kinds are in network_distributed.h) */
enum
{
	_coop_sound_impulse,
	_coop_sound_looping_start,
	_coop_sound_looping_stop,
};
void network_coop_note_sound(short kind, int32_t definition_index, int32_t object_index, real scale);

struct sound_source
{
	short spatialization_mode;
	short pad_2;
	real scale;
	real gain;
	struct sound_location location;
	real obstruction;
	real occlusion;
};

struct sound_attachment_data
{
	short function_index;
	short node_index;
	real_point3d position;
	real_vector3d forward;
};

struct game_looping_sound_datum
{
	struct datum_header header;
	short state;
	uint32_t flags;
	real scale;
	int32_t definition_index;
	int32_t object_index;
	int32_t last_audible_frame_index;
	short function_index;
	short node_index;
	real_point3d position;
	real_vector3d forward;
};

struct game_sound_globals
{
	int32_t update_index;
	int32_t music_looping_sound_index;
};

typedef char verify_game_looping_datum_size[
	sizeof(struct game_looping_sound_datum) == 0x34 ? 1 : -1];
typedef char verify_chupa_game_looping_datum_size[
	sizeof(struct chupa_halo_game_sound_looping_datum) ==
		sizeof(struct game_looping_sound_datum) ? 1 : -1];
typedef char verify_chupa_game_sound_globals_size[
	sizeof(struct chupa_halo_game_sound_globals) ==
		sizeof(struct game_sound_globals) ? 1 : -1];
typedef char verify_chupa_game_sound_source_size[
	sizeof(struct chupa_halo_game_sound_source) ==
		sizeof(struct sound_source) ? 1 : -1];
typedef char verify_game_sound_source_size[
	sizeof(struct sound_source) == 0x40 ? 1 : -1];
typedef char verify_game_sound_attachment_size[
	sizeof(struct chupa_halo_game_sound_attachment_data) ==
		sizeof(struct sound_attachment_data) ? 1 : -1];
typedef char verify_game_sound_sound_location_size[
	sizeof(struct chupa_halo_game_sound_location) ==
		sizeof(struct sound_location) ? 1 : -1];
typedef char verify_game_sound_location_size[
	sizeof(struct chupa_halo_game_sound_game_location) ==
		sizeof(struct location) ? 1 : -1];
typedef char verify_game_sound_matrix_size[
	sizeof(struct chupa_halo_game_sound_matrix4x3) ==
		sizeof(real_matrix4x3) ? 1 : -1];
typedef char verify_game_sound_obstruction_cache_size[
	sizeof(struct chupa_halo_game_sound_obstruction_cache_entry) ==
		0x20 ? 1 : -1];
typedef char verify_game_sound_music_update_size[
	sizeof(struct chupa_halo_game_sound_music_update) == 8 ? 1 : -1];
typedef char verify_game_sound_refresh_input_size[
	sizeof(struct chupa_halo_game_sound_looping_refresh_input) == 16 ? 1 : -1];
typedef char verify_game_sound_refresh_output_size[
	sizeof(struct chupa_halo_game_sound_looping_refresh_output) == 16 ? 1 : -1];

struct game_sound_globals *game_sound_globals;
struct data_array *game_looping_sound_data;
uint32_t combined_pas[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];

static struct chupa_halo_game_sound_obstruction_cache_entry obstruction_cache[
	CHUPA_HALO_GAME_SOUND_OBSTRUCTION_CACHE_SLOTS];

static void game_sound_compute_combined_pas(void);
static boolean game_sound_location_potentially_audible(
	struct location *location);
static void game_sound_update_potentially_audible_looping_sound(
	int32_t looping_sound_index,
	struct location const *location);
static boolean game_sound_looping_definition_is_music(
	int32_t definition_index);
static void game_sound_scripted_music_stop_all(void);
static void game_sound_scripted_looping_sound_stop_internal(
	int32_t sound_index,
	boolean fixed_fadeout);

static struct game_looping_sound_datum *game_sound_looping_get(
	int32_t index)
{
	return (struct game_looping_sound_datum *)datum_get(
		game_looping_sound_data, index);
}

static void game_sound_point_to_abi(
	real_point3d const *source,
	struct chupa_halo_game_sound_point3 *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void game_sound_vector_to_abi(
	real_vector3d const *source,
	struct chupa_halo_game_sound_vector3 *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void game_sound_location_to_abi(
	struct location const *source,
	struct chupa_halo_game_sound_game_location *destination)
{
	destination->leaf_index = source->leaf_index;
	destination->cluster_index = source->cluster_index;
	destination->bonus = source->bonus;
}

static void game_sound_sound_location_to_abi(
	struct sound_location const *source,
	struct chupa_halo_game_sound_location *destination)
{
	game_sound_point_to_abi(&source->position, &destination->position);
	game_sound_vector_to_abi(&source->forward, &destination->forward);
	game_sound_vector_to_abi(&source->translational_velocity,
		&destination->translational_velocity);
	game_sound_location_to_abi(&source->game_location,
		&destination->game_location);
}

static void game_sound_matrix_to_abi(
	real_matrix4x3 const *source,
	struct chupa_halo_game_sound_matrix4x3 *destination)
{
	destination->scale = source->scale;
	game_sound_vector_to_abi(&source->forward, &destination->forward);
	game_sound_vector_to_abi(&source->left, &destination->left);
	game_sound_vector_to_abi(&source->up, &destination->up);
	game_sound_point_to_abi(&source->position, &destination->position);
}

static void game_sound_source_to_abi(
	struct sound_source const *source,
	struct chupa_halo_game_sound_source *destination)
{
	destination->spatialization_mode = source->spatialization_mode;
	destination->pad_2 = source->pad_2;
	destination->scale = source->scale;
	destination->gain = source->gain;
	destination->location.position.x = source->location.position.x;
	destination->location.position.y = source->location.position.y;
	destination->location.position.z = source->location.position.z;
	destination->location.forward.i = source->location.forward.i;
	destination->location.forward.j = source->location.forward.j;
	destination->location.forward.k = source->location.forward.k;
	destination->location.translational_velocity.i =
		source->location.translational_velocity.i;
	destination->location.translational_velocity.j =
		source->location.translational_velocity.j;
	destination->location.translational_velocity.k =
		source->location.translational_velocity.k;
	destination->location.game_location.leaf_index =
		source->location.game_location.leaf_index;
	destination->location.game_location.cluster_index =
		source->location.game_location.cluster_index;
	destination->location.game_location.bonus =
		source->location.game_location.bonus;
	destination->obstruction = source->obstruction;
	destination->occlusion = source->occlusion;
}

static void game_sound_source_from_abi(
	struct chupa_halo_game_sound_source const *source,
	struct sound_source *destination)
{
	destination->spatialization_mode = source->spatialization_mode;
	destination->pad_2 = source->pad_2;
	destination->scale = source->scale;
	destination->gain = source->gain;
	destination->location.position.x = source->location.position.x;
	destination->location.position.y = source->location.position.y;
	destination->location.position.z = source->location.position.z;
	destination->location.forward.i = source->location.forward.i;
	destination->location.forward.j = source->location.forward.j;
	destination->location.forward.k = source->location.forward.k;
	destination->location.translational_velocity.i =
		source->location.translational_velocity.i;
	destination->location.translational_velocity.j =
		source->location.translational_velocity.j;
	destination->location.translational_velocity.k =
		source->location.translational_velocity.k;
	destination->location.game_location.leaf_index =
		source->location.game_location.leaf_index;
	destination->location.game_location.cluster_index =
		source->location.game_location.cluster_index;
	destination->location.game_location.bonus =
		source->location.game_location.bonus;
	destination->obstruction = source->obstruction;
	destination->occlusion = source->occlusion;
}

static void game_sound_looping_datum_from_abi(
	struct game_looping_sound_datum *destination,
	struct chupa_halo_game_sound_looping_datum const *source)
{
	destination->state = source->state;
	destination->flags = source->flags;
	destination->scale = source->scale;
	destination->definition_index = source->definition_index;
	destination->object_index = source->object_index;
	destination->last_audible_frame_index = source->last_audible_frame_index;
	destination->function_index = source->function_index;
	destination->node_index = source->node_index;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
}

void game_sound_initialize(
	void)
{
	struct chupa_halo_game_sound_init_plan plan;

	plan.looping_sound_capacity = 0;
	plan.looping_datum_size = 0;
	plan.globals_size = 0;
	chupa_blood_halo_game_sound_initialize_plan(
		(int32_t)MAXIMUM_GAME_LOOPING_SOUNDS, &plan, 1);
	game_looping_sound_data = game_state_data_new(
		"object looping sounds",
		(short)plan.looping_sound_capacity,
		(short)plan.looping_datum_size);
	game_sound_globals = (struct game_sound_globals *)game_state_malloc(
		"game sound globals",
		NULL,
		plan.globals_size);

	return;
}

void game_sound_dispose(
	void)
{
	if (game_looping_sound_data &&
		chupa_blood_halo_game_sound_dispose_policy(TRUE))
	{
		game_looping_sound_data = NULL;
	}

	return;
}

void game_sound_initialize_for_new_map(
	void)
{
	struct chupa_halo_game_sound_globals globals;

	globals.update_index = 0;
	globals.music_looping_sound_index = NONE;
	if (chupa_blood_halo_game_sound_initialize_for_new_map_policy(
		game_looping_sound_data != NULL,
		&globals, 1))
	{
		data_make_valid(game_looping_sound_data);
		game_sound_globals->music_looping_sound_index =
			globals.music_looping_sound_index;
		game_sound_globals->update_index = globals.update_index;
	}

	return;
}

void game_sound_dispose_from_old_map(
	void)
{
	if (game_looping_sound_data &&
		chupa_blood_halo_game_sound_dispose_from_old_map_policy(
			TRUE,
			game_looping_sound_data->valid != FALSE))
	{
		game_sound_clear();
		data_make_invalid(game_looping_sound_data);
	}

	return;
}

void game_sound_clear(
	void)
{
	int32_t looping_sound_index;

	for (looping_sound_index = data_next_index(game_looping_sound_data, NONE);
		looping_sound_index != NONE;
		looping_sound_index = data_next_index(game_looping_sound_data, looping_sound_index))
	{
		struct game_looping_sound_datum *sound =
			game_sound_looping_get(looping_sound_index);
		struct looping_sound_definition *definition =
			looping_sound_definition_get(sound->definition_index);
		uint32_t action =
			chupa_blood_halo_game_sound_clear_action(
				looping_sound_index,
				definition->runtime_scripting_sound_index,
				sound->flags);

		if ((action & CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_CLEAR_DEFINITION) != 0)
		{
			match_assert(
				"c:\\halo\\SOURCE\\sound\\game_sound.c",
				176,
				(action & CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_SCRIPTED_MISSING) == 0);
			definition->runtime_scripting_sound_index = NONE;
		}
		else if ((action & CHUPA_HALO_GAME_SOUND_CLEAR_ACTION_VALIDATE_RUNTIME) != 0)
		{
			game_sound_looping_get(definition->runtime_scripting_sound_index);
		}
	}

	return;
}

void game_sound_restore(
	void)
{
	int32_t looping_sound_index;
	struct tag_iterator iterator;
	int32_t sound_definition_index;

	for (looping_sound_index = data_next_index(game_looping_sound_data, NONE);
		looping_sound_index != NONE;
		looping_sound_index = data_next_index(game_looping_sound_data, looping_sound_index))
	{
		struct game_looping_sound_datum *sound =
			game_sound_looping_get(looping_sound_index);

		if (chupa_blood_halo_game_sound_restore_needs_definition(sound->flags))
		{
			struct looping_sound_definition *definition =
				looping_sound_definition_get(sound->definition_index);
			int32_t action =
				chupa_blood_halo_game_sound_restore_action(
					definition->flags);

			if (action == CHUPA_HALO_GAME_SOUND_RESTORE_ACTION_SET_RUNTIME)
			{
				definition->runtime_scripting_sound_index =
					looping_sound_index;
			}
			else if (action == CHUPA_HALO_GAME_SOUND_RESTORE_ACTION_DELETE_DATUM)
			{
				datum_delete(game_looping_sound_data, looping_sound_index);
			}
		}
	}

	tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);
	for (sound_definition_index = tag_iterator_next(&iterator);
		sound_definition_index != NONE;
		sound_definition_index = tag_iterator_next(&iterator))
	{
		sound_definition_get(sound_definition_index)->scripting_time = NONE;
	}

	return;
}

int32_t game_looping_sound_new(
	int32_t object_index,
	int32_t definition_index,
	char const *marker_name,
	short function_index)
{
	struct object_marker marker;
	int32_t looping_sound_index = NONE;
	struct game_looping_sound_datum *sound;
	struct chupa_halo_game_sound_looping_datum blood_datum;
	struct chupa_halo_game_sound_point3 marker_position;
	struct chupa_halo_game_sound_vector3 marker_forward;
	int32_t query;
	boolean marker_found = FALSE;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		240,
		marker_name != NULL);

	marker.node_index = 0;
	marker.node_matrix.position.x = 0.0f;
	marker.node_matrix.position.y = 0.0f;
	marker.node_matrix.position.z = 0.0f;
	marker.node_matrix.forward.i = 0.0f;
	marker.node_matrix.forward.j = 0.0f;
	marker.node_matrix.forward.k = 0.0f;
	marker_position.x = 0.0f;
	marker_position.y = 0.0f;
	marker_position.z = 0.0f;
	marker_forward.i = 0.0f;
	marker_forward.j = 0.0f;
	marker_forward.k = 0.0f;
	blood_datum.header = 0;
	blood_datum.state = 0;
	blood_datum.flags = 0;
	blood_datum.scale = 0.0f;
	blood_datum.definition_index = NONE;
	blood_datum.object_index = NONE;
	blood_datum.last_audible_frame_index = NONE;
	blood_datum.function_index = 0;
	blood_datum.node_index = 0;
	blood_datum.position.x = 0.0f;
	blood_datum.position.y = 0.0f;
	blood_datum.position.z = 0.0f;
	blood_datum.forward.i = 0.0f;
	blood_datum.forward.j = 0.0f;
	blood_datum.forward.k = 0.0f;

	query = chupa_blood_halo_game_sound_looping_new_query(
		definition_index, object_index);
	if (query != CHUPA_HALO_GAME_SOUND_LOOPING_NEW_SKIP)
	{
		if (query == CHUPA_HALO_GAME_SOUND_LOOPING_NEW_MARKER)
		{
			marker_found = object_get_marker_by_name(
				object_index, marker_name, &marker, 1) != 0 ? TRUE : FALSE;
			if (marker_found)
			{
				game_sound_point_to_abi(&marker.node_matrix.position,
					&marker_position);
				game_sound_vector_to_abi(&marker.node_matrix.forward,
					&marker_forward);
			}
		}
		if (chupa_blood_halo_game_sound_looping_sound_new(
			definition_index,
			object_index,
			marker_found != FALSE,
			function_index,
			marker.node_index,
			&marker_position, 1,
			&marker_forward, 1,
			&blood_datum, 1))
		{
			looping_sound_index = datum_new(game_looping_sound_data);
			if (looping_sound_index != NONE)
			{
				sound = game_sound_looping_get(looping_sound_index);
				game_sound_looping_datum_from_abi(sound, &blood_datum);
			}
		}
	}

	return looping_sound_index;
}

void game_looping_sound_delete(
	int32_t looping_sound_index)
{
	struct game_looping_sound_datum *sound =
		game_sound_looping_get(looping_sound_index);
	struct looping_sound_definition *definition =
		looping_sound_definition_get(sound->definition_index);
	uint32_t policy =
		chupa_blood_halo_game_sound_looping_sound_delete_policy(
			definition->runtime_scripting_sound_index,
			looping_sound_index);

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		281,
		(policy & CHUPA_HALO_GAME_SOUND_DELETE_POLICY_RUNTIME_CONFLICT) == 0);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		282,
		(policy & CHUPA_HALO_GAME_SOUND_DELETE_POLICY_VALIDATE_RUNTIME) == 0 ||
			game_sound_looping_get(definition->runtime_scripting_sound_index));
	datum_delete(game_looping_sound_data, looping_sound_index);

	return;
}

boolean track_object_impulse_sound(
	int32_t object_index,
	void const *attachment_data,
	struct sound_source *source)
{
	struct object_datum *object = object_try_and_get(object_index);
	struct sound_attachment_data const *attachment =
		(struct sound_attachment_data const *)attachment_data;
	struct location location;
	real_matrix4x3 const *node_matrix;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		794,
		attachment_data != NULL);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		795,
		source != NULL);

	if (object)
	{
		object_get_location(object_index, &location);
		if (chupa_blood_halo_game_sound_track_cluster_valid(
			location.cluster_index))
		{
			short node_index;
			struct chupa_halo_game_sound_attachment_data abi_attachment;
			struct chupa_halo_game_sound_game_location abi_location;
			struct chupa_halo_game_sound_matrix4x3 abi_matrix;
			struct chupa_halo_game_sound_vector3 abi_velocity;
			struct chupa_halo_game_sound_source abi_source;
			real_vector3d velocity;

			node_index = chupa_blood_halo_game_sound_attachment_node_index(
				attachment->node_index);
			node_matrix = object_get_node_matrix(object_index, node_index);
			velocity.i = 0.0f;
			velocity.j = 0.0f;
			velocity.k = 0.0f;
			object_get_velocities(object_index, &velocity, NULL);
			abi_attachment.function_index = attachment->function_index;
			abi_attachment.node_index = attachment->node_index;
			game_sound_point_to_abi(&attachment->position,
				&abi_attachment.position);
			game_sound_vector_to_abi(&attachment->forward,
				&abi_attachment.forward);
			game_sound_location_to_abi(&location, &abi_location);
			game_sound_matrix_to_abi(node_matrix, &abi_matrix);
			game_sound_vector_to_abi(&velocity, &abi_velocity);
			game_sound_source_to_abi(source, &abi_source);
			chupa_blood_halo_game_sound_track_apply(
				&abi_attachment, 1,
				&abi_location, 1,
				&abi_matrix, 1,
				&abi_velocity, 1,
				&abi_source, 1);
			game_sound_source_from_abi(&abi_source, source);

			return TRUE;
		}
	}

	return FALSE;
}

int32_t object_impulse_sound_new(
	int32_t object_index,
	int32_t definition_index,
	short node_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real scale)
{
	struct sound_attachment_data attachment_data;
	struct sound_source source;
	struct chupa_halo_game_sound_point3 abi_position;
	struct chupa_halo_game_sound_vector3 abi_forward;
	struct chupa_halo_game_sound_source abi_source;
	int32_t sound_index = NONE;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		301,
		position && forward);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		302,
		chupa_blood_halo_game_sound_impulse_scale_valid(scale));

	attachment_data.function_index = 0;
	attachment_data.node_index = node_index;
	attachment_data.position = *position;
	attachment_data.forward = *forward;
	game_sound_point_to_abi(position, &abi_position);
	game_sound_vector_to_abi(forward, &abi_forward);
	chupa_blood_halo_game_sound_object_impulse_source(
		definition_index, object_index, node_index,
		&abi_position, 1, &abi_forward, 1, scale,
		&abi_source, 1);
	game_sound_source_from_abi(&abi_source, &source);
	if (track_object_impulse_sound(object_index, &attachment_data, &source))
	{
		source.scale = scale;
		sound_index = sound_new_impulse(
			definition_index,
			&source,
			object_index,
			track_object_impulse_sound,
			&attachment_data,
			sizeof(attachment_data));
	}

	return sound_index;
}

int32_t unattached_impulse_sound_new(
	int32_t definition_index,
	struct sound_location const *location,
	real scale)
{
	struct sound_source source;
	struct chupa_halo_game_sound_location abi_location;
	struct chupa_halo_game_sound_source abi_source;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		329,
		location != NULL);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		330,
		chupa_blood_halo_game_sound_impulse_scale_valid(scale));

	game_sound_sound_location_to_abi(location, &abi_location);
	chupa_blood_halo_game_sound_unattached_impulse_source(
		&abi_location, 1, scale, &abi_source, 1);
	game_sound_source_from_abi(&abi_source, &source);

	return sound_new_impulse(
		definition_index,
		&source,
		NONE,
		NULL,
		NULL,
		0);
}

int32_t unspatialized_impulse_sound_new(
	int32_t definition_index,
	real scale)
{
	struct sound_source source;
	struct chupa_halo_game_sound_source abi_source;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		346,
		chupa_blood_halo_game_sound_impulse_scale_valid(scale));

	chupa_blood_halo_game_sound_unspatialized_impulse_source(
		scale, &abi_source, 1);
	game_sound_source_from_abi(&abi_source, &source);

	return sound_new_impulse(
		definition_index,
		&source,
		NONE,
		NULL,
		NULL,
		0);
}

void scripted_sound_new(
	int32_t definition_index,
	int32_t source_object_index,
	real scale)
{
	struct sound_definition *definition;
	struct object_marker marker;
	real_vector3d forward;
	real_point3d position;
	int32_t impulse_sound_index;
	struct chupa_halo_game_sound_point3 marker_position;
	struct chupa_halo_game_sound_point3 origin_position;
	struct chupa_halo_game_sound_vector3 marker_forward;
	struct chupa_halo_game_sound_vector3 global_forward;
	struct chupa_halo_game_sound_attachment_data attachment;
	boolean marker_found;

	if (!object_try_and_get(source_object_index))
		source_object_index = NONE;
	if (definition_index != NONE)
	{
		network_coop_note_sound(_coop_sound_impulse, definition_index, source_object_index, scale);
		definition = sound_definition_get(definition_index);
		sound_stop_impulse(definition->scripting_sound_index);
		definition->scripting_time = (uint32_t)
			chupa_blood_halo_game_sound_scripted_sound_time_new(
				game_time_get(),
				definition->longest_permutation_length);
		scale = chupa_blood_halo_game_sound_pin_scale(scale);
		if (source_object_index != NONE)
		{
			short node_index;

			marker.node_index = 0;
			marker.node_matrix.position.x = 0.0f;
			marker.node_matrix.position.y = 0.0f;
			marker.node_matrix.position.z = 0.0f;
			marker.node_matrix.forward.i = 0.0f;
			marker.node_matrix.forward.j = 0.0f;
			marker.node_matrix.forward.k = 0.0f;
			marker_found = object_get_marker_by_name(
				source_object_index, "head", &marker, 1) != 0 ? TRUE : FALSE;
			marker_position.x = 0.0f;
			marker_position.y = 0.0f;
			marker_position.z = 0.0f;
			marker_forward.i = 0.0f;
			marker_forward.j = 0.0f;
			marker_forward.k = 0.0f;
			origin_position.x = 0.0f;
			origin_position.y = 0.0f;
			origin_position.z = 0.0f;
			global_forward.i = 0.0f;
			global_forward.j = 0.0f;
			global_forward.k = 0.0f;
			if (marker_found)
			{
				game_sound_point_to_abi(&marker.node_matrix.position,
					&marker_position);
				game_sound_vector_to_abi(&marker.node_matrix.forward,
					&marker_forward);
			}
			else
			{
				game_sound_point_to_abi(global_origin3d,
					&origin_position);
				game_sound_vector_to_abi(global_forward3d,
					&global_forward);
			}
			attachment.function_index = 0;
			attachment.node_index = 0;
			attachment.position.x = 0.0f;
			attachment.position.y = 0.0f;
			attachment.position.z = 0.0f;
			attachment.forward.i = 0.0f;
			attachment.forward.j = 0.0f;
			attachment.forward.k = 0.0f;
			chupa_blood_halo_game_sound_scripted_head_attachment(
				marker_found != FALSE,
				marker.node_index,
				&marker_position, 1,
				&marker_forward, 1,
				&origin_position, 1,
				&global_forward, 1,
				&attachment, 1);
			node_index = attachment.node_index;
			position.x = attachment.position.x;
			position.y = attachment.position.y;
			position.z = attachment.position.z;
			forward.i = attachment.forward.i;
			forward.j = attachment.forward.j;
			forward.k = attachment.forward.k;
			impulse_sound_index = object_impulse_sound_new(
				source_object_index,
				definition_index,
				node_index,
				&position,
				&forward,
				scale);
			if (impulse_sound_index != NONE)
			{
				object_type_notify_impulse_sound(
					source_object_index,
					definition_index,
					impulse_sound_index);
			}
		}
		else
		{
			impulse_sound_index = unspatialized_impulse_sound_new(definition_index, scale);
		}
		definition->scripting_sound_index = impulse_sound_index;
	}

	return;
}

int32_t scripted_sound_time(
	int32_t sound_index)
{
	struct sound_definition *definition;
	int32_t time = 0;

	if (sound_index != NONE)
	{
		definition = sound_definition_get(sound_index);
		if (chupa_blood_halo_game_sound_scripted_sound_time_active(
			definition->scripting_time))
		{
			int32_t game_time = game_time_get();

			time = chupa_blood_halo_game_sound_scripted_sound_time_remaining(
				TRUE,
				(int32_t)definition->scripting_time,
				game_time);
		}
	}

	return time;
}

void scripted_sound_stop(
	int32_t sound_index)
{
	struct sound_definition *definition;

	if (sound_index != NONE)
	{
		definition = sound_definition_get(sound_index);
		if (chupa_blood_halo_game_sound_scripted_sound_stop_should_stop(
			definition->scripting_sound_index))
		{
			sound_stop_impulse(definition->scripting_sound_index);
			definition->scripting_sound_index = NONE;
			definition->scripting_time = NONE;
		}
	}

	return;
}

void scripted_foley_predict(
	int32_t definition_index)
{
	struct looping_sound_definition *definition;
	short track_index;

	if (definition_index != NONE)
	{
		definition = looping_sound_definition_get(definition_index);
		for (track_index = 0; track_index < definition->tracks.count; track_index++)
		{
			struct looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(
				&definition->tracks,
				track_index,
				struct looping_sound_track);

			if (chupa_blood_halo_game_sound_foley_predict_track_has_sound(
				track->loop_sound.index))
			{
				struct sound_definition *sound =
					sound_definition_get(track->loop_sound.index);

				if (chupa_blood_halo_game_sound_foley_predict_select_pitch_range(
					sound->pitch_ranges.count))
				{
					struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(
						&sound->pitch_ranges,
						0,
						struct sound_pitch_range);

					if (chupa_blood_halo_game_sound_foley_predict_select_permutation(
						pitch_range->permutations.count))
					{
						struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(
							&pitch_range->permutations,
							0,
							struct sound_permutation);

						_sound_cache_sound_request(permutation, FALSE, TRUE, FALSE);
					}
				}
			}
		}
	}

	return;
}

void scripted_looping_sound_set_scale(
	int32_t sound_index,
	real scale)
{
	struct looping_sound_definition *definition;
	struct game_looping_sound_datum *looping_sound;

	if (sound_index != NONE)
	{
		definition = looping_sound_definition_get(sound_index);
		if (chupa_blood_halo_game_sound_scripted_looping_should_apply(
			definition->runtime_scripting_sound_index))
		{
			looping_sound = game_sound_looping_get(
				definition->runtime_scripting_sound_index);
			looping_sound->scale =
				chupa_blood_halo_game_sound_pin_scale(scale);
		}
	}

	return;
}

void scripted_looping_sound_set_alternate(
	int32_t sound_index,
	boolean alternate)
{
	struct looping_sound_definition *definition;
	struct game_looping_sound_datum *looping_sound;

	if (sound_index != NONE)
	{
		definition = looping_sound_definition_get(sound_index);
		if (chupa_blood_halo_game_sound_scripted_looping_should_apply(
			definition->runtime_scripting_sound_index))
		{
			looping_sound = game_sound_looping_get(
				definition->runtime_scripting_sound_index);
			looping_sound->flags =
				chupa_blood_halo_game_sound_scripted_looping_alternate_flags(
					looping_sound->flags,
					alternate != FALSE);
		}
	}

	return;
}

void unattached_looping_sound_stop(
	int32_t looping_sound_index)
{
	struct game_looping_sound_datum *looping_sound =
		game_sound_looping_get(looping_sound_index);

	chupa_blood_halo_game_sound_unattached_looping_sound_stop(
		(struct chupa_halo_game_sound_looping_datum *)looping_sound, 1);

	return;
}

static void game_sound_scripted_looping_sound_stop_internal(
	int32_t sound_index,
	boolean fixed_fadeout)
{
	struct looping_sound_definition *definition;
	struct game_looping_sound_datum *looping_sound;
	int32_t updated_runtime_index;

	if (sound_index != NONE)
	{
		definition = looping_sound_definition_get(sound_index);
		if (chupa_blood_halo_game_sound_scripted_looping_should_apply(
			definition->runtime_scripting_sound_index))
		{
			looping_sound = game_sound_looping_get(
				definition->runtime_scripting_sound_index);
			updated_runtime_index =
				chupa_blood_halo_game_sound_scripted_looping_sound_stop_internal(
					definition->runtime_scripting_sound_index,
					fixed_fadeout != FALSE,
					(struct chupa_halo_game_sound_looping_datum *)looping_sound,
					1);
			unattached_looping_sound_stop(
				definition->runtime_scripting_sound_index);
			definition->runtime_scripting_sound_index =
				updated_runtime_index;
		}
	}

	return;
}

void scripted_looping_sound_stop(
	int32_t sound_index)
{
	if (sound_index != NONE)
		network_coop_note_sound(_coop_sound_looping_stop, sound_index, NONE, 0.0f);
	game_sound_scripted_looping_sound_stop_internal(sound_index, FALSE);

	return;
}

void scripted_looping_sound_start(
	int32_t sound_index,
	int32_t source_object_index,
	real gain)
{
	struct looping_sound_definition *definition;
	int32_t looping_sound_index;
	struct game_looping_sound_datum *looping_sound;

	if (!object_try_and_get(source_object_index))
		source_object_index = NONE;
	if (sound_index != NONE)
	{
		definition = looping_sound_definition_get(sound_index);
		scripted_looping_sound_stop(sound_index);
		network_coop_note_sound(_coop_sound_looping_start, sound_index, source_object_index, gain);
		match_assert(
			"c:\\halo\\SOURCE\\sound\\game_sound.c",
			495,
			definition->runtime_scripting_sound_index == NONE);
		if (chupa_blood_halo_game_sound_scripted_looping_start_requires_music_stop(
			definition->flags))
		{
			game_sound_scripted_music_stop_all();
		}
		looping_sound_index = unattached_looping_sound_start(
			sound_index,
			source_object_index,
			gain);
		definition->runtime_scripting_sound_index = looping_sound_index;
		if (looping_sound_index != NONE)
		{
			looping_sound = game_sound_looping_get(looping_sound_index);
			chupa_blood_halo_game_sound_scripted_looping_mark_scripted(
				(struct chupa_halo_game_sound_looping_datum *)looping_sound,
				1);
		}
	}

	return;
}

int32_t unattached_looping_sound_start(
	int32_t definition_index,
	int32_t source_object_index,
	real scale)
{
	int32_t looping_sound_index;
	struct game_looping_sound_datum *looping_sound;

	looping_sound_definition_get(definition_index);
	looping_sound_index = game_looping_sound_new(
		source_object_index,
		definition_index,
		"",
		NONE);
	if (looping_sound_index != NONE)
	{
		looping_sound = game_sound_looping_get(looping_sound_index);
		chupa_blood_halo_game_sound_unattached_looping_sound_mark_started(
			(struct chupa_halo_game_sound_looping_datum *)looping_sound,
			1,
			scale);
	}

	return looping_sound_index;
}

void game_sound_update(
	real dt)
{
	int32_t background_sound_definition_index;
	struct sound_environment_definition const *sound_environment;
	boolean crossed_water_boundary;
	int32_t looping_sound_index;
	struct location location;
	int32_t music_looping_sound_index;
	int32_t current_music_definition_index;
	struct chupa_halo_game_sound_music_update music_update;

	(void)dt;
	scenario_get_sound_environment(
		&background_sound_definition_index,
		&sound_environment,
		&crossed_water_boundary);
	sound_manager_set_sound_environment(sound_environment);
	game_sound_compute_combined_pas();

	music_looping_sound_index =
		game_sound_globals->music_looping_sound_index;
	current_music_definition_index = NONE;
	if (background_sound_definition_index != NONE &&
		music_looping_sound_index != NONE)
	{
		struct game_looping_sound_datum *music_sound =
			game_sound_looping_get(music_looping_sound_index);

		current_music_definition_index = music_sound->definition_index;
	}
	music_update.stop_current = 0;
	music_update.start_background = 0;
	music_update.start_definition_index = NONE;
	chupa_blood_halo_game_sound_update_music_policy(
		background_sound_definition_index,
		music_looping_sound_index,
		current_music_definition_index,
		&music_update, 1);
	if (music_update.stop_current != 0)
	{
		if (music_looping_sound_index != NONE)
			unattached_looping_sound_stop(music_looping_sound_index);
		game_sound_globals->music_looping_sound_index = NONE;
	}
	if (music_update.start_background != 0)
	{
		game_sound_globals->music_looping_sound_index =
			unattached_looping_sound_start(
				music_update.start_definition_index,
				NONE,
				1.f);
	}

	for (looping_sound_index = data_next_index(game_looping_sound_data, NONE);
		looping_sound_index != NONE;
		looping_sound_index = data_next_index(game_looping_sound_data, looping_sound_index))
	{
		struct game_looping_sound_datum *sound =
			game_sound_looping_get(looping_sound_index);
		int32_t branch =
			chupa_blood_halo_game_sound_update_entry_branch(
				sound->object_index,
				sound->flags);

		if (branch == CHUPA_HALO_GAME_SOUND_UPDATE_BRANCH_UNATTACHED)
		{
			game_sound_update_potentially_audible_looping_sound(
				looping_sound_index, NULL);
		}
		else
		{
			boolean detached = FALSE;

			if (branch == CHUPA_HALO_GAME_SOUND_UPDATE_BRANCH_TRY_OBJECT &&
				!object_try_and_get(sound->object_index))
			{
				struct looping_sound_definition *definition =
					looping_sound_definition_get(sound->definition_index);

				if (chupa_blood_halo_game_sound_looping_update_detached(
					definition->runtime_scripting_sound_index,
					looping_sound_index))
				{
					definition->runtime_scripting_sound_index = NONE;
				}
				game_looping_sound_delete(looping_sound_index);
				detached = TRUE;
			}
			if (!detached)
			{
				struct object_datum *object =
					object_get(sound->object_index);

				if (chupa_blood_halo_game_sound_object_is_connected(
					object->object.flags))
				{
					object_get_location(sound->object_index, &location);
					if (game_sound_location_potentially_audible(&location))
					{
						game_sound_update_potentially_audible_looping_sound(
							looping_sound_index, &location);
					}
				}
			}
		}
	}

	chupa_blood_halo_game_sound_advance_update_index(
		(struct chupa_halo_game_sound_globals *)game_sound_globals, 1);

	return;
}

void game_sound_set_mouth_aperture(
	int32_t object_index,
	real mouth_aperture)
{
	if (game_looping_sound_data->valid)
	{
		if (object_try_and_get_and_verify_type(
			object_index,
			chupa_blood_halo_game_sound_unit_object_mask()))
		{
			unit_set_mouth_aperture(object_index, mouth_aperture);
		}
	}

	return;
}

/* port: whether both clusters are the current structure BSP's (see
compute_sound_obstruction) */
static boolean game_sound_obstruction_clusters_valid(
	short source_cluster_index,
	short camera_cluster_index,
	int32_t cluster_count)
{
	boolean valid = chupa_blood_halo_game_sound_obstruction_clusters_valid(
		source_cluster_index, camera_cluster_index, cluster_count);

	match_warn(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		888,
		valid);

	return valid;
}

void compute_sound_obstruction(
	short local_player_index,
	struct sound_source *source,
	real distance)
{
	struct observer_result const *camera = observer_get_camera(local_player_index);
	struct chupa_halo_game_sound_point3 source_position;
	struct chupa_halo_game_sound_obstruction_cache_entry cache_entry;
	int32_t now;
	short source_cluster_index;
	short camera_cluster_index;
	int32_t cluster_count = 0;
	uint8_t encoded_distance = 0;
	boolean pvs_visible = FALSE;
	boolean ray_obstructed = FALSE;
	struct chupa_halo_game_sound_obstruction_result result;

	game_sound_point_to_abi(&source->location.position, &source_position);
	now = game_time_get();
	cache_entry.valid = 0;
	cache_entry.game_time = 0;
	cache_entry.local_player_index = 0;
	cache_entry.position.x = 0.0f;
	cache_entry.position.y = 0.0f;
	cache_entry.position.z = 0.0f;
	cache_entry.obstruction = 0.0f;
	cache_entry.occlusion = 0.0f;
	if (chupa_blood_halo_game_sound_obstruction_cache_lookup(
		obstruction_cache,
		CHUPA_HALO_GAME_SOUND_OBSTRUCTION_CACHE_SLOTS,
		local_player_index,
		&source_position, 1,
		now,
		&cache_entry, 1))
	{
		source->obstruction = cache_entry.obstruction;
		source->occlusion = cache_entry.occlusion;
		return;
	}

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		882,
		global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
	global_current_collision_users[global_current_collision_user_depth++] =
		_collision_user_sounds;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		887,
		source->spatialization_mode ==
			CHUPA_HALO_GAME_SOUND_SPATIALIZATION_ABSOLUTE);

	source_cluster_index = source->location.game_location.cluster_index;
	camera_cluster_index = camera->location.cluster_index;
	if (source_cluster_index != NONE && camera_cluster_index != NONE)
	{
		struct structure_bsp *structure_bsp_for_valid =
			global_structure_bsp_get();

		cluster_count = structure_bsp_for_valid->clusters.count;
		if (game_sound_obstruction_clusters_valid(
			source_cluster_index, camera_cluster_index, cluster_count))
		{
			struct structure_bsp *structure_bsp =
				global_structure_bsp_get();

			encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(
				structure_bsp,
				camera_cluster_index,
				source_cluster_index);
			if (chupa_blood_halo_game_sound_obstruction_request_clusters(
				source_cluster_index,
				camera_cluster_index,
				cluster_count,
				encoded_distance))
			{
				uint32_t *pvs = structure_bsp_get_cluster_pvs(
					global_structure_bsp_get(),
					camera_cluster_index);

				pvs_visible = chupa_blood_halo_game_sound_combined_pas_test(
					(const uint8_t *)pvs,
					sizeof(combined_pas),
					source_cluster_index) ? TRUE : FALSE;
				if (pvs_visible)
				{
					struct chupa_halo_game_sound_point3 camera_position;
					struct chupa_halo_game_sound_vector3 abi_listener;
					real_vector3d listener_to_source;
					struct collision_result collision;
					uint32_t collision_flags;

					game_sound_point_to_abi(&camera->position,
						&camera_position);
					chupa_blood_halo_game_sound_vector_from_points3d(
						&camera_position, 1,
						&source_position, 1,
						&abi_listener, 1);
					listener_to_source.i = abi_listener.i;
					listener_to_source.j = abi_listener.j;
					listener_to_source.k = abi_listener.k;
					collision_flags =
						chupa_blood_halo_game_sound_obstruction_collision_flags();
					ray_obstructed = collision_test_vector(
						collision_flags,
						&camera->position,
						&listener_to_source,
						NONE,
						&collision) ? TRUE : FALSE;
				}
			}
		}
	}

	chupa_blood_halo_game_sound_obstruction_policy(
		source_cluster_index,
		camera_cluster_index,
		cluster_count,
		encoded_distance,
		pvs_visible != FALSE,
		ray_obstructed != FALSE,
		distance,
		&result, 1);
	source->obstruction = result.obstruction;
	source->occlusion = result.occlusion;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		926,
		global_current_collision_user_depth > 1);
	--global_current_collision_user_depth;
	chupa_blood_halo_game_sound_obstruction_cache_store(
		obstruction_cache,
		CHUPA_HALO_GAME_SOUND_OBSTRUCTION_CACHE_SLOTS,
		local_player_index,
		&source_position, 1,
		now,
		source->obstruction,
		source->occlusion);

	return;
}

/* ---------- private code */

static void game_sound_compute_combined_pas(
	void)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	short local_player_index;

	csmemset(
		combined_pas,
		0,
		BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));

	for (local_player_index = 0;
		local_player_index < MAXIMUM_LOCAL_PLAYERS;
		local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct observer_result const *camera = observer_get_camera(local_player_index);

			if (camera->location.cluster_index != NONE)
			{
				uint8_t encoded_distances[MAXIMUM_CLUSTERS_PER_STRUCTURE];
				short cluster_index;
				int32_t cluster_count = structure_bsp->clusters.count;
				int32_t stored_count = cluster_count;

				if (stored_count < 0)
					stored_count = 0;
				if (stored_count > MAXIMUM_CLUSTERS_PER_STRUCTURE)
					stored_count = MAXIMUM_CLUSTERS_PER_STRUCTURE;
				for (cluster_index = 0;
					cluster_index < structure_bsp->clusters.count;
					cluster_index++)
				{
					byte encoded = structure_bsp_get_cluster_encoded_sound_distance(
						structure_bsp,
						cluster_index,
						camera->location.cluster_index);

					if (cluster_index >= 0 &&
						cluster_index < MAXIMUM_CLUSTERS_PER_STRUCTURE)
					{
						encoded_distances[cluster_index] = (uint8_t)encoded;
					}
				}
				chupa_blood_halo_game_sound_combined_pas_add_listener(
					(uint8_t *)combined_pas,
					sizeof(combined_pas),
					camera->location.cluster_index,
					stored_count,
					encoded_distances,
					(size_t)stored_count);
			}
		}
	}

	return;
}

static boolean game_sound_location_potentially_audible(
	struct location *location)
{
	match_assert(
		"c:\\halo\\SOURCE\\sound\\game_sound.c",
		870,
		location->cluster_index>=NONE && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return chupa_blood_halo_game_sound_location_potentially_audible(
		location->cluster_index,
		(const uint8_t *)combined_pas,
		sizeof(combined_pas)) ? TRUE : FALSE;
}

static boolean game_sound_looping_definition_is_music(
	int32_t definition_index)
{
	struct looping_sound_definition *definition =
		looping_sound_definition_get(definition_index);
	short track_index;

	for (track_index = 0; track_index < definition->tracks.count; track_index++)
	{
		struct looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(
			&definition->tracks,
			track_index,
			struct looping_sound_track);

		if (track->loop_sound.index != NONE)
		{
			int16_t sound_class =
				sound_definition_get(track->loop_sound.index)->sound_class;

			if (chupa_blood_halo_game_sound_looping_definition_is_music(
				&sound_class, 1))
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

static void game_sound_update_potentially_audible_looping_sound(
	int32_t looping_sound_index,
	struct location const *location)
{
	struct game_looping_sound_datum *sound =
		game_sound_looping_get(looping_sound_index);
	struct looping_sound_definition *definition =
		looping_sound_definition_get(sound->definition_index);
	boolean serviced_last_frame =
		sound->last_audible_frame_index == NONE ||
		sound->last_audible_frame_index == game_sound_globals->update_index - 1;
	boolean audible;
	real_vector3d unused_velocity;
	struct sound_source source;
	struct chupa_halo_game_sound_looping_refresh_input input;
	struct chupa_halo_game_sound_looping_refresh_output output;
	int32_t refresh_state;
	real fade_time;
	boolean refresh_result;

	unused_velocity.i = 0.0f;
	unused_velocity.j = 0.0f;
	unused_velocity.k = 0.0f;
	source.spatialization_mode = CHUPA_HALO_GAME_SOUND_SPATIALIZATION_NONE;
	source.pad_2 = 0;
	source.scale = 0.0f;
	source.gain = 0.0f;
	source.location.position.x = 0.0f;
	source.location.position.y = 0.0f;
	source.location.position.z = 0.0f;
	source.location.forward.i = 0.0f;
	source.location.forward.j = 0.0f;
	source.location.forward.k = 0.0f;
	source.location.translational_velocity.i = 0.0f;
	source.location.translational_velocity.j = 0.0f;
	source.location.translational_velocity.k = 0.0f;
	source.location.game_location.leaf_index = 0;
	source.location.game_location.cluster_index = NONE;
	source.location.game_location.bonus = 0;
	source.obstruction = 0.0f;
	source.occlusion = 0.0f;

	if (!(sound->flags & CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED))
	{
		audible = object_get_function_value(
			sound->object_index,
			sound->function_index,
			&source.scale) ? TRUE : FALSE;
	}
	else
	{
		audible = (sound->flags &
			CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED_STOP) == 0 ?
			TRUE : FALSE;
		source.scale = sound->scale;
	}

	input.unattached = (sound->flags &
		CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED) != 0 ? 1 : 0;
	input.alternate = (sound->flags &
		CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_ALTERNATE) != 0 ? 1 : 0;
	input.fixed_fadeout = (sound->flags &
		CHUPA_HALO_GAME_SOUND_LOOPING_FLAG_UNATTACHED_STOP_FIXED_FADEOUT) != 0 ? 1 : 0;
	input.state = sound->state;
	input.serviced_last_frame = serviced_last_frame ? 1 : 0;
	input.audible = audible ? 1 : 0;
	input.scale = source.scale;
	input.refresh_result = 0;
	input.runtime_scripting_matches =
		definition->runtime_scripting_sound_index == looping_sound_index ? 1 : 0;
	output.refresh_performed = 0;
	output.refresh_state = CHUPA_HALO_GAME_SOUND_REFRESH_NONE;
	output.fade_time = 0.0f;
	output.state = sound->state;
	output.delete_looping_sound = 0;
	output.clear_runtime_scripting_sound_index = 0;
	output.update_last_audible_frame_index = 0;
	chupa_blood_halo_game_sound_looping_refresh_policy(
		&input, 1, &output, 1);
	if (!output.refresh_performed)
	{
		sound->state = output.state;
		if (output.update_last_audible_frame_index)
			sound->last_audible_frame_index =
				game_sound_globals->update_index;
		return;
	}

	if (sound->object_index != NONE)
	{
		real_matrix4x3 const *node_matrix = object_get_node_matrix(
			sound->object_index,
			sound->node_index);
		struct chupa_halo_game_sound_matrix4x3 abi_matrix;
		struct chupa_halo_game_sound_game_location abi_location;
		struct chupa_halo_game_sound_point3 abi_position;
		struct chupa_halo_game_sound_vector3 abi_forward;
		struct chupa_halo_game_sound_vector3 abi_velocity;
		struct chupa_halo_game_sound_source abi_source;
		real_vector3d velocity;

		velocity.i = 0.0f;
		velocity.j = 0.0f;
		velocity.k = 0.0f;
		object_get_velocities(
			sound->object_index,
			&velocity,
			&unused_velocity);
		game_sound_location_to_abi(location, &abi_location);
		game_sound_matrix_to_abi(node_matrix, &abi_matrix);
		game_sound_point_to_abi(&sound->position, &abi_position);
		game_sound_vector_to_abi(&sound->forward, &abi_forward);
		game_sound_vector_to_abi(&velocity, &abi_velocity);
		abi_source.spatialization_mode = CHUPA_HALO_GAME_SOUND_SPATIALIZATION_NONE;
		abi_source.pad_2 = 0;
		abi_source.scale = 0.0f;
		abi_source.gain = 0.0f;
		abi_source.location.position.x = 0.0f;
		abi_source.location.position.y = 0.0f;
		abi_source.location.position.z = 0.0f;
		abi_source.location.forward.i = 0.0f;
		abi_source.location.forward.j = 0.0f;
		abi_source.location.forward.k = 0.0f;
		abi_source.location.translational_velocity.i = 0.0f;
		abi_source.location.translational_velocity.j = 0.0f;
		abi_source.location.translational_velocity.k = 0.0f;
		abi_source.location.game_location.leaf_index = 0;
		abi_source.location.game_location.cluster_index = NONE;
		abi_source.location.game_location.bonus = 0;
		abi_source.obstruction = 0.0f;
		abi_source.occlusion = 0.0f;
		chupa_blood_halo_game_sound_looping_absolute_source(
			&abi_location, 1,
			&abi_matrix, 1,
			&abi_position, 1,
			&abi_forward, 1,
			&abi_velocity, 1,
			source.scale,
			&abi_source, 1);
		game_sound_source_from_abi(&abi_source, &source);
	}
	else
	{
		struct chupa_halo_game_sound_source abi_source;

		abi_source.spatialization_mode = CHUPA_HALO_GAME_SOUND_SPATIALIZATION_NONE;
		abi_source.pad_2 = 0;
		abi_source.scale = 0.0f;
		abi_source.gain = 0.0f;
		abi_source.location.position.x = 0.0f;
		abi_source.location.position.y = 0.0f;
		abi_source.location.position.z = 0.0f;
		abi_source.location.forward.i = 0.0f;
		abi_source.location.forward.j = 0.0f;
		abi_source.location.forward.k = 0.0f;
		abi_source.location.translational_velocity.i = 0.0f;
		abi_source.location.translational_velocity.j = 0.0f;
		abi_source.location.translational_velocity.k = 0.0f;
		abi_source.location.game_location.leaf_index = 0;
		abi_source.location.game_location.cluster_index = NONE;
		abi_source.location.game_location.bonus = 0;
		abi_source.obstruction = 0.0f;
		abi_source.occlusion = 0.0f;
		chupa_blood_halo_game_sound_looping_unattached_source(
			source.scale, &abi_source, 1);
		game_sound_source_from_abi(&abi_source, &source);
	}

	if (input.audible != 0)
		sound->state = output.state;
	refresh_state = output.refresh_state;
	fade_time = output.fade_time;
	refresh_result = sound_refresh_looping(
		sound->definition_index,
		looping_sound_index,
		&source,
		refresh_state,
		input.alternate != 0 ? TRUE : FALSE,
		fade_time) ? TRUE : FALSE;

	input.refresh_result = refresh_result ? 1 : 0;
	input.runtime_scripting_matches =
		definition->runtime_scripting_sound_index == looping_sound_index ? 1 : 0;
	chupa_blood_halo_game_sound_looping_refresh_policy(
		&input, 1, &output, 1);
	if (output.clear_runtime_scripting_sound_index)
	{
		definition->runtime_scripting_sound_index = NONE;
	}
	sound->state = output.state;
	if (output.delete_looping_sound)
	{
		game_looping_sound_delete(looping_sound_index);
	}
	if (output.update_last_audible_frame_index)
	{
		sound->last_audible_frame_index =
			game_sound_globals->update_index;
	}

	return;
}

static void game_sound_scripted_music_stop_all(
	void)
{
	int32_t looping_sound_index;

	for (looping_sound_index = data_next_index(game_looping_sound_data, NONE);
		looping_sound_index != NONE;
		looping_sound_index = data_next_index(game_looping_sound_data, looping_sound_index))
	{
		struct game_looping_sound_datum *looping_sound =
			game_sound_looping_get(looping_sound_index);

		if (looping_sound->object_index == NONE &&
			game_sound_looping_definition_is_music(looping_sound->definition_index))
		{
			game_sound_scripted_looping_sound_stop_internal(
				looping_sound->definition_index,
				TRUE);
		}
	}

	return;
}
