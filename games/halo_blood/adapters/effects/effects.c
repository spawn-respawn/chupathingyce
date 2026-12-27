/* Blood adapter for effects/effects.c. Effect lifecycle masks, delete and
 * location plans, allocation, entry-point setup, event scheduling, update
 * state transitions, first-person handling, information counts, BSP
 * reconnect policy and random/scale math live in
 * games/halo_blood/effects/effects.blood; this translation unit keeps the
 * exact C symbols and all tag/object/particle/sound/damage/decal host side
 * effects. */
#define real_local_random real_local_random_inline
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "game/game.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "memory/data.h"
#include "math/real_math.h"
#include "game/game_globals.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"
#undef real_local_random

#include <stdlib.h>
#include <string.h>

#include "../../effects/effects_abi.h"

/* ---------- constants ---------- */

enum effect_flags
{
	_effect_in_duration_bit = 0,
	_effect_loop_bit,
	_effect_stopping_bit,
	_effect_stopped_bit,
	_effect_invisible_bit,
	_effect_delete_on_stop_bit,
	_effect_nonviolent_bit,
	_effect_port_harmless_bit,
	NUMBER_OF_EFFECT_FLAGS
};

enum
{
	MAXIMUM_EFFECT_INSTANCES = 16,
	MAXIMUM_EFFECT_EVENTS_PER_UPDATE = 8,
	CORPSE_SETTLING_TIME = 30,
	MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT = 6
};

enum
{
	_effect_location_first_person_bit = 15
};

enum effect_camera_mode
{
	_effect_camera_mode_independent_of_camera_mode = 0,
	_effect_camera_mode_first_person_only,
	_effect_camera_mode_third_person_only,
	_effect_camera_mode_both,
	NUMBER_OF_EFFECT_CAMERA_MODES
};

enum effect_part_definition_flags
{
	_effect_part_definition_world_down_bit = 0,
	NUMBER_OF_EFFECT_PART_DEFINITION_FLAGS
};

enum effect_part_type_scale_flags
{
	_effect_part_type_scale_bit = 5,
	NUMBER_OF_EFFECT_PART_SCALEABLE_VALUES
};

enum effect_particle_definition_flags
{
	_effect_particle_attached_bit = 0,
	_effect_particle_random_orientation_bit,
	_effect_particle_tint_from_change_color_bit,
	_effect_particle_tint_interpolate_hsv_bit,
	_effect_particle_tint_do_it_the_hard_way_bit,
	NUMBER_OF_EFFECT_PARTICLE_DEFINITION_FLAGS
};

enum effect_particle_scale_flags
{
	_effect_particle_count_bit = 5,
	_effect_particle_count_delta_bit,
	_effect_particle_distribution_radius_bit,
	_effect_particle_distribution_radius_delta_bit,
	_effect_particle_radius_bit,
	_effect_particle_radius_delta_bit,
	_effect_particle_tint_bit,
	NUMBER_OF_EFFECT_PARTICLES_SCALEABLE_VALUES
};

enum effect_environment
{
	_effect_environment_anywhere = 0,
	_effect_environment_air,
	_effect_environment_water,
	_effect_environment_vacuum,
	NUMBER_OF_EFFECT_ENVIRONMENTS
};

enum effect_disposition
{
	_effect_disposition_agnostic = 0,
	_effect_disposition_violent,
	_effect_disposition_nonviolent,
	NUMBER_OF_EFFECT_DISPOSITIONS
};

enum effect_particle_distribution_function
{
	_effect_particle_distribution_function_start = 0,
	_effect_particle_distribution_function_end,
	_effect_particle_distribution_function_constant,
	_effect_particle_distribution_function_buildup,
	_effect_particle_distribution_function_falloff,
	_effect_particle_distribution_function_quadratic,
	NUMBER_OF_EFFECT_PARTICLE_DISTRIBUTION_FUNCTIONS
};

enum effect_velocity_scaleable_values_flags
{
	_effect_velocity_bit = 0,
	_effect_velocity_delta_bit,
	_effect_velocity_cone_bit,
	_effect_angular_velocity_bit,
	_effect_angular_velocity_delta_bit,
	NUMBER_OF_EFFECT_VELOCITY_SCALEABLE_VALUES
};

enum effect_definition_flags
{
	_effect_definition_deleted_when_inactive_bit = 0,
	_effect_definition_must_be_deterministic_bit,
	NUMBER_OF_EFFECT_DEFINITION_FLAGS
};

/* ---------- macros ---------- */

#define effect_get(index) ((struct effect_datum *)datum_get(effect_data, (index)))
#define effect_try_and_get(index) ((struct effect_datum *)datum_try_and_get(effect_data, (index)))
#define effect_location_get(index) ((struct effect_location_datum *)datum_get(effect_location_data, (index)))
#define effect_definition_get(index) ((struct effect_definition *)tag_get(EFFECT_DEFINITION_TAG, (index)))

/* ---------- globals ---------- */

extern struct data_array *effect_data;
struct data_array *effect_location_data;

boolean effects_corpse_nonviolent = TRUE;
boolean debug_effects_nonviolent = FALSE;
boolean effects_port_harmless = FALSE;

static struct effect_marker_list const *global_effect_marker_list;
static struct profile_section effects_update_section = {"effects_update", NONE, TRUE};
static boolean bad_change_color_reported = FALSE;

/* ---------- ABI conversion helpers ---------- */

static void chupa_effect_location_to_abi(
	const struct location *source,
	struct chupa_halo_effect_location *destination)
{
	destination->leaf_index = source->leaf_index;
	destination->cluster_index = source->cluster_index;
	destination->bonus = source->bonus;
}

static void chupa_effect_location_from_abi(
	const struct chupa_halo_effect_location *source,
	struct location *destination)
{
	destination->leaf_index = source->leaf_index;
	destination->cluster_index = source->cluster_index;
	destination->bonus = source->bonus;
}

