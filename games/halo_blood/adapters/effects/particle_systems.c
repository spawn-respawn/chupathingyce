/* Blood adapter for effects/particle_systems.c. State-machine transitions,
 * interpolation, spawn counts, creation math, validation predicates and
 * render-weight policy live in games/halo_blood/effects/particle_systems.blood;
 * this translation unit keeps datum pools, tag/object/marker queries, random
 * seed addresses, point-physics calls, scenario locations and sprite
 * submission with the exact C symbols. */
#include "cseries/cseries.h"
#include "effects/particle_systems.h"
#include "mcc_particles.h"
#include "effects/particle_system_definitions.h"

#include "bitmaps/bitmap_group.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "render/render.h"
#include "render/render_sprite.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "../../effects/particle_systems_abi.h"

/* ---------- constants */

enum
{
#ifndef HALO_XBOX_CONSOLE
	MAXIMUM_PARTICLE_SYSTEMS = HALO_PORT_MAXIMUM_PARTICLE_SYSTEMS,
	PARTICLE_SYSTEM_DATUM_SIZE = 0x158,
	MAXIMUM_SYSTEM_PARTICLES = HALO_PORT_MAXIMUM_SYSTEM_PARTICLES,
#else
	MAXIMUM_PARTICLE_SYSTEMS = 64,
	PARTICLE_SYSTEM_DATUM_SIZE = 0x158,
	MAXIMUM_SYSTEM_PARTICLES = 512,
#endif
	SYSTEM_PARTICLE_DATUM_SIZE = 0x80,
};

/* ---------- macros */

#define particle_system_get(system_index) \
	((struct particle_system_datum *)datum_get(particle_systems, (system_index)))
#define ps_particle_get(particle_index) \
	((struct ps_particle_datum *)datum_get(system_particles, (particle_index)))

/* ---------- structures */

typedef void (*particle_system_update_proc)(
	struct particle_system_datum *system,
	real delta_time);

typedef void (*particle_system_particle_creation_proc)(
	struct particle_system_datum const *system,
	short type_index,
	struct ps_particle_datum *particle,
	struct object_marker const *marker);

/* ---------- prototypes */

static void particle_system_delete(int32_t system_index);
static boolean particle_system_initialize(int32_t system_index);
static void particle_system_update_default(
	struct particle_system_datum *system, real delta_time);
static void particle_system_update_explosion(
	struct particle_system_datum *system, real delta_time);
static void particle_system_update(real delta_time, int32_t system_index);
static void particle_system_render(int32_t system_index);
static void particle_system_new_particles(
	struct particle_system_datum *system, short type_index, real delta_time);
static void particle_system_update_particle_default(
	struct particle_system_datum const *system, short type_index,
	real delta_time, struct ps_particle_datum *particle);

/* ---------- globals */

static particle_system_update_proc const system_update_functions[] =
{
	particle_system_update_default,
	particle_system_update_explosion,
};

real const ground_error = 0.05f;
static real const seconds_per_tick = 1.0f/TICKS_PER_SECOND;
struct data_array *particle_systems;
struct data_array *system_particles;

/* ---------- ABI conversion helpers ---------- */

static void chupa_ps_color_to_abi(
	real_argb_color const *source,
	struct chupa_halo_particle_system_argb_color *destination)
{
	destination->alpha = source->alpha;
	destination->red = source->red;
	destination->green = source->green;
	destination->blue = source->blue;
}

static void chupa_ps_color_from_abi(
	struct chupa_halo_particle_system_argb_color const *source,
	real_argb_color *destination)
{
	destination->alpha = source->alpha;
	destination->red = source->red;
	destination->green = source->green;
	destination->blue = source->blue;
}

