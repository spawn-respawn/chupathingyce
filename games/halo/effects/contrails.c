#ifdef CHUPA_BLOOD_HALO_EFFECTS_CONTRAILS
/* Blood adapter for effects/contrails.c. Contrail lifecycle, scale helpers,
 * point generation, update activity, animation policy, pruning and deletion
 * plans live in games/halo/blood/contrails.blood; this translation unit keeps
 * tag/object/bitmap/datum-pool/data-array lookups, scenario location
 * refinement, point physics, random direction draws and the original C
 * fallback remains in #else. */
#include "cseries/cseries.h"
#include "effects/contrails.h"

#include "bitmaps/bitmap_group.h"
#include "cseries/errors.h"
#include "effects/contrail_definitions.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "game/game.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#ifdef HALO_CONSOLE_COLLISION_CACHES
#include "physics/point_leaf_cache.h"
#endif
#include "blood/contrails_abi.h"

/* ---------- constants ---------- */

enum
{
	MAXIMUM_CONTRAIL_INSTANCES = 4,
#ifndef HALO_XBOX_CONSOLE
	MAXIMUM_CONTRAIL_POINTS = HALO_PORT_MAXIMUM_CONTRAIL_POINTS
#else
	MAXIMUM_CONTRAIL_POINTS = 1024
#endif
};

enum
{
	_contrail_active_bit = 0
};

enum
{
	_contrail_point_new_bit = 0,
	_contrail_point_transitioning_bit,
	_contrail_point_expired_bit,
	_contrail_point_provisional_bit
};

enum
{
	_contrail_scales_point_generation_rate_bit = 0,
	_contrail_scales_point_velocity_bit,
	_contrail_scales_point_velocity_delta_bit,
	_contrail_scales_point_velocity_cone_angle_bit,
	_contrail_scales_inherited_velocity_fraction_bit,
	_contrail_scales_sequence_animation_rate_bit,
	_contrail_scales_texture_scale_u_bit,
	_contrail_scales_texture_scale_v_bit,
	_contrail_scales_texture_animation_u_bit,
	_contrail_scales_texture_animation_v_bit
};

/* ---------- macros ---------- */

#define contrail_get(index) \
	((struct contrail_datum *)datum_get(contrail_data, (index)))
#define contrail_point_get(index) \
	((struct contrail_point_datum *)datum_get(contrail_point_data, (index)))

/* ---------- globals ---------- */

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
static int32_t last_point_game_time = NONE;
#endif

/* ---------- ABI conversion helpers ---------- */

static void chupa_contrail_definition_to_abi(
	const struct contrail_definition *source,
	struct chupa_halo_contrail_definition *destination)
{
	destination->flags = source->flags;
	destination->scale_flags = source->scale_flags;
	destination->point_generation_rate = source->point_generation_rate;
	destination->point_velocity_lower_bound = source->point_velocity_lower_bound;
	destination->point_velocity_upper_bound = source->point_velocity_upper_bound;
	destination->point_velocity_cone_angle = source->point_velocity_cone_angle;
	destination->point_inherited_velocity_fraction = source->point_inherited_velocity_fraction;
	destination->render_type = source->render_type;
	destination->texture_repeats_u = source->texture_repeats_u;
	destination->texture_repeats_v = source->texture_repeats_v;
	destination->texture_animation_u = source->texture_animation_u;
	destination->texture_animation_v = source->texture_animation_v;
	destination->frames_per_second = source->frames_per_second;
	destination->bitmap_index = source->bitmap.index;
	destination->first_sequence_index = source->first_sequence_index;
	destination->sequence_count = source->sequence_count;
	destination->shader_map_index = 0;
}

static void chupa_contrail_state_to_abi(
	const struct contrail_point_state *source,
	struct chupa_halo_contrail_point_state *destination)
{
	destination->duration_lower_bound = source->duration_lower_bound;
	destination->duration_upper_bound = source->duration_upper_bound;
	destination->transition_duration_lower_bound = source->transition_duration_lower_bound;
	destination->transition_duration_upper_bound = source->transition_duration_upper_bound;
	destination->physics_index = source->physics.index;
	destination->width = source->width;
	destination->color_lower_bound.alpha = source->color_lower_bound.alpha;
	destination->color_lower_bound.red = source->color_lower_bound.red;
	destination->color_lower_bound.green = source->color_lower_bound.green;
	destination->color_lower_bound.blue = source->color_lower_bound.blue;
	destination->color_upper_bound.alpha = source->color_upper_bound.alpha;
	destination->color_upper_bound.red = source->color_upper_bound.red;
	destination->color_upper_bound.green = source->color_upper_bound.green;
	destination->color_upper_bound.blue = source->color_upper_bound.blue;
	destination->scale_flags = source->scale_flags;
}

static void chupa_contrail_datum_to_abi(
	const struct contrail_datum *source,
	struct chupa_halo_contrail_datum *destination)
{
	int index;

	destination->identifier = source->identifier;
	destination->flags = source->flags;
	destination->definition_index = source->definition_index;
	destination->object_index = source->object_index;
	destination->attachment_index = source->attachment_index;
	destination->density_function_index = source->density_function_index;
	destination->density = source->density;
	destination->sequence_index = source->sequence_index;
	destination->frame_index = source->frame_index;
	destination->texture_offset_u = source->texture_offset_u;
	destination->texture_offset_v = source->texture_offset_v;
	destination->time_until_point = source->time_until_point;
	destination->frame_time = source->frame_time;
	destination->expired_dt = source->expired_dt;
	for (index = 0; index < MAXIMUM_CONTRAIL_INSTANCES; index++)
	{
		destination->contrail_point_counts[index] = source->contrail_point_counts[index];
		destination->first_contrail_point_indices[index] = source->first_contrail_point_indices[index];
	}
}

static void chupa_contrail_datum_store(
	const struct chupa_halo_contrail_datum *source,
	struct contrail_datum *destination)
{
	short identifier = destination->identifier;
	int index;

	destination->flags = source->flags;
	destination->definition_index = source->definition_index;
	destination->object_index = source->object_index;
	destination->attachment_index = source->attachment_index;
	destination->density_function_index = source->density_function_index;
	destination->density = source->density;
	destination->sequence_index = source->sequence_index;
	destination->frame_index = source->frame_index;
	destination->texture_offset_u = source->texture_offset_u;
	destination->texture_offset_v = source->texture_offset_v;
	destination->time_until_point = source->time_until_point;
	destination->frame_time = source->frame_time;
	destination->expired_dt = source->expired_dt;
	for (index = 0; index < MAXIMUM_CONTRAIL_INSTANCES; index++)
	{
		destination->contrail_point_counts[index] = source->contrail_point_counts[index];
		destination->first_contrail_point_indices[index] = source->first_contrail_point_indices[index];
	}
	destination->identifier = identifier;
}

static void chupa_contrail_point_to_abi(
	const struct contrail_point_datum *source,
	struct chupa_halo_contrail_point_datum *destination)
{
	destination->identifier = source->identifier;
	destination->flags = source->flags;
	destination->state_index = source->state_index;
	destination->time = source->time;
	destination->delta = source->delta;
	destination->density = source->density;
	destination->width = source->width;
	destination->location.leaf_index = source->location.leaf_index;
	destination->location.cluster_index = source->location.cluster_index;
	destination->location.bonus = source->location.bonus;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->next_contrail_point_index = source->next_contrail_point_index;
}

static void chupa_contrail_point_from_abi(
	const struct chupa_halo_contrail_point_datum *source,
	struct contrail_point_datum *destination)
{
	destination->identifier = source->identifier;
	destination->flags = source->flags;
	destination->state_index = source->state_index;
	destination->time = source->time;
	destination->delta = source->delta;
	destination->density = source->density;
	destination->width = source->width;
	destination->location.leaf_index = source->location.leaf_index;
	destination->location.cluster_index = source->location.cluster_index;
	destination->location.bonus = source->location.bonus;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->next_contrail_point_index = source->next_contrail_point_index;
}

static void chupa_contrail_point_store(
	const struct chupa_halo_contrail_point_datum *source,
	struct contrail_point_datum *destination)
{
	short identifier = destination->identifier;

	chupa_contrail_point_from_abi(source, destination);
	destination->identifier = identifier;
}

/* ---------- private host helper ports ---------- */

