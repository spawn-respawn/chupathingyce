#ifdef CHUPA_BLOOD_HALO_EFFECTS_MATERIAL
/* Blood adapter for effects/material_effects.c. The pure visibility, point
 * query, material resolution and spawn-request policy lives in
 * games/halo/blood/material_effects.blood; this file keeps only tag/object/
 * effect/sound/debug host calls and the original C fallback remains in #else. */
#include "cseries/cseries.h"
#include "effects/material_effects.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "game/players.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "blood/material_effects_abi.h"

boolean debug_material_effects;

boolean material_effect_visible(
	real_point3d const *position)
{
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_point3 cameras[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	uint8_t present[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	int32_t local_player_index;
	short player_count = local_player_count();

	abi_position.x = position->x;
	abi_position.y = position->y;
	abi_position.z = position->z;
	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		present[local_player_index] = 0;
		cameras[local_player_index].x = 0.0f;
		cameras[local_player_index].y = 0.0f;
		cameras[local_player_index].z = 0.0f;
		if (local_player_get_player_index((short)local_player_index) != NONE)
		{
			struct observer_result const *camera = observer_get_camera((short)local_player_index);
			if (camera != NULL)
			{
				cameras[local_player_index].x = camera->position.x;
				cameras[local_player_index].y = camera->position.y;
				cameras[local_player_index].z = camera->position.z;
				present[local_player_index] = 1;
			}
		}
	}

	return chupa_blood_halo_material_effect_visible(
		&abi_position, 1, (int32_t)player_count,
		cameras, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS,
		present, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
}

void material_effect_new(
	int32_t definition_index,
	short effect_index,
	short material_index,
	real_point3d const *position,
	real_vector3d const *normal,
	struct location const *location,
	real scale)
{
	struct material_effects_definition *definition;
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_normal;
	struct chupa_halo_material_effect_request request;

	definition = material_effects_definition_get(definition_index);
	if (effect_index < definition->effects.count)
	{
		struct material_effect *effect = TAG_BLOCK_GET_ELEMENT(
			&definition->effects, effect_index, struct material_effect);

		if (material_index != NONE && material_index < effect->materials.count)
		{
			struct material_effect_material *material = TAG_BLOCK_GET_ELEMENT(
				&effect->materials, material_index, struct material_effect_material);

			abi_position.x = position->x;
			abi_position.y = position->y;
			abi_position.z = position->z;
			abi_normal.i = normal->i;
			abi_normal.j = normal->j;
			abi_normal.k = normal->k;
			chupa_blood_halo_material_effect_new_request(
				(int32_t)effect_index, definition->effects.count,
				(int32_t)material_index, effect->materials.count,
				material->effect.index, material->sound.index,
				&abi_position, 1, &abi_normal, 1,
				location->leaf_index, location->cluster_index, location->bonus,
				scale, &request, 1);
			if (request.valid)
			{
				real_point3d effect_position;
				real_vector3d effect_normal;

				effect_position.x = request.position.x;
				effect_position.y = request.position.y;
				effect_position.z = request.position.z;
				effect_normal.i = request.forward.i;
				effect_normal.j = request.forward.j;
				effect_normal.k = request.forward.k;

				if (request.has_effect)
				{
					effect_new_unattached_from_markers(
						request.effect_index,
						NONE,
						NULL,
						1,
						NULL,
						&effect_position,
						&effect_normal,
						request.scale,
						0.0f,
						NULL,
						NULL,
						FALSE);
				}

				if (request.has_sound)
				{
					struct sound_location sound_location;

					sound_location.position = effect_position;
					sound_location.forward = *normal;
					sound_location.translational_velocity = *global_zero_vector3d;
					sound_location.game_location = *location;
					unattached_impulse_sound_new(request.sound_index, &sound_location, request.scale);
				}

				if (debug_material_effects)
					render_debug_sphere(FALSE, position, 0.05f, global_real_argb_cyan);
			}
		}
	}
}

void material_effect_new_from_point(
	int32_t definition_index,
	short effect_index,
	real_point3d const *position,
	real scale)
{
	struct material_effects_definition *definition;
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_down;
	struct chupa_halo_material_effect_collision_query query;

	definition = material_effects_definition_get(definition_index);
	if (effect_index < definition->effects.count)
	{
		struct collision_result collision;

		abi_position.x = position->x;
		abi_position.y = position->y;
		abi_position.z = position->z;
		abi_down.i = global_down3d->i;
		abi_down.j = global_down3d->j;
		abi_down.k = global_down3d->k;
		chupa_blood_halo_material_effect_point_query(
			&abi_position, 1, &abi_down, 1, &query, 1);

		if (collision_test_vector(
			query.collision_flags,
			(real_point3d const *)&query.point,
			(real_vector3d const *)&query.vector,
			NONE,
			&collision))
		{
			int32_t material_type;

			if (scenario_location_underwater(&collision.location, &collision.point, NULL))
			{
				material_type = chupa_blood_halo_material_effect_resolve_material_type(
					(uint16_t)collision.material_type, collision.material_type_pad, TRUE);
			}
			else
			{
				material_type = chupa_blood_halo_material_effect_resolve_material_type(
					(uint16_t)collision.material_type, collision.material_type_pad, FALSE);
			}
			material_effect_new(
				definition_index,
				effect_index,
				(short)material_type,
				&collision.point,
				&collision.plane.n,
				&collision.location,
				scale);
		}
		else if (debug_material_effects)
		{
			render_debug_sphere(FALSE, position, 0.05f, global_real_argb_red);
		}
	}
}

#else
/*
MATERIAL_EFFECTS.C

symbols in this file:
0008DA20 0080:
	_material_effect_visible (0000)
0008DAA0 0140:
	_material_effect_new (0000)
0008DBE0 0110:
	_material_effect_new_from_point (0000)
0043D589 0001:
	_debug_material_effects (0000)
*/

/* ---------- headers */

#include "effects/material_effects.h"

#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "game/players.h"
#include "networking/network_connection.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"

/* ---------- constants */

enum
{
	_material_effect_collision_flags =
		_collision_test_objects_sight_blocking_flags |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit),
	_material_effect_underwater_material_type = 0x1C,
};

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

#if !defined(HALO_ANDROID) && !defined(__APPLE__) /* Mach-O section names differ; the default is .bss anyway */
#pragma bss_seg(".bss")
#endif
boolean debug_material_effects;
#if !defined(HALO_ANDROID) && !defined(__APPLE__)
#pragma bss_seg()
#endif

/* ---------- public code */

boolean material_effect_visible(
	real_point3d const *position)
{
	boolean visible = FALSE;
	short local_player_index;

	if (local_player_count() > 2)
	{
		visible = TRUE;
	}
	else
	{
		for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
		{
			if (local_player_get_player_index(local_player_index) != NONE)
			{
				struct observer_result const *camera = observer_get_camera(local_player_index);
				if (distance_squared3d(&camera->position, position) < 100.0f)
				{
					visible = TRUE;
					break;
				}
			}
		}
	}

	return visible;
}

void material_effect_new(
	int32_t definition_index,
	short effect_index,
	short material_index,
	real_point3d const *position,
	real_vector3d const *normal,
	struct location const *location,
	real scale)
{
	struct material_effects_definition *definition; HALO2(if (material_index == 28 || material_index == 18) { extern boolean h2_water_contact(short event, boolean shallow, real_point3d const *point, real_vector3d const *normal, real scale); if (h2_water_contact(effect_index, material_index == 18, position, normal, scale)) return; })

	definition = material_effects_definition_get(definition_index);
	if (effect_index < definition->effects.count)
	{
		struct material_effect *effect;

		effect = TAG_BLOCK_GET_ELEMENT(&definition->effects, effect_index, struct material_effect);
		if (material_index != NONE && material_index < effect->materials.count)
		{
			struct material_effect_material *material;
			real_point3d effect_position;

			material = TAG_BLOCK_GET_ELEMENT(&effect->materials, material_index, struct material_effect_material);
			effect_position.x = position->x + normal->i * 0.01f;
			effect_position.y = position->y + normal->j * 0.01f;
			effect_position.z = position->z + normal->k * 0.01f;

			if (material->effect.index != NONE)
			{
				effect_new_unattached_from_markers(
					material->effect.index,
					NONE,
					NULL,
					1,
					NULL,
					&effect_position,
					normal,
					scale,
					0.f,
					NULL,
					NULL,
					FALSE);
			}

			if (material->sound.index != NONE)
			{
				struct sound_location sound_location;

				sound_location.position = effect_position;
				sound_location.forward = *normal;
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = *location;
				unattached_impulse_sound_new(material->sound.index, &sound_location, scale);
			}

			if (debug_material_effects)
				render_debug_sphere(FALSE, position, 0.05f, global_real_argb_cyan);
		}
	}

	return;
}

void material_effect_new_from_point(
	int32_t definition_index,
	short effect_index,
	real_point3d const *position,
	real scale)
{
	struct material_effects_definition *definition;

	definition = material_effects_definition_get(definition_index);
	if (effect_index < definition->effects.count)
	{
		real_point3d test_point;
		real_vector3d test_vector;
		struct collision_result collision;

		TAG_BLOCK_GET_ELEMENT(&definition->effects, effect_index, struct material_effect);
		test_point = *position;
		test_point.z += 0.15f;
		test_vector.i = global_down3d->i * 0.3f;
		test_vector.j = global_down3d->j * 0.3f;
		test_vector.k = global_down3d->k * 0.3f;

		if (collision_test_vector(
			_material_effect_collision_flags,
			&test_point,
			&test_vector,
			NONE,
			&collision))
		{
			int32_t material_type;

			/* The January build consumes the complete 32-bit material slot here
			(port: its two halves put together in the Xbox's order, for any byte
			order). */
			material_type = scenario_location_underwater(&collision.location, &collision.point, NULL)
				? _material_effect_underwater_material_type
				: (int32_t)((unsigned int)(unsigned short)collision.material_type |
					((unsigned int)(unsigned short)collision.material_type_pad << 16));
			material_effect_new(
				definition_index,
				effect_index,
				(short)material_type,
				&collision.point,
				&collision.plane.n,
				&collision.location,
				scale);
		}
		else if (debug_material_effects)
		{
			render_debug_sphere(FALSE, position, 0.05f, global_real_argb_red);
		}
	}

	return;
}

/* ---------- private code */

#endif /* CHUPA_BLOOD_HALO_EFFECTS_MATERIAL */