static void chupa_ps_vector_to_abi(
	real_vector3d const *source,
	struct chupa_halo_camera_vector3 *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void chupa_ps_vector_from_abi(
	struct chupa_halo_camera_vector3 const *source,
	real_vector3d *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void chupa_ps_particle_to_abi(
	struct ps_particle_datum const *source,
	struct chupa_halo_particle_system_particle *destination)
{
	csmemset(destination, 0, sizeof(*destination));
	destination->states_moving_forward = source->states_moving_forward;
	destination->valid = source->valid;
	destination->next_particle_index = source->next_particle_index;
	destination->state_index = source->state_index;
	destination->transition_state_index = source->transition_state_index;
	destination->time_left_in_state = source->time_left_in_state;
	destination->state_length = source->state_length;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	chupa_ps_vector_to_abi(&source->velocity, &destination->velocity);
	chupa_ps_vector_to_abi(&source->axis, &destination->axis);
	destination->rotation = source->rotation;
	destination->sprite_index = source->sprite_index;
	destination->randomized_variables.scale =
		source->randomized_variables.scale;
	destination->randomized_variables.animation_rate =
		source->randomized_variables.animation_rate;
	destination->randomized_variables.rotation_rate =
		source->randomized_variables.rotation_rate;
	chupa_ps_color_to_abi(&source->randomized_variables.color,
		&destination->randomized_variables.color);
	destination->transition_randomized_variables.scale =
		source->transition_randomized_variables.scale;
	destination->transition_randomized_variables.animation_rate =
		source->transition_randomized_variables.animation_rate;
	destination->transition_randomized_variables.rotation_rate =
		source->transition_randomized_variables.rotation_rate;
	chupa_ps_color_to_abi(&source->transition_randomized_variables.color,
		&destination->transition_randomized_variables.color);
}

static void chupa_ps_particle_from_abi(
	struct chupa_halo_particle_system_particle const *source,
	struct ps_particle_datum *destination)
{
	short identifier = destination->header.identifier;
	struct location location = destination->location;

	destination->states_moving_forward = source->states_moving_forward;
	destination->valid = source->valid;
	destination->next_particle_index = source->next_particle_index;
	destination->state_index = source->state_index;
	destination->transition_state_index = source->transition_state_index;
	destination->time_left_in_state = source->time_left_in_state;
	destination->state_length = source->state_length;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	chupa_ps_vector_from_abi(&source->velocity, &destination->velocity);
	chupa_ps_vector_from_abi(&source->axis, &destination->axis);
	destination->rotation = source->rotation;
	destination->sprite_index = source->sprite_index;
	destination->randomized_variables.scale =
		source->randomized_variables.scale;
	destination->randomized_variables.animation_rate =
		source->randomized_variables.animation_rate;
	destination->randomized_variables.rotation_rate =
		source->randomized_variables.rotation_rate;
	chupa_ps_color_from_abi(&source->randomized_variables.color,
		&destination->randomized_variables.color);
	destination->transition_randomized_variables.scale =
		source->transition_randomized_variables.scale;
	destination->transition_randomized_variables.animation_rate =
		source->transition_randomized_variables.animation_rate;
	destination->transition_randomized_variables.rotation_rate =
		source->transition_randomized_variables.rotation_rate;
	chupa_ps_color_from_abi(&source->transition_randomized_variables.color,
		&destination->transition_randomized_variables.color);
	destination->header.identifier = identifier;
	destination->location = location;
}

static void chupa_ps_shader_policy(
	struct shader_effect_definition const *shader, boolean present,
	struct chupa_halo_particle_system_shader_policy *destination)
{
	csmemset(destination, 0, sizeof(*destination));
	destination->present = present ? 1 : 0;
	destination->framebuffer_blend_function =
		shader->framebuffer_blend_function;
	destination->primary_map_flags = shader->primary_map_flags;
}

static struct particle_system_type_state const *chupa_ps_type_state_base(
	struct tag_block const *block, size_t *length)
{
	if (block->count <= 0)
	{
		*length = 0;
		return NULL;
	}
	*length = (size_t)block->count;
	return (struct particle_system_type_state const *)TAG_BLOCK_GET_ELEMENT(
		block, 0, struct particle_system_type_state);
}

static struct particle_system_type_particle_state const *chupa_ps_particle_state_base(
	struct tag_block const *block, size_t *length)
{
	if (block->count <= 0)
	{
		*length = 0;
		return NULL;
	}
	*length = (size_t)block->count;
	return (struct particle_system_type_particle_state const *)TAG_BLOCK_GET_ELEMENT(
		block, 0, struct particle_system_type_particle_state);
}

/* ABI layout guards: C records and Blood ABI records share exact layouts. */
typedef char chupa_ps_type_runtime_size_assert[
	sizeof(struct chupa_halo_particle_system_type_runtime) ==
	sizeof(struct particle_type) ? 1 : -1];
typedef char chupa_ps_type_state_size_assert[
	sizeof(struct chupa_halo_particle_system_type_state) ==
	sizeof(struct particle_system_type_state) ? 1 : -1];
typedef char chupa_ps_particle_state_size_assert[
	sizeof(struct chupa_halo_particle_system_type_particle_state) ==
	sizeof(struct particle_system_type_particle_state) ? 1 : -1];
typedef char chupa_ps_type_size_assert[
	sizeof(struct chupa_halo_particle_system_type) ==
	sizeof(struct particle_system_type) ? 1 : -1];

/* ---------- public code ---------- */

#ifdef CHUPA_SHELL
#include "map_fields.h"

#define PS_TYPE(F, T, I) \
	F(T, types[I].state_index) F(T, types[I].transition_state_index) F(T, types[I].time_left_in_state) \
	F(T, types[I].state_length) F(T, types[I].variables) F(T, types[I].fractional_particle_count) \
	F(T, types[I].states_moving_forward) F(T, types[I].particle_count) F(T, types[I].first_particle_index)
#define PARTICLE_SYSTEM_FIELDS(F, T) \
	F(T, flags) F(T, definition_index) F(T, object_index) \
	F(T, attachment_index) F(T, function_index) F(T, scale) \
	F(T, location) F(T, position) F(T, velocity) \
	F(T, color) F(T, lighting) F(T, physics_state.explosion.grounded) \
	PS_TYPE(F, T, 0) PS_TYPE(F, T, 1) PS_TYPE(F, T, 2) PS_TYPE(F, T, 3)
HALO_MAP_CODEC(particle_system, 0x31595350, struct particle_system_datum, PARTICLE_SYSTEM_FIELDS)
#undef PARTICLE_SYSTEM_FIELDS
#undef PS_TYPE

#define PS_PARTICLE_FIELDS(F, T) \
	F(T, states_moving_forward) F(T, valid) F(T, next_particle_index) \
	F(T, state_index) F(T, transition_state_index) F(T, time_left_in_state) \
	F(T, state_length) F(T, location) F(T, position) \
	F(T, velocity) F(T, axis) F(T, rotation) \
	F(T, sprite_index) F(T, randomized_variables) F(T, transition_randomized_variables)
HALO_MAP_CODEC(ps_particle, 0x31505350, struct ps_particle_datum, PS_PARTICLE_FIELDS)
#undef PS_PARTICLE_FIELDS

static int system_state_valid(short current, short next, int count)
{
	return chupa_blood_halo_particle_system_state_indices_valid(
		(int16_t)current, (int16_t)next, (int32_t)count) ? 1 : 0;
}

int halo_systems_valid(const struct chupa_datum_pool *systems, const struct chupa_datum_pool *particles)
{
	byte seen[MAXIMUM_SYSTEM_PARTICLES] = {0};
	unsigned total = 0;
	if (particles->capacity > NUMBEROF(seen)) return 0;
	for (unsigned i = 0; i < systems->end; ++i)
	{
		const struct particle_system_datum *system = (const void *)(systems->records + i*systems->stride);
		if (!system->header.identifier) continue;
		if (!halo_checkpoint_tag_valid(system->definition_index, PARTICLE_SYSTEM_DEFINITION_TAG)) return 0;
		struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
		if (!chupa_blood_halo_particle_system_validation_definition_types_valid(definition->types.count)) return 0;
		for (int j = 0; j < definition->types.count; ++j)
		{
			const struct particle_type *type = &system->types[j];
			const struct particle_system_type *def = TAG_BLOCK_GET_ELEMENT(&definition->types, j, struct particle_system_type);
			if (!def->type_states.count && !type->particle_count) continue;
			if (!system_state_valid(type->state_index, type->transition_state_index, def->type_states.count)) return 0;
			int remaining = type->particle_count;
			int32_t id = type->first_particle_index;
			while (id != NONE)
			{
				const struct ps_particle_datum *p = chupa_datum_get(particles, id);
				if (!p || remaining <= 0 || seen[(uint16_t)id] ||
					!system_state_valid(p->state_index, p->transition_state_index, def->particle_states.count)) return 0;
				seen[(uint16_t)id] = 1;
				++total;
				--remaining;
				id = p->next_particle_index;
			}
			if (remaining) return 0;
		}
	}
	return total == particles->live;
}
#endif

void particle_systems_initialize(
	void)
{
	particle_systems = game_state_owned_data_new(HALO_PARTICLE_SYSTEMS, "particle systems", MAXIMUM_PARTICLE_SYSTEMS, PARTICLE_SYSTEM_DATUM_SIZE);
	system_particles = game_state_owned_data_new(HALO_SYSTEM_PARTICLES, "particle system particles", MAXIMUM_SYSTEM_PARTICLES, SYSTEM_PARTICLE_DATUM_SIZE);

	return;
}

void particle_systems_initialize_for_new_map(
	void)
{
	uint32_t actions = chupa_blood_halo_particle_systems_initialize_for_new_map();
	if (actions & PARTICLE_SYSTEMS_LIFECYCLE_MAKE_SYSTEMS_VALID)
		data_make_valid(particle_systems);
	if (actions & PARTICLE_SYSTEMS_LIFECYCLE_MAKE_PARTICLES_VALID)
		data_make_valid(system_particles);

	return;
}

void particle_system_orphan(
	int32_t system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);

	system->flags = chupa_blood_halo_particle_system_orphan_flags(system->flags);
	system->object_index = NONE;

	return;
}

void particle_systems_dispose_from_old_map(
	void)
{
	uint32_t actions = chupa_blood_halo_particle_systems_dispose_from_old_map(
		particle_systems != NULL,
		particle_systems && particle_systems->valid);

	if (actions & PARTICLE_SYSTEMS_LIFECYCLE_INVALIDATE_SYSTEMS &&
		actions & PARTICLE_SYSTEMS_LIFECYCLE_INVALIDATE_PARTICLES)
	{
		int32_t system_index;

		for (system_index = data_next_index(particle_systems, NONE);
			system_index != NONE;
			system_index = data_next_index(particle_systems, system_index))
		{
			particle_system_delete(system_index);
		}

		data_make_invalid(particle_systems);
		data_make_invalid(system_particles);
	}

	return;
}

void particle_systems_dispose(
	void)
{
	uint32_t mask = chupa_blood_halo_particle_systems_dispose(
		particle_systems != NULL,
		system_particles != NULL);

	if (mask & PARTICLE_SYSTEMS_LIFECYCLE_CLEAR_SYSTEMS)
		particle_systems = NULL;
	if (mask & PARTICLE_SYSTEMS_LIFECYCLE_CLEAR_PARTICLES)
		system_particles = NULL;

	return;
}

void particle_systems_disconnect_from_structure_bsp(
	void)
{
	chupa_blood_halo_particle_systems_disconnect_from_structure_bsp();
	return;
}

void particle_systems_reconnect_to_structure_bsp(
	void)
{
	int32_t system_index;

	for (system_index = data_next_index(particle_systems, NONE);
		system_index != NONE;
		system_index = data_next_index(particle_systems, system_index))
	{
		struct particle_system_datum *system = particle_system_get(system_index);
		struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
		int32_t type_index;
		int32_t type_count = chupa_blood_halo_particle_system_effective_type_count(
			definition->types.count);

		if (system->object_index != NONE)
		{
			object_get_location(system->object_index, &system->location);
		}
		else
		{
			scenario_location_from_point(&system->location, &system->position);

			if (chupa_blood_halo_particle_system_reconnect_should_delete_location(
				system->location.cluster_index))
			{
				particle_system_delete(system_index);
				continue;
			}
		}

		for (type_index = 0; type_index < type_count; type_index++)
		{
			int32_t *particle_index_reference = &system->types[type_index].first_particle_index;

			while (*particle_index_reference != NONE)
			{
				struct ps_particle_datum *particle = ps_particle_get(*particle_index_reference);

				scenario_location_from_point(&particle->location, &particle->position);

				if (chupa_blood_halo_particle_system_reconnect_should_delete_location(
					particle->location.cluster_index))
				{
					datum_delete(system_particles, *particle_index_reference);
					*particle_index_reference = particle->next_particle_index;
				}
				else
				{
					particle_index_reference = &particle->next_particle_index;
				}
			}
		}
	}

	return;
}

int32_t particle_system_new_unattached(
	int32_t definition_index,
	real_point3d const *position,
	real_vector3d const *velocity,
	real_argb_color const *color,
	real scale)
{
	int32_t system_index = datum_new(particle_systems);

	if (system_index != NONE)
	{
		struct particle_system_datum *system = particle_system_get(system_index);
		real_rgb_color diffuse;

		system->definition_index = definition_index;
		system->object_index = NONE;
		system->position = *position;
		system->velocity = *velocity;
		system->color = *color;
		system->scale = scale;
		system->flags = chupa_blood_halo_particle_system_apply_active_flag(
			system->flags, true);

		light_particle(&system->position, &system->lighting, &diffuse, FALSE);

		if (!particle_system_initialize(system_index))
		{
			datum_delete(particle_systems, system_index);
			return NONE;
		}
	}

	return system_index;
}

int32_t particle_system_new_attached(
	int32_t definition_index,
	int32_t object_index,
	short attachment_index)
{
	int32_t system_index = datum_new(particle_systems);

	if (system_index != NONE)
	{
		struct particle_system_datum *system = particle_system_get(system_index);
		struct object_datum *object = object_get(object_index);
		struct object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(
			&object_definition_get(object->definition_index)->object.attachments,
			attachment_index,
			struct object_attachment_definition);
		struct object_marker marker;
		short change_color_reference = attachment->change_color_reference;
		struct chupa_halo_particle_system_argb_color outgoing;
		struct chupa_halo_particle_system_argb_color white;
		struct chupa_halo_particle_system_argb_color color;
		struct chupa_halo_camera_vector3 velocity_abi;
		struct chupa_halo_camera_vector3 scaled_velocity;

		system->definition_index = definition_index;
		system->object_index = object_index;
		system->attachment_index = attachment_index;
		system->function_index = chupa_blood_halo_particle_system_attach_function_index(
			attachment->primary_scale_function_reference);

		if (chupa_blood_halo_particle_system_attach_change_color_error(
			change_color_reference))
		{
			static boolean bad_change_color_reported = FALSE;

			if (!bad_change_color_reported)
			{
				bad_change_color_reported = TRUE;
				error(
					_error_silent,
					"particle system %s is attached with change color %d (of %d)",
					tag_get_name(definition_index),
					change_color_reference,
					NUMBER_OF_OBJECT_CHANGE_COLORS);
			}
		}

		csmemset(&outgoing, 0, sizeof(outgoing));
		if (chupa_blood_halo_particle_system_attach_change_color_valid(
			change_color_reference))
		{
			outgoing.red = object->object.outgoing_change_colors[change_color_reference].red;
			outgoing.green = object->object.outgoing_change_colors[change_color_reference].green;
			outgoing.blue = object->object.outgoing_change_colors[change_color_reference].blue;
			outgoing.alpha = 1.0f;
		}
		chupa_ps_color_to_abi(global_real_argb_white, &white);
		chupa_blood_halo_particle_system_attach_color(
			change_color_reference, &outgoing, 1, &white, 1, &color, 1);
		chupa_ps_color_from_abi(&color, &system->color);

		object_get_marker_by_name(object_index, attachment->marker_name, &marker, 1);
		system->position = marker.matrix.position;
		object_get_velocities(object_index, &system->velocity, NULL);
		chupa_ps_vector_to_abi(&system->velocity, &velocity_abi);
		chupa_blood_halo_particle_system_scale_velocity_ticks(
			&velocity_abi, 1, &scaled_velocity, 1);
		chupa_ps_vector_from_abi(&scaled_velocity, &system->velocity);

		system->lighting = *global_real_rgb_white;
		system->flags = chupa_blood_halo_particle_system_apply_active_flag(
			system->flags,
			object_get_function_value(object_index, system->function_index,
				&system->scale) != FALSE);

		if (!particle_system_initialize(system_index))
		{
			datum_delete(particle_systems, system_index);
			system_index = NONE;
		}

	}

	return system_index;
}

/* ---------- private code */

static void particle_system_delete(
	int32_t system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	int32_t type_count = chupa_blood_halo_particle_system_effective_type_count(
		definition->types.count);
	int32_t type_index;

	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct particle_type *type = &system->types[type_index];
		int32_t particle_index = type->first_particle_index;

		while (particle_index != NONE)
		{
			int32_t next_particle_index = ps_particle_get(particle_index)->next_particle_index;

			datum_delete(system_particles, particle_index);
			particle_index = next_particle_index;
		}
	}

	datum_delete(particle_systems, system_index);

	return;
}

