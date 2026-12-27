/* Blood adapter for camera/following_camera.c. The chase camera state, facing
 * offsets, spline sampling, pitch clamps, distance scaling and command policy
 * live in games/halo_blood/camera/following_camera.blood. This file keeps the
 * exact C entry points plus the player/unit/vehicle/camera-track host lookups
 * and the short-track report. The original C fallback remains in #else. */
#include "following_camera.h"
#include "errors.h"
#include "observer.h"
#include "static_camera.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "../../camera/following_camera_abi.h"

/* ---------- constants */

enum
{
	CAMERA_TRACK_DEFINITION_TAG = 'trak'
};

/* ---------- structures */

struct following_camera_control
{
	short local_player_index;
	boolean active;
	byte pad3[5];
	real_euler_angles2d facing_delta;
};

struct following_camera_result
{
	struct camera_command command;
	byte parameter_flags[5];
	byte pad51[3];
	real parameter_timers[5];
};

struct camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
	int32_t unused[8];
};

struct camera_track_definition
{
	uint32_t flags;
	struct tag_block control_points;
	int32_t unused[8];
};

struct unit_camera_track
{
	struct tag_reference track;
	int32_t unused[3];
};

typedef char following_camera_adapter_track_point_size_assert[
	sizeof(struct camera_track_control_point) == 0x3C ? 1 : -1];
typedef char following_camera_adapter_camera_size_assert[
	sizeof(struct chupa_halo_following_camera) ==
	sizeof(struct following_camera) ? 1 : -1];
typedef char following_camera_adapter_control_size_assert[
	sizeof(struct chupa_halo_following_camera_control) ==
	sizeof(struct following_camera_control) ? 1 : -1];
typedef char following_camera_adapter_result_size_assert[
	sizeof(struct chupa_halo_camera_extended_command) ==
	sizeof(struct following_camera_result) ? 1 : -1];
typedef char following_camera_adapter_track_size_assert[
	sizeof(struct chupa_halo_following_camera_track_point) ==
	sizeof(struct camera_track_control_point) ? 1 : -1];

/* ---------- globals */

static struct chupa_halo_following_camera_track_point const
	following_camera_adapter_empty_track_point = {
		{ 0.0f, 0.0f, 0.0f },
		{ { 0.0f, 0.0f, 0.0f }, 0.0f },
		{ 0, 0, 0, 0, 0, 0, 0, 0 }
	};

/* ---------- private code */

static struct unit_camera const *following_camera_adapter_unit_camera_get(
	int32_t unit_index)
{
	struct unit_datum *unit;
	struct unit_camera const *camera;

	unit = unit_get(unit_index);
	camera = NULL;
	if (unit->object.parent_object_index != NONE)
	{
		struct unit_datum *vehicle;

		vehicle = vehicle_try_and_get(unit->object.parent_object_index);
		if (vehicle)
		{
			struct unit_definition *definition;
			struct unit_seat *seat;

			definition = vehicle_definition_get(vehicle->definition_index);
			seat = TAG_BLOCK_GET_ELEMENT(
				&definition->unit.seats,
				unit->unit.parent_seat_index,
				struct unit_seat);
			if (seat->flags &
				(FLAG(_unit_seat_invisible_bit) |
					FLAG(_unit_seat_driver_bit) |
					FLAG(_unit_seat_third_person_camera_bit)))
			{
				camera = &seat->camera;
			}
		}
	}

	if (!camera)
		camera = &unit_definition_get(unit->definition_index)->unit.camera;

	return camera;
}

static void following_camera_adapter_track_points(
	struct unit_camera const *camera,
	struct chupa_halo_following_camera_track_point const **points,
	size_t *point_count)
{
	int32_t camera_track_index;
	struct camera_track_definition *camera_track;
	int32_t control_point_count;

	camera_track_index = NONE;
	if (camera->unit_camera_tracks.count)
	{
		struct unit_camera_track *track;
		int32_t track_index;

		track_index = MIN(0, camera->unit_camera_tracks.count - 1);
		track = TAG_BLOCK_GET_ELEMENT(
			&camera->unit_camera_tracks,
			track_index,
			struct unit_camera_track);
		if (track)
			camera_track_index = track->track.index;
	}

	if (camera_track_index == NONE)
	{
		struct tag_reference *default_camera_track;

		default_camera_track = TAG_BLOCK_GET_ELEMENT(
			&scenario_get_game_globals()->camera,
			0,
			struct tag_reference);
		camera_track_index = default_camera_track->index;
	}

	camera_track = (struct camera_track_definition *)tag_get(
		CAMERA_TRACK_DEFINITION_TAG,
		camera_track_index);
	control_point_count = camera_track->control_points.count;
	/* The curve below reads four control points. A custom map can supply
	fewer, so the Blood policy samples the points it has; the report stays
	here with the other host effects. */
	if (control_point_count < 4)
	{
		static boolean short_track_reported = FALSE;

		if (!short_track_reported)
		{
			error(_error_silent,
				"following camera: a camera track has %d control points, and the curve wants four, so the camera uses the points it has",
				control_point_count);
			short_track_reported = TRUE;
		}
	}

	if (control_point_count < 1)
	{
		*points = &following_camera_adapter_empty_track_point;
		*point_count = 0;
		return;
	}

	*points = (struct chupa_halo_following_camera_track_point const *)
		TAG_BLOCK_GET_ELEMENT(
			&camera_track->control_points,
			0,
			struct camera_track_control_point);
	*point_count = (size_t)control_point_count;
}

