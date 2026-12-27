/* Blood adapter for camera/orbiting_camera.c. The facing, pitch/zoom clamps,
 * distance floor and camera command policy live in
 * games/halo_blood/camera/orbiting_camera.blood; host unit-camera, velocity and
 * director calls remain here and the original C implementation is in #else. */
#include "cseries/cseries.h"
#include "orbiting_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "camera/director.h"
#include "game/players.h"
#include "objects/objects.h"
#include "../../camera/orbiting_camera_abi.h"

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