static boolean particle_system_initialize(
	int32_t system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	boolean success = TRUE;
	int32_t effective_count;
	short type_index;

	scenario_location_from_point(&system->location, &system->position);
	SET_FLAG(system->flags, _particle_system_initializing_bit, TRUE);

	effective_count = chupa_blood_halo_particle_system_effective_type_count(
		definition->types.count);
	if (definition->types.count > MAXIMUM_PARTICLE_SYSTEM_TYPES_PER_SYSTEM)
	{
		error(
			_error_silent,
			"particle system %s has %d types (only %d are used)",
			tag_get_name(system->definition_index),
			definition->types.count,
			MAXIMUM_PARTICLE_SYSTEM_TYPES_PER_SYSTEM);
		definition->types.count = (short)effective_count;
	}

	for (type_index = 0; type_index < definition->types.count; type_index++)
	{
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(
			&definition->types,
			type_index,
			struct particle_system_type);
		struct particle_type *type = &system->types[type_index];
		struct particle_system_type_state const *states;
		size_t state_count;
		uint32_t *seed_address;
		uint32_t seed_state;
		boolean ok;

		states = chupa_ps_type_state_base(&type_definition->type_states,
			&state_count);
		seed_address = get_global_local_random_seed_address();
		seed_state = *seed_address;
		ok = chupa_blood_halo_particle_system_type_initialize(
			(struct chupa_halo_particle_system_type_runtime *)type, 1,
			(struct chupa_halo_particle_system_type_state const *)states,
			state_count, type_definition->type_states.count,
			&seed_state, 1) ? TRUE : FALSE;
		*seed_address = seed_state;
		if (!ok)
			success = FALSE;
	}

	if (success)
	{
		particle_system_update(0.001f, system_index);
	}

	return success;
}

