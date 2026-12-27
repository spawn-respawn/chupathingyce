/* Blood adapter for camera/flying_camera.c. The free-flying camera policy
 * lives in games/halo_blood/camera/flying_camera.blood. This adapter only copies the
 * camera/action/result values and the rasterizer/forge host state into the
 * Blood ABI, then writes the consumed state back. The original C fallback
 * remains in #else. */
#include "flying_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "../../camera/flying_camera_abi.h"

#ifndef HALO_CONSOLE_NO_FORGE
/* port: forge.c's, set while Forge's monitor flies */
extern int forge_monitor_flying;
#endif

static void flying_camera_adapter_camera_to_abi(
	struct flying_camera const *source,
	struct chupa_halo_flying_camera *destination)
{
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->facing.yaw = source->facing.yaw;
	destination->facing.pitch = source->facing.pitch;
	destination->roll = source->roll;
	destination->field_of_view = source->field_of_view;
}

static void flying_camera_adapter_camera_from_abi(
	struct chupa_halo_flying_camera const *source,
	struct flying_camera *destination)
{
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->facing.yaw = source->facing.yaw;
	destination->facing.pitch = source->facing.pitch;
	destination->roll = source->roll;
	destination->field_of_view = source->field_of_view;
}

static void flying_camera_adapter_action_to_abi(
	struct flying_camera_action const *source,
	struct chupa_halo_flying_camera_action *destination)
{
	int32_t index;

	destination->local_player_index = source->local_player_index;
	destination->active = source->active;
	for (index = 0; index < 5; index++)
		destination->pad3[index] = source->pad3[index];
	destination->facing_delta.yaw = source->facing_delta.yaw;
	destination->facing_delta.pitch = source->facing_delta.pitch;
	destination->facing_delta.roll = source->facing_delta.roll;
	destination->translation.i = source->translation.i;
	destination->translation.j = source->translation.j;
	destination->translation.k = source->translation.k;
	destination->wheel_delta = source->wheel_delta;
}

static void flying_camera_adapter_command_to_abi(
	struct camera_command const *source,
	struct chupa_halo_camera_command *destination)
{
	destination->flags = source->flags;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->offset.i = source->offset.i;
	destination->offset.j = source->offset.j;
	destination->offset.k = source->offset.k;
	destination->depth = source->depth;
	destination->field_of_view = source->field_of_view;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
	destination->up.i = source->up.i;
	destination->up.j = source->up.j;
	destination->up.k = source->up.k;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->timer = source->timer;
}

static void flying_camera_adapter_command_from_abi(
	struct chupa_halo_camera_command const *source,
	struct camera_command *destination)
{
	destination->flags = source->flags;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->offset.i = source->offset.i;
	destination->offset.j = source->offset.j;
	destination->offset.k = source->offset.k;
	destination->depth = source->depth;
	destination->field_of_view = source->field_of_view;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
	destination->up.i = source->up.i;
	destination->up.j = source->up.j;
	destination->up.k = source->up.k;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->timer = source->timer;
}

void flying_camera_new(
	struct flying_camera *camera)
{
	struct chupa_halo_flying_camera abi_camera;

	flying_camera_adapter_camera_to_abi(camera, &abi_camera);
	chupa_blood_halo_flying_camera_new(&abi_camera, 1);
	flying_camera_adapter_camera_from_abi(&abi_camera, camera);
}

void flying_camera_new_from_point_and_vector(
	struct flying_camera *camera,
	real_point3d const *position,
	real_vector3d const *forward)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_forward;

	flying_camera_adapter_camera_to_abi(camera, &abi_camera);
	abi_position.x = position->x;
	abi_position.y = position->y;
	abi_position.z = position->z;
	abi_forward.i = forward->i;
	abi_forward.j = forward->j;
	abi_forward.k = forward->k;
	chupa_blood_halo_flying_camera_new_from_point_and_vector(
		&abi_camera, 1, &abi_position, 1, &abi_forward, 1);
	flying_camera_adapter_camera_from_abi(&abi_camera, camera);
}

void flying_camera_update(
	struct flying_camera *camera,
	struct flying_camera_action const *controls,
	struct camera_command *result)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_flying_camera_action abi_controls;
	struct chupa_halo_camera_command abi_result;
	struct chupa_halo_flying_camera_env abi_env;

	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 41, camera);
	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 42, controls);
	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 43, result);

	flying_camera_adapter_camera_to_abi(camera, &abi_camera);
	flying_camera_adapter_action_to_abi(controls, &abi_controls);
	flying_camera_adapter_command_to_abi(result, &abi_result);
	abi_env.freeze_flying_camera =
		rasterizer_debug_options.freeze_flying_camera;
#ifndef HALO_CONSOLE_NO_FORGE
	abi_env.forge_monitor_flying = forge_monitor_flying ? 1 : 0;
#else
	abi_env.forge_monitor_flying = 0;
#endif
	chupa_blood_halo_flying_camera_update(
		&abi_camera, 1, &abi_controls, 1, &abi_result, 1, &abi_env, 1);
	flying_camera_adapter_camera_from_abi(&abi_camera, camera);
	flying_camera_adapter_command_from_abi(&abi_result, result);
	rasterizer_debug_options.freeze_flying_camera =
		abi_env.freeze_flying_camera;
}