static void chupa_effect_vector_to_abi(
	const real_vector3d *source, struct chupa_halo_camera_vector3 *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void chupa_effect_vector_from_abi(
	const struct chupa_halo_camera_vector3 *source, real_vector3d *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void chupa_effect_point_to_abi(
	const real_point3d *source, struct chupa_halo_camera_point3 *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void chupa_effect_point_from_abi(
	const struct chupa_halo_camera_point3 *source, real_point3d *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void chupa_effect_matrix_to_abi(
	const real_matrix4x3 *source, struct chupa_halo_camera_matrix4x3 *destination)
{
	destination->scale = source->scale;
	chupa_effect_vector_to_abi(&source->forward, &destination->forward);
	chupa_effect_vector_to_abi(&source->left, &destination->left);
	chupa_effect_vector_to_abi(&source->up, &destination->up);
	chupa_effect_point_to_abi(&source->position, &destination->position);
}

static void chupa_effect_matrix_from_abi(
	const struct chupa_halo_camera_matrix4x3 *source, real_matrix4x3 *destination)
{
	destination->scale = source->scale;
	chupa_effect_vector_from_abi(&source->forward, &destination->forward);
	chupa_effect_vector_from_abi(&source->left, &destination->left);
	chupa_effect_vector_from_abi(&source->up, &destination->up);
	chupa_effect_point_from_abi(&source->position, &destination->position);
}

static void chupa_effect_datum_to_abi(
	const struct effect_datum *source,
	struct chupa_halo_effect_datum *destination)
{
	int index;

	destination->identifier = source->header.identifier;
	destination->flags = source->header.flags;
	destination->definition_index = source->definition_index;
	destination->scale_a_function_index = source->scale_a_function_index;
	destination->scale_b_function_index = source->scale_b_function_index;
	destination->change_color_index = source->change_color_index;
	destination->unused0e = source->unused0e;
	destination->location.leaf_index = source->location.leaf_index;
	destination->location.cluster_index = source->location.cluster_index;
	destination->location.bonus = source->location.bonus;
	destination->color.red = source->color.red;
	destination->color.green = source->color.green;
	destination->color.blue = source->color.blue;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->object_index = source->object_index;
	destination->owner_object_index = source->owner_object_index;
	destination->scale_a = source->scale_a;
	destination->scale_b = source->scale_b;
	destination->local_player_index = source->local_player_index;
	destination->event_index = source->event_index;
	destination->event_time = source->event_time;
	destination->event_duration = source->event_duration;
	destination->last_event_fraction = source->last_event_fraction;
	for (index = 0; index < 32; index++)
	{
		destination->location_datum_indices[index] = source->location_datum_indices[index];
		destination->particle_counts[index] = source->particle_counts[index];
	}
}

static void chupa_effect_datum_from_abi(
	const struct chupa_halo_effect_datum *source,
	struct effect_datum *destination)
{
	int index;

	destination->header.flags = source->flags;
	destination->definition_index = source->definition_index;
	destination->scale_a_function_index = source->scale_a_function_index;
	destination->scale_b_function_index = source->scale_b_function_index;
	destination->change_color_index = source->change_color_index;
	destination->unused0e = source->unused0e;
	destination->location.leaf_index = source->location.leaf_index;
	destination->location.cluster_index = source->location.cluster_index;
	destination->location.bonus = source->location.bonus;
	destination->color.red = source->color.red;
	destination->color.green = source->color.green;
	destination->color.blue = source->color.blue;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->object_index = source->object_index;
	destination->owner_object_index = source->owner_object_index;
	destination->scale_a = source->scale_a;
	destination->scale_b = source->scale_b;
	destination->local_player_index = source->local_player_index;
	destination->event_index = source->event_index;
	destination->event_time = source->event_time;
	destination->event_duration = source->event_duration;
	destination->last_event_fraction = source->last_event_fraction;
	for (index = 0; index < 32; index++)
	{
		destination->location_datum_indices[index] = source->location_datum_indices[index];
		destination->particle_counts[index] = source->particle_counts[index];
	}
}

static void chupa_effect_definition_to_abi(
	const struct effect_definition *source,
	struct chupa_halo_effect_definition *destination)
{
	destination->flags = source->flags;
	destination->loop_start_index = source->loop_start_index;
	destination->loop_stop_index = source->loop_stop_index;
	destination->runtime_danger_radius = source->runtime_danger_radius;
	destination->location_count = source->locations.count;
	destination->event_count = source->events.count;
}

static void chupa_effect_event_to_abi(
	const struct effect_event_definition *source,
	struct chupa_halo_effect_event_definition *destination)
{
	destination->flags = source->flags;
	destination->skip_fraction = source->skip_fraction;
	destination->delay_lower_bound = source->delay_lower_bound;
	destination->delay_upper_bound = source->delay_upper_bound;
	destination->duration_lower_bound = source->duration_lower_bound;
	destination->duration_upper_bound = source->duration_upper_bound;
	destination->parts_count = source->parts.count;
	destination->particles_count = source->particles.count;
}

static struct chupa_halo_effect_event_definition *chupa_effect_events_to_abi(
	const struct effect_definition *definition, int32_t *out_count)
{
	int32_t count = definition->events.count;
	size_t bytes;
	struct chupa_halo_effect_event_definition *events;
	int32_t index;

	if (count < 0)
		count = 0;
	bytes = (count > 0) ? (size_t)count * sizeof(*events) : 1;
	events = (struct chupa_halo_effect_event_definition *)malloc(bytes);
	if (events == NULL)
		abort();
	for (index = 0; index < count; index++)
	{
		struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(
			&definition->events, index, struct effect_event_definition);
		chupa_effect_event_to_abi(event, &events[index]);
	}
	*out_count = count;
	return events;
}

static void chupa_effect_particles_to_abi(
	const struct chupa_halo_effect_particles_tag_definition *source,
	struct chupa_halo_effect_particles_definition *destination)
{
	destination->environment = source->environment;
	destination->disposition = source->disposition;
	destination->camera_mode = source->camera_mode;
	destination->location_index = source->location_index;
	destination->direction.yaw = source->direction.yaw;
	destination->direction.pitch = source->direction.pitch;
	destination->offset.i = source->offset.i;
	destination->offset.j = source->offset.j;
	destination->offset.k = source->offset.k;
	destination->runtime_direction.i = source->runtime_direction.i;
	destination->runtime_direction.j = source->runtime_direction.j;
	destination->runtime_direction.k = source->runtime_direction.k;
	destination->particle_index = source->particle.index;
	destination->flags = source->flags;
	destination->distribution_function = source->distribution_function;
	destination->count_lower_bound = source->count_lower_bound;
	destination->count_upper_bound = source->count_upper_bound;
	destination->distribution_radius_lower_bound = source->distribution_radius_lower_bound;
	destination->distribution_radius_upper_bound = source->distribution_radius_upper_bound;
	destination->velocity_lower_bound = source->velocity_lower_bound;
	destination->velocity_upper_bound = source->velocity_upper_bound;
	destination->velocity_cone_angle = source->velocity_cone_angle;
	destination->angular_velocity_lower_bound = source->angular_velocity_lower_bound;
	destination->angular_velocity_upper_bound = source->angular_velocity_upper_bound;
	destination->radius_lower_bound = source->radius_lower_bound;
	destination->radius_upper_bound = source->radius_upper_bound;
	destination->tint_lower_bound.alpha = source->tint_lower_bound.alpha;
	destination->tint_lower_bound.red = source->tint_lower_bound.red;
	destination->tint_lower_bound.green = source->tint_lower_bound.green;
	destination->tint_lower_bound.blue = source->tint_lower_bound.blue;
	destination->tint_upper_bound.alpha = source->tint_upper_bound.alpha;
	destination->tint_upper_bound.red = source->tint_upper_bound.red;
	destination->tint_upper_bound.green = source->tint_upper_bound.green;
	destination->tint_upper_bound.blue = source->tint_upper_bound.blue;
	destination->scale_a_flags = source->scale_a_flags;
	destination->scale_b_flags = source->scale_b_flags;
}

/* ---------- Blood policy call helpers ---------- */

static real chupa_effect_scale_policy(
	const struct effect_datum *effect,
	real value,
	uint32_t scale_a_flags,
	uint32_t scale_b_flags,
	short bit_index)
{
	struct chupa_halo_effect_datum effect_abi;

	chupa_effect_datum_to_abi(effect, &effect_abi);
	return chupa_blood_halo_effect_scale(&effect_abi, 1, value,
		scale_a_flags, scale_b_flags, (int16_t)bit_index);
}

static real chupa_effect_real_random_range_policy(
	uint32_t *seed,
	const struct effect_datum *effect,
	real lower_bound,
	real upper_bound,
	uint32_t scale_a_flags,
	uint32_t scale_b_flags,
	short first_bit_index)
{
	struct chupa_halo_effect_datum effect_abi;

	chupa_effect_datum_to_abi(effect, &effect_abi);
	return chupa_blood_halo_effect_real_random_range(seed, 1,
		&effect_abi, 1, lower_bound, upper_bound,
		scale_a_flags, scale_b_flags, (int16_t)first_bit_index);
}

static void chupa_effect_random_translational_velocity_policy(
	uint32_t *seed,
	const struct effect_datum *effect,
	const real_vector3d *forward,
	real_vector3d *direction,
	real_vector3d *velocity,
	real lower_bound,
	real upper_bound,
	real cone_angle,
	uint32_t scale_a_flags,
	uint32_t scale_b_flags)
{
	struct chupa_halo_effect_datum effect_abi;
	struct chupa_halo_camera_vector3 forward_abi;
	struct chupa_halo_effect_velocity_draw draw;
	uint32_t state = *seed;

	chupa_effect_datum_to_abi(effect, &effect_abi);
	chupa_effect_vector_to_abi(forward, &forward_abi);
	memset(&draw, 0, sizeof(draw));
	chupa_blood_halo_effect_random_translational_velocity_prepare(
		&state, 1, &effect_abi, 1, &forward_abi, 1,
		lower_bound, upper_bound, cone_angle,
		scale_a_flags, scale_b_flags, &draw, 1);
	if (draw.needs_axis != 0)
	{
		real_vector3d axis;
		struct chupa_halo_camera_vector3 axis_abi;
		struct chupa_halo_effect_velocity_draw finished;

		seed_random_direction3d(&state, &axis);
		chupa_effect_vector_to_abi(&axis, &axis_abi);
		memset(&finished, 0, sizeof(finished));
		chupa_blood_halo_effect_random_translational_velocity_finish(
			&draw, 1, &axis_abi, 1, &finished, 1);
		draw = finished;
	}
	*seed = state;
	chupa_effect_vector_from_abi(&draw.direction, direction);
	chupa_effect_vector_from_abi(&draw.velocity, velocity);
}

static void chupa_effect_random_angular_velocity_policy(
	uint32_t *seed,
	const struct effect_datum *effect,
	real_vector3d *velocity,
	real lower_bound,
	real upper_bound,
	uint32_t scale_a_flags,
	uint32_t scale_b_flags)
{
	struct chupa_halo_effect_datum effect_abi;
	struct chupa_halo_effect_angular_draw draw;
	struct chupa_halo_camera_vector3 out_abi;
	uint32_t state = *seed;

	chupa_effect_datum_to_abi(effect, &effect_abi);
	memset(&draw, 0, sizeof(draw));
	chupa_blood_halo_effect_random_angular_velocity_prepare(
		&state, 1, &effect_abi, 1, lower_bound, upper_bound,
		scale_a_flags, scale_b_flags, &draw, 1);
	if (draw.needs_axis != 0)
	{
		real_vector3d axis;
		struct chupa_halo_camera_vector3 axis_abi;

		seed_random_direction3d(&state, &axis);
		chupa_effect_vector_to_abi(&axis, &axis_abi);
		memset(&out_abi, 0, sizeof(out_abi));
		chupa_blood_halo_effect_random_angular_velocity_finish(
			&draw, 1, &axis_abi, 1, &out_abi, 1);
		chupa_effect_vector_from_abi(&out_abi, velocity);
	}
	else
	{
		*velocity = *global_zero_vector3d;
	}
	*seed = state;
}

static boolean chupa_effect_allowed_by_environment_policy(
	short environment,
	struct location const *location,
	real_point3d const *world_point)
{
	boolean underwater = FALSE;

	if (chupa_blood_halo_effect_environment_underwater_required(
		(int16_t)environment))
	{
		underwater = scenario_location_underwater(location, world_point, NULL);
	}
	return chupa_blood_halo_effect_allowed_by_environment(
		(int16_t)environment, underwater != FALSE) ? TRUE : FALSE;
}

static boolean chupa_effect_part_allowed_by_disposition_policy(
	boolean nonviolent,
	short disposition)
{
	return chupa_blood_halo_effect_part_allowed_by_disposition(
		nonviolent != FALSE, (int16_t)disposition) ? TRUE : FALSE;
}

/* ---------- private host helper ports ---------- */

static struct effect_location_datum *chupa_effect_location_get_next_instance(
	struct effect_datum const *effect,
	int32_t *location_datum_index,
	short camera_mode)
{
	struct effect_location_datum *location = NULL;

	while (*location_datum_index != NONE)
	{
		int32_t local_count = 0;

		location = effect_location_get(*location_datum_index);
		*location_datum_index = location->next_instance_location_index;
		if (camera_mode == _effect_camera_mode_both &&
			effect->local_player_index != NONE)
			local_count = local_player_count();
		if (chupa_blood_halo_effect_location_camera_accepts(
			effect->local_player_index, local_count,
			location->node_designator, (int16_t)camera_mode))
			return location;
	}
	return location;
}

static void chupa_effect_marker_list_get_marker(
	struct object_marker *marker,
	struct effect_marker_list const *marker_list,
	short effect_marker_index)
{
	real_point3d point;
	real_vector3d forward;
	real_vector3d up;
	real_matrix4x3 marker_matrix;

	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 1120,
		effect_marker_index>=0 && effect_marker_index<marker_list->count);
	match_assert_valid_real_normal3d("c:\\halo\\SOURCE\\effects\\effects.c",
		1121, &marker_list->forwards[effect_marker_index]);

	marker->node_index = marker_list->node_index;

	if (marker_list->node_matrix)
	{
		real_matrix4x3 node_matrix;

		chupa_effect_matrix_from_abi(marker_list->node_matrix, &node_matrix);
		matrix4x3_inverse_transform_point(&node_matrix,
			&marker_list->points[effect_marker_index], &point);
		matrix4x3_inverse_transform_normal(&node_matrix,
			&marker_list->forwards[effect_marker_index], &forward);
	}
	else
	{
		point.x = marker_list->points[effect_marker_index].x;
		point.y = marker_list->points[effect_marker_index].y;
		point.z = marker_list->points[effect_marker_index].z;
		forward.i = marker_list->forwards[effect_marker_index].i;
		forward.j = marker_list->forwards[effect_marker_index].j;
		forward.k = marker_list->forwards[effect_marker_index].k;
	}

	match_assert_valid_real_normal3d("c:\\halo\\SOURCE\\effects\\effects.c",
		1136, &forward);

	perpendicular3d(&forward, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&marker_matrix, &point, &forward, &up);
	memcpy(&marker->node_matrix, &marker_matrix, sizeof(marker->node_matrix));
}

static short chupa_effect_marker_list_get_markers_by_name(
	int32_t object_index,
	char const *name,
	struct object_marker *markers,
	short maximum_marker_count)
{
	short marker_count = 0;

	(void)object_index;
	if (global_effect_marker_list->names && csstrlen(name))
	{
		short marker_index;

		for (marker_index = 0; marker_count < maximum_marker_count; marker_index++)
		{
			if (marker_index >= global_effect_marker_list->count)
				break;

			if (csstrcmp(name, global_effect_marker_list->names[marker_index]) == 0)
			{
				struct object_marker *marker = &markers[marker_count++];

				chupa_effect_marker_list_get_marker(marker,
					global_effect_marker_list, marker_index);
			}
		}
	}

	if (marker_count == 0)
	{
		chupa_effect_marker_list_get_marker(markers,
			global_effect_marker_list, 0);
		marker_count = 1;
	}

	return marker_count;
}

static boolean chupa_effects_object_is_corpse(int32_t object_index)
{
	boolean is_corpse = FALSE;
	struct biped_datum *unit = biped_try_and_get(object_index);

	if (unit && TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		if (unit->unit.time_of_death != NONE)
		{
			is_corpse = chupa_blood_halo_effect_corpse_is_settled(
				TRUE, unit->unit.time_of_death, game_time_get()) ? TRUE : FALSE;
		}
	}

	return is_corpse;
}

static void chupa_effect_apply_corpse_nonviolent(
	struct effect_datum *effect,
	boolean is_corpse)
{
	effect->header.flags = chupa_blood_halo_effect_apply_corpse_nonviolent(
		effect->header.flags, effects_corpse_nonviolent != FALSE,
		is_corpse != FALSE);
}

static real_matrix4x3 *chupa_effect_get_node_matrix(
	struct effect_datum const *effect,
	short node_designator)
{
	short node_index;

	if (node_designator != NONE &&
		chupa_blood_halo_effect_location_is_first_person(node_designator))
	{
		node_index = chupa_blood_halo_effect_location_node_index(
			node_designator);
		return first_person_weapon_get_node_matrix(
			effect->local_player_index, node_index);
	}

	if (node_designator == NONE)
		node_index = NONE;
	else
		node_index = chupa_blood_halo_effect_location_node_index(
			node_designator);

	return object_get_node_matrix(effect->object_index, node_index);
}

static uint32_t *chupa_effect_get_random_seed(int32_t definition_index)
{
	struct effect_definition *definition =
		effect_definition_get(definition_index);

	if (TEST_FLAG(definition->flags,
		_effect_definition_must_be_deterministic_bit))
		return get_global_random_seed_address();

	return get_global_local_random_seed_address();
}

static void chupa_effect_set_event(int32_t effect_index, short event_index)
{
	struct effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);

		if (event_index >= 0 && event_index < definition->events.count)
		{
			int32_t event_count;
			struct chupa_halo_effect_event_definition *events =
				chupa_effect_events_to_abi(definition, &event_count);
			struct chupa_halo_effect_datum effect_abi;
			uint32_t *seed_address =
				chupa_effect_get_random_seed(effect->definition_index);
			uint32_t seed_state = *seed_address;

			chupa_effect_datum_to_abi(effect, &effect_abi);
			chupa_blood_halo_effect_set_event(&effect_abi, 1,
				events, (size_t)event_count, (int16_t)event_index,
				&seed_state, 1);
			*seed_address = seed_state;
			chupa_effect_datum_from_abi(&effect_abi, effect);
			free(events);
		}
	}
}

static int32_t chupa_effect_allocate(
	int32_t definition_index,
	int32_t owner_object_index,
	boolean can_be_deterministic)
{
	int32_t effect_index = NONE;
	boolean in_editor = game_in_editor();

	if (!in_editor && definition_index != NONE)
	{
		struct effect_definition *definition =
			effect_definition_get(definition_index);
		struct chupa_halo_effect_allocate_plan plan;

		chupa_blood_halo_effect_allocate_plan(definition_index,
			definition->flags, definition->events.count,
			can_be_deterministic != FALSE, FALSE,
			effects_port_harmless != FALSE, &plan, 1);
		if (plan.rejection ==
			CHUPA_HALO_EFFECTS_ALLOCATE_REJECTION_MUST_BE_DETERMINISTIC)
		{
			error(_error_silent,
				"cannot create objects, lights, or damage from an effect created by particles.");
		}
		else if (plan.allowed != 0)
		{
			effect_index = datum_new(effect_data);

			if (effect_index == NONE &&
				plan.must_evict_non_deterministic != 0)
			{
				for (effect_index = data_next_index(effect_data, NONE);
					effect_index != NONE;
					effect_index = data_next_index(effect_data, effect_index))
				{
					if (!TEST_FLAG(
						effect_definition_get(
							effect_get(effect_index)->definition_index)->flags,
						_effect_definition_must_be_deterministic_bit))
					{
						datum_delete(effect_data, effect_index);
						effect_index = datum_new(effect_data);
						match_assert(
							"c:\\halo\\SOURCE\\effects\\effects.c",
							941,
							effect_index!=NONE);
						break;
					}
				}
			}

			if (effect_index != NONE)
			{
				struct effect_datum *effect = effect_get(effect_index);

				effect->definition_index = definition_index;
				effect->owner_object_index = owner_object_index;
				effect->local_player_index = NONE;
				effect->header.flags = plan.initial_flags;
				chupa_effect_set_event(effect_index, 0);
			}
		}
	}
	else
	{
		struct chupa_halo_effect_allocate_plan plan;

		chupa_blood_halo_effect_allocate_plan(definition_index, 0, 0,
			can_be_deterministic != FALSE, in_editor != FALSE,
			effects_port_harmless != FALSE, &plan, 1);
	}

	return effect_index;
}

static void chupa_impulse_effect_initialize(
	struct effect_datum *effect,
	real scale_a,
	real scale_b,
	real_rgb_color const *color,
	struct effect_vector_field const *impulse_field)
{
	struct chupa_halo_effect_rgb_color color_abi;
	struct chupa_halo_effect_rgb_color color_out;

	memset(&color_abi, 0, sizeof(color_abi));
	if (color != NULL)
	{
		color_abi.red = color->red;
		color_abi.green = color->green;
		color_abi.blue = color->blue;
	}
	memset(&color_out, 0, sizeof(color_out));
	chupa_blood_halo_effect_impulse_color(color != NULL, &color_abi,
		color != NULL ? 1 : 0, &color_out, 1);

	effect->scale_a = scale_a;
	effect->scale_b = scale_b;
	effect->color.red = color_out.red;
	effect->color.green = color_out.green;
	effect->color.blue = color_out.blue;

	if (impulse_field)
	{
		effect->impulse_field = *impulse_field;
	}
	else
	{
		effect->impulse_field.translational_function = NULL;
		effect->impulse_field.angular_function = NULL;
	}
}

static int32_t chupa_effect_build_location(
	struct effect_datum *effect,
	struct object_marker const *marker,
	short location_index,
	boolean first_person_weapon)
{
	int32_t location_datum_index = datum_new(effect_location_data);

	if (location_datum_index != NONE)
	{
		struct effect_location_datum *location =
			effect_location_get(location_datum_index);
		int32_t node_designator;

		if (marker->node_index == NONE)
			node_designator = NONE;
		else
			node_designator = chupa_blood_halo_effect_location_node_designator(
				marker->node_index, first_person_weapon != FALSE);

		location->node_designator = (short)node_designator;
		chupa_effect_matrix_to_abi(&marker->node_matrix, &location->matrix);
		location->next_instance_location_index =
			effect->location_datum_indices[location_index];
		effect->location_datum_indices[location_index] = location_datum_index;
	}

	return location_datum_index;
}

static void chupa_effect_build_locations(
	struct effect_datum *effect,
	short (*get_markers_by_name)(
		int32_t object_index,
		char const *name,
		struct object_marker *markers,
		short maximum_marker_count))
{
	struct effect_definition *definition =
		effect_definition_get(effect->definition_index);
	struct object_marker markers[MAXIMUM_EFFECT_INSTANCES];
	struct chupa_halo_effect_location_build_plan plan;
	int32_t location_index;

	chupa_blood_halo_effects_location_build_plan(definition->locations.count,
		&plan, 1);
	if (plan.exceeded > 0)
	{
		error(
			_error_silent,
			"effect %s has %d locations (only %d are used)",
			tag_get_name(effect->definition_index),
			definition->locations.count,
			32);
		definition->locations.count = 32;
	}

	for (location_index = 0;
		location_index < plan.location_count;
		location_index++)
	{
		struct chupa_halo_effect_location_definition *location =
			TAG_BLOCK_GET_ELEMENT(
				&definition->locations,
				location_index,
				struct chupa_halo_effect_location_definition);
		short marker_count = get_markers_by_name(
			effect->object_index,
			location->marker_name,
			markers,
			NUMBEROF(markers));
		short marker_index;

		for (marker_index = 0; marker_index < marker_count; marker_index++)
		{
			if (chupa_effect_build_location(
				effect,
				&markers[marker_index],
				(short)location_index,
				get_markers_by_name == first_person_weapon_get_marker_by_name) == NONE)
			{
				break;
			}
		}
	}
}

static void chupa_effect_generate_part(
	struct effect_datum const *effect,
	struct effect_part_definition const *part_definition,
	struct effect_location_datum const *instance,
	real_point3d const *world_point,
	real_vector3d const *world_forward,
	real_vector3d const *world_up,
	real scale)
{
	real_vector3d direction;
	real_vector3d velocity;
	struct location effect_location;

	chupa_effect_location_from_abi(&effect->location, &effect_location);

	switch (part_definition->runtime_base_class_tag)
	{
		case PARTICLE_SYSTEM_DEFINITION_TAG:
		{
			real_argb_color tint;

			tint.alpha = 1.0f;
			tint.rgb.red = effect->color.red;
			tint.rgb.green = effect->color.green;
			tint.rgb.blue = effect->color.blue;

			chupa_effect_random_translational_velocity_policy(
				get_global_local_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->scale_a_flags,
				part_definition->scale_b_flags);

			velocity.i += effect->velocity.i;
			velocity.j += effect->velocity.j;
			velocity.k += effect->velocity.k;

			particle_system_new_unattached(
				part_definition->reference.index,
				world_point,
				&velocity,
				&tint,
				scale);
			break;
		}

		case SOUND_DEFINITION_TAG:
			if (effect->object_index != NONE)
			{
				short node_index = instance->node_designator;

				if (node_index != NONE)
					node_index &= (short)(FLAG(_effect_location_first_person_bit) - 1);

				object_impulse_sound_new(
					effect->object_index,
					part_definition->reference.index,
					node_index,
					&instance->matrix.position,
					&instance->matrix.forward,
					scale);
			}
			else
			{
				struct sound_location location;
				real_point3d position;
				real_vector3d forward;

				chupa_effect_point_from_abi(&instance->matrix.position, &position);
				chupa_effect_vector_from_abi(&instance->matrix.forward, &forward);
				location.position = *world_point;
				location.forward = *world_forward;
				location.translational_velocity = *global_zero_vector3d;
				chupa_effect_location_from_abi(&effect->location,
					&location.game_location);

				unattached_impulse_sound_new(
					part_definition->reference.index,
					&location,
					scale);
			}
			break;

		case OBJECT_DEFINITION_TAG:
		{
			struct object_placement_data data;
			uint32_t *seed;

			object_placement_data_new(
				&data,
				part_definition->reference.index,
				effect->owner_object_index);

			data.position = *world_point;
			data.forward = *world_forward;
			data.up = *world_up;

			chupa_effect_random_translational_velocity_policy(
				get_global_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&data.translational_velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->scale_a_flags,
				part_definition->scale_b_flags);

			data.translational_velocity.i += effect->velocity.i;
			data.translational_velocity.j += effect->velocity.j;
			data.translational_velocity.k += effect->velocity.k;

			seed = get_global_random_seed_address();
			chupa_effect_random_angular_velocity_policy(
				seed,
				effect,
				&data.angular_velocity,
				part_definition->angular_velocity_lower_bound,
				part_definition->angular_velocity_upper_bound,
				part_definition->scale_a_flags,
				part_definition->scale_b_flags);

			object_new(&data);
			break;
		}

		case DECAL_GROUP_TAG:
		{
			real radius_modifier;

			chupa_effect_random_translational_velocity_policy(
				get_global_local_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->scale_a_flags,
				part_definition->scale_b_flags);

			radius_modifier = chupa_blood_halo_effect_real_seed_random_range(
				get_global_local_random_seed_address(), 1,
				part_definition->radius_modifier_lower_bound,
				part_definition->radius_modifier_upper_bound);

			decal_new(
				part_definition->reference.index,
				world_point,
				&velocity,
				radius_modifier,
				FALSE,
				NONE,
				NULL);
			break;
		}

		case DAMAGE_EFFECT_DEFINITION_TAG:
		{
			struct damage_data damage;
			struct object_datum *owner =
				object_try_and_get(effect->owner_object_index);

			if (TEST_FLAG(effect->header.flags, _effect_port_harmless_bit))
				break;
			damage_data_new(&damage, part_definition->reference.index);

			if (owner)
			{
				damage.owner_player_index = owner->object.owner_player_index;
				damage.owner_object_index = effect->owner_object_index;
				damage.owner_team_index = owner->object.owner_team_index;
			}

			damage.scale = scale;
			chupa_effect_location_from_abi(&effect->location, &damage.location);
			damage.origin = *world_point;
			damage.epicenter = *world_point;
			damage.direction = *world_forward;

			area_of_effect_cause_damage(&damage, NONE);
			break;
		}

		case LIGHT_DEFINITION_TAG:
		{
			short node_index = instance->node_designator;
			real_point3d position;
			real_vector3d forward;

			if (node_index != NONE)
				node_index &= (short)(FLAG(_effect_location_first_person_bit) - 1);

			chupa_effect_point_from_abi(&instance->matrix.position, &position);
			chupa_effect_vector_from_abi(&instance->matrix.forward, &forward);

			light_new_unattached(
				part_definition->reference.index,
				effect->object_index,
				node_index,
				&position,
				&forward,
				scale);
			break;
		}

		default:
			match_vassert(
				"c:\\halo\\SOURCE\\effects\\effects.c",
				1753,
				FALSE,
				csprintf(
					temporary,
					"effect %s has a bad part %s",
					tag_get_name(effect->definition_index),
					part_definition->reference.name));
			break;
	}
}

static void chupa_effect_generate_parts(struct effect_datum *effect)
{
	struct effect_definition *definition =
		effect_definition_get(effect->definition_index);
	struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(
		&definition->events,
		effect->event_index,
		struct effect_event_definition);
	short part_index;
	struct location effect_location;

	chupa_effect_location_from_abi(&effect->location, &effect_location);

	for (part_index = 0; part_index < event->parts.count; part_index++)
	{
		struct effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(
			&event->parts,
			part_index,
			struct effect_part_definition);
		int32_t location_datum_index;
		struct effect_location_datum *instance;

		if (part->location_index < 0 ||
			part->location_index >= definition->locations.count ||
			part->location_index >= 32 ||
			part->reference.index == NONE)
		{
			continue;
		}

		if (!chupa_effect_part_allowed_by_disposition_policy(
			TEST_FLAG(effect->header.flags, _effect_nonviolent_bit),
			part->disposition))
		{
			continue;
		}

		location_datum_index = effect->location_datum_indices[part->location_index];

		while ((instance = chupa_effect_location_get_next_instance(
			effect,
			&location_datum_index,
			_effect_camera_mode_independent_of_camera_mode)) != NULL)
		{
			real_point3d world_point;
			real_vector3d world_forward;
			real_vector3d world_up;
			real scale;

			if (instance->node_designator != NONE)
			{
				real_matrix4x3 *node_matrix = chupa_effect_get_node_matrix(
					effect,
					instance->node_designator);
				real_matrix4x3 instance_matrix;
				real_point3d instance_position;
				real_vector3d instance_forward;
				real_vector3d instance_up;

				chupa_effect_matrix_from_abi(&instance->matrix, &instance_matrix);
				chupa_effect_point_from_abi(&instance->matrix.position,
					&instance_position);
				chupa_effect_vector_from_abi(&instance->matrix.forward,
					&instance_forward);
				chupa_effect_vector_from_abi(&instance->matrix.up,
					&instance_up);

				matrix4x3_transform_point(
					node_matrix,
					&instance_position,
					&world_point);
				matrix4x3_transform_normal(
					node_matrix,
					&instance_forward,
					&world_forward);
				matrix4x3_transform_normal(
					node_matrix,
					&instance_up,
					&world_up);
			}
			else
			{
				chupa_effect_point_from_abi(&instance->matrix.position,
					&world_point);
				chupa_effect_vector_from_abi(&instance->matrix.forward,
					&world_forward);
				chupa_effect_vector_from_abi(&instance->matrix.up,
					&world_up);
			}

			if (TEST_FLAG(part->flags, _effect_part_definition_world_down_bit))
			{
				world_forward = *global_down3d;
				world_up = *global_forward3d;
			}

			if (chupa_effect_allowed_by_environment_policy(
				part->environment,
				&effect_location,
				&world_point))
			{
				scale = chupa_effect_scale_policy(
					effect,
					1.0f,
					part->scale_a_flags,
					part->scale_b_flags,
					_effect_part_type_scale_bit);
				chupa_effect_generate_part(
					effect,
					part,
					instance,
					&world_point,
					&world_forward,
					&world_up,
					scale);
			}
		}
	}
}

static void chupa_effect_generate_particles(struct effect_datum *effect)
{
	struct effect_definition *definition =
		effect_definition_get(effect->definition_index);
	struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(
		&definition->events,
		effect->event_index,
		struct effect_event_definition);
	real last_event_fraction = effect->last_event_fraction;
	real event_fraction;
	short particle_index;
	struct location effect_location;

	if (effect->event_duration > 0.0f)
		event_fraction = effect->event_time / effect->event_duration;
	else
		event_fraction = 1.0f;

	chupa_effect_location_from_abi(&effect->location, &effect_location);

	for (particle_index = 0;
		particle_index < event->particles.count &&
			particle_index < 32;
		particle_index++)
	{
		struct chupa_halo_effect_particles_tag_definition *particles =
			TAG_BLOCK_GET_ELEMENT(
				&event->particles,
				particle_index,
				struct chupa_halo_effect_particles_tag_definition);
		short count_delta;
		int32_t location_datum_index;
		struct effect_location_datum *instance;

		if (particles->location_index < 0 ||
			particles->location_index >= definition->locations.count ||
			particles->location_index >= 32)
		{
			continue;
		}

		if (!chupa_effect_part_allowed_by_disposition_policy(
			TEST_FLAG(effect->header.flags, _effect_nonviolent_bit),
			particles->disposition))
		{
			continue;
		}

		count_delta = (short)chupa_blood_halo_effect_particle_count_delta(
			effect->particle_counts[particle_index],
			particles->distribution_function,
			last_event_fraction,
			event_fraction);

		match_assert(
			"c:\\halo\\SOURCE\\effects\\effects.c",
			1411,
			count_delta>=0);

		if (count_delta <= 0)
			continue;

		location_datum_index =
			effect->location_datum_indices[particles->location_index];
		instance = chupa_effect_location_get_next_instance(
			effect,
			&location_datum_index,
			particles->camera_mode);

		while (instance)
		{
			short instance_particle_index;

			for (instance_particle_index = 0;
				instance_particle_index < count_delta;
				instance_particle_index++)
			{
				struct new_particle_data data;
				real_vector3d random_offset;
				real_vector3d relative_offset;
				real_point3d world_point;
				real_vector3d world_direction;
				real_vector3d world_velocity;
				real emission_radius;
				uint32_t *local_seed = get_global_local_random_seed_address();
				struct chupa_halo_camera_matrix4x3 instance_matrix_abi;
				real_matrix4x3 instance_matrix;

				memset(&data, 0, sizeof(data));
				emission_radius = chupa_effect_real_random_range_policy(
					local_seed,
					effect,
					particles->distribution_radius_lower_bound,
					particles->distribution_radius_upper_bound,
					particles->scale_a_flags,
					particles->scale_b_flags,
					_effect_particle_distribution_radius_bit);

				local_random_direction3d(&random_offset);
				chupa_effect_matrix_to_abi(&instance->matrix, &instance_matrix_abi);
				chupa_effect_matrix_from_abi(&instance_matrix_abi, &instance_matrix);
				matrix4x3_transform_vector(
					&instance_matrix,
					(real_vector3d const *)&particles->offset,
					&relative_offset);

				data.position.x = instance_matrix_abi.position.x +
					random_offset.i * emission_radius + relative_offset.i;
				data.position.y = instance_matrix_abi.position.y +
					random_offset.j * emission_radius + relative_offset.j;
				data.position.z = instance_matrix_abi.position.z +
					random_offset.k * emission_radius + relative_offset.k;

				chupa_effect_random_translational_velocity_policy(
					local_seed,
					effect,
					(real_vector3d const *)&particles->runtime_direction,
					&data.direction,
					&data.velocity,
					particles->velocity_lower_bound,
					particles->velocity_upper_bound,
					particles->velocity_cone_angle,
					particles->scale_a_flags,
					particles->scale_b_flags);

				matrix4x3_transform_normal(
					&instance_matrix,
					&data.direction,
					&data.direction);
				matrix4x3_transform_vector(
					&instance_matrix,
					&data.velocity,
					&data.velocity);

				if (instance->node_designator != NONE)
				{
					real_matrix4x3 *node_matrix = chupa_effect_get_node_matrix(
						effect,
						instance->node_designator);

					matrix4x3_transform_point(
						node_matrix,
						&data.position,
						&world_point);
					matrix4x3_transform_normal(
						node_matrix,
						&data.direction,
						&world_direction);
					matrix4x3_transform_vector(
						node_matrix,
						&data.velocity,
						&world_velocity);
				}
				else
				{
					world_point = data.position;
					world_direction = data.direction;
					world_velocity = data.velocity;
				}

				if (chupa_effect_allowed_by_environment_policy(
					particles->environment,
					&effect_location,
					&world_point))
				{
					data.definition_index = particles->particle.index;

					if (TEST_FLAG(particles->flags, _effect_particle_attached_bit))
					{
						short node_index = instance->node_designator;

						if (node_index != NONE)
							node_index &= (short)(FLAG(_effect_location_first_person_bit) - 1);

						data.object_index = effect->object_index;
						data.node_index = node_index;
						data.initial_impulse = *global_zero_vector3d;
					}
					else
					{
						if (effect->impulse_field.translational_function)
						{
							effect->impulse_field.translational_function(
								(struct chupa_halo_camera_vector3 *)&data.initial_impulse,
								(struct chupa_halo_camera_point3 *)&world_point,
								effect->impulse_field.user_data);
						}
						else
						{
							data.initial_impulse = *global_zero_vector3d;
						}

						data.object_index = NONE;
						data.position = world_point;
						data.direction = world_direction;
						data.velocity.i = world_velocity.i + effect->velocity.i * 30.0f;
						data.velocity.j = world_velocity.j + effect->velocity.j * 30.0f;
						data.velocity.k = world_velocity.k + effect->velocity.k * 30.0f;
					}

					data.radius = chupa_effect_real_random_range_policy(
						local_seed,
						effect,
						particles->radius_lower_bound,
						particles->radius_upper_bound,
						particles->scale_a_flags,
						particles->scale_b_flags,
						_effect_particle_radius_bit);
					data.angular_velocity = chupa_effect_real_random_range_policy(
						local_seed,
						effect,
						particles->angular_velocity_lower_bound,
						particles->angular_velocity_upper_bound,
						particles->scale_a_flags,
						particles->scale_b_flags,
						_effect_angular_velocity_bit);
					data.rotation = TEST_FLAG(
						particles->flags,
						_effect_particle_random_orientation_bit)
						? chupa_blood_halo_effect_real_seed_random_range(
							local_seed, 1, 0.0f, 2.f*_pi)
						: 0.0f;

					if (TEST_FLAG(particles->scale_a_flags, _effect_particle_tint_bit) ||
						TEST_FLAG(particles->scale_b_flags, _effect_particle_tint_bit))
					{
						data.color.alpha = chupa_effect_scale_policy(
							effect,
							1.0f,
							particles->scale_a_flags,
							particles->scale_b_flags,
							_effect_particle_tint_bit);
					}
					else
					{
						data.color.alpha = chupa_blood_halo_effect_real_seed_random(
							local_seed, 1);
					}

					rgb_colors_interpolate(
						&data.color.rgb,
						(particles->flags >> _effect_particle_tint_interpolate_hsv_bit) & 3,
						(real_rgb_color const *)&particles->tint_lower_bound.red,
						(real_rgb_color const *)&particles->tint_upper_bound.red,
						data.color.alpha);
					data.color.alpha =
						(1.0f - data.color.alpha) * particles->tint_lower_bound.alpha +
						particles->tint_upper_bound.alpha * data.color.alpha;

					if (TEST_FLAG(
						particles->flags,
						_effect_particle_tint_from_change_color_bit))
					{
						data.color.rgb.red *= effect->color.red;
						data.color.rgb.green *= effect->color.green;
						data.color.rgb.blue *= effect->color.blue;
					}

					data.local_player_index = effect->local_player_index;
					data.attached_to_local_player = instance->node_designator != NONE &&
						chupa_blood_halo_effect_location_is_first_person(
							instance->node_designator);
					data.dont_draw_first_person =
						particles->camera_mode == _effect_camera_mode_third_person_only;
					data.dont_draw_third_person =
						particles->camera_mode == _effect_camera_mode_first_person_only;

					if (TEST_FLAG(particles->flags, _effect_particle_attached_bit) ||
						instance->node_designator == NONE ||
						chupa_blood_halo_effect_location_is_first_person(
							instance->node_designator) ||
						(!TEST_FLAG(effect->header.flags, _effect_loop_bit) &&
							(last_event_fraction < 0.0f ||
								particles->distribution_function == _effect_particle_distribution_function_start ||
								particles->distribution_function == _effect_particle_distribution_function_end)) ||
						!render_interpolation_particle_later(
							&data,
							effect->object_index,
							instance->node_designator,
							(real)instance_particle_index / count_delta))
					{
						particle_new(&data);
					}
				}
			}

			instance = chupa_effect_location_get_next_instance(
				effect,
				&location_datum_index,
				particles->camera_mode);
		}
	}

	effect->last_event_fraction = event_fraction;
}

static boolean chupa_effect_location_potentially_visible_local(
	struct location const *location)
{
#ifdef HALO_GAME_BROWSER
	boolean dedicated_server_active(void);

	if (dedicated_server_active())
		return scenario_location_potentially_visible(location);
#endif
	return scenario_location_potentially_visible_local(location);
}

static void chupa_effect_update(int32_t effect_index, real dt)
{
	struct effect_datum *effect = effect_get(effect_index);
	struct effect_definition *definition =
		effect_definition_get(effect->definition_index);
	boolean visible;
	short iteration_index;

	if (effect->object_index != NONE)
	{
		struct object_datum *object =
			object_try_and_get(effect->object_index);
		struct object_datum *parent;
		int32_t parent_object_index;

		if (!object)
		{
			effect_delete(effect_index);
			return;
		}

		parent_object_index = object_get_ultimate_parent(effect->object_index);
		parent = object_get(parent_object_index);
		if (TEST_FLAG(parent->object.flags, _object_connected_to_map_bit))
		{
			effect->location.leaf_index = parent->object.location.leaf_index;
			effect->location.cluster_index = parent->object.location.cluster_index;
			effect->location.bonus = parent->object.location.bonus;
			effect->velocity.i = parent->object.translational_velocity.i;
			effect->velocity.j = parent->object.translational_velocity.j;
			effect->velocity.k = parent->object.translational_velocity.k;
		}
		else
		{
			effect->location.cluster_index = NONE;
		}

		if (TEST_FLAG(effect->header.flags, _effect_loop_bit))
		{
			boolean scale_a_valid = object_get_function_value(
				effect->object_index,
				effect->scale_a_function_index,
				&effect->scale_a);
			struct chupa_halo_effect_datum effect_abi;
			struct chupa_halo_effect_definition definition_abi;
			struct chupa_halo_effect_update_object_policy policy;

			chupa_effect_datum_to_abi(effect, &effect_abi);
			chupa_effect_definition_to_abi(definition, &definition_abi);
			chupa_blood_halo_effect_update_object_policy(
				&effect_abi, 1, &definition_abi, 1,
				TRUE, scale_a_valid != FALSE, &policy, 1);

			if (policy.action ==
				CHUPA_HALO_EFFECTS_UPDATE_OBJECT_DELETE_INACTIVE)
			{
				struct object_definition *object_definition =
					object_definition_get(object->definition_index);
				short attachment_index;
				short attachment_count = (short)MIN(
					object_definition->object.attachments.count,
					MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT);

				for (attachment_index = 0;
					attachment_index < attachment_count;
					attachment_index++)
				{
					if (object->object.attachment_indices[attachment_index] ==
						effect_index)
					{
						object->object.attachment_indices[attachment_index] =
							NONE;
						break;
					}
				}

				effect_delete(effect_index);
				return;
			}
			else if (policy.action == CHUPA_HALO_EFFECTS_UPDATE_OBJECT_STOP)
			{
				effect_stop(effect_index, FALSE);
			}
			else if (policy.action ==
				CHUPA_HALO_EFFECTS_UPDATE_OBJECT_DELETE_STOPPED)
			{
				effect_delete(effect_index);
				return;
			}
			else if (policy.action == CHUPA_HALO_EFFECTS_UPDATE_OBJECT_RESTART)
			{
				effect->header.flags = policy.flags;
				chupa_effect_set_event(effect_index, 0);
			}

			object_get_function_value(
				effect->object_index,
				effect->scale_b_function_index,
				&effect->scale_b);

			if (effect->change_color_index != NONE)
			{
				real_rgb_color color = object->object.outgoing_change_colors[
					effect->change_color_index];
				effect->color.red = color.red;
				effect->color.green = color.green;
				effect->color.blue = color.blue;
			}
		}
	}

	visible = FALSE;
	if (effect->location.cluster_index != NONE)
	{
		struct location effect_location;

		chupa_effect_location_from_abi(&effect->location, &effect_location);
		visible = TEST_FLAG(
			definition->flags,
			_effect_definition_must_be_deterministic_bit)
			? scenario_location_potentially_visible(&effect_location)
			: chupa_effect_location_potentially_visible_local(&effect_location);
	}

	{
		struct chupa_halo_effect_datum effect_abi;
		boolean delete_effect;

		chupa_effect_datum_to_abi(effect, &effect_abi);
		delete_effect = chupa_blood_halo_effect_apply_visibility(
			&effect_abi, 1, visible != FALSE) ? TRUE : FALSE;
		chupa_effect_datum_from_abi(&effect_abi, effect);
		if (delete_effect)
		{
			effect_delete(effect_index);
			return;
		}
	}

	for (iteration_index = 0;
		dt >= 0.0f;
		iteration_index++)
	{
		struct chupa_halo_effect_datum effect_abi;
		boolean event_completed;
		short iteration_flags = effect->header.flags;

		if (chupa_blood_halo_effect_flag_set(
			effect->header.flags, _effect_stopped_bit) ||
			iteration_index >= MAXIMUM_EFFECT_EVENTS_PER_UPDATE)
		{
			break;
		}
		(void)iteration_flags;

		{
			struct chupa_halo_effect_clock_step step;

			chupa_effect_datum_to_abi(effect, &effect_abi);
			chupa_blood_halo_effect_update_advance_time(
				&effect_abi, 1, dt, &step, 1);
			chupa_effect_datum_from_abi(&effect_abi, effect);
			event_completed = step.event_completed != 0;
			dt = step.dt;
		}

		if (chupa_blood_halo_effect_flag_set(
			effect->header.flags, _effect_in_duration_bit))
		{
			if (!chupa_blood_halo_effect_flag_set(
				effect->header.flags, _effect_invisible_bit))
			{
				chupa_effect_generate_particles(effect);
			}

			if (!event_completed)
				continue;

			{
				int32_t event_count;
				struct chupa_halo_effect_event_definition *events =
					chupa_effect_events_to_abi(definition, &event_count);
				struct chupa_halo_effect_definition definition_abi;
				uint32_t *seed_address =
					chupa_effect_get_random_seed(effect->definition_index);
				uint32_t seed_state = *seed_address;
				int32_t next_event_index;

				chupa_effect_datum_to_abi(effect, &effect_abi);
				chupa_effect_definition_to_abi(definition, &definition_abi);
				next_event_index = chupa_blood_halo_effect_select_next_event(
					&effect_abi, 1, &definition_abi, 1,
					events, (size_t)event_count, &seed_state, 1);

				if (next_event_index < 0)
				{
					*seed_address = seed_state;
					if (chupa_blood_halo_effect_flag_set(
						effect->header.flags, _effect_loop_bit))
					{
						effect->header.flags =
							chupa_blood_halo_effect_flag_update(
								effect->header.flags,
								_effect_stopped_bit, TRUE);
					}
					else
					{
						free(events);
						effect_delete(effect_index);
						return;
					}
				}
				else
				{
					chupa_blood_halo_effect_set_event(
						&effect_abi, 1,
						events, (size_t)event_count,
						(int16_t)next_event_index,
						&seed_state, 1);
					*seed_address = seed_state;
					chupa_effect_datum_from_abi(&effect_abi, effect);
				}
				free(events);
			}
		}
		else if (event_completed)
		{
			int32_t event_index = effect->event_index;
			struct effect_event_definition *event = NULL;
			struct chupa_halo_effect_event_definition event_abi;
			struct chupa_halo_effect_particles_definition particles_abi[32];
			uint32_t *seed_address;
			uint32_t event_seed_state;
			uint32_t *local_seed_address;
			uint32_t local_seed_state;
			int32_t excess;
			int32_t particle_count;
			int32_t particle_index;

			if (event_index >= 0 && event_index < definition->events.count)
			{
				event = TAG_BLOCK_GET_ELEMENT(
					&definition->events,
					event_index,
					struct effect_event_definition);
			}
			if (event != NULL)
			{
				particle_count = event->particles.count;
				if (particle_count > 32)
					particle_count = 32;
				if (particle_count < 0)
					particle_count = 0;
				for (particle_index = 0; particle_index < particle_count; particle_index++)
				{
					struct chupa_halo_effect_particles_tag_definition *particles =
						TAG_BLOCK_GET_ELEMENT(
							&event->particles,
							particle_index,
							struct chupa_halo_effect_particles_tag_definition);
					chupa_effect_particles_to_abi(particles,
						&particles_abi[particle_index]);
				}

				chupa_effect_event_to_abi(event, &event_abi);
				chupa_effect_datum_to_abi(effect, &effect_abi);
				seed_address = chupa_effect_get_random_seed(effect->definition_index);
				event_seed_state = *seed_address;
				local_seed_address = get_global_local_random_seed_address();
				local_seed_state = *local_seed_address;
				excess = chupa_blood_halo_effect_event_begin(
					&effect_abi, 1, &event_abi, 1,
					particles_abi, (size_t)particle_count,
					(int32_t)local_player_count(),
					&event_seed_state, 1, &local_seed_state, 1);
				*seed_address = event_seed_state;
				*local_seed_address = local_seed_state;
				chupa_effect_datum_from_abi(&effect_abi, effect);

				if (excess > 0)
				{
					error(
						_error_silent,
						"effect %s has an event with %d particles (only %d are made)",
						tag_get_name(effect->definition_index),
						event->particles.count,
						32);
					event->particles.count = 32;
				}

				if (!chupa_blood_halo_effect_flag_set(
					effect->header.flags, _effect_invisible_bit))
				{
					chupa_effect_generate_parts(effect);
				}
			}
		}
	}
}

/* ---------- public code ---------- */

void effects_initialize(void)
{
#ifndef HALO_XBOX_CONSOLE
#ifdef HALO_64BIT
	effect_data = game_state_owned_data_new(HALO_EFFECTS, "effect", HALO_PORT_MAXIMUM_EFFECTS, sizeof(struct effect_datum));
#else
	effect_data = game_state_owned_data_new(HALO_EFFECTS, "effect", HALO_PORT_MAXIMUM_EFFECTS, 0xFC);
#endif
	effect_location_data = game_state_owned_data_new(HALO_LOCATIONS, "effect location", HALO_PORT_MAXIMUM_EFFECT_LOCATIONS, 0x3C);
#else
	effect_data = game_state_owned_data_new(HALO_EFFECTS, "effect", 0x100, 0xFC);
	effect_location_data = game_state_owned_data_new(HALO_LOCATIONS, "effect location", 0x200, 0x3C);
#endif
	if (chupa_blood_halo_effects_initialize(
		effect_data != NULL,
		effect_location_data != NULL) != CHUPA_HALO_EFFECTS_INITIALIZE_SUCCESS)
	{
		error(_error_immediate, "couldn't allocate effect globals");
	}
}

void effects_initialize_for_new_map(void)
{
	uint32_t actions = chupa_blood_halo_effects_initialize_for_new_map();

	if (actions & CHUPA_HALO_EFFECTS_LIFECYCLE_MAKE_EFFECT_VALID)
		data_make_valid(effect_data);
	if (actions & CHUPA_HALO_EFFECTS_LIFECYCLE_MAKE_LOCATION_VALID)
		data_make_valid(effect_location_data);
}

void effects_dispose_from_old_map(void)
{
	uint32_t actions = chupa_blood_halo_effects_dispose_from_old_map();

	if (actions & CHUPA_HALO_EFFECTS_LIFECYCLE_INVALIDATE_EFFECT)
		data_make_invalid(effect_data);
	if (actions & CHUPA_HALO_EFFECTS_LIFECYCLE_INVALIDATE_LOCATION)
		data_make_invalid(effect_location_data);
}

void effects_dispose(void)
{
	uint32_t mask = chupa_blood_halo_effects_dispose(
		effect_data != NULL,
		effect_location_data != NULL);

	if (mask & CHUPA_HALO_EFFECTS_LIFECYCLE_CLEAR_EFFECT)
		effect_data = NULL;
	if (mask & CHUPA_HALO_EFFECTS_LIFECYCLE_CLEAR_LOCATION)
		effect_location_data = NULL;
}

void effect_delete(int32_t effect_index)
{
	struct effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);
		struct chupa_halo_effect_delete_plan plan;
		short location_index;

		chupa_blood_halo_effects_delete_plan(
			definition->locations.count,
			effect->location_datum_indices, 32,
			&plan, 1);
		for (location_index = 0;
			location_index < (short)plan.location_count;
			location_index++)
		{
			int32_t location_datum_index =
				plan.location_indices[location_index];

			while (location_datum_index != NONE)
			{
				struct effect_location_datum *location =
					effect_location_get(location_datum_index);

				datum_delete(effect_location_data, location_datum_index);
				location_datum_index =
					location->next_instance_location_index;
			}
		}

		datum_delete(effect_data, effect_index);
	}
}