static void particle_system_update_default(
	struct particle_system_datum *system,
	real delta_time)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);

	if (chupa_blood_halo_particle_system_should_update_point_physics(
		system->object_index,
		definition->system_update_point_physics.index))
	{
		point_physics_update(
			0,
			point_physics_definition_get(definition->system_update_point_physics.index),
			&system->location,
			NONE,
			&system->position,
			&system->velocity,
			NULL,
			NULL,
			NULL,
			1.0f,
			delta_time);
	}

	return;
}

static void particle_system_update_explosion(
	struct particle_system_datum *system,
	real delta_time)
{
	particle_system_definition_get(system->definition_index);
	particle_system_update_default(system, delta_time);

	return;
}

static void particle_system_new_particles(
	struct particle_system_datum *system,
	short type_index,
	real delta_time)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_type *type = &system->types[type_index];
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(
		&definition->types,
		type_index,
		struct particle_system_type);
	boolean initializing = TEST_FLAG(system->flags, _particle_system_initializing_bit);
	struct particle_system_type_state *state_definition = initializing ? NULL : TAG_BLOCK_GET_ELEMENT(
		&type_definition->type_states,
		type->state_index,
		struct particle_system_type_state);
	struct object_marker markers[8];
	short marker_count;
	struct chupa_halo_particle_system_target_count target;
	real min_count_time;

	chupa_blood_halo_particle_system_new_particles_target_count(
		initializing ? true : false,
		type_definition->flags,
		type_definition->initial_particle_count,
		type->variables.particle_creation_rate,
		type->particle_count,
		type->fractional_particle_count,
		system->scale,
		delta_time,
		&target, 1);
	if (!initializing)
		type->fractional_particle_count = target.fractional_particle_count;

	if (type->particle_count < target.target_particle_count)
	{
		if (system->object_index != NONE)
		{
			struct object_datum *object = object_get(system->object_index);

			marker_count = object_get_marker_by_name(
				system->object_index,
				TAG_BLOCK_GET_ELEMENT(
					&object_definition_get(object->definition_index)->object.attachments,
					system->attachment_index,
					struct object_attachment_definition)->marker_name,
				markers,
				NUMBEROF(markers));
			marker_count = mcc_particle_system_markers(system->object_index,
				system->attachment_index, type_definition->flags, markers, NUMBEROF(markers), marker_count);
			object_get_location(system->object_index, &system->location);
		}
		else
		{
			marker_count = 1;
			markers[0].matrix.position = system->position;
			markers[0].matrix.forward = *global_zero_vector3d;
		}

		if (system->location.cluster_index != NONE)
		{
			short particles_created = 0;

			while (type->particle_count < target.target_particle_count)
			{
				int32_t particle_index;

				if (!marker_count || particles_created >= 128)
					break;

				particle_index = datum_new(system_particles);

				if (particle_index == NONE)
					break;

				{
					struct ps_particle_datum *particle = ps_particle_get(particle_index);
					short raw_creation_function_index = initializing
						? type_definition->initial_particle_creation_physics
						: state_definition->particle_creation_physics;
					short creation_function_index = raw_creation_function_index;
					struct chupa_halo_particle_system_particle particle_abi;
					struct chupa_halo_particle_system_spawn_begin spawn;
					struct chupa_halo_camera_point3 marker_position;
					struct chupa_halo_camera_vector3 marker_forward;
					struct chupa_halo_camera_vector3 system_velocity;
					struct chupa_halo_camera_vector3 random_direction_abi;
					uint32_t *seed_address;
					uint32_t seed_state;
					short marker_index;

					chupa_ps_particle_to_abi(particle, &particle_abi);
					seed_address = get_global_local_random_seed_address();
					seed_state = *seed_address;
					chupa_blood_halo_particle_system_particle_spawn_begin(
						&particle_abi, 1, &seed_state, 1, marker_count,
						raw_creation_function_index, &spawn, 1);
					*seed_address = seed_state;
					creation_function_index =
						spawn.creation_function_index;
					if (creation_function_index != raw_creation_function_index)
					{
						error(
							_error_silent,
							"particle system %s has particle creation physics %d (default used)",
							tag_get_name(system->definition_index),
							raw_creation_function_index);
						if (initializing)
							type_definition->initial_particle_creation_physics = creation_function_index;
						else
							state_definition->particle_creation_physics = creation_function_index;
					}

					marker_index = spawn.marker_index;
					{
						struct object_marker *marker = &markers[marker_index];
						marker_position.x = marker->matrix.position.x;
						marker_position.y = marker->matrix.position.y;
						marker_position.z = marker->matrix.position.z;
						chupa_ps_vector_to_abi(&marker->matrix.forward,
							&marker_forward);
						chupa_ps_vector_to_abi(&system->velocity,
							&system_velocity);

						if (creation_function_index == 0)
						{
							chupa_blood_halo_particle_system_new_particle_default(
								&particle_abi, 1, &marker_position, 1,
								&system_velocity, 1);
						}
						else if (creation_function_index == 1)
						{
							real xy_spread = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_explosion_type_definition_physics_constant_xy_spread,
								struct particle_system_physics_constant)->k;
							real z_spread = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_explosion_type_definition_physics_constant_z_spread,
								struct particle_system_physics_constant)->k;
							real intensity = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_explosion_type_definition_physics_constant_intensity,
								struct particle_system_physics_constant)->k;
							real_vector3d direction;

							local_random_direction3d(&direction);
							chupa_ps_vector_to_abi(&direction,
								&random_direction_abi);
							chupa_blood_halo_particle_system_new_particle_explosion(
								&particle_abi, 1, &marker_position, 1,
								&system_velocity, 1,
								system->physics_state.explosion.grounded != FALSE,
								xy_spread, z_spread, intensity,
								&random_direction_abi, 1);
						}
						else
						{
							real velocity = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_jet_type_definition_physics_constant_velocity,
								struct particle_system_physics_constant)->k;
							real spread_fraction = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_jet_type_definition_physics_constant_spread_fraction,
								struct particle_system_physics_constant)->k;
							real rotates_up = TAG_BLOCK_GET_ELEMENT(
								&type_definition->physics_constants,
								_jet_type_definition_physics_constant_rotates_up,
								struct particle_system_physics_constant)->k;
							real_vector3d spread;

							local_random_direction3d(&spread);
							chupa_ps_vector_to_abi(&spread,
								&random_direction_abi);
							chupa_blood_halo_particle_system_new_particle_jet(
								&particle_abi, 1, &marker_position, 1,
								&marker_forward, 1, &system_velocity, 1,
								velocity, spread_fraction,
								rotates_up != 0.0f,
								&random_direction_abi, 1);
						}
					}

					chupa_ps_particle_from_abi(&particle_abi, particle);
					scenario_location_from_point(&particle->location, &particle->position);

					if (particle->location.cluster_index != NONE)
					{
						type->particle_count++;
						particle->next_particle_index = type->first_particle_index;
						type->first_particle_index = particle_index;
					}
					else
					{
						datum_delete(system_particles, particle_index);
					}
				}

				particles_created++;
			}
		}
	}

	min_count_time =
		chupa_blood_halo_particle_system_new_particles_minimum_count_time_scale(
			type->particle_count,
			type->variables.minimum_particle_count,
			type->time_left_in_state,
			delta_time,
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
			true
#else
			false
#endif
			);
	type->time_left_in_state = min_count_time;

	return;
}

