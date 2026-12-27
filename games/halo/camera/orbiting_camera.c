#ifdef CHUPA_BLOOD_HALO_CAMERA_ORBITING
/* Blood adapter for camera/orbiting_camera.c. The facing, pitch/zoom clamps,
 * distance floor and camera command policy live in
 * games/halo/blood/orbiting_camera.blood; host unit-camera, velocity and
 * director calls remain here and the original C implementation is in #else. */
#include "cseries/cseries.h"
#include "orbiting_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "camera/director.h"
#include "game/players.h"
#include "objects/objects.h"
#include "blood/orbiting_camera_abi.h"

struct camera_action
{
	short local_player_index;
	boolean inhibit_input;
	byte pad3[5];
	real yaw_delta;
	real pitch_delta;
	byte pad10[0x10];
	real zoom_delta;
};

static void orbiting_camera_to_abi(
	struct orbiting_camera const *camera,
	struct chupa_halo_orbiting_camera *abi_camera)
{
	abi_camera->facing.yaw = camera->facing.yaw;
	abi_camera->facing.pitch = camera->facing.pitch;
	abi_camera->distance = camera->distance;
}

static void orbiting_camera_from_abi(
	struct camera_command *result,
	struct chupa_halo_camera_command const *abi_result)
{
	result->flags = abi_result->flags;
	result->position.x = abi_result->position.x;
	result->position.y = abi_result->position.y;
	result->position.z = abi_result->position.z;
	result->offset.i = abi_result->offset.i;
	result->offset.j = abi_result->offset.j;
	result->offset.k = abi_result->offset.k;
	result->depth = abi_result->depth;
	result->field_of_view = abi_result->field_of_view;
	result->forward.i = abi_result->forward.i;
	result->forward.j = abi_result->forward.j;
	result->forward.k = abi_result->forward.k;
	result->up.i = abi_result->up.i;
	result->up.j = abi_result->up.j;
	result->up.k = abi_result->up.k;
	result->velocity.i = abi_result->velocity.i;
	result->velocity.j = abi_result->velocity.j;
	result->velocity.k = abi_result->velocity.k;
	result->timer = abi_result->timer;
}

static void orbiting_camera_result_to_abi(
	struct camera_command const *result,
	struct chupa_halo_camera_command *abi_result)
{
	abi_result->flags = result->flags;
	abi_result->position.x = result->position.x;
	abi_result->position.y = result->position.y;
	abi_result->position.z = result->position.z;
	abi_result->offset.i = result->offset.i;
	abi_result->offset.j = result->offset.j;
	abi_result->offset.k = result->offset.k;
	abi_result->depth = result->depth;
	abi_result->field_of_view = result->field_of_view;
	abi_result->forward.i = result->forward.i;
	abi_result->forward.j = result->forward.j;
	abi_result->forward.k = result->forward.k;
	abi_result->up.i = result->up.i;
	abi_result->up.j = result->up.j;
	abi_result->up.k = result->up.k;
	abi_result->velocity.i = result->velocity.i;
	abi_result->velocity.j = result->velocity.j;
	abi_result->velocity.k = result->velocity.k;
	abi_result->timer = result->timer;
}

void orbiting_camera_new(
	struct orbiting_camera *camera,
	real distance,
	real_vector3d const *forward)
{
	struct chupa_halo_orbiting_camera abi_camera;
	struct chupa_halo_camera_vector3 abi_forward;

	abi_camera.facing.yaw = 0.f;
	abi_camera.facing.pitch = 0.f;
	abi_camera.distance = 0.f;
	abi_forward.i = forward->i;
	abi_forward.j = forward->j;
	abi_forward.k = forward->k;
	chupa_blood_halo_orbiting_camera_new(
		&abi_camera, 1, distance, &abi_forward, 1);
	camera->facing.yaw = abi_camera.facing.yaw;
	camera->facing.pitch = abi_camera.facing.pitch;
	camera->distance = abi_camera.distance;
}