int32_t effect_new_attached_from_markers(
	int32_t definition_index,
	int32_t owner_object_index,
	int32_t object_index,
	short node_index,
	short marker_count,
	char const **marker_names,
	real_point3d const *marker_points,
	real_vector3d const *marker_forwards,
	real scale_a,
	real scale_b,
	real_rgb_color const *color,
	struct effect_vector_field const *impulse_field)
{
	int32_t effect_index;

	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 375, object_index!=NONE);
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 377, marker_count>0);
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 379, marker_points);
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 380, marker_forwards);
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 381, scale_a>=0.f && scale_a<=1.f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 382, scale_b>=0.f && scale_b<=1.f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));

	effect_index = chupa_effect_allocate(definition_index, owner_object_index, TRUE);
	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_marker_list marker_list;

		chupa_impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);

		effect->object_index = object_index;

		chupa_effect_apply_corpse_nonviolent(effect,
			chupa_effects_object_is_corpse(effect->object_index));

		if (debug_effects_nonviolent)
		{
			struct object_datum *object = object_try_and_get(object_index);

			error(
				_error_silent,
				"created %sviolent %s on %s",
				TEST_FLAG(effect->header.flags, _effect_nonviolent_bit) ? "non" : "",
				tag_name_strip_path(tag_get_name(definition_index)),
				object == NULL
					? "<none>"
					: tag_name_strip_path(
						tag_get_name(object->definition_index)));
		}

		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = (struct chupa_halo_camera_point3 const *)marker_points;
		marker_list.forwards = (struct chupa_halo_camera_vector3 const *)marker_forwards;
		marker_list.node_index = chupa_blood_halo_effect_marker_node_index(
			(int16_t)node_index);
		marker_list.node_matrix = (struct chupa_halo_camera_matrix4x3 const *)
			object_get_node_matrix(object_index, marker_list.node_index);

		global_effect_marker_list = &marker_list;
		csmemset(
			effect->location_datum_indices,
			NONE,
			sizeof(effect->location_datum_indices));
		chupa_effect_build_locations(effect, chupa_effect_marker_list_get_markers_by_name);

		chupa_effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