static void chupa_contrail_verify(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	short instance_index;

	if (contrail->object_index != NONE)
	{
		struct object_datum *object = object_get(contrail->object_index);

		match_vassert(
			"c:\\halo\\SOURCE\\effects\\contrails.c",
			654,
			contrail->attachment_index >= 0 &&
				contrail->attachment_index < object_definition_get(
					object->definition_index)->object.attachments.count,
			csprintf(
				temporary,
				"contrail %s attachment index %d is outside the valid range.",
				tag_get_name(contrail->definition_index),
				contrail->attachment_index));
		if (VALID_INDEX(contrail->attachment_index, MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT))
		{
			match_vassert(
				"c:\\halo\\SOURCE\\effects\\contrails.c",
				655,
				object->object.attachment_indices[contrail->attachment_index] == contrail_index,
				csprintf(
					temporary,
					"contrail %s (%d) has an object that thinks it's attached to %d",
					tag_get_name(contrail->definition_index),
					contrail_index,
					object->object.attachment_indices[contrail->attachment_index]));
		}
	}

	for (instance_index = 0;
		instance_index < MAXIMUM_CONTRAIL_INSTANCES;
		instance_index++)
	{
		short contrail_point_count = 0;
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;
			contrail_point_count++;
		}

		match_vassert(
			"c:\\halo\\SOURCE\\effects\\contrails.c",
			677,
			contrail_point_count == contrail->contrail_point_counts[instance_index],
			csprintf(
				temporary,
				"contrail %s thinks it has %d points but really it has %d",
				tag_get_name(contrail->definition_index),
				contrail->contrail_point_counts[instance_index],
				contrail_point_count));
	}
}

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
static void chupa_contrail_remove_provisional_points(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
	{
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		if (contrail_point_index != NONE &&
			chupa_blood_halo_contrail_point_is_provisional(contrail_point_get(contrail_point_index)->flags))
		{
			contrail->first_contrail_point_indices[instance_index] =
				contrail_point_get(contrail_point_index)->next_contrail_point_index;
			contrail->contrail_point_counts[instance_index]--;
			datum_delete(contrail_point_data, contrail_point_index);
		}
	}
}

static void chupa_contrail_add_provisional_points(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct object_datum *object;
	struct object_marker markers[MAXIMUM_CONTRAIL_INSTANCES];
	short marker_count;
	short marker_index;

	if (!halo_interpolation_enabled())
		return;
	object = object_get(contrail->object_index);
	marker_count = object_get_marker_by_name(
		contrail->object_index,
		TAG_BLOCK_GET_ELEMENT(
			&object_definition_get(object->definition_index)->object.attachments,
			contrail->attachment_index,
			struct object_attachment_definition)->marker_name,
		markers,
		NUMBEROF(markers));
	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		int32_t head_index = contrail->first_contrail_point_indices[marker_index];
		struct contrail_point_datum *head;
		struct contrail_point_datum *contrail_point;
		struct chupa_halo_contrail_point_datum head_abi;
		struct chupa_halo_contrail_point_datum point_abi;
		struct chupa_halo_camera_point3 marker_position;
		int32_t contrail_point_index;

		if (head_index == NONE)
			continue;
		head = contrail_point_get(head_index);
		chupa_contrail_point_to_abi(head, &head_abi);
		marker_position.x = markers[marker_index].matrix.position.x;
		marker_position.y = markers[marker_index].matrix.position.y;
		marker_position.z = markers[marker_index].matrix.position.z;
		if (!chupa_blood_halo_contrail_provisional_point(
			&head_abi, 1,
			&marker_position, 1,
			head_index,
			&point_abi, 1))
		{
			continue;
		}
		contrail_point_index = datum_new(contrail_point_data);
		if (contrail_point_index == NONE)
			continue;
		contrail_point = contrail_point_get(contrail_point_index);
		chupa_contrail_point_store(&point_abi, contrail_point);
		contrail->contrail_point_counts[marker_index]++;
		contrail->first_contrail_point_indices[marker_index] = contrail_point_index;
	}
}
#endif

static void chupa_contrail_add_points(
	int32_t contrail_index,
	short contrail_point_count,
	boolean force)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);

	if (contrail_point_count != 0)
	{
		struct object_datum *object = object_get(contrail->object_index);
		struct object_marker markers[MAXIMUM_CONTRAIL_INSTANCES];
		short marker_count = object_get_marker_by_name(
			contrail->object_index,
			TAG_BLOCK_GET_ELEMENT(
				&object_definition_get(object->definition_index)->object.attachments,
				contrail->attachment_index,
				struct object_attachment_definition)->marker_name,
			markers,
			NUMBEROF(markers));

		if (marker_count > 0)
		{
			uint32_t *seed_address = get_global_local_random_seed_address();
			uint32_t seed_state = *seed_address;
			real point_velocity;
			real point_velocity_cone_angle;
			real point_inherited_velocity_fraction;
			short marker_index;

			point_velocity = chupa_blood_halo_contrail_scale_random_value(
				&seed_state, 1,
				contrail->density,
				definition->point_velocity_lower_bound,
				definition->point_velocity_upper_bound,
				definition->scale_flags,
				_contrail_scales_point_velocity_bit);
			*seed_address = seed_state;
			point_velocity_cone_angle = chupa_blood_halo_contrail_scale_value(
				contrail->density,
				definition->point_velocity_cone_angle,
				definition->scale_flags,
				_contrail_scales_point_velocity_cone_angle_bit);
			point_inherited_velocity_fraction = chupa_blood_halo_contrail_scale_value(
				contrail->density,
				definition->point_inherited_velocity_fraction,
				definition->scale_flags,
				_contrail_scales_inherited_velocity_fraction_bit);

			for (marker_index = 0; marker_index < marker_count; marker_index++)
			{
				struct object_marker *marker = &markers[marker_index];
				struct contrail_point_datum *previous_contrail_point;
				short new_contrail_point_count;
				short contrail_point_index;

				if (contrail->first_contrail_point_indices[marker_index] != NONE)
				{
					previous_contrail_point = contrail_point_get(
						contrail->first_contrail_point_indices[marker_index]);
					new_contrail_point_count = contrail_point_count;
				}
				else
				{
					previous_contrail_point = NULL;
					new_contrail_point_count = 1;
				}

				if (previous_contrail_point &&
					!csmemcmp(
						&marker->matrix.position,
						&previous_contrail_point->position,
						sizeof(real_point3d)) &&
					!force)
				{
					continue;
				}

				for (contrail_point_index = 1;
					contrail_point_index <= new_contrail_point_count;
					contrail_point_index++)
				{
					int32_t new_contrail_point_index = datum_new(contrail_point_data);

					if (new_contrail_point_index != NONE)
					{
						struct contrail_point_datum *contrail_point =
							contrail_point_get(new_contrail_point_index);
						struct chupa_halo_contrail_point_datum previous_abi;
						struct chupa_halo_contrail_point_datum point_abi;
						struct chupa_halo_camera_point3 marker_position_abi;
						struct chupa_halo_camera_vector3 direction_abi;
						struct chupa_halo_camera_vector3 object_velocity_abi;
						struct location computed_location;
						real_vector3d direction;
						real_vector3d object_velocity;
						struct contrail_point_datum point_result;

						local_random_vector_in_cone3d(
							&marker->matrix.forward,
							0.0f,
							point_velocity_cone_angle,
							&direction);
						scenario_location_from_point(
							&computed_location,
							&marker->matrix.position);
						object_get_velocities(contrail->object_index, &object_velocity, NULL);

						if (previous_contrail_point)
							chupa_contrail_point_to_abi(previous_contrail_point, &previous_abi);
						marker_position_abi.x = marker->matrix.position.x;
						marker_position_abi.y = marker->matrix.position.y;
						marker_position_abi.z = marker->matrix.position.z;
						direction_abi.i = direction.i;
						direction_abi.j = direction.j;
						direction_abi.k = direction.k;
						object_velocity_abi.i = object_velocity.i;
						object_velocity_abi.j = object_velocity.j;
						object_velocity_abi.k = object_velocity.k;
						chupa_blood_halo_contrail_make_point(
							&point_abi, 1,
							contrail->density,
							&marker_position_abi, 1,
							&direction_abi, 1,
							&object_velocity_abi, 1,
							point_velocity,
							point_inherited_velocity_fraction,
							previous_contrail_point ? &previous_abi : NULL,
							previous_contrail_point ? 1 : 0,
							contrail_point_index,
							new_contrail_point_count);
						chupa_contrail_point_from_abi(&point_abi, &point_result);
						if (contrail_point_index < new_contrail_point_count)
						{
							scenario_location_from_line(
								&computed_location,
								&computed_location,
								&marker->matrix.position,
								&point_result.position);
						}
						point_result.location = computed_location;
						point_result.identifier = contrail_point->identifier;
						point_result.next_contrail_point_index =
							contrail->first_contrail_point_indices[marker_index];
						*contrail_point = point_result;
						contrail->contrail_point_counts[marker_index]++;
						contrail->first_contrail_point_indices[marker_index] = new_contrail_point_index;
					}
				}
			}
		}
	}
}

static void chupa_contrail_delete_impl(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct chupa_halo_contrail_datum contrail_abi;
	struct chupa_halo_contrail_delete_plan delete_plan;
	short instance_index;

	chupa_contrail_datum_to_abi(contrail, &contrail_abi);
	chupa_blood_halo_contrail_delete_plan(
		&contrail_abi, 1,
		&delete_plan, 1);
	for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
	{
		int32_t contrail_point_index = delete_plan.heads[instance_index];

		while (contrail_point_index != NONE)
		{
			int32_t next_contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;

			datum_delete(contrail_point_data, contrail_point_index);
			contrail_point_index = next_contrail_point_index;
		}
	}

	datum_delete(contrail_data, contrail_index);
}