void orbiting_camera_update(
	struct orbiting_camera *camera,
	struct camera_action const *action,
	struct camera_command *result)
{
	struct player_control_unit_camera_info camera_info;
	struct chupa_halo_orbiting_camera abi_camera;
	struct chupa_halo_orbiting_camera_action abi_action;
	struct chupa_halo_orbiting_camera_unit_camera_info abi_camera_info;
	struct chupa_halo_camera_vector3 abi_velocity;
	struct chupa_halo_camera_command abi_result;
	real_vector3d velocity;
	boolean inhibit_input;
	int32_t index;

	player_control_get_unit_camera_info(action->local_player_index, &camera_info);

	orbiting_camera_to_abi(camera, &abi_camera);
	abi_action.local_player_index = action->local_player_index;
	abi_action.inhibit_input = action->inhibit_input;
	for (index = 0; index < 5; index++)
		abi_action.pad3[index] = 0;
	abi_action.yaw_delta = action->yaw_delta;
	abi_action.pitch_delta = action->pitch_delta;
	for (index = 0; index < 16; index++)
		abi_action.pad10[index] = 0;
	abi_action.zoom_delta = action->zoom_delta;

	abi_camera_info.unit_index = camera_info.unit_index;
	for (index = 0; index < 8; index++)
		abi_camera_info.pad4[index] = 0;
	abi_camera_info.position.x = camera_info.position.x;
	abi_camera_info.position.y = camera_info.position.y;
	abi_camera_info.position.z = camera_info.position.z;

	if (camera_info.unit_index != NONE)
	{
		object_get_velocities(camera_info.unit_index, &velocity, NULL);
		abi_velocity.i = velocity.i;
		abi_velocity.j = velocity.j;
		abi_velocity.k = velocity.k;
	}
	else
	{
		abi_velocity.i = 0.f;
		abi_velocity.j = 0.f;
		abi_velocity.k = 0.f;
	}

	if (camera_info.unit_index != NONE)
	{
		abi_result.flags = 0;
		abi_result.position.x = 0.f;
		abi_result.position.y = 0.f;
		abi_result.position.z = 0.f;
		abi_result.offset.i = 0.f;
		abi_result.offset.j = 0.f;
		abi_result.offset.k = 0.f;
		abi_result.depth = 0.f;
		abi_result.field_of_view = 0.f;
		abi_result.forward.i = 0.f;
		abi_result.forward.j = 0.f;
		abi_result.forward.k = 0.f;
		abi_result.up.i = 0.f;
		abi_result.up.j = 0.f;
		abi_result.up.k = 0.f;
		abi_result.velocity.i = 0.f;
		abi_result.velocity.j = 0.f;
		abi_result.velocity.k = 0.f;
		abi_result.timer = 0.f;
	}
	else
	{
		orbiting_camera_result_to_abi(result, &abi_result);
	}
	inhibit_input = chupa_blood_halo_orbiting_camera_update(
		&abi_camera, 1,
		&abi_action, 1,
		&abi_camera_info, 1,
		&abi_velocity, 1,
		&abi_result, 1);
	if (inhibit_input)
		director_inhibit_input(action->local_player_index);

	camera->facing.yaw = abi_camera.facing.yaw;
	camera->facing.pitch = abi_camera.facing.pitch;
	camera->distance = abi_camera.distance;
	orbiting_camera_from_abi(result, &abi_result);
}

#else
/*
ORBITING_CAMERA.C

symbols in this file:
0007B580 0020:
	_orbiting_camera_new (0000)
0007B5A0 0470:
	_orbiting_camera_update (0000)
0025724C 0014:
	_rdata_0025724c (0000)
00257260 0028:
	??_C@_0CI@JLFPHGKF@c?3?2halo?2SOURCE?2camera?2orbiting_c@ (0000)
*/

/* ---------- headers */

#include "orbiting_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "camera/director.h"
#include "objects/objects.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct camera_action
{
	short local_player_index;
	boolean inhibit_input;
	byte pad3[5];
	real yaw_delta;
	real pitch_delta;
	byte pad10[0x10];
	real zoom_delta;
};

struct unit_camera_info
{
	int32_t unit_index;
	byte pad4[8];
	real_point3d position;
};

