/* Blood adapter for effects/weather_particle_systems.c. Weather lifecycle,
 * system/type state, spawn fields, animation, acceleration, clip planes,
 * boxes, polyhedra visibility, depth fade and draw parameters live in
 * games/halo_blood/effects/weather_particle_systems.blood; this translation
 * unit keeps tag/bitmap/scenario/weather/camera/physics/render host calls and
 * the datum pool/random seed glue. */
#include "cseries/cseries.h"
#include "effects/weather_particle_systems.h"

#include <math.h>

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/errors.h"
#include "effects/weather_particle_definitions.h"
#include "math/real_math.h"
#include "networking/network_connection.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "render/render.h"
#include "render/render_cameras_internal.h"
#include "render/render_sprite.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "../../effects/weather_particle_systems_abi.h"
#ifdef HALO_HALO2
boolean halo2_mode_active(void);
#endif

/* ---------- constants ---------- */

enum
{
#ifdef HALO_HALO2
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLES = 1024,
	HALO_WEATHER_PARTICLES_HALO = 512,
#else
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLES = 512,
#endif
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES = 8,
	MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_POLYHEDRA = 8,
	MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES = 26,
	NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES = 5,
};

/* ---------- private host layouts (copied from weather_particle_systems.c) ---------- */

struct weather_particle_type_definition
{
	char name[32];
	uint32_t flags;
	real distance_fadein_start;
	real distance_fadein_end;
	real distance_fadeout_start;
	real distance_fadeout_end;
	real height_fadein_start;
	real height_fadein_end;
	real height_fadeout_start;
	real height_fadeout_end;
	int32_t unused[24];
	real particle_count_lower_bound;
	real particle_count_upper_bound;
	struct tag_reference physics;
	int32_t unused2[4];
	real acceleration_lower_bound;
	real acceleration_upper_bound;
	real acceleration_turning_rate;
	real acceleration_change_rate;
	int32_t unused3[8];
	real radius_lower_bound;
	real radius_upper_bound;
	real animation_rate_lower_bound;
	real animation_rate_upper_bound;
	real rotation_rate_lower_bound;
	real rotation_rate_upper_bound;
	int32_t unused4[8];
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	real runtime_one_over_sprite_width;
	int32_t unused5[15];
	struct tag_reference bitmap;
	short render_mode;
	short render_direction_source;
	struct shader_effect_definition shader;
};

struct structure_weather_palette_entry
{
	char name[32];
	struct tag_reference particle_system;
	word pad30;
	short runtime_particle_system_global_function_index;
	char particle_system_global_function_name[32];
	int32_t particle_system_unused[11];
	struct tag_reference wind;
	real_vector3d wind_direction;
	real wind_magnitude;
	word padA0;
	short wind_global_function_index;
	char wind_global_function_name[32];
	int32_t wind_unused[11];
};

struct structure_weather_polyhedron
{
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	int32_t unused;
	struct tag_block planes;
};

typedef char chupa_weather_type_definition_size_assert[
	sizeof(struct weather_particle_type_definition) == 0x25C ? 1 : -1];
typedef char chupa_weather_palette_entry_size_assert[
	sizeof(struct structure_weather_palette_entry) == 0xF0 ? 1 : -1];
typedef char chupa_weather_polyhedron_size_assert[
	sizeof(struct structure_weather_polyhedron) == 0x20 ? 1 : -1];
typedef char chupa_weather_particle_abi_size_assert[
	sizeof(struct chupa_halo_weather_particle) == 0x54 ? 1 : -1];
typedef char chupa_weather_particle_type_abi_size_assert[
	sizeof(struct chupa_halo_weather_particle_type) == 0x10 ? 1 : -1];
typedef char chupa_weather_particle_system_abi_size_assert[
	sizeof(struct chupa_halo_weather_particle_system) == 0x9C ? 1 : -1];
typedef char chupa_weather_particle_systems_state_abi_size_assert[
	sizeof(struct chupa_halo_weather_particle_systems_state) == 0x274 ? 1 : -1];