static void chupa_contrail_update_points(
	int32_t contrail_index,
	real dt)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	struct chupa_halo_contrail_point_state states_abi[16];
	int32_t point_indices[MAXIMUM_CONTRAIL_POINTS];
	uint8_t point_flags[MAXIMUM_CONTRAIL_POINTS];
	int32_t point_next[MAXIMUM_CONTRAIL_POINTS];
	short state_count = definition->states.count;
	short instance_index;
	int state_index;

	if (state_count > 16)
		state_count = 16;
	for (state_index = 0; state_index < state_count; state_index++)
	{
		struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(
			&definition->states,
			state_index,
			struct contrail_point_state);
		chupa_contrail_state_to_abi(state, &states_abi[state_index]);
	}

	for (instance_index = 0;
		instance_index < MAXIMUM_CONTRAIL_INSTANCES;
		instance_index++)
	{
		short contrail_point_count = 0;
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];
		struct chupa_halo_contrail_prune_plan prune_plan;

		while (contrail_point_index != NONE)
		{
			struct contrail_point_datum *contrail_point = contrail_point_get(contrail_point_index);
			struct chupa_halo_contrail_point_datum point_abi;
			uint32_t *seed_address = get_global_local_random_seed_address();
			uint32_t seed_state = *seed_address;
			boolean was_new = TEST_FLAG(contrail_point->flags, _contrail_point_new_bit);

			chupa_contrail_point_to_abi(contrail_point, &point_abi);
			chupa_blood_halo_contrail_point_advance_step(
				&point_abi, 1,
				&seed_state, 1,
				states_abi, (size_t)state_count,
				dt);
			*seed_address = seed_state;
			chupa_contrail_point_from_abi(&point_abi, contrail_point);

			if (!was_new && !TEST_FLAG(contrail_point->flags, _contrail_point_expired_bit))
			{
				if (contrail_point->state_index >= 0 &&
					contrail_point->state_index < definition->states.count)
				{
					struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(
						&definition->states,
						contrail_point->state_index,
						struct contrail_point_state);

					if (state->physics.index != NONE)
					{
#ifdef HALO_CONSOLE_COLLISION_CACHES
						point_physics_update_keyed(
							POINT_LEAF_KEY(_point_leaf_contrail_point, contrail_point_index),
#else
						point_physics_update(
#endif
							0,
							point_physics_definition_get(state->physics.index),
							&contrail_point->location,
							NONE,
							&contrail_point->position,
							&contrail_point->velocity,
							NULL,
							NULL,
							NULL,
							state->width * 0.5f,
							dt);
					}
				}
			}

			point_indices[contrail_point_count] = contrail_point_index;
			point_flags[contrail_point_count] = contrail_point->flags;
			point_next[contrail_point_count] = contrail_point->next_contrail_point_index;
			contrail_point_count++;
			contrail_point_index = contrail_point->next_contrail_point_index;
		}

		chupa_blood_halo_contrail_point_prune_plan(
			point_flags, (size_t)contrail_point_count,
			point_next, (size_t)contrail_point_count,
			&prune_plan, 1);
		if (prune_plan.tail_count > 0)
		{
			int tail_index;
			for (tail_index = 0; tail_index < prune_plan.tail_count; tail_index++)
			{
				short current_position = (short)(contrail_point_count - 1 - tail_index);
				struct contrail_point_datum *previous_contrail_point =
					contrail_point_get(point_indices[current_position - 1]);

				previous_contrail_point->next_contrail_point_index = NONE;
				contrail->contrail_point_counts[instance_index]--;
				datum_delete(contrail_point_data, point_indices[current_position]);
			}
			contrail_point_count -= (short)prune_plan.tail_count;
		}
		if (contrail->contrail_point_counts[instance_index] == 1 &&
			prune_plan.delete_head)
		{
			datum_delete(
				contrail_point_data,
				contrail->first_contrail_point_indices[instance_index]);
			contrail->first_contrail_point_indices[instance_index] = NONE;
			contrail->contrail_point_counts[instance_index] = 0;
		}
	}
}

/* ---------- public code ---------- */

real contrail_scale_value(
	real value,
	real scale,
	uint32_t flags,
	short flag_bit)
{
	return chupa_blood_halo_contrail_scale_value(value, scale, flags, (int16_t)flag_bit);
}

real contrail_scale_random_value(
	real value,
	real lower_bound,
	real upper_bound,
	uint32_t flags,
	short flag_bit)
{
	uint32_t *seed_address = get_global_local_random_seed_address();
	uint32_t seed_state = *seed_address;
	real result = chupa_blood_halo_contrail_scale_random_value(
		&seed_state, 1,
		value, lower_bound, upper_bound, flags, (int16_t)flag_bit);
	*seed_address = seed_state;
	return result;
}

void contrails_initialize(
	void)
{
	int32_t result;

#ifndef HALO_XBOX_CONSOLE
	contrail_data = game_state_owned_data_new(HALO_CONTRAILS, "contrail", HALO_PORT_MAXIMUM_CONTRAILS, 0x44);
	contrail_point_data = game_state_owned_data_new(HALO_CONTRAIL_POINTS, "contrail point", MAXIMUM_CONTRAIL_POINTS, 0x38);
#else
	contrail_data = game_state_owned_data_new(HALO_CONTRAILS, "contrail", 256, 0x44);
	contrail_point_data = game_state_owned_data_new(HALO_CONTRAIL_POINTS, "contrail point", 1024, 0x38);
#endif
	result = chupa_blood_halo_contrails_initialize(
		contrail_data != NULL,
		contrail_point_data != NULL);
	if (result == CHUPA_HALO_CONTRAIL_INIT_SUCCESS)
		return;

	if (result == CHUPA_HALO_CONTRAIL_INIT_ERROR_DROP_POINT)
	{
		if (contrail_point_data)
		{
			contrail_point_data = NULL;
			error(_error_immediate, "couldn't allocate contrail globals");
			return;
		}
	}

	if (contrail_data)
		contrail_data = NULL;

	error(_error_immediate, "couldn't allocate contrail globals");
}

void contrails_initialize_for_new_map(
	void)
{
	uint32_t actions = chupa_blood_halo_contrails_initialize_for_new_map();
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_RESET_EMISSION_CLOCK)
		last_point_game_time = NONE;
#endif
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_MAKE_CONTRAIL_VALID)
		data_make_valid(contrail_data);
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_MAKE_POINT_VALID)
		data_make_valid(contrail_point_data);
}

void contrails_dispose_from_old_map(
	void)
{
	uint32_t actions = chupa_blood_halo_contrails_dispose_from_old_map();
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_RESET_EMISSION_CLOCK)
		last_point_game_time = NONE;
#endif
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_INVALIDATE_POINT)
		data_make_invalid(contrail_point_data);
	if (actions & CHUPA_HALO_CONTRAIL_LIFECYCLE_INVALIDATE_CONTRAIL)
		data_make_invalid(contrail_data);
}

void contrails_dispose(
	void)
{
	uint32_t mask = chupa_blood_halo_contrails_dispose(
		contrail_data != NULL,
		contrail_point_data != NULL);

	if (mask & CHUPA_HALO_CONTRAIL_LIFECYCLE_CLEAR_POINT)
		contrail_point_data = NULL;
	if (mask & CHUPA_HALO_CONTRAIL_LIFECYCLE_CLEAR_CONTRAIL)
		contrail_data = NULL;
}

void contrail_delete(
	int32_t contrail_index)
{
	chupa_contrail_delete_impl(contrail_index);
}

void contrails_disconnect_from_structure_bsp(
	void)
{
	chupa_blood_halo_contrails_disconnect_from_structure_bsp();
}

void contrails_reconnect_to_structure_bsp(
	void)
{
	int32_t contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE);
		contrail_index != NONE;
		contrail_index = data_next_index(contrail_data, contrail_index))
	{
		struct contrail_datum *contrail = contrail_get(contrail_index);
		struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
		short instance_index;
		(void)definition;

		for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
		{
			int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

			while (contrail_point_index != NONE)
			{
				struct contrail_point_datum *contrail_point = contrail_point_get(contrail_point_index);
				struct chupa_halo_contrail_location location_abi;

				location_abi.leaf_index = contrail_point->location.leaf_index;
				location_abi.cluster_index = contrail_point->location.cluster_index;
				location_abi.bonus = contrail_point->location.bonus;
				if (chupa_blood_halo_contrails_reconnect_to_structure_bsp(&location_abi, 1))
					scenario_location_from_point(&contrail_point->location, &contrail_point->position);

				contrail_point_index = contrail_point->next_contrail_point_index;
			}
		}
	}
}