int32_t effect_new_unattached_from_markers(
	int32_t definition_index,
	int32_t owner_object_index,
	real_vector3d const *translational_velocity,
	short marker_count,
	char const **marker_names,
	real_point3d const *marker_points,
	real_vector3d const *marker_forwards,
	real scale_a,
	real scale_b,
	real_rgb_color const *color,
	struct effect_vector_field const *impulse_field,
	boolean can_be_deterministic)
{
	int32_t effect_index;

	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 448, !translational_velocity || valid_real_vector3d(translational_velocity));
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 449, marker_count>0);
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 451, marker_points);
	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 452, marker_forwards);
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 453, scale_a>=0.f && scale_a<=1.f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 454, scale_b>=0.f && scale_b<=1.f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));

	effect_index = chupa_effect_allocate(
		definition_index,
		owner_object_index,
		can_be_deterministic);
	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_marker_list marker_list;

		chupa_impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);

		effect->object_index = NONE;

		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = (struct chupa_halo_camera_point3 const *)marker_points;
		marker_list.forwards = (struct chupa_halo_camera_vector3 const *)marker_forwards;
		marker_list.node_index = NONE;
		marker_list.node_matrix = NULL;

		scenario_location_from_point(
			(struct location *)&effect->location, marker_points);

		if (translational_velocity)
		{
			effect->velocity.i = translational_velocity->i;
			effect->velocity.j = translational_velocity->j;
			effect->velocity.k = translational_velocity->k;
		}
		else
		{
			effect->velocity.i = global_zero_vector3d->i;
			effect->velocity.j = global_zero_vector3d->j;
			effect->velocity.k = global_zero_vector3d->k;
		}

		global_effect_marker_list = &marker_list;
		csmemset(
			effect->location_datum_indices,
			NONE,
			sizeof(effect->location_datum_indices));
		chupa_effect_build_locations(effect, chupa_effect_marker_list_get_markers_by_name);

		chupa_effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