void particle_systems_update(
	real delta_time)
{
	int32_t system_index;

	match_assert(
		"c:\\halo\\SOURCE\\effects\\particle_systems.c",
		0x232,
		particle_systems && particle_systems->valid);

	for (system_index = data_next_index(particle_systems, NONE);
		system_index != NONE;
		system_index = data_next_index(particle_systems, system_index))
	{
		particle_system_update(delta_time, system_index);
	}

	return;
}

static void particle_system_update_particle_default(
	struct particle_system_datum const *system,
	short type_index,
	real delta_time,
	struct ps_particle_datum *particle)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(
		&definition->types,
		type_index,
		struct particle_system_type);
	struct particle_type const *type = &system->types[type_index];
	struct particle_system_type_particle_state *state_definition = TAG_BLOCK_GET_ELEMENT(
		&type_definition->particle_states,
		particle->state_index,
		struct particle_system_type_particle_state);
	struct particle_system_type_particle_state *transition_state_definition = NULL;
	boolean has_transition = particle->transition_state_index != NONE;
	struct point_physics_definition *physics;
	struct point_physics_definition interpolated_physics;
	uint32_t collision_flags;
	real radius;

	if (has_transition)
	{
		transition_state_definition = TAG_BLOCK_GET_ELEMENT(
			&type_definition->particle_states,
			particle->transition_state_index,
			struct particle_system_type_particle_state);
	}
	radius = chupa_blood_halo_particle_system_particle_radius(
		type_definition->variables.radius,
		type->variables.particle_state_multipliers.radius,
		state_definition->variables.radius,
		has_transition
			? transition_state_definition->variables.radius
			: state_definition->variables.radius,
		particle->time_left_in_state,
		particle->state_length,
		has_transition ? true : false);

	if (!has_transition)
	{
		physics = point_physics_definition_get(state_definition->point_physics.index);
	}
	else
	{
		real t = chupa_blood_halo_particle_system_state_fraction(
			particle->time_left_in_state, particle->state_length);
		physics = point_physics_definition_interpolate(
			point_physics_definition_get(state_definition->point_physics.index),
			point_physics_definition_get(transition_state_definition->point_physics.index),
			t,
			&interpolated_physics);
	}

	collision_flags = point_physics_update(
		0,
		physics,
		&particle->location,
		NONE,
		&particle->position,
		&particle->velocity,
		NULL,
		NULL,
		NULL,
		radius,
		delta_time);

	{
		struct chupa_halo_particle_system_particle particle_abi;

		chupa_ps_particle_to_abi(particle, &particle_abi);
		chupa_blood_halo_particle_system_particle_apply_collision_death(
			&particle_abi, 1, type_definition->flags, collision_flags);
		chupa_ps_particle_from_abi(&particle_abi, particle);
	}

	return;
}