/* ---------- globals ---------- */

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
static int32_t weather_particle_update_ticks = 1;
static real weather_leftover_ticks[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
#endif
static uint8_t weather_type_count_reported;
static struct chupa_halo_weather_particle_systems_state weather_particle_system_globals;

real const one_over_char_max = 1.f / 255.f;

boolean weather = TRUE;

struct data_array *weather_particle_data;

/* ---------- ABI conversion helpers ---------- */

static void chupa_weather_point_to_abi(
	real_point3d const *source,
	struct chupa_halo_camera_point3 *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void chupa_weather_vector_to_abi(
	real_vector3d const *source,
	struct chupa_halo_camera_vector3 *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void chupa_weather_plane_to_abi(
	real_plane3d const *source,
	struct chupa_halo_weather_plane *destination)
{
	destination->n.i = source->n.i;
	destination->n.j = source->n.j;
	destination->n.k = source->n.k;
	destination->d = source->d;
}

static void chupa_weather_bounds_from_abi(
	struct chupa_halo_weather_box_bounds const *source,
	real_rectangle3d *destination)
{
	destination->x0 = source->x0;
	destination->x1 = source->x1;
	destination->y0 = source->y0;
	destination->y1 = source->y1;
	destination->z0 = source->z0;
	destination->z1 = source->z1;
}

static void chupa_weather_type_definition_to_abi(
	struct weather_particle_type_definition const *source,
	struct chupa_halo_weather_particle_type_definition *destination)
{
	destination->flags = source->flags;
	destination->distance_fadein_start = source->distance_fadein_start;
	destination->distance_fadein_end = source->distance_fadein_end;
	destination->distance_fadeout_start = source->distance_fadeout_start;
	destination->distance_fadeout_end = source->distance_fadeout_end;
	destination->height_fadein_start = source->height_fadein_start;
	destination->height_fadein_end = source->height_fadein_end;
	destination->height_fadeout_start = source->height_fadeout_start;
	destination->height_fadeout_end = source->height_fadeout_end;
	destination->particle_count_lower_bound = source->particle_count_lower_bound;
	destination->particle_count_upper_bound = source->particle_count_upper_bound;
	destination->acceleration_lower_bound = source->acceleration_lower_bound;
	destination->acceleration_upper_bound = source->acceleration_upper_bound;
	destination->acceleration_turning_rate = source->acceleration_turning_rate;
	destination->acceleration_change_rate = source->acceleration_change_rate;
	destination->radius_lower_bound = source->radius_lower_bound;
	destination->radius_upper_bound = source->radius_upper_bound;
	destination->animation_rate_lower_bound = source->animation_rate_lower_bound;
	destination->animation_rate_upper_bound = source->animation_rate_upper_bound;
	destination->rotation_rate_lower_bound = source->rotation_rate_lower_bound;
	destination->rotation_rate_upper_bound = source->rotation_rate_upper_bound;
	destination->color_lower_bound.alpha = source->color_lower_bound.alpha;
	destination->color_lower_bound.red = source->color_lower_bound.rgb.red;
	destination->color_lower_bound.green = source->color_lower_bound.rgb.green;
	destination->color_lower_bound.blue = source->color_lower_bound.rgb.blue;
	destination->color_upper_bound.alpha = source->color_upper_bound.alpha;
	destination->color_upper_bound.red = source->color_upper_bound.rgb.red;
	destination->color_upper_bound.green = source->color_upper_bound.rgb.green;
	destination->color_upper_bound.blue = source->color_upper_bound.rgb.blue;
	destination->runtime_one_over_sprite_width = source->runtime_one_over_sprite_width;
	destination->bitmap_index = source->bitmap.index;
	destination->render_mode = source->render_mode;
	destination->render_direction_source = source->render_direction_source;
}

/* ---------- private host helper ports ---------- */

static short chupa_weather_type_count(
	struct weather_particle_system_definition const *definition)
{
	int32_t declared_count = definition->particle_types.count;
	uint8_t reported = weather_type_count_reported;
	short count = chupa_blood_halo_weather_particle_system_type_count_checked(
		declared_count, &reported, 1);

	if (reported != weather_type_count_reported)
	{
		weather_type_count_reported = reported;
		error(
			_error_silent,
			"weather particle system has %d particle types (only %d are made)",
			declared_count,
			MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES);
	}

	return count;
}

static struct chupa_halo_weather_particle_systems_state *chupa_weather_state_get(void)
{
	return &weather_particle_system_globals;
}

static struct chupa_halo_weather_particle_system *chupa_weather_system_get(
	short local_player_index)
{
	return &weather_particle_system_globals.systems[local_player_index];
}

static struct chupa_halo_weather_particle_type *chupa_weather_type_get(
	short local_player_index,
	short type_index)
{
	return &weather_particle_system_globals.systems[local_player_index].types[type_index];
}

static int32_t chupa_weather_new_particle(
	short local_player_index,
	short type_index)
{
	int32_t particle_index;
	struct weather_particle_system_definition *definition;
	struct weather_particle_type_definition *type_definition;
	struct chupa_halo_weather_particle *particle;
	struct bitmap_group *bitmap_group;
	struct chupa_halo_weather_particle_type_definition definition_abi;
	struct chupa_halo_camera_vector3 direction_abi;
	struct bitmap_group_sequence *sequence;
	uint32_t *seed_address;
	uint32_t seed_state;
	real_vector3d random_direction;

#ifdef HALO_HALO2
	particle_index = !halo2_mode_active() &&
		weather_particle_data->actual_count >= HALO_WEATHER_PARTICLES_HALO
		? NONE
		: datum_new(weather_particle_data);
#else
	particle_index = datum_new(weather_particle_data);
#endif
	if (particle_index == NONE)
		return NONE;

	definition = weather_particle_system_definition_get(
		chupa_weather_system_get(local_player_index)->definition_index);
	type_definition = TAG_BLOCK_GET_ELEMENT(
		&definition->particle_types,
		type_index,
		struct weather_particle_type_definition);
	particle = (struct chupa_halo_weather_particle *)datum_get(
		weather_particle_data,
		particle_index);
	bitmap_group = bitmap_group_get(type_definition->bitmap.index);
	chupa_weather_type_definition_to_abi(type_definition, &definition_abi);
	seed_address = get_global_local_random_seed_address();

	seed_state = *seed_address;
	chupa_blood_halo_weather_particle_system_spawn_begin(
		chupa_weather_state_get(), 1,
		local_player_index, type_index,
		&seed_state, 1,
		particle, 1);
	*seed_address = seed_state;

	local_random_direction3d(&random_direction);
	direction_abi.i = random_direction.i;
	direction_abi.j = random_direction.j;
	direction_abi.k = random_direction.k;

	seed_state = *seed_address;
	chupa_blood_halo_weather_particle_system_spawn_mid(
		&definition_abi, 1,
		particle, 1,
		&direction_abi, 1,
		bitmap_group->sequences.count,
		&seed_state, 1);
	*seed_address = seed_state;

	sequence = TAG_BLOCK_GET_ELEMENT(
		&bitmap_group->sequences,
		particle->sequence_index,
		struct bitmap_group_sequence);
	seed_state = *seed_address;
	chupa_blood_halo_weather_particle_system_spawn_finish(
		&definition_abi, 1,
		particle, 1,
		sequence->sprites.count,
		&seed_state, 1);
	*seed_address = seed_state;

	chupa_blood_halo_weather_particle_system_spawn_link(
		chupa_weather_state_get(), 1,
		local_player_index, type_index, particle_index,
		particle, 1);
	return particle_index;
}

static void chupa_weather_type_delete_particle(
	short local_player_index,
	short type_index)
{
	struct chupa_halo_weather_particle_type *type =
		chupa_weather_type_get(local_player_index, type_index);
	int32_t head = type->first_particle_index;
	struct chupa_halo_weather_particle *particle =
		(struct chupa_halo_weather_particle *)datum_get(
			weather_particle_data,
			head);
	int32_t next_particle_index = particle->next_particle_index;

	datum_delete(weather_particle_data, head);
	chupa_blood_halo_weather_particle_system_delete_head_step(
		chupa_weather_state_get(), 1,
		local_player_index, type_index,
		next_particle_index);
}

static void chupa_weather_update_particle_count(
	short local_player_index,
	short type_index,
	real scale)
{
	struct weather_particle_system_definition *definition =
		weather_particle_system_definition_get(
			chupa_weather_system_get(local_player_index)->definition_index);
	struct chupa_halo_weather_particle_type *type =
		chupa_weather_type_get(local_player_index, type_index);
	int32_t target_particle_count;
	(void)definition;

	target_particle_count =
		chupa_blood_halo_weather_particle_system_target_particle_count(
			type->density,
			type->box_width,
			scale,
			(int32_t)weather_particle_system_globals.active_system_count);

	while (type->particle_count < target_particle_count)
	{
		if (chupa_weather_new_particle(local_player_index, type_index) == NONE)
			break;
	}
	while (type->particle_count > target_particle_count)
	{
		chupa_weather_type_delete_particle(local_player_index, type_index);
	}
}

static void chupa_weather_update_physics(
	short local_player_index,
	short type_index,
	short particle_index)
{
	struct weather_particle_system_definition *definition =
		weather_particle_system_definition_get(
			chupa_weather_system_get(local_player_index)->definition_index);
	struct weather_particle_type_definition *type_definition =
		TAG_BLOCK_GET_ELEMENT(
			&definition->particle_types,
			type_index,
			struct weather_particle_type_definition);
	struct chupa_halo_weather_particle *particle =
		(struct chupa_halo_weather_particle *)datum_get(
			weather_particle_data,
			particle_index);
	struct chupa_halo_weather_particle_type_definition definition_abi;
	struct chupa_halo_weather_acceleration_plan plan;
	struct chupa_halo_camera_vector3 direction_abi;
	real_vector3d random_direction;
	uint32_t *seed_address;
	uint32_t seed_state;
	int32_t update_ticks;
	uint32_t flags;
	struct point_physics_definition *physics_definition;
	uint32_t seed;

	chupa_weather_type_definition_to_abi(type_definition, &definition_abi);
	update_ticks = 1;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	update_ticks = weather_particle_update_ticks;
#endif
	seed_address = get_global_local_random_seed_address();
	seed_state = *seed_address;
	chupa_blood_halo_weather_particle_update_acceleration_plan(
		&definition_abi, 1,
		particle, 1,
		chupa_weather_system_get(local_player_index)->time_delta_sec,
		update_ticks,
		&seed_state, 1,
		&plan, 1);
	*seed_address = seed_state;

	if (plan.branch == CHUPA_HALO_WEATHER_ACCELERATION_BRANCH_TURN)
	{
		local_random_direction3d(&random_direction);
	}
	else
	{
		random_direction.i = 0.f;
		random_direction.j = 0.f;
		random_direction.k = 0.f;
	}
	direction_abi.i = random_direction.i;
	direction_abi.j = random_direction.j;
	direction_abi.k = random_direction.k;
	chupa_blood_halo_weather_particle_update_acceleration_apply(
		&definition_abi, 1,
		particle, 1,
		&plan, 1,
		&direction_abi, 1);

	flags = chupa_blood_halo_weather_particle_point_physics_flags(
		chupa_weather_system_get(local_player_index)->under_water != 0);
	physics_definition = point_physics_definition_get(
		type_definition->physics.index);
	point_physics_update(
		flags,
		physics_definition,
		(struct location *)&chupa_weather_system_get(local_player_index)->location,
		chupa_weather_system_get(local_player_index)->weather_palette_index,
		(real_point3d *)&particle->position,
		(real_vector3d *)&particle->velocity,
		NULL,
		NULL,
		NULL,
		particle->radius,
		chupa_weather_system_get(local_player_index)->time_delta_sec);

	seed = (uint32_t)particle_index;
	seed_random_direction3d(&seed, &random_direction);
	direction_abi.i = random_direction.i;
	direction_abi.j = random_direction.j;
	direction_abi.k = random_direction.k;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	chupa_blood_halo_weather_particle_finish_physics_frames(
		particle, 1,
		&direction_abi, 1,
		chupa_weather_type_get(local_player_index, type_index)->box_width,
		chupa_weather_system_get(local_player_index)->time_delta_sec);
#else
	chupa_blood_halo_weather_particle_finish_physics_base(
		particle, 1,
		&direction_abi, 1,
		chupa_weather_type_get(local_player_index, type_index)->box_width);
#endif
}

static void chupa_weather_system_update(
	short local_player_index)
{
	struct weather_particle_system_definition *definition;
	short type_count;
	short type_index;

	definition = weather_particle_system_definition_get(
		chupa_weather_system_get(local_player_index)->definition_index);
	chupa_blood_halo_weather_particle_system_update_time(
		chupa_weather_state_get(), 1,
		local_player_index,
		render.time_delta_since_tick_sec);
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	weather_particle_update_ticks =
		chupa_blood_halo_weather_particle_system_update_ticks(
			local_player_index,
			render.time_delta_since_tick_sec,
			weather_leftover_ticks,
			MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
#endif
	type_count = chupa_weather_type_count(definition);
	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct weather_particle_type_definition *type_definition =
			TAG_BLOCK_GET_ELEMENT(
				&definition->particle_types,
				type_index,
				struct weather_particle_type_definition);
		struct bitmap_group *bitmap_group =
			bitmap_group_get(type_definition->bitmap.index);
		struct chupa_halo_weather_particle_type_definition definition_abi;
		real height = render.camera.position.z;
		real scale = chupa_weather_system_get(local_player_index)->scale;
		int32_t particle_index;

		chupa_weather_type_definition_to_abi(type_definition, &definition_abi);
		scale = chupa_blood_halo_weather_particle_system_height_scale(
			scale,
			height,
			&definition_abi, 1);
		chupa_weather_update_particle_count(local_player_index, type_index, scale);

		particle_index = chupa_weather_type_get(local_player_index, type_index)->first_particle_index;
		while (particle_index != NONE)
		{
			struct chupa_halo_weather_particle *particle =
				(struct chupa_halo_weather_particle *)datum_get(
					weather_particle_data,
					particle_index);
			struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(
				&bitmap_group->sequences,
				particle->sequence_index,
				struct bitmap_group_sequence);

			chupa_blood_halo_weather_particle_system_animate_particle(
				particle_index,
				particle, 1,
				chupa_weather_system_get(local_player_index)->time_delta_sec,
				sequence->sprites.count);
			chupa_weather_update_physics(local_player_index, type_index, (short)particle_index);
			particle_index = particle->next_particle_index;
		}
	}
}

static void chupa_weather_system_render(
	short local_player_index)
{
	struct weather_particle_system_definition *definition;
	struct structure_bsp *structure;
	short type_count;
	short type_index;

	structure = global_structure_bsp_get();
	definition = weather_particle_system_definition_get(
		chupa_weather_system_get(local_player_index)->definition_index);
	chupa_weather_system_update(local_player_index);
	if (!render_tuning_draws(_render_tuning_weather_bit))
		return;

	type_count = chupa_weather_type_count(definition);
	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct weather_particle_type_definition *type_definition =
			TAG_BLOCK_GET_ELEMENT(
				&definition->particle_types,
				type_index,
				struct weather_particle_type_definition);
		struct chupa_halo_weather_particle_type *type =
			chupa_weather_type_get(local_player_index, type_index);
		boolean port_stood_in = FALSE;
		struct build_sprite_data sprite_data;
		struct chupa_halo_weather_plane clip_planes[NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES];
		struct chupa_halo_weather_plane frustum_planes[4];
		struct chupa_halo_weather_boxes boxes;
		struct chupa_halo_weather_visible_polyhedra visible_polyhedra;
		struct chupa_halo_camera_point3 camera_position_abi;
		struct chupa_halo_camera_vector3 camera_forward_abi;
		struct chupa_halo_camera_vector3 world_up_abi;
		struct chupa_halo_weather_particle_type_definition definition_abi;
		int polyhedron_index;
		int candidate_index;

#ifdef HALO_CUSTOM_EDITION
		port_stood_in = TEST_FLAG(
			bitmap_group_get(type_definition->bitmap.index)->flags,
			_bitmap_group_port_stood_in_bit) != FALSE;
#endif
		if (!chupa_blood_halo_weather_particle_system_render_type_enabled(
			type->particle_count,
			port_stood_in))
		{
			continue;
		}

		chupa_weather_type_definition_to_abi(type_definition, &definition_abi);
		chupa_weather_point_to_abi(&render.camera.position, &camera_position_abi);
		chupa_weather_vector_to_abi(&render.camera.forward, &camera_forward_abi);
		chupa_weather_vector_to_abi(global_up3d, &world_up_abi);
		for (polyhedron_index = 0; polyhedron_index < 4; polyhedron_index++)
			chupa_weather_plane_to_abi(&render.frustum.world_planes[polyhedron_index], &frustum_planes[polyhedron_index]);
		chupa_blood_halo_weather_particle_system_build_clipping_planes(
			&camera_position_abi, 1,
			&camera_forward_abi, 1,
			frustum_planes, 4,
			type->box_width,
			clip_planes, NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES);
		chupa_blood_halo_weather_particle_system_boxes_begin(
			type->box_width,
			&camera_position_abi, 1,
			clip_planes, NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES,
			&boxes, 1);
		for (candidate_index = 0;
			candidate_index < MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES;
			candidate_index++)
		{
			struct chupa_halo_weather_box_bounds candidate_bounds;
			real_rectangle3d cube_bounds;

			if (boxes.box_count >= MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES)
				break;
			chupa_blood_halo_weather_particle_system_boxes_candidate(
				candidate_index,
				type->box_width,
				&boxes.bounds, 1,
				&candidate_bounds, 1);
			chupa_weather_bounds_from_abi(&candidate_bounds, &cube_bounds);
			if (render_frustum_cube_visible(&render.frustum, &cube_bounds, TRUE))
			{
				match_assert("c:\\halo\\SOURCE\\effects\\weather_particle_systems.c", 673, boxes.box_count < MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES);
				chupa_blood_halo_weather_particle_system_box_append(
					&boxes, 1,
					type->box_width,
					clip_planes, NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES,
					&candidate_bounds, 1);
			}
		}

		visible_polyhedra = (struct chupa_halo_weather_visible_polyhedra){
			0, 0, {0, 0, 0}, 0, {-1, -1, -1, -1, -1, -1, -1, -1}
		};
		for (polyhedron_index = 0;
			polyhedron_index < structure->weather_polyhedra.count;
			polyhedron_index++)
		{
			struct structure_weather_polyhedron *polyhedron =
				TAG_BLOCK_GET_ELEMENT(
					&structure->weather_polyhedra,
					polyhedron_index,
					struct structure_weather_polyhedron);
			struct chupa_halo_camera_point3 polyhedron_center_abi;
			int32_t previous_overflow_count = visible_polyhedra.overflow_count;

			chupa_weather_point_to_abi(&polyhedron->bounding_sphere_center, &polyhedron_center_abi);
			if (!chupa_blood_halo_weather_polyhedra_visible(
				&camera_position_abi, 1,
				type->box_width,
				&polyhedron_center_abi, 1,
				polyhedron->bounding_sphere_radius))
			{
				continue;
			}
			chupa_blood_halo_weather_visible_polyhedra_append(
				&visible_polyhedra, 1,
				polyhedron_index,
				&visible_polyhedra, 1);
			while (previous_overflow_count < visible_polyhedra.overflow_count)
			{
				error(_error_silent, "too many weather polyhedra visible.");
				previous_overflow_count++;
			}
		}

		build_sprites_begin(
			&sprite_data,
			type->particle_count,
			type_definition->bitmap.index,
			&type_definition->shader,
			0);

		{
			int32_t particle_index = type->first_particle_index;
			while (particle_index != NONE)
			{
				struct chupa_halo_weather_particle *particle =
					(struct chupa_halo_weather_particle *)datum_get(
						weather_particle_data,
						particle_index);
				int32_t next_particle_index = particle->next_particle_index;
				int32_t box_index = chupa_blood_halo_weather_particle_system_particle_visible_in_boxes(
					&particle->position, 1,
					clip_planes, NUMBER_OF_WEATHER_PARTICLE_CLIPPING_PLANES,
					&boxes, 1);

				if (box_index < boxes.box_count)
				{
					struct chupa_halo_weather_render_particle params;
					boolean inside_polyhedron = FALSE;

					chupa_blood_halo_weather_particle_system_draw_params(
						particle, 1,
						&definition_abi, 1,
						type->box_width,
						&boxes.box_positions[box_index], 1,
						&camera_position_abi, 1,
						&camera_forward_abi, 1,
						&world_up_abi, 1,
						&params, 1);
					if (params.draw)
					{
						int visible_index;
						for (visible_index = 0;
							visible_index < visible_polyhedra.count;
							visible_index++)
						{
							struct structure_weather_polyhedron *polyhedron =
								TAG_BLOCK_GET_ELEMENT(
									&structure->weather_polyhedra,
									visible_polyhedra.indices[visible_index],
									struct structure_weather_polyhedron);
							boolean inside = TRUE;
							short plane_index;
							for (plane_index = 0;
								plane_index < polyhedron->planes.count;
								plane_index++)
							{
								real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(
									&polyhedron->planes,
									plane_index,
									real_plane3d);
								struct chupa_halo_weather_plane plane_abi;
								chupa_weather_plane_to_abi(plane, &plane_abi);
								if (chupa_blood_halo_weather_plane_distance_to_point(
									&plane_abi, 1,
									&params.position, 1) < 0.f)
								{
									inside = FALSE;
									break;
								}
							}
							if (inside)
							{
								inside_polyhedron = TRUE;
								break;
							}
						}
						if (!inside_polyhedron)
						{
							real_point3d position;
							real_vector3d direction;
							real_argb_color color;

							position.x = params.position.x;
							position.y = params.position.y;
							position.z = params.position.z;
							direction.i = params.direction.i;
							direction.j = params.direction.j;
							direction.k = params.direction.k;
							color.alpha = params.color.alpha;
							color.red = params.color.red;
							color.green = params.color.green;
							color.blue = params.color.blue;
							build_sprite(
								&sprite_data,
								type_definition->render_mode,
								particle->sequence_index,
								(short)particle->sprite_index,
								&position,
								&direction,
								particle->rotation,
								2.f * particle->radius * type_definition->runtime_one_over_sprite_width,
								&color,
								params.fade,
								0);
						}
					}
				}
				particle_index = next_particle_index;
			}
		}
		build_sprites_end(&sprite_data);
	}
}

/* ---------- public code ---------- */

void weather_particle_systems_initialize(
	void)
{
	int32_t result;

	weather_particle_data = data_new(
		"weather particles",
		MAXIMUM_NUMBER_OF_WEATHER_PARTICLES,
		sizeof(struct chupa_halo_weather_particle));
	result = chupa_blood_halo_weather_particle_systems_initialize_result(
		weather_particle_data != NULL);
	if (result == CHUPA_HALO_WEATHER_INIT_ERROR)
	{
		error(_error_immediate, "couldn't allocate weather particle system globals.");
	}

	return;
}

void weather_particle_systems_initialize_for_new_map(
	void)
{
	short local_player_index;
	uint32_t actions;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		local_player_index++)
	{
		match_assert("c:\\halo\\SOURCE\\effects\\weather_particle_systems.c", 91, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
	actions = chupa_blood_halo_weather_particle_systems_initialize_for_new_map(
		chupa_weather_state_get(), 1);
	if (actions & CHUPA_HALO_WEATHER_LIFECYCLE_MAKE_DATA_VALID)
		data_make_valid(weather_particle_data);

	return;
}

void weather_particle_systems_dispose_from_old_map(
	void)
{
	uint32_t actions = chupa_blood_halo_weather_particle_systems_dispose_from_old_map_actions(
		weather_particle_data != NULL && weather_particle_data->valid != FALSE);

	if (actions & CHUPA_HALO_WEATHER_LIFECYCLE_INVALIDATE_DATA)
		data_make_invalid(weather_particle_data);

	return;
}

void weather_particle_systems_dispose(
	void)
{
	uint32_t actions = chupa_blood_halo_weather_particle_systems_dispose_actions(
		weather_particle_data != NULL);

	if (actions & CHUPA_HALO_WEATHER_LIFECYCLE_DISPOSE_DATA)
	{
		data_dispose(weather_particle_data);
		weather_particle_data = NULL;
	}

	return;
}

void weather_particle_system_new(
	short local_player_index,
	int32_t definition_index,
	real scale)
{
	short type_index;
	short type_count;
	struct weather_particle_system_definition *definition =
		weather_particle_system_definition_get(definition_index);

	match_assert("c:\\halo\\SOURCE\\effects\\weather_particle_systems.c", 177, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS && chupa_weather_system_get(local_player_index)->definition_index==NONE);
	chupa_blood_halo_weather_particle_system_new_begin(
		chupa_weather_state_get(), 1,
		local_player_index,
		definition_index,
		scale);
	type_count = chupa_weather_type_count(definition);
	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct weather_particle_type_definition *type_definition =
			TAG_BLOCK_GET_ELEMENT(
				&definition->particle_types,
				type_index,
				struct weather_particle_type_definition);
		struct chupa_halo_weather_particle_type_definition definition_abi;
		uint32_t *seed_address = get_global_local_random_seed_address();
		uint32_t seed_state = *seed_address;

		chupa_weather_type_definition_to_abi(type_definition, &definition_abi);
		chupa_blood_halo_weather_particle_system_new_type(
			chupa_weather_state_get(), 1,
			local_player_index, type_index,
			&definition_abi, 1,
			&seed_state, 1);
		*seed_address = seed_state;
	}

	return;
}

void weather_particle_system_delete(
	short local_player_index)
{
	struct weather_particle_system_definition *definition =
		weather_particle_system_definition_get(
			chupa_weather_system_get(local_player_index)->definition_index);
	short type_count = chupa_weather_type_count(definition);
	short type_index;

	for (type_index = 0; type_index < type_count; type_index++)
	{
		while (chupa_weather_type_get(local_player_index, type_index)->first_particle_index != NONE)
		{
			chupa_weather_type_delete_particle(local_player_index, type_index);
		}
	}
	chupa_blood_halo_weather_particle_system_delete_finish(
		chupa_weather_state_get(), 1,
		local_player_index);

	return;
}

void weather_particle_systems_render(
	void)
{
	if (!chupa_blood_halo_weather_particle_systems_render_enabled(
		render_particle_systems_enabled != FALSE,
		weather != FALSE,
		render.local_player_index))
	{
		return;
	}
	if (render.local_player_index != NONE)
	{
		struct chupa_halo_weather_particle_system *system =
			chupa_weather_system_get(render.local_player_index);
		struct chupa_halo_weather_location *location =
			(struct chupa_halo_weather_location *)&system->location;
		boolean underwater;
		int32_t definition_index = NONE;
		uint32_t actions;

		chupa_blood_halo_weather_particle_system_render_begin(
			chupa_weather_state_get(), 1,
			render.local_player_index,
			render.cluster_index,
			render.leaf_index);
		underwater = scenario_location_underwater(
			(struct location *)location,
			&render.camera.position,
			&system->weather_palette_index);
		chupa_blood_halo_weather_particle_system_render_set_underwater(
			chupa_weather_state_get(), 1,
			render.local_player_index,
			underwater != FALSE);
		if (system->weather_palette_index != NONE)
		{
			struct structure_weather_palette_entry *weather_palette_entry =
				TAG_BLOCK_GET_ELEMENT(
					&global_structure_bsp_get()->weather_palette,
					system->weather_palette_index,
					struct structure_weather_palette_entry);
			definition_index = weather_palette_entry->particle_system.index;
		}
		actions = chupa_blood_halo_weather_particle_systems_render_transition_actions(
			chupa_weather_state_get(), 1,
			render.local_player_index,
			definition_index);
		if (actions & CHUPA_HALO_WEATHER_RENDER_ACTION_DELETE)
			weather_particle_system_delete(render.local_player_index);
		if (actions & CHUPA_HALO_WEATHER_RENDER_ACTION_NEW)
			weather_particle_system_new(render.local_player_index, definition_index, 1.f);
		if (actions & CHUPA_HALO_WEATHER_RENDER_ACTION_RENDER)
			chupa_weather_system_render(render.local_player_index);
	}

	return;
}