int32_t effect_new_from_object(
	int32_t definition_index,
	int32_t owner_object_index,
	int32_t object_index,
	short force_local_player_index,
	real scale_a,
	real scale_b,
	real_rgb_color const *color,
	struct effect_vector_field const *impulse_field)
{
	int32_t effect_index;

	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 305, object_index!=NONE);
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 306, scale_a>=0.f && scale_a<=1.f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert("c:\\halo\\SOURCE\\effects\\effects.c", 307, scale_b>=0.f && scale_b<=1.f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));

	effect_index = chupa_effect_allocate(definition_index, owner_object_index, TRUE);
	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);

		chupa_impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);

		effect->object_index = object_index;
		effect->local_player_index =
			(short)first_person_weapon_get_local_index(object_index);

		chupa_effect_apply_corpse_nonviolent(effect,
			chupa_effects_object_is_corpse(effect->object_index));

		if (debug_effects_nonviolent)
		{
			struct object_datum *object = object_try_and_get(object_index);

			error(
				_error_silent,
				"created %sviolent %s on %s",
				TEST_FLAG(effect->header.flags, _effect_nonviolent_bit) ? "non" : "",
				tag_name_strip_path(tag_get_name(definition_index)),
				object == NULL
					? "<none>"
					: tag_name_strip_path(
						tag_get_name(object->definition_index)));
		}

		csmemset(
			effect->location_datum_indices,
			NONE,
			sizeof(effect->location_datum_indices));

		chupa_effect_build_locations(effect, object_get_marker_by_name);
		if (effect->local_player_index != NONE)
			chupa_effect_build_locations(effect, first_person_weapon_get_marker_by_name);

		if (force_local_player_index != NONE)
		{
			effect->local_player_index = chupa_blood_halo_effect_force_local_player(
				effect->local_player_index, force_local_player_index);
		}

		chupa_effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