int32_t contrail_new(
	int32_t definition_index,
	int32_t object_index,
	short attachment_index)
{
	int32_t contrail_index = NONE;

	match_assert(
		"c:\\halo\\SOURCE\\effects\\contrails.c",
		97,
		object_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\effects\\contrails.c",
		98,
		definition_index!=NONE);

	if (definition_index != NONE)
	{
		struct contrail_definition *definition = contrail_definition_get(definition_index);

		contrail_index = datum_new(contrail_data);
		if (contrail_index != NONE)
		{
			struct contrail_datum *contrail = contrail_get(contrail_index);
			struct object_datum *object = object_get(object_index);
			short density_function_index = (short)(TAG_BLOCK_GET_ELEMENT(
				&object_definition_get(object->definition_index)->object.attachments,
				attachment_index,
				struct object_attachment_definition)->primary_scale_function_reference - 1);
			struct bitmap_group *bitmap = bitmap_group_get(definition->bitmap.index);
			boolean active;
			real density = 0.0f;
			struct chupa_halo_contrail_definition definition_abi;
			struct chupa_halo_contrail_datum contrail_abi;
			uint32_t *seed_address = get_global_local_random_seed_address();
			uint32_t seed_state = *seed_address;
			bool emitted;

			active = object_get_function_value(
				object_index,
				density_function_index,
				&density) HALO2(&& __extension__ ({ extern boolean h3_contrail_on(int32_t contrail_index, int32_t const *window); h3_contrail_on(contrail_index, definition->reserved44); }));
			chupa_contrail_definition_to_abi(definition, &definition_abi);
			emitted = chupa_blood_halo_contrail_new(
				&contrail_abi, 1,
				&seed_state, 1,
				&definition_abi, 1,
				definition_index, object_index, attachment_index,
				density_function_index, active != FALSE, density,
				bitmap->sequences.count, 0);
			*seed_address = seed_state;
			chupa_contrail_datum_store(&contrail_abi, contrail);
			if (emitted)
				chupa_contrail_add_points(contrail_index, 1, TRUE);
		}
	}

	return contrail_index;
}

void contrails_update(
	real dt)
{
	int32_t contrail_index;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	real point_dt;
	int32_t now = game_time_get();
	boolean double_speed = FALSE;

	if (last_point_game_time != now)
		double_speed = game_players_are_double_speed();
	point_dt = chupa_blood_halo_contrails_update_clock(
		now, double_speed != FALSE,
		&last_point_game_time, 1);
#endif

	for (contrail_index = data_next_index(contrail_data, NONE);
		contrail_index != NONE;
		contrail_index = data_next_index(contrail_data, contrail_index))
	{
		struct contrail_datum *contrail = contrail_get(contrail_index);
		struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
		real frame_dt = dt - contrail->expired_dt;
		struct chupa_halo_contrail_definition definition_abi;
		struct chupa_halo_contrail_datum contrail_abi;
		struct chupa_halo_contrail_update_actions actions;
		boolean has_object;
		boolean active = FALSE;
		real density = contrail->density;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		boolean emitted = FALSE;
#endif

		chupa_contrail_definition_to_abi(definition, &definition_abi);
		chupa_contrail_verify(contrail_index);
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		chupa_contrail_remove_provisional_points(contrail_index);
#endif
		has_object = contrail->object_index != NONE;
		if (has_object)
		{
			active = object_get_function_value(
				contrail->object_index,
				contrail->density_function_index,
				&density); HALO2({ extern boolean h3_contrail_on(int32_t contrail_index, int32_t const *window); active = active && h3_contrail_on(contrail_index, definition->reserved44); })
		}
		chupa_contrail_datum_to_abi(contrail, &contrail_abi);
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		chupa_blood_halo_contrail_update_activities(
			&contrail_abi, 1,
			&definition_abi, 1,
			has_object != FALSE,
			active != FALSE,
			density,
			point_dt,
			&actions, 1);
		emitted = actions.emitted != 0;
#else
		chupa_blood_halo_contrail_update_activities(
			&contrail_abi, 1,
			&definition_abi, 1,
			has_object != FALSE,
			active != FALSE,
			density,
			dt,
			&actions, 1);
#endif
		contrail->flags = (word)contrail_abi.flags;
		contrail->time_until_point = contrail_abi.time_until_point;
		contrail->expired_dt = contrail_abi.expired_dt;
		contrail->density = contrail_abi.density;

		if (actions.changed != 0)
		{
			real saved_density = contrail->density;

			contrail->density = 0.0f;
			chupa_contrail_add_points(contrail_index, 1, TRUE);
			contrail->density = saved_density;
		}
		if (actions.active != 0 && actions.new_point_count > 0)
		{
			chupa_contrail_add_points(contrail_index, actions.new_point_count, TRUE);
		}

		{
			short inline_frame_counts[64];
			short *frame_counts = inline_frame_counts;
			short frame_count = 0;

			if (frame_dt > 0.0f)
			{
				struct bitmap_group *bitmap = bitmap_group_get(definition->bitmap.index);
				short sequence_index;

				frame_count = bitmap->sequences.count;
				if (frame_count > 64)
					frame_counts = (short *)malloc((size_t)frame_count * sizeof(short));
				for (sequence_index = 0; sequence_index < frame_count; sequence_index++)
				{
					frame_counts[sequence_index] = TAG_BLOCK_GET_ELEMENT(
						&bitmap->sequences,
						sequence_index,
						struct bitmap_group_sequence)->bitmap_count;
				}
			}
			chupa_contrail_datum_to_abi(contrail, &contrail_abi);
			{
				uint32_t *seed_address = get_global_local_random_seed_address();
				uint32_t seed_state = *seed_address;

				chupa_blood_halo_contrail_update_animation(
					&contrail_abi, 1,
					&definition_abi, 1,
					frame_counts, (size_t)frame_count,
					frame_dt,
					&seed_state, 1);
				*seed_address = seed_state;
			}
			chupa_contrail_datum_store(&contrail_abi, contrail);
			if (frame_counts != inline_frame_counts)
				free(frame_counts);
		}

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		chupa_contrail_update_points(contrail_index, point_dt);
		if (contrail->object_index != NONE &&
			TEST_FLAG(contrail->flags, _contrail_active_bit) &&
			!emitted)
		{
			chupa_contrail_add_provisional_points(contrail_index);
		}
#else
		chupa_contrail_update_points(contrail_index, dt);
#endif
		chupa_contrail_verify(contrail_index);
		{
			struct chupa_halo_contrail_datum after_abi;

			chupa_contrail_datum_to_abi(contrail, &after_abi);
			if (chupa_blood_halo_contrail_update_should_delete(&after_abi, 1))
				chupa_contrail_delete_impl(contrail_index);
		}
	}
}

void contrail_owner_collision(
	int32_t contrail_index,
	unsigned char object_dying,
	real dt)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	struct chupa_halo_contrail_definition definition_abi;
	struct chupa_halo_contrail_datum contrail_abi;
	int16_t point_count;

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	chupa_contrail_remove_provisional_points(contrail_index);
#endif
	chupa_contrail_definition_to_abi(definition, &definition_abi);
	chupa_contrail_datum_to_abi(contrail, &contrail_abi);
	point_count = chupa_blood_halo_contrail_owner_collision(
		&contrail_abi, 1,
		&definition_abi, 1,
		object_dying != 0,
		dt);
	contrail->time_until_point = contrail_abi.time_until_point;
	if (point_count > 0)
		chupa_contrail_add_points(contrail_index, point_count, FALSE);
	contrail->object_index = contrail_abi.object_index;
	contrail->expired_dt = contrail_abi.expired_dt;
}

#ifdef CHUPA_SHELL
#include "map_fields.h"

#define CONTRAIL_DATUM_FIELDS(F, T) \
	F(T, flags) \
	F(T, definition_index) \
	F(T, object_index) \
	F(T, attachment_index) \
	F(T, density_function_index) \
	F(T, density) \
	F(T, sequence_index) \
	F(T, frame_index) \
	F(T, texture_offset_u) \
	F(T, texture_offset_v) \
	F(T, time_until_point) \
	F(T, frame_time) \
	F(T, expired_dt) \
	F(T, contrail_point_counts) \
	F(T, first_contrail_point_indices)
HALO_MAP_CODEC(contrail, 0x314c5443, struct contrail_datum, CONTRAIL_DATUM_FIELDS)
#undef CONTRAIL_DATUM_FIELDS

#define CONTRAIL_POINT_DATUM_FIELDS(F, T) \
	F(T, flags) \
	F(T, state_index) \
	F(T, time) \
	F(T, delta) \
	F(T, density) \
	F(T, width) \
	F(T, location) \
	F(T, position) \
	F(T, velocity) \
	F(T, next_contrail_point_index)
HALO_MAP_CODEC(contrail_point, 0x31505443, struct contrail_point_datum, CONTRAIL_POINT_DATUM_FIELDS)
#undef CONTRAIL_POINT_DATUM_FIELDS

int halo_contrails_valid(const struct chupa_datum_pool *trails, const struct chupa_datum_pool *points)
{
	byte seen[MAXIMUM_CONTRAIL_POINTS] = {0};
	unsigned total = 0;
	if (points->capacity > NUMBEROF(seen)) return 0;
	for (unsigned i = 0; i < trails->end; ++i)
	{
		const struct contrail_datum *trail = (const void *)(trails->records + i*trails->stride);
		if (!trail->identifier) continue;
		if (!halo_checkpoint_tag_valid(trail->definition_index, CONTRAIL_DEFINITION_TAG)) return 0;
		const struct contrail_definition *definition = contrail_definition_get(trail->definition_index);
		for (unsigned j = 0; j < NUMBEROF(trail->first_contrail_point_indices); ++j)
		{
			int32_t id = trail->first_contrail_point_indices[j];
			int remaining = trail->contrail_point_counts[j];
			while (id != NONE)
			{
				const struct contrail_point_datum *point = chupa_datum_get(points, id);
				if (!point || remaining <= 0 || seen[(uint16_t)id]) return 0;
				if (point->state_index != NONE && !VALID_INDEX(point->state_index, definition->states.count)) return 0;
				seen[(uint16_t)id] = 1;
				++total;
				--remaining;
				id = point->next_contrail_point_index;
			}
			if (remaining) return 0;
		}
	}
	return total == points->live;
}
#endif /* CHUPA_SHELL */