static void particle_system_update(
	real delta_time,
	int32_t system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *system_definition = particle_system_definition_get(system->definition_index);
	int32_t live_type_count = 0;
	int32_t type_count;
	int32_t type_index;

	if (system->object_index != NONE)
	{
		struct object_datum *object = object_get(system->object_index);
		boolean active = FALSE;

		if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit) &&
			object_get_function_value(system->object_index, system->function_index, &system->scale))
		{
			active = TRUE;
		}
		system->flags = chupa_blood_halo_particle_system_apply_active_flag(
			system->flags, active != FALSE);

		object_get_origin(system->object_index, &system->position);
		object_get_velocities(system->object_index, &system->velocity, NULL);
		{
			struct chupa_halo_camera_vector3 velocity_abi;
			struct chupa_halo_camera_vector3 scaled_velocity;

			chupa_ps_vector_to_abi(&system->velocity, &velocity_abi);
			chupa_blood_halo_particle_system_scale_velocity_ticks(
				&velocity_abi, 1, &scaled_velocity, 1);
			chupa_ps_vector_from_abi(&scaled_velocity, &system->velocity);
		}
	}

	{
		short raw_physics = system_definition->system_update_physics;
		short physics = chupa_blood_halo_particle_system_update_physics_index(
			raw_physics);

		if (physics != raw_physics)
		{
			error(
				_error_silent,
				"particle system %s has system physics %d (default used)",
				tag_get_name(system->definition_index),
				raw_physics);
			system_definition->system_update_physics = physics;
		}
		system_update_functions[physics](system, delta_time);
	}

	type_count = chupa_blood_halo_particle_system_effective_type_count(
		system_definition->types.count);
	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(
			&system_definition->types,
			type_index,
			struct particle_system_type);
		struct particle_type *type = &system->types[type_index];
		struct particle_system_type_state const *type_states;
		size_t type_states_len;
		struct chupa_halo_particle_system_argb_color system_color;
		uint32_t *seed_address;
		uint32_t seed_state;
		boolean live;

		if (chupa_blood_halo_particle_system_type_disabled(
			type_definition->flags))
			continue;

		type_states = chupa_ps_type_state_base(&type_definition->type_states,
			&type_states_len);
		chupa_ps_color_to_abi(&system->color, &system_color);
		seed_address = get_global_local_random_seed_address();
		seed_state = *seed_address;
		live = chupa_blood_halo_particle_system_type_update_state(
			(struct chupa_halo_particle_system_type_runtime *)type, 1,
			(struct chupa_halo_particle_system_type const *)type_definition, 1,
			(struct chupa_halo_particle_system_type_state const *)type_states,
			type_states_len,
			system->object_index,
			&system_color, 1,
			system->scale,
			delta_time,
			&seed_state, 1) ? TRUE : FALSE;
		*seed_address = seed_state;

		if (live)
		{
			struct ps_particle_datum *previous_particle = NULL;
			short particle_index;

			if (TEST_FLAG(system->flags, _particle_system_active_bit))
				particle_system_new_particles(system, (short)type_index, delta_time);

			particle_index = (short)type->first_particle_index;
			while (particle_index != NONE)
			{
				struct ps_particle_datum *particle = ps_particle_get(particle_index);
				struct particle_system_type_particle_state const *particle_states;
				size_t particle_states_len;
				struct chupa_halo_particle_system_particle particle_abi;
				boolean particle_live;

				particle_states = chupa_ps_particle_state_base(
					&type_definition->particle_states, &particle_states_len);
				chupa_ps_particle_to_abi(particle, &particle_abi);
				seed_address = get_global_local_random_seed_address();
				seed_state = *seed_address;
				particle_live = chupa_blood_halo_particle_system_particle_update_state(
					&particle_abi, 1,
					type_definition->flags,
					(struct chupa_halo_particle_system_type_particle_state const *)particle_states,
					particle_states_len,
					delta_time,
					&seed_state, 1) ? TRUE : FALSE;
				*seed_address = seed_state;
				chupa_ps_particle_from_abi(&particle_abi, particle);

				if (!particle_live)
				{
					if (previous_particle)
						previous_particle->next_particle_index = particle->next_particle_index;
					else
						type->first_particle_index = particle->next_particle_index;

					datum_delete(system_particles, particle_index);
					particle_index = (short)particle->next_particle_index;
					type->particle_count--;
				}
				else
				{
					struct particle_system_type_state *type_state_definition = TAG_BLOCK_GET_ELEMENT(
						&type_definition->type_states,
						type->state_index,
						struct particle_system_type_state);
					short raw_particle_update_physics;
					short particle_update_physics;
					struct chupa_halo_particle_system_particle motion_abi;

					chupa_ps_particle_to_abi(particle, &motion_abi);
					chupa_blood_halo_particle_system_particle_update_motion(
						&motion_abi, 1,
						(struct chupa_halo_particle_system_type_runtime const *)type, 1,
						particle->transition_state_index != NONE,
						delta_time);
					chupa_ps_particle_from_abi(&motion_abi, particle);

					raw_particle_update_physics =
						type_state_definition->particle_update_physics;
					particle_update_physics =
						chupa_blood_halo_particle_system_type_particle_update_physics_index(
							raw_particle_update_physics);
					if (particle_update_physics != raw_particle_update_physics)
					{
						error(
							_error_silent,
							"particle system %s has particle physics %d (default used)",
							tag_get_name(system->definition_index),
							raw_particle_update_physics);
						type_state_definition->particle_update_physics = particle_update_physics;
					}
					particle_system_update_particle_default(
						system, (short)type_index, delta_time, particle);

					previous_particle = particle;
					particle_index = (short)particle->next_particle_index;
				}
			}

			live_type_count++;
		}
	}

	system->flags = chupa_blood_halo_particle_system_clear_initializing_flag(
		system->flags);

	if (chupa_blood_halo_particle_system_should_delete(live_type_count,
		system->object_index))
		particle_system_delete(system_index);

	return;
}