int32_t effect_new_looping(
	int32_t definition_index,
	int32_t object_index,
	short scale_a_function_index,
	short scale_b_function_index,
	short change_color_index)
{
	int32_t effect_index;

	match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 249, object_index!=NONE);

	effect_index = chupa_effect_allocate(definition_index, object_index, TRUE);
	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct chupa_halo_effect_change_color_policy change_policy;

		effect->object_index = object_index;
		effect->local_player_index =
			(short)first_person_weapon_get_local_index(object_index);
		effect->scale_a_function_index = scale_a_function_index;
		effect->scale_b_function_index = scale_b_function_index;

		chupa_blood_halo_effect_change_color_policy(
			change_color_index, NUMBER_OF_OBJECT_CHANGE_COLORS,
			&change_policy, 1);
		if (change_policy.bad_index && !bad_change_color_reported)
		{
			bad_change_color_reported = TRUE;
			error(
				_error_silent,
				"effect %s is attached with change color %d (of %d)",
				tag_get_name(definition_index),
				change_color_index,
				NUMBER_OF_OBJECT_CHANGE_COLORS);
		}
		change_color_index = change_policy.change_color_index;
		effect->change_color_index = change_color_index;
		effect->impulse_field.translational_function = NULL;
		effect->impulse_field.angular_function = NULL;

		if (change_policy.use_white_color)
		{
			effect->color.red = global_real_rgb_white->red;
			effect->color.green = global_real_rgb_white->green;
			effect->color.blue = global_real_rgb_white->blue;
		}

		effect->header.flags = chupa_blood_halo_effect_flag_update(
			effect->header.flags, _effect_loop_bit, TRUE);
		csmemset(
			effect->location_datum_indices,
			NONE,
			sizeof(effect->location_datum_indices));

		chupa_effect_build_locations(effect, object_get_marker_by_name);
		if (effect->local_player_index != NONE)
			chupa_effect_build_locations(effect, first_person_weapon_get_marker_by_name);

		chupa_effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