/* ---------- public code */

void following_camera_new(
	struct following_camera *camera)
{
	struct chupa_halo_following_camera abi_camera;

	match_assert("c:\\halo\\SOURCE\\camera\\following_camera.c", 19, camera);
	csmemcpy(&abi_camera, camera, sizeof(abi_camera));
	chupa_blood_halo_following_camera_new(&abi_camera, 1);
	csmemcpy(camera, &abi_camera, sizeof(abi_camera));
}

void following_camera_deterministic(
	int32_t unit_index,
	real_point3d *position,
	real_vector3d *forward)
{
	struct unit_datum *unit;
	struct unit_camera const *camera;
	struct chupa_halo_following_camera_unit_input input = { 0 };
	struct chupa_halo_following_camera_track_point const *track_points;
	size_t track_point_count;
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_forward;

	unit = unit_get(unit_index);
	camera = following_camera_adapter_unit_camera_get(unit_index);
	unit_get_camera_position(unit_index, position);

	input.unit_index = unit_index;
	input.position.x = position->x;
	input.position.y = position->y;
	input.position.z = position->z;
	input.aiming_vector.i = unit->unit.aiming_vector.i;
	input.aiming_vector.j = unit->unit.aiming_vector.j;
	input.aiming_vector.k = unit->unit.aiming_vector.k;
	following_camera_adapter_track_points(
		camera, &track_points, &track_point_count);

	abi_position.x = position->x;
	abi_position.y = position->y;
	abi_position.z = position->z;
	abi_forward.i = unit->unit.aiming_vector.i;
	abi_forward.j = unit->unit.aiming_vector.j;
	abi_forward.k = unit->unit.aiming_vector.k;
	chupa_blood_halo_following_camera_deterministic(
		&input, 1,
		track_points, track_point_count,
		&abi_position, 1,
		&abi_forward, 1);
	position->x = abi_position.x;
	position->y = abi_position.y;
	position->z = abi_position.z;
	forward->i = abi_forward.i;
	forward->j = abi_forward.j;
	forward->k = abi_forward.k;
}

void following_camera_update(
	struct following_camera *camera,
	struct following_camera_control const *controls,
	struct following_camera_result *result)
{
	struct player_control_unit_camera_info camera_info;
	struct chupa_halo_following_camera abi_camera;
	struct chupa_halo_following_camera_control abi_controls;
	struct chupa_halo_following_camera_unit_input input = { 0 };
	struct chupa_halo_following_camera_track_point const *track_points;
	size_t track_point_count;
	struct chupa_halo_camera_extended_command abi_result;
	real distance_scale;

	match_assert("c:\\halo\\SOURCE\\camera\\following_camera.c", 138, camera);
	match_assert("c:\\halo\\SOURCE\\camera\\following_camera.c", 139, result);

	player_control_get_unit_camera_info(
		controls->local_player_index, &camera_info);
#ifndef HALO_CONSOLE_NO_FORGE
	{
		real forge_flyable_camera_scale(int32_t unit_index);

		distance_scale = forge_flyable_camera_scale(camera_info.unit_index);
	}
#else
	distance_scale = camera->distance_scale;
#endif
	input.unit_index = camera_info.unit_index;
	input.seat_index = camera_info.seat_index;
	input.position.x = camera_info.position.x;
	input.position.y = camera_info.position.y;
	input.position.z = camera_info.position.z;
	input.distance_scale = distance_scale;
	input.has_camera = camera_info.camera != NULL ? 1 : 0;
	track_points = &following_camera_adapter_empty_track_point;
	track_point_count = 0;

	if (camera_info.camera)
	{
		struct unit_datum *unit;
		real_euler_angles2d const *facing;
		real_vector3d velocity;

		unit = unit_get(camera_info.unit_index);
		input.crouched = (TEST_FLAG(
				unit->unit.control_flags, _unit_control_crouch_modifier_bit) ||
			TEST_FLAG(unit->unit.control_flags, _unit_control_jump_bit))
			? 1 : 0;
		facing = player_control_get_facing_angles(
			controls->local_player_index);
		input.facing_angles.yaw = facing->yaw;
		input.facing_angles.pitch = facing->pitch;
		following_camera_adapter_track_points(
			camera_info.camera, &track_points, &track_point_count);
		object_get_velocities(camera_info.unit_index, &velocity, NULL);
		input.velocity.i = velocity.i;
		input.velocity.j = velocity.j;
		input.velocity.k = velocity.k;
	}

	csmemcpy(&abi_camera, camera, sizeof(abi_camera));
	csmemcpy(&abi_controls, controls, sizeof(abi_controls));
	csmemcpy(&abi_result, result, sizeof(abi_result));
	chupa_blood_halo_following_camera_update(
		&abi_camera, 1,
		&abi_controls, 1,
		&input, 1,
		track_points, track_point_count,
		&abi_result, 1);
	csmemcpy(camera, &abi_camera, sizeof(abi_camera));
	csmemcpy(result, &abi_result, sizeof(abi_result));
}