struct orbiting_camera_constants
{
	real field_of_view;
	real unknown4;
	real unknown8;
	real timer;
	real vertical_offset;
};

/* ---------- prototypes */

void player_control_get_unit_camera_info(
	short local_player_index,
	struct unit_camera_info *camera_info);

/* ---------- globals */

static struct orbiting_camera_constants const rdata_0025724c =
{
	DEGREES_TO_RADIANS(50.f),
	1.f,
	0.5f,
	0.5f,
	0.52f
};

/* ---------- public code */

void orbiting_camera_new(
	struct orbiting_camera *camera,
	real distance,
	real_vector3d const *forward)
{
	camera->distance = distance;
	euler_angles2d_from_vector3d(&camera->facing, forward);
	return;
}

void orbiting_camera_update(
	struct orbiting_camera *camera,
	struct camera_action const *action,
	struct camera_command *result)
{
	struct unit_camera_info camera_info;

	player_control_get_unit_camera_info(action->local_player_index, &camera_info);
	result->position = camera_info.position;

	if (action->inhibit_input)
	{
		camera->facing.yaw -= action->yaw_delta;
		camera->facing.pitch = PIN(
			camera->facing.pitch - action->pitch_delta,
			-DEGREES_TO_RADIANS(72.f),
			DEGREES_TO_RADIANS(72.f));
		director_inhibit_input(action->local_player_index);
	}

	camera->distance = MAX(camera->distance - action->zoom_delta / 3.f, 0.6f);

	if (camera_info.unit_index != NONE)
	{
		vector3d_from_euler_angles2d(&result->forward, &camera->facing);
		observer_up_from_forward(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->velocity, NULL);
		result->position.z += rdata_0025724c.vertical_offset;
		result->flags = FLAG(0);
	}

	result->offset = *global_zero_vector3d;
	result->depth = camera->distance;
	result->field_of_view = rdata_0025724c.field_of_view;
	result->timer = rdata_0025724c.timer;

	match_vassert(
		"c:\\halo\\SOURCE\\camera\\orbiting_camera.c",
		71,
		!(result->flags & FLAG(0)) ||
		(valid_real_vector3d_axes2(&result->forward, &result->up) &&
			valid_real(result->position.x) && result->position.x>=-5000.f && result->position.x<=5000.f &&
			valid_real(result->position.y) && result->position.y>=-5000.f && result->position.y<=5000.f &&
			valid_real(result->position.z) && result->position.z>=-5000.f && result->position.z<=5000.f &&
			valid_real(result->offset.i) && result->offset.i>=-5000.f && result->offset.i<=5000.f &&
			valid_real(result->offset.j) && result->offset.j>=-5000.f && result->offset.j<=5000.f &&
			valid_real(result->offset.k) && result->offset.k>=-5000.f && result->offset.k<=5000.f &&
			valid_real_vector3d(&result->velocity) &&
			valid_real(result->depth) && result->depth>=0.f && result->depth<=5000.f &&
			valid_real(rdata_0025724c.field_of_view) && rdata_0025724c.field_of_view>=0.001f && rdata_0025724c.field_of_view<=_pi / 2.f &&
			valid_real(rdata_0025724c.timer) && rdata_0025724c.timer>=0.f && rdata_0025724c.timer<=3600.f),
		csprintf(
			temporary,
			"Invalid camera command.\nF: (%f, %f, %f) U: (%f, %f, %f)\nP: (%f, %f, %f) O: (%f, %f, %f)\nD: %f V: (%f, %f, %f), FOV: %f, T: %f, FL: %d",
			result->forward.i,
			result->forward.j,
			result->forward.k,
			result->up.i,
			result->up.j,
			result->up.k,
			result->position.x,
			result->position.y,
			result->position.z,
			result->offset.i,
			result->offset.j,
			result->offset.k,
			result->depth,
			result->velocity.i,
			result->velocity.j,
			result->velocity.k,
			rdata_0025724c.field_of_view,
			rdata_0025724c.timer,
			result->flags));

	return;
}

/* ---------- private code */

#endif /* CHUPA_BLOOD_HALO_CAMERA_ORBITING */