void effects_update(real dt)
{
	int32_t effect_index;

	profile_enter(effects_update_section);

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		chupa_effect_update(effect_index, dt);
	}

	profile_exit(effects_update_section);
}

void effects_start_on_first_person_weapon(
	short local_player_index,
	int32_t object_index)
{
	int32_t effect_index;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);

		(void)definition;
		if (chupa_blood_halo_effect_first_person_start_applies(
			effect->object_index, object_index))
		{
			match_assert("c:\\halo\\SOURCE\\effects\\effects.c", 585,
				effect->local_player_index==NONE);

			effect->local_player_index = local_player_index;
			chupa_effect_build_locations(
				effect,
				first_person_weapon_get_marker_by_name);
		}
	}
}

void effects_stop_on_first_person_weapon(
	short local_player_index)
{
	int32_t effect_index;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);

		if (chupa_blood_halo_effect_first_person_stop_matches(
			effect->local_player_index, local_player_index))
		{
			struct chupa_halo_effect_location_build_plan plan;
			short location_index;

			chupa_blood_halo_effects_location_build_plan(
				definition->locations.count, &plan, 1);

			for (location_index = 0;
				location_index < (short)plan.location_count;
				location_index++)
			{
				int32_t *location_datum_index =
					&effect->location_datum_indices[location_index];

				while (*location_datum_index != NONE)
				{
					struct effect_location_datum *location =
						effect_location_get(*location_datum_index);

					if (!chupa_blood_halo_effect_location_is_first_person(
						location->node_designator))
					{
						location_datum_index =
							&location->next_instance_location_index;
					}
					else
					{
						datum_delete(
							effect_location_data,
							*location_datum_index);
						*location_datum_index =
							location->next_instance_location_index;
					}
				}
			}

			effect->local_player_index = NONE;
		}
	}
}