#else
/*
CONTRAILS.C

symbols in this file:
00085EE0 0020:
	_contrail_scale_value (0000)
00085F00 0020:
	_contrails_initialize_for_new_map (0000)
00085F20 0020:
	_contrails_dispose_from_old_map (0000)
00085F40 0020:
	_contrails_dispose (0000)
00085F60 0080:
	_contrail_delete (0000)
00085FE0 0010:
	_contrails_disconnect_from_structure_bsp (0000)
00085FF0 00d0:
	_contrails_reconnect_to_structure_bsp (0000)
000860C0 0090:
	_contrail_compute_new_point_count (0000)
00086150 01a0:
	_contrail_verify (0000)
000862F0 0020:
	_local_random_range (0000)
00086310 0030:
	_local_random_vector_in_cone3d (0000)
00086340 0070:
	_contrail_scale_random_value (0000)
000863B0 0070:
	_contrails_initialize (0000)
00086420 0090:
	_contrail_next_frame (0000)
000864B0 03c0:
	_contrail_add_points (0000)
00086870 0380:
	_contrail_update_points (0000)
00086BF0 0150:
	_contrail_new (0000)
00086D40 0080:
	_contrail_owner_collision (0000)
00086DC0 0220:
	_contrails_update (0000)
0025976C 0039:
	??_C@_0DJ@LAEOKLOH@contrail?5?$CFs?5thinks?5it?5has?5?$CFd?5poi@ (0000)
002597A8 0041:
	??_C@_0EB@OBNMHKML@contrail?5?$CFs?5?$CI?$CFld?$CJ?5has?5an?5object?5@ (0000)
002597EC 003c:
	??_C@_0DM@BEOPFMNL@contrail?5?$CFs?5attachment?5index?5?$CFd?5@ (0000)
00259828 0023:
	??_C@_0CD@HFOFGNFP@c?3?2halo?2SOURCE?2effects?2contrails@ (0000)
0025984C 0023:
	??_C@_0CD@MIFFODIN@couldn?8t?5allocate?5contrail?5globa@ (0000)
00259870 000f:
	??_C@_0P@NFJLENP@contrail?5point?$AA@ (0000)
00259880 0009:
	??_C@_08LACPGLIF@contrail?$AA@ (0000)
0025988C 0002:
	??_C@_01PFHFFBPC@t?$AA@ (0000)
00259890 0017:
	??_C@_0BH@KJOJEDNC@definition_index?$CB?$DNNONE?$AA@ (0000)
002598A8 0013:
	??_C@_0BD@GHNECCAG@object_index?$CB?$DNNONE?$AA@ (0000)
002598C0 0070:
	??_C@_0HA@NOKFPIOB@contrail?9?$DOcontrail_point_counts?$FL@ (0000)
*/

/* ---------- headers */

#include "effects/contrails.h"

#include "bitmaps/bitmap_group.h"
#include "cseries/errors.h"
#include "effects/contrail_definitions.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "game/game.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#ifdef HALO_CONSOLE_COLLISION_CACHES
#include "physics/point_leaf_cache.h"
#endif

/* ---------- constants */

enum
{
	MAXIMUM_CONTRAIL_INSTANCES = 4,
#ifndef HALO_XBOX_CONSOLE
	/* the native builds' larger contrail point pool (halo_port_capacity.h);
	contrail_update_points lists a contrail's points in an array of this size
	without a bound check, so it must stay the size of the pool */
	MAXIMUM_CONTRAIL_POINTS = HALO_PORT_MAXIMUM_CONTRAIL_POINTS
#else
	MAXIMUM_CONTRAIL_POINTS = 1024
#endif
};

enum
{
	_contrail_active_bit = 0
};

enum
{
	_contrail_point_new_bit = 0,
	_contrail_point_transitioning_bit,
	_contrail_point_expired_bit,
	/* port: a head point on the drawn marker until the next update
	(contrail_add_provisional_points) */
	_contrail_point_provisional_bit
};

enum
{
	_contrail_state_duration_bit = 0,
	_contrail_state_duration_delta_bit,
	_contrail_state_transition_duration_bit,
	_contrail_state_transition_duration_delta_bit
};

enum
{
	_contrail_scales_point_generation_rate_bit = 0,
	_contrail_scales_point_velocity_bit,
	_contrail_scales_point_velocity_delta_bit,
	_contrail_scales_point_velocity_cone_angle_bit,
	_contrail_scales_inherited_velocity_fraction_bit,
	_contrail_scales_sequence_animation_rate_bit,
	_contrail_scales_texture_scale_u_bit,
	_contrail_scales_texture_scale_v_bit,
	_contrail_scales_texture_animation_u_bit,
	_contrail_scales_texture_animation_v_bit
};

/* ---------- macros */

#define contrail_get(index) \
	((struct contrail_datum *)datum_get(contrail_data, (index)))
#define contrail_point_get(index) \
	((struct contrail_point_datum *)datum_get(contrail_point_data, (index)))

/* ---------- structures */

/* ---------- prototypes */

static void contrail_next_frame(
	struct contrail_datum *contrail);
static short contrail_compute_new_point_count(
	int32_t contrail_index,
	real dt);
static void contrail_add_points(
	int32_t contrail_index,
	short contrail_point_count,
	boolean force);
static void contrail_update_points(
	int32_t contrail_index,
	real dt);
static void contrail_verify(
	int32_t contrail_index);
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
static void contrail_remove_provisional_points(
	int32_t contrail_index);
static void contrail_add_provisional_points(
	int32_t contrail_index);
#endif

/* ---------- globals */

#ifdef CHUPA_SHELL
#include "map_fields.h"

#define CONTRAIL_DATUM_FIELDS(F, T) \
	F(T, flags) \
	F(T, definition_index) \
	F(T, object_index) \
	F(T, attachment_index) \
	F(T, density_function_index) \
	F(T, density) \
	F(T, sequence_index) \
	F(T, frame_index) \
	F(T, texture_offset_u) \
	F(T, texture_offset_v) \
	F(T, time_until_point) \
	F(T, frame_time) \
	F(T, expired_dt) \
	F(T, contrail_point_counts) \
	F(T, first_contrail_point_indices)
HALO_MAP_CODEC(contrail, 0x314c5443, struct contrail_datum, CONTRAIL_DATUM_FIELDS)
#undef CONTRAIL_DATUM_FIELDS

#define CONTRAIL_POINT_DATUM_FIELDS(F, T) \
	F(T, flags) \
	F(T, state_index) \
	F(T, time) \
	F(T, delta) \
	F(T, density) \
	F(T, width) \
	F(T, location) \
	F(T, position) \
	F(T, velocity) \
	F(T, next_contrail_point_index)
HALO_MAP_CODEC(contrail_point, 0x31505443, struct contrail_point_datum, CONTRAIL_POINT_DATUM_FIELDS)
#undef CONTRAIL_POINT_DATUM_FIELDS

int halo_contrails_valid(const struct chupa_datum_pool *trails, const struct chupa_datum_pool *points)
{
	byte seen[MAXIMUM_CONTRAIL_POINTS] = {0};
	unsigned total = 0;
	if (points->capacity > NUMBEROF(seen)) return 0;
	for (unsigned i = 0; i < trails->end; ++i)
	{
		const struct contrail_datum *trail = (const void *)(trails->records + i*trails->stride);
		if (!trail->identifier) continue;
		if (!halo_checkpoint_tag_valid(trail->definition_index, CONTRAIL_DEFINITION_TAG)) return 0;
		const struct contrail_definition *definition = contrail_definition_get(trail->definition_index);
		for (unsigned j = 0; j < NUMBEROF(trail->first_contrail_point_indices); ++j)
		{
			int32_t id = trail->first_contrail_point_indices[j];
			int remaining = trail->contrail_point_counts[j];
			while (id != NONE)
			{
				const struct contrail_point_datum *point = chupa_datum_get(points, id);
				if (!point || remaining <= 0 || seen[(uint16_t)id]) return 0;
				if (point->state_index != NONE && !VALID_INDEX(point->state_index, definition->states.count)) return 0;
				seen[(uint16_t)id] = 1;
				++total;
				--remaining;
				id = point->next_contrail_point_index;
			}
			if (remaining) return 0;
		}
	}
	return total == points->live;
}
#endif

/* ---------- public code */

real contrail_scale_value(
	real value,
	real scale,
	uint32_t flags,
	short flag_bit)
{
	real result = scale;

	if (TEST_FLAG(flags, flag_bit))
		result *= value;

	return result;
}

real contrail_scale_random_value(
	real value,
	real lower_bound,
	real upper_bound,
	uint32_t flags,
	short flag_bit)
{
	real minimum = contrail_scale_value(
		value,
		lower_bound,
		flags,
		flag_bit);
	real range = contrail_scale_value(
		value,
		upper_bound - lower_bound,
		flags,
		flag_bit + 1);

	return real_local_random_range(0.0f, range) + minimum;
}