static void particle_system_render(
	int32_t system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	int32_t type_count = chupa_blood_halo_particle_system_effective_type_count(
		definition->types.count);
	int32_t type_index;
	short thinning = system->object_index == NONE ? render_tuning_particle_system_thinning() : 1;

	for (type_index = 0; type_index < type_count; type_index++)
	{
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(
			&definition->types,
			type_index,
			struct particle_system_type);
		struct particle_type *type = &system->types[type_index];

		if (!mcc_particle_system_visible(system->object_index, type_definition->flags, render.local_player_index))
			continue;

		if (type->state_index != NONE &&
			!chupa_blood_halo_particle_system_type_disabled(
				type_definition->flags))
		{
			short particle_index = (short)type->first_particle_index;
			struct build_sprite_data sprite_data;

			while (particle_index != NONE)
			{
				struct ps_particle_datum *particle = ps_particle_get(particle_index);

				if (particle->valid && render_location_visible(&particle->location))
				{
					real_point3d position_viewer_space;
					real_vector3d axis_viewer_space;
					struct particle_system_type_particle_state *state_definition = TAG_BLOCK_GET_ELEMENT(
						&type_definition->particle_states,
						particle->state_index,
						struct particle_system_type_particle_state);
					struct particle_system_type_particle_state *transition_state_definition = NULL;
					struct shader_effect_definition const *shader = &state_definition->shader;
					struct shader_effect_definition const *transition_shader = NULL;
					struct bitmap_group *bitmap;
					struct bitmap_group_sequence *sequence;
					struct chupa_halo_particle_system_particle particle_abi;
					struct chupa_halo_particle_system_type_runtime *type_runtime_abi;
					struct chupa_halo_particle_system_shader_policy state_shader_policy;
					struct chupa_halo_particle_system_shader_policy transition_shader_policy;
					struct chupa_halo_particle_system_render_weights weights;
					short sprite_index;
					short state_sequence = state_definition->sequence_index;
					short rotational_sequence;
					int32_t sequence_count;
					int32_t state_sequence_sprites = 0;
					int32_t rotational_sequence_sprites = 0;
					boolean has_transition = particle->transition_state_index != NONE;
					real_argb_color lit_color;
					boolean kept = TRUE;
					uint32_t *seed_address;
					uint32_t seed_state;

					matrix4x3_transform_point(
						&render.frustum.world_to_view,
						&particle->position,
						&position_viewer_space);
					matrix4x3_transform_normal(
						&render.frustum.world_to_view,
						&particle->axis,
						&axis_viewer_space);

					if (has_transition)
					{
						transition_state_definition = TAG_BLOCK_GET_ELEMENT(
							&type_definition->particle_states,
							particle->transition_state_index,
							struct particle_system_type_particle_state);
						transition_shader = &transition_state_definition->shader;
					}

					bitmap = bitmap_group_get(state_definition->bitmaps.index);
					sequence_count = bitmap->sequences.count;
					rotational_sequence = (short)(state_sequence + 1);
					if (state_sequence >= 0 && state_sequence < sequence_count)
					{
						state_sequence_sprites = TAG_BLOCK_GET_ELEMENT(
							&bitmap->sequences,
							state_sequence,
							struct bitmap_group_sequence)->sprites.count;
					}
					if (rotational_sequence >= 0 && rotational_sequence < sequence_count)
					{
						rotational_sequence_sprites = TAG_BLOCK_GET_ELEMENT(
							&bitmap->sequences,
							rotational_sequence,
							struct bitmap_group_sequence)->sprites.count;
					}

					chupa_ps_particle_to_abi(particle, &particle_abi);
					type_runtime_abi =
						(struct chupa_halo_particle_system_type_runtime *)type;
					chupa_ps_shader_policy(shader, TRUE, &state_shader_policy);
					chupa_ps_shader_policy(
						transition_shader ? transition_shader : shader,
						has_transition, &transition_shader_policy);
					chupa_blood_halo_particle_system_render_weights(
						type_definition->complex_sprite_render_mode,
						type_runtime_abi, 1,
						&particle_abi, 1,
						state_definition->sequence_index,
						has_transition
							? transition_state_definition->sequence_index
							: state_definition->sequence_index,
						&state_shader_policy, 1,
						&transition_shader_policy, 1,
						has_transition ? true : false,
						sequence_count,
						state_sequence_sprites,
						rotational_sequence_sprites,
						&weights, 1);
					if (!weights.valid)
					{
						particle_index = (short)particle->next_particle_index;
						continue;
					}
					sequence = TAG_BLOCK_GET_ELEMENT(
						&bitmap->sequences,
						weights.sequence_index,
						struct bitmap_group_sequence);

					seed_address = get_global_local_random_seed_address();
					seed_state = *seed_address;
					sprite_index =
						chupa_blood_halo_particle_system_resolve_sprite_index(
							&particle_abi, 1,
							sequence->sprites.count,
							&seed_state, 1);
					*seed_address = seed_state;
					chupa_ps_particle_from_abi(&particle_abi, particle);

					if (thinning > 1)
						kept = render_tuning_particle_kept(particle_index, thinning);
					if (chupa_blood_halo_particle_system_render_thinning_skip(
						(thinning > 1) ? (int32_t)thinning : 1,
						kept != FALSE))
					{
						weights.state_weight = 0.0f;
						weights.transition_weight = 0.0f;
						render_tuning_count(_render_tuning_sprites_count, 1);
					}

					if (chupa_blood_halo_particle_system_render_weight_builds(
						weights.state_weight))
					{
						struct chupa_halo_particle_system_argb_color base_color;
						struct chupa_halo_particle_system_argb_color lit_abi;
						struct chupa_halo_particle_system_rgb_color lighting;
						boolean lit_by_lighting;

						base_color.alpha = weights.color.alpha;
						base_color.red = weights.color.red;
						base_color.green = weights.color.green;
						base_color.blue = weights.color.blue;
						lighting.red = system->lighting.red;
						lighting.green = system->lighting.green;
						lighting.blue = system->lighting.blue;
						lit_by_lighting =
							chupa_blood_halo_particle_system_shader_lit_by_lighting(
								&state_shader_policy, 1) ? TRUE : FALSE;
						chupa_blood_halo_particle_system_render_lit_color(
							&base_color, 1, &lighting, 1,
							lit_by_lighting != FALSE, &lit_abi, 1);
						chupa_ps_color_from_abi(&lit_abi, &lit_color);

						build_sprites_begin(
							&sprite_data,
							2,
							state_definition->bitmaps.index,
							shader,
							0);
						if (type_definition->complex_sprite_render_mode ==
							_particle_system_type_complex_sprite_render_mode_rotational)
						{
							uint32_t flags = FLAG(_build_sprite_rotational_viewer_space_bit);

							if (TEST_FLAG(type_definition->flags, _particle_system_type_rotational_sprites_animate_sideways_bit))
							{
								SET_FLAG(flags, _build_sprite_rotational_sideways_rotation_animates_bit, TRUE);
							}

							build_sprite_rotational(
								&sprite_data,
								flags,
								state_definition->sequence_index,
								sprite_index,
								&position_viewer_space,
								&axis_viewer_space,
								particle->rotation,
								weights.scale,
								&lit_color,
								weights.state_weight);
						}
						else
						{
							build_sprite(
								&sprite_data,
								type_definition->sprite_render_mode,
								state_definition->sequence_index,
								sprite_index,
								&position_viewer_space,
								&axis_viewer_space,
								particle->rotation,
								weights.scale,
								&lit_color,
								weights.state_weight,
								FLAG(_build_sprite_viewer_space_bit));
						}

						((struct shader_effect_definition *)sprite_data.shader)->secondary_map_radius =
							state_definition->variables.radius;
						build_sprites_end(&sprite_data);
					}

					if (chupa_blood_halo_particle_system_render_weight_builds(
						weights.transition_weight))
					{
						struct chupa_halo_particle_system_argb_color base_color;
						struct chupa_halo_particle_system_argb_color lit_abi;
						struct chupa_halo_particle_system_rgb_color lighting;
						boolean lit_by_lighting;

						base_color.alpha = weights.color.alpha;
						base_color.red = weights.color.red;
						base_color.green = weights.color.green;
						base_color.blue = weights.color.blue;
						lighting.red = system->lighting.red;
						lighting.green = system->lighting.green;
						lighting.blue = system->lighting.blue;
						lit_by_lighting =
							chupa_blood_halo_particle_system_shader_lit_by_lighting(
								&state_shader_policy, 1) ? TRUE : FALSE;
						chupa_blood_halo_particle_system_render_lit_color(
							&base_color, 1, &lighting, 1,
							lit_by_lighting != FALSE, &lit_abi, 1);
						chupa_ps_color_from_abi(&lit_abi, &lit_color);

						build_sprites_begin(
							&sprite_data,
							2,
							transition_state_definition->bitmaps.index,
							transition_shader,
							0);
						position_viewer_space.z += 0.001f;
						if (type_definition->complex_sprite_render_mode ==
							_particle_system_type_complex_sprite_render_mode_rotational)
						{
							uint32_t flags = FLAG(_build_sprite_rotational_viewer_space_bit);

							if (TEST_FLAG(type_definition->flags, _particle_system_type_rotational_sprites_animate_sideways_bit))
							{
								SET_FLAG(flags, _build_sprite_rotational_sideways_rotation_animates_bit, TRUE);
							}

							build_sprite_rotational(
								&sprite_data,
								flags,
								transition_state_definition->sequence_index,
								sprite_index,
								&position_viewer_space,
								&axis_viewer_space,
								particle->rotation,
								weights.scale,
								&lit_color,
								weights.transition_weight);
						}
						else
						{
							build_sprite(
								&sprite_data,
								type_definition->sprite_render_mode,
								transition_state_definition->sequence_index,
								sprite_index,
								&position_viewer_space,
								&axis_viewer_space,
								particle->rotation,
								weights.scale,
								&lit_color,
								weights.transition_weight,
								FLAG(_build_sprite_viewer_space_bit));
						}

						((struct shader_effect_definition *)sprite_data.shader)->secondary_map_radius =
							state_definition->variables.radius;
						build_sprites_end(&sprite_data);
					}
				}

				particle_index = (short)particle->next_particle_index;
			}
		}
	}

	return;
}

void particle_systems_render(
	void)
{
	if (chupa_blood_halo_particle_systems_render_enabled(
		render_particle_systems_enabled != FALSE))
	{
		int32_t system_index;

		match_assert(
			"c:\\halo\\SOURCE\\effects\\particle_systems.c",
			0x3D0,
			particle_systems && particle_systems->valid);

		for (system_index = data_next_index(particle_systems, NONE);
			system_index != NONE;
			system_index = data_next_index(particle_systems, system_index))
		{
			struct particle_system_datum const *system = particle_system_get(system_index);

			if (system->location.cluster_index != NONE &&
				scenario_location_potentially_visible_local(&system->location))
			{
				particle_system_render(system_index);
			}
		}
	}

	return;
}