void effects_information_get(
	struct effects_information *information)
{
	int32_t effect_index;
	uint16_t flags[256];
	uint16_t *flag_buffer = flags;
	int32_t flag_count = 0;
	int32_t flag_capacity = 256;
	struct chupa_halo_effect_information info;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);

		if (flag_count >= flag_capacity)
		{
			uint16_t *grown = (uint16_t *)malloc(
				(size_t)(flag_capacity * 2) * sizeof(uint16_t));
			if (grown == NULL)
				abort();
			memcpy(grown, flag_buffer, (size_t)flag_count * sizeof(uint16_t));
			if (flag_buffer != flags)
				free(flag_buffer);
			flag_buffer = grown;
			flag_capacity *= 2;
		}
		flag_buffer[flag_count++] = effect->header.flags;
	}

	chupa_blood_halo_effects_information(
		flag_buffer, (size_t)flag_count,
		(short)effect_data->actual_count,
		(short)effect_location_data->actual_count,
		&info, 1);
	information->effect_count = info.effect_count;
	information->location_count = info.location_count;
	information->active_effect_count = info.active_effect_count;
	if (flag_buffer != flags)
		free(flag_buffer);
}

void effects_disconnect_from_structure_bsp(void)
{
}

void effects_reconnect_to_structure_bsp(void)
{
	int32_t effect_index;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);

		if (chupa_blood_halo_effect_reconnect_applies(effect->object_index))
		{
			int32_t location_datum_index = effect->location_datum_indices[0];
			struct effect_location_datum *instance = NULL;

			if (location_datum_index != NONE)
			{
				instance = effect_location_get(location_datum_index);
				location_datum_index = instance->next_instance_location_index;
				if (chupa_blood_halo_effect_location_is_first_person(
					instance->node_designator))
				{
					instance = chupa_effect_location_get_next_instance(
						effect,
						&location_datum_index,
						0);
				}
			}

			if (instance)
			{
				real_point3d position;

				chupa_effect_point_from_abi(&instance->matrix.position, &position);
				scenario_location_from_point(
					(struct location *)&effect->location,
					&position);
			}
			else
			{
				effect_delete(effect_index);
			}
		}
	}
}

void effect_stop(
	int32_t effect_index,
	boolean and_delete)
{
	struct effect_datum *effect = effect_try_and_get(effect_index);

	if (effect)
	{
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);
		int32_t event_count;
		struct chupa_halo_effect_event_definition *events =
			chupa_effect_events_to_abi(definition, &event_count);
		struct chupa_halo_effect_definition definition_abi;
		struct chupa_halo_effect_datum effect_abi;
		struct chupa_halo_effect_stop_result result;
		uint32_t *seed_address =
			chupa_effect_get_random_seed(effect->definition_index);
		uint32_t seed_state = *seed_address;

		chupa_effect_datum_to_abi(effect, &effect_abi);
		chupa_effect_definition_to_abi(definition, &definition_abi);
		memset(&result, 0, sizeof(result));
		chupa_blood_halo_effect_stop(&effect_abi, 1,
			&definition_abi, 1, events, (size_t)event_count,
			and_delete != FALSE, &seed_state, 1, &result, 1);
		*seed_address = seed_state;
		chupa_effect_datum_from_abi(&effect_abi, effect);
		free(events);

		if (result.delete_effect != 0)
			effect_delete(effect_index);
	}
}

static boolean chupa_effect_dangerous_near_unit(
	struct effect_datum *effect,
	struct effect_definition const *definition,
	int32_t unit_index)
{
	struct object_datum *unit = object_get(unit_index);
	int32_t location_datum_index = effect->location_datum_indices[0];
	struct effect_location_datum *instance;
	struct chupa_halo_effect_definition definition_abi;
	struct chupa_halo_camera_point3 unit_center_abi;

	chupa_effect_definition_to_abi(definition, &definition_abi);
	chupa_effect_point_to_abi(&unit->object.bounding_sphere_center,
		&unit_center_abi);

	while ((instance = chupa_effect_location_get_next_instance(
		effect,
		&location_datum_index,
		_effect_camera_mode_independent_of_camera_mode)) != NULL)
	{
		real_point3d position;

		if (instance->node_designator != NONE)
		{
			real_matrix4x3 *node_matrix = chupa_effect_get_node_matrix(
				effect,
				instance->node_designator);
			real_point3d instance_position;
			real_point3d transformed;

			chupa_effect_point_from_abi(&instance->matrix.position,
				&instance_position);
			matrix4x3_transform_point(node_matrix, &instance_position,
				&transformed);
			position = transformed;
		}
		else
		{
			chupa_effect_point_from_abi(&instance->matrix.position, &position);
		}

		{
			struct chupa_halo_camera_point3 point_abi;

			chupa_effect_point_to_abi(&position, &point_abi);
			if (chupa_blood_halo_effect_dangerous_near_unit(
				&definition_abi, 1, &unit_center_abi, 1,
				unit->object.bounding_sphere_radius,
				&point_abi, 1))
				return TRUE;
		}
	}

	return FALSE;
}

boolean dangerous_effects_near_player(void)
{
	int32_t effect_index;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);

		if (chupa_blood_halo_effect_dangerous_active(
			effect->header.flags, definition->runtime_danger_radius))
		{
			struct data_iterator iterator;
			struct player_datum *player;

			data_iterator_new(&iterator, player_data);
			while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index != NONE &&
					chupa_effect_dangerous_near_unit(effect, definition, player->unit_index))
				{
					return TRUE;
				}
			}
		}
	}

	return FALSE;
}

boolean dangerous_effects_near_unit(
	int32_t unit_index)
{
	int32_t effect_index;

	for (effect_index = data_next_index(effect_data, NONE);
		effect_index != NONE;
		effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition =
			effect_definition_get(effect->definition_index);

		if (chupa_blood_halo_effect_dangerous_active(
			effect->header.flags, definition->runtime_danger_radius) &&
			chupa_effect_dangerous_near_unit(effect, definition, unit_index))
		{
			return TRUE;
		}
	}

	return FALSE;
}

real real_local_random(void)
{
	uint32_t *seed = get_global_local_random_seed_address();

	return chupa_blood_halo_effect_real_seed_random(seed, 1);
}