void contrails_initialize(
	void)
{
#ifndef HALO_XBOX_CONSOLE
	/* the native builds' larger contrail pools (halo_port_capacity.h) */
	contrail_data = game_state_owned_data_new(HALO_CONTRAILS, "contrail", HALO_PORT_MAXIMUM_CONTRAILS, 0x44);
	contrail_point_data = game_state_owned_data_new(HALO_CONTRAIL_POINTS, "contrail point", MAXIMUM_CONTRAIL_POINTS, 0x38);
#else
	contrail_data = game_state_owned_data_new(HALO_CONTRAILS, "contrail", 256, 0x44);
	contrail_point_data = game_state_owned_data_new(HALO_CONTRAIL_POINTS, "contrail point", 1024, 0x38);
#endif
	if (contrail_data && contrail_point_data)
		return;

	if (contrail_point_data)
	{
		contrail_point_data = NULL;
		error(_error_immediate, "couldn't allocate contrail globals");
		return;
	}

	if (contrail_data)
		contrail_data = NULL;

	error(_error_immediate, "couldn't allocate contrail globals");

	return;
}

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
/* the emission clock (contrails_update): reset with each map */
static int32_t last_point_game_time = NONE;
#endif

void contrails_initialize_for_new_map(
	void)
{
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	last_point_game_time = NONE;
#endif
	data_make_valid(contrail_data);
	data_make_valid(contrail_point_data);

	return;
}

void contrails_dispose_from_old_map(
	void)
{
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	last_point_game_time = NONE;
#endif
	data_make_invalid(contrail_point_data);
	data_make_invalid(contrail_data);

	return;
}

void contrails_dispose(
	void)
{
	if (contrail_point_data)
		contrail_point_data = NULL;
	if (contrail_data)
		contrail_data = NULL;

	return;
}

void contrail_delete(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
	{
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			int32_t next_contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;

			datum_delete(contrail_point_data, contrail_point_index);
			contrail_point_index = next_contrail_point_index;
		}
	}

	datum_delete(contrail_data, contrail_index);

	return;
}

void contrails_disconnect_from_structure_bsp(
	void)
{
	return;
}

void contrails_reconnect_to_structure_bsp(
	void)
{
	int32_t contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE);
		contrail_index != NONE;
		contrail_index = data_next_index(contrail_data, contrail_index))
	{
		struct contrail_datum *contrail = contrail_get(contrail_index);
		struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
		short instance_index;

		for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
		{
			int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

			while (contrail_point_index != NONE)
			{
				struct contrail_point_datum *contrail_point = contrail_point_get(contrail_point_index);

				if (contrail_point->location.cluster_index != NONE)
					scenario_location_from_point(&contrail_point->location, &contrail_point->position);

				contrail_point_index = contrail_point->next_contrail_point_index;
			}
		}
	}

	return;
}

int32_t contrail_new(
	int32_t definition_index,
	int32_t object_index,
	short attachment_index)
{
	int32_t contrail_index = NONE;

	match_assert(
		"c:\\halo\\SOURCE\\effects\\contrails.c",
		97,
		object_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\effects\\contrails.c",
		98,
		definition_index!=NONE);

	if (definition_index != NONE)
	{
		struct contrail_definition *definition = contrail_definition_get(definition_index);

		contrail_index = datum_new(contrail_data);
		if (contrail_index != NONE)
		{
			struct contrail_datum *contrail = contrail_get(contrail_index);
			struct object_datum *object = object_get(object_index);
			short instance_index;

			contrail->flags = 0;
			contrail->definition_index = definition_index;
			contrail->object_index = object_index;
			contrail->attachment_index = attachment_index;
			contrail->density_function_index = (short)(TAG_BLOCK_GET_ELEMENT(
				&object_definition_get(object->definition_index)->object.attachments,
				attachment_index,
				struct object_attachment_definition)->primary_scale_function_reference - 1);
			contrail->sequence_index = NONE;
			contrail_next_frame(contrail);
			contrail->texture_offset_u = 0.0f;
			contrail->texture_offset_v = 0.0f;

			for (instance_index = 0;
				instance_index < MAXIMUM_CONTRAIL_INSTANCES;
				instance_index++)
			{
				contrail->contrail_point_counts[instance_index] = 0;
				contrail->first_contrail_point_indices[instance_index] = NONE;
			}

			if (object_get_function_value(
				contrail->object_index,
				contrail->density_function_index,
				&contrail->density) HALO2(&& __extension__ ({ extern boolean h3_contrail_on(int32_t contrail_index, int32_t const *window); h3_contrail_on(contrail_index, definition->reserved44); })))
			{
				SET_FLAG(contrail->flags, _contrail_active_bit, TRUE);
				contrail_add_points(contrail_index, 1, TRUE);
			}
		}
	}

	return contrail_index;
}

void contrails_update(
	real dt)
{
	int32_t contrail_index;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	/* The native builds update contrails every frame, several frames per
	tick (port/linux/game/render_interpolation.c), but objects and their
	markers move only on ticks: points due on a frame that ran no tick would
	land on the last point, be skipped and be lost. Emit on the first frame
	after each tick, for all the time since the last emission. The points
	age by that same interval, not by frame time: the Xbox stepped both once
	per tick, and aging every frame made trails thinner and dimmer above
	30 fps. */
	real point_dt;
	int32_t now = game_time_get();

	/* (by whole ticks of game time, not the frames' summed time: at 144 fps
	that was 28 or 35 ms, uneven, and points with very short states, a far
	plasma turret's trail, faded unevenly from tick to tick and flickered. A
	clock that went back or jumped past a second, a new map or a revert,
	counts as one tick; at the players' double speed a tick is half as long,
	as game_frame halves the frame's time) */
	if (last_point_game_time != now)
	{
		int32_t ticks = last_point_game_time == NONE ? 1 : now - last_point_game_time;

		if (ticks <= 0 || ticks > TICKS_PER_SECOND)
			ticks = 1;
		last_point_game_time = now;
		point_dt = (real)ticks / (real)TICKS_PER_SECOND;
		if (game_players_are_double_speed())
			point_dt *= 0.5f;
	}
	else
	{
		point_dt = 0.0f;
	}
#endif

	for (contrail_index = data_next_index(contrail_data, NONE);
		contrail_index != NONE;
		contrail_index = data_next_index(contrail_data, contrail_index))
	{
		struct contrail_datum *contrail = contrail_get(contrail_index);
		struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
		real frame_dt = dt - contrail->expired_dt;
		real frames_per_second;
		real frame_period;
		real remaining_dt;
		real texture_animation_u;
		real texture_animation_v;
		short instance_index;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		boolean emitted = FALSE;
#endif

		contrail_verify(contrail_index);
		contrail->expired_dt = 0.0f;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		/* port: last frame's head points off first: what is emitted starts
		from the last real point */
		contrail_remove_provisional_points(contrail_index);
#endif

		if (contrail->object_index != NONE)
		{
			boolean active = object_get_function_value(
				contrail->object_index,
				contrail->density_function_index,
				&contrail->density); HALO2({ extern boolean h3_contrail_on(int32_t contrail_index, int32_t const *window); active = active && h3_contrail_on(contrail_index, definition->reserved44); })

			if (active != TEST_FLAG(contrail->flags, _contrail_active_bit))
			{
				real density = contrail->density;

				contrail->density = 0.0f;
				contrail_add_points(contrail_index, 1, TRUE);
				contrail->density = density;
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
				emitted = TRUE;
#endif
			}

			SET_FLAG(contrail->flags, _contrail_active_bit, active);

			if (active)
			{
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
				short new_point_count = contrail_compute_new_point_count(contrail_index, point_dt);

				contrail_add_points(
					contrail_index,
					new_point_count,
					TRUE);
				if (new_point_count)
					emitted = TRUE;
#else
				contrail_add_points(
					contrail_index,
					contrail_compute_new_point_count(contrail_index, dt),
					TRUE);
#endif
			}
		}

		remaining_dt = frame_dt;
		frames_per_second = definition->frames_per_second;
		if (TEST_FLAG(definition->scale_flags, _contrail_scales_sequence_animation_rate_bit))
			frames_per_second = frames_per_second * contrail->density;
		frame_period = 1.0f / frames_per_second;

		while (remaining_dt > 0.0f)
		{
			real time_until_next_frame = frame_period - contrail->frame_time;

			if (time_until_next_frame <= remaining_dt)
			{
				contrail_next_frame(contrail);
				remaining_dt = remaining_dt - time_until_next_frame;
			}
			else
			{
				contrail->frame_time = remaining_dt + contrail->frame_time;
				break;
			}
		}

		texture_animation_u = definition->texture_animation_u;
		if (TEST_FLAG(definition->scale_flags, _contrail_scales_texture_animation_u_bit))
			texture_animation_u = texture_animation_u * contrail->density;
		contrail->texture_offset_u = contrail->texture_offset_u - texture_animation_u * frame_dt;

		texture_animation_v = definition->texture_animation_v;
		if (TEST_FLAG(definition->scale_flags, _contrail_scales_texture_animation_v_bit))
			texture_animation_v = texture_animation_v * contrail->density;
		contrail->texture_offset_v = texture_animation_v * frame_dt + contrail->texture_offset_v;

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
		contrail_update_points(contrail_index, point_dt);
		/* port: in a frame that emitted no point (drawn between ticks, the
		object moving on from the last point), a head point on the marker as
		drawn, so the trail stays on its projectile */
		if (contrail->object_index != NONE &&
			TEST_FLAG(contrail->flags, _contrail_active_bit) &&
			!emitted)
		{
			contrail_add_provisional_points(contrail_index);
		}
#else
		contrail_update_points(contrail_index, dt);
#endif

		for (instance_index = 0;
			instance_index < MAXIMUM_CONTRAIL_INSTANCES;
			instance_index++)
		{
			match_assert(
				"c:\\halo\\SOURCE\\effects\\contrails.c",
				266,
				contrail->contrail_point_counts[instance_index]>0==contrail->first_contrail_point_indices[instance_index]!=NONE);

			if (contrail->first_contrail_point_indices[instance_index] != NONE)
				break;
		}

		contrail_verify(contrail_index);

		if (instance_index == MAXIMUM_CONTRAIL_INSTANCES &&
			contrail->object_index == NONE)
		{
			contrail_delete(contrail_index);
		}
	}

	return;
}

void contrail_owner_collision(
	int32_t contrail_index,
	unsigned char object_dying,
	real dt)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
	/* port: the last points from the last real point */
	contrail_remove_provisional_points(contrail_index);
#endif

	if (TEST_FLAG(contrail->flags, _contrail_active_bit))
	{
		short contrail_point_count = contrail_compute_new_point_count(contrail_index, dt);

		contrail_add_points(contrail_index, MAX(1, contrail_point_count), FALSE);
	}

	if (object_dying)
		contrail->object_index = NONE;

	contrail->expired_dt += dt;

	return;
}

/* ---------- private code */

static void contrail_verify(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	short instance_index;

	if (contrail->object_index != NONE)
	{
		struct object_datum *object = object_get(contrail->object_index);

		match_vassert(
			"c:\\halo\\SOURCE\\effects\\contrails.c",
			654,
			contrail->attachment_index >= 0 &&
				contrail->attachment_index < object_definition_get(
					object->definition_index)->object.attachments.count,
			csprintf(
				temporary,
				"contrail %s attachment index %d is outside the valid range.",
				tag_get_name(contrail->definition_index),
				contrail->attachment_index));
		/* port: and only an index the object holds (8; the first assert
		only logs in a release build, and the count is the map's) */
		if (VALID_INDEX(contrail->attachment_index, MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT))
		{
			match_vassert(
				"c:\\halo\\SOURCE\\effects\\contrails.c",
				655,
				object->object.attachment_indices[contrail->attachment_index] == contrail_index,
				csprintf(
					temporary,
					"contrail %s (%d) has an object that thinks it's attached to %d",
					tag_get_name(contrail->definition_index),
					contrail_index,
					object->object.attachment_indices[contrail->attachment_index]));
		}
	}

	for (instance_index = 0;
		instance_index < MAXIMUM_CONTRAIL_INSTANCES;
		instance_index++)
	{
		short contrail_point_count = 0;
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;
			contrail_point_count++;
		}

		match_vassert(
			"c:\\halo\\SOURCE\\effects\\contrails.c",
			677,
			contrail_point_count == contrail->contrail_point_counts[instance_index],
			csprintf(
				temporary,
				"contrail %s thinks it has %d points but really it has %d",
				tag_get_name(contrail->definition_index),
				contrail->contrail_point_counts[instance_index],
				contrail_point_count));
	}

	return;
}

static void contrail_update_points(
	int32_t contrail_index,
	real dt)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	int32_t contrail_point_indices[MAXIMUM_CONTRAIL_POINTS];
	short instance_index;

	for (instance_index = 0;
		instance_index < MAXIMUM_CONTRAIL_INSTANCES;
		instance_index++)
	{
		short contrail_point_count = 0;
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			struct contrail_point_datum *contrail_point = contrail_point_get(contrail_point_index);

			if (!TEST_FLAG(contrail_point->flags, _contrail_point_expired_bit))
			{
				contrail_point->time = dt * contrail_point->delta + contrail_point->time;

				while (contrail_point->delta == 0.0f || contrail_point->time > 1.0f)
				{
					if (TEST_FLAG(contrail_point->flags, _contrail_point_transitioning_bit))
					{
						struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(
							&definition->states,
							contrail_point->state_index + 1,
							struct contrail_point_state);

						contrail_point->state_index++;
						contrail_point->time = 0.0f;
						contrail_point->delta = contrail_scale_random_value(
							contrail_point->density,
							state->duration_lower_bound,
							state->duration_upper_bound,
							state->scale_flags,
							_contrail_state_duration_bit);
						if (contrail_point->delta != 0.0f)
							contrail_point->delta = 1.0f / contrail_point->delta;

						SET_FLAG(contrail_point->flags, _contrail_point_transitioning_bit, FALSE);
					}
					else if (contrail_point->state_index + 1 < definition->states.count)
					{
						struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(
							&definition->states,
							contrail_point->state_index,
							struct contrail_point_state);

						contrail_point->time = 0.0f;
						contrail_point->delta = contrail_scale_random_value(
							contrail_point->density,
							state->transition_duration_lower_bound,
							state->transition_duration_upper_bound,
							state->scale_flags,
							_contrail_state_transition_duration_bit);
						if (contrail_point->delta != 0.0f)
							contrail_point->delta = 1.0f / contrail_point->delta;

						SET_FLAG(contrail_point->flags, _contrail_point_transitioning_bit, TRUE);
					}
					else
					{
						SET_FLAG(contrail_point->flags, _contrail_point_expired_bit, TRUE);
						break;
					}
				}
			}

			if (TEST_FLAG(contrail_point->flags, _contrail_point_new_bit))
			{
				SET_FLAG(contrail_point->flags, _contrail_point_new_bit, FALSE);
			}
			else if (!TEST_FLAG(contrail_point->flags, _contrail_point_expired_bit))
			{
				struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(
					&definition->states,
					contrail_point->state_index,
					struct contrail_point_state);

				if (state->physics.index != NONE)
				{
#ifdef HALO_CONSOLE_COLLISION_CACHES
					/* port: the point names its cell (point_leaf_cache.c) */
					point_physics_update_keyed(
						POINT_LEAF_KEY(_point_leaf_contrail_point, contrail_point_index),
#else
					point_physics_update(
#endif
						0,
						point_physics_definition_get(state->physics.index),
						&contrail_point->location,
						NONE,
						&contrail_point->position,
						&contrail_point->velocity,
						NULL,
						NULL,
						NULL,
						state->width * 0.5f,
						dt);
				}
			}

			contrail_point_indices[contrail_point_count++] = contrail_point_index;
			contrail_point_index = contrail_point->next_contrail_point_index;
		}

		while (contrail_point_count > 1)
		{
			struct contrail_point_datum *contrail_point;
			struct contrail_point_datum *previous_contrail_point;

			contrail_point_count--;
			contrail_point = contrail_point_get(contrail_point_indices[contrail_point_count]);
			previous_contrail_point = contrail_point_get(
				contrail_point_indices[contrail_point_count - 1]);

			if (!TEST_FLAG(contrail_point->flags, _contrail_point_expired_bit) ||
				!TEST_FLAG(previous_contrail_point->flags, _contrail_point_expired_bit) ||
				contrail_point->next_contrail_point_index != NONE)
			{
				break;
			}

			previous_contrail_point->next_contrail_point_index = NONE;
			contrail->contrail_point_counts[instance_index]--;
			datum_delete(contrail_point_data, contrail_point_indices[contrail_point_count]);
		}

		if (contrail->contrail_point_counts[instance_index] == 1)
		{
			if (TEST_FLAG(
				contrail_point_get(
					contrail->first_contrail_point_indices[instance_index])->flags,
				_contrail_point_expired_bit))
			{
				datum_delete(
					contrail_point_data,
					contrail->first_contrail_point_indices[instance_index]);
				contrail->first_contrail_point_indices[instance_index] = NONE;
				contrail->contrail_point_counts[instance_index] = 0;
			}
		}
	}

	return;
}

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
/* port: Contrails emit on the first frame after each tick, at their markers
as drawn then (contrails_update). In the frames after, drawn between ticks
(port/linux/game/render_interpolation.c), the projectile moved on and the
trail's head stayed behind, a gap that opened and closed 30 times a second.
In those frames each trail gets a head point on its marker as drawn, a copy
of its newest point moved there, made again each frame and taken off before
anything is emitted. It draws no random numbers and is not aged; with
display.interpolation off none is made. */
static void contrail_remove_provisional_points(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_CONTRAIL_INSTANCES; instance_index++)
	{
		int32_t contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		if (contrail_point_index != NONE &&
			TEST_FLAG(contrail_point_get(contrail_point_index)->flags, _contrail_point_provisional_bit))
		{
			contrail->first_contrail_point_indices[instance_index] =
				contrail_point_get(contrail_point_index)->next_contrail_point_index;
			contrail->contrail_point_counts[instance_index]--;
			datum_delete(contrail_point_data, contrail_point_index);
		}
	}

	return;
}

static void contrail_add_provisional_points(
	int32_t contrail_index)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct object_datum *object;
	struct object_marker markers[MAXIMUM_CONTRAIL_INSTANCES];
	short marker_count;
	short marker_index;

	if (!halo_interpolation_enabled())
		return;
	object = object_get(contrail->object_index);
	marker_count = object_get_marker_by_name(
		contrail->object_index,
		TAG_BLOCK_GET_ELEMENT(
			&object_definition_get(object->definition_index)->object.attachments,
			contrail->attachment_index,
			struct object_attachment_definition)->marker_name,
		markers,
		NUMBEROF(markers));
	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		int32_t head_index = contrail->first_contrail_point_indices[marker_index];
		struct contrail_point_datum *head;
		struct contrail_point_datum *contrail_point;
		int32_t contrail_point_index;
		short identifier;

		if (head_index == NONE)
			continue;
		head = contrail_point_get(head_index);
		/* (none where the marker is on the last point) */
		if (TEST_FLAG(head->flags, _contrail_point_expired_bit) ||
			!csmemcmp(&markers[marker_index].matrix.position, &head->position, sizeof(real_point3d)))
		{
			continue;
		}
		contrail_point_index = datum_new(contrail_point_data);
		if (contrail_point_index == NONE)
			continue;
		contrail_point = contrail_point_get(contrail_point_index);
		/* (the datum's own identifier kept; the head's location too, which
		only the points' physics reads, and this point never moves) */
		identifier = contrail_point->identifier;
		*contrail_point = *head;
		contrail_point->identifier = identifier;
		SET_FLAG(contrail_point->flags, _contrail_point_new_bit, FALSE);
		SET_FLAG(contrail_point->flags, _contrail_point_provisional_bit, TRUE);
		contrail_point->position = markers[marker_index].matrix.position;
		contrail_point->next_contrail_point_index = head_index;
		contrail->contrail_point_counts[marker_index]++;
		contrail->first_contrail_point_indices[marker_index] = contrail_point_index;
	}

	return;
}
#endif

static void contrail_next_frame(
	struct contrail_datum *contrail)
{
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	struct bitmap_group *bitmap = bitmap_group_get(definition->bitmap.index);
	short sequence_index = contrail->sequence_index;

	contrail->frame_time = 0.0f;
	contrail->frame_index++;

	if (sequence_index < 0 ||
		sequence_index >= bitmap->sequences.count ||
		contrail->frame_index < 0 ||
		contrail->frame_index >= TAG_BLOCK_GET_ELEMENT(
			&bitmap->sequences,
			sequence_index,
			struct bitmap_group_sequence)->bitmap_count)
	{
		contrail->sequence_index = local_random_range(
			definition->first_sequence_index,
			definition->sequence_count + definition->first_sequence_index);
		contrail->frame_index = 0;
	}

	return;
}

static short contrail_compute_new_point_count(
	int32_t contrail_index,
	real dt)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);
	real point_generation_rate = definition->point_generation_rate;
	real time_between_points;
	short contrail_point_count = 0;

	if (TEST_FLAG(definition->scale_flags, _contrail_scales_point_generation_rate_bit))
		point_generation_rate = point_generation_rate * contrail->density;

	time_between_points = 1.0f / point_generation_rate;

	while (dt != 0.0f)
	{
		if (dt >= contrail->time_until_point)
		{
			dt = dt - contrail->time_until_point;
			contrail->time_until_point = time_between_points;
			contrail_point_count++;
		}
		else
		{
			contrail->time_until_point = contrail->time_until_point - dt;
			break;
		}
	}

	return contrail_point_count;
}

static void contrail_add_points(
	int32_t contrail_index,
	short contrail_point_count,
	boolean force)
{
	struct contrail_datum *contrail = contrail_get(contrail_index);
	struct contrail_definition *definition = contrail_definition_get(contrail->definition_index);

	if (contrail_point_count != 0)
	{
		struct object_datum *object = object_get(contrail->object_index);
		struct object_marker markers[MAXIMUM_CONTRAIL_INSTANCES];
		short marker_count = object_get_marker_by_name(
			contrail->object_index,
			TAG_BLOCK_GET_ELEMENT(
				&object_definition_get(object->definition_index)->object.attachments,
				contrail->attachment_index,
				struct object_attachment_definition)->marker_name,
			markers,
			NUMBEROF(markers));

		if (marker_count > 0)
		{
			real point_velocity = contrail_scale_random_value(
				contrail->density,
				definition->point_velocity_lower_bound,
				definition->point_velocity_upper_bound,
				definition->scale_flags,
				_contrail_scales_point_velocity_bit);
			real point_velocity_cone_angle = contrail_scale_value(
				contrail->density,
				definition->point_velocity_cone_angle,
				definition->scale_flags,
				_contrail_scales_point_velocity_cone_angle_bit);
			real point_inherited_velocity_fraction = contrail_scale_value(
				contrail->density,
				definition->point_inherited_velocity_fraction,
				definition->scale_flags,
				_contrail_scales_inherited_velocity_fraction_bit);
			short marker_index;

			for (marker_index = 0; marker_index < marker_count; marker_index++)
			{
				struct object_marker *marker = &markers[marker_index];
				struct contrail_point_datum *previous_contrail_point;
				short new_contrail_point_count;
				short contrail_point_index;

				if (contrail->first_contrail_point_indices[marker_index] != NONE)
				{
					previous_contrail_point = contrail_point_get(
						contrail->first_contrail_point_indices[marker_index]);
					new_contrail_point_count = contrail_point_count;
				}
				else
				{
					previous_contrail_point = NULL;
					new_contrail_point_count = 1;
				}

				if (previous_contrail_point &&
					!csmemcmp(
						&marker->matrix.position,
						&previous_contrail_point->position,
						sizeof(real_point3d)) &&
					!force)
				{
					continue;
				}

				for (contrail_point_index = 1;
					contrail_point_index <= new_contrail_point_count;
					contrail_point_index++)
				{
					int32_t new_contrail_point_index = datum_new(contrail_point_data);

					if (new_contrail_point_index != NONE)
					{
						struct contrail_point_datum *contrail_point =
							contrail_point_get(new_contrail_point_index);
						real_vector3d direction;
						real_vector3d object_velocity;

						contrail_point->time = 0.0f;
						contrail_point->delta = 0.0f;
						contrail_point->flags = FLAG(_contrail_point_new_bit) |
							FLAG(_contrail_point_transitioning_bit);
						contrail_point->state_index = NONE;
						contrail_point->density = contrail->density;
						local_random_vector_in_cone3d(
							&marker->matrix.forward,
							0.0f,
							point_velocity_cone_angle,
							&direction);
						contrail_point->position = marker->matrix.position;
						scenario_location_from_point(
							&contrail_point->location,
							&contrail_point->position);
						object_get_velocities(contrail->object_index, &object_velocity, NULL);
						contrail_point->velocity.i = point_inherited_velocity_fraction *
							object_velocity.i + direction.i * point_velocity;
						contrail_point->velocity.j = point_inherited_velocity_fraction *
							object_velocity.j + direction.j * point_velocity;
						contrail_point->velocity.k = point_inherited_velocity_fraction *
							object_velocity.k + direction.k * point_velocity;

						if (contrail_point_index < new_contrail_point_count)
						{
							real t = (real)contrail_point_index / new_contrail_point_count;
							real one_minus_t = 1.0f - t;
							real_point3d interpolated_position;

							match_assert_valid_real(
								"c:\\halo\\SOURCE\\effects\\contrails.c",
								471,
								t);

							contrail_point->density = one_minus_t * previous_contrail_point->density +
								t * contrail_point->density;

							interpolated_position.x = one_minus_t * previous_contrail_point->position.x +
								t * contrail_point->position.x;
							interpolated_position.y = one_minus_t * previous_contrail_point->position.y +
								t * contrail_point->position.y;
							interpolated_position.z = one_minus_t * previous_contrail_point->position.z +
								t * contrail_point->position.z;
							scenario_location_from_line(
								&contrail_point->location,
								&contrail_point->location,
								&contrail_point->position,
								&interpolated_position);
							contrail_point->position = interpolated_position;

							contrail_point->velocity.i = one_minus_t * previous_contrail_point->velocity.i +
								t * contrail_point->velocity.i;
							contrail_point->velocity.j = one_minus_t * previous_contrail_point->velocity.j +
								t * contrail_point->velocity.j;
							contrail_point->velocity.k = one_minus_t * previous_contrail_point->velocity.k +
								t * contrail_point->velocity.k;
						}

						contrail_point->next_contrail_point_index =
							contrail->first_contrail_point_indices[marker_index];
						contrail->contrail_point_counts[marker_index]++;
						contrail->first_contrail_point_indices[marker_index] = new_contrail_point_index;
					}
				}
			}
		}
	}

	return;
}

#endif /* CHUPA_BLOOD_HALO_EFFECTS_CONTRAILS */
