#ifdef CHUPA_BLOOD_HALO_CAMERA_FLYING
/* Blood adapter for camera/flying_camera.c. The free-flying camera policy
 * lives in games/halo/blood/flying_camera.blood. This adapter only copies the
 * camera/action/result values and the rasterizer/forge host state into the
 * Blood ABI, then writes the consumed state back. The original C fallback
 * remains in #else. */
#include "flying_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "blood/flying_camera_abi.h"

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

#else
/*
FLYING_CAMERA.C

symbols in this file:
000779A0 0020:
	_flying_camera_new (0000)
000779C0 0050:
	_flying_camera_new_from_point_and_vector (0000)
00077A10 04b0:
	_flying_camera_update (0000)
00256E34 0026:
	??_C@_0CG@FECMEHCO@c?3?2halo?2SOURCE?2camera?2flying_cam@ (0000)
*/

/* ---------- headers */

#include "flying_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "rasterizer/rasterizer_console_vars.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

#ifndef HALO_CONSOLE_NO_FORGE
/* port: forge.c's, set while Forge's monitor flies */
extern int forge_monitor_flying;
#endif

/* ---------- public code */

void flying_camera_new(
	struct flying_camera *camera)
{
	camera->position.y = 0.f;
	camera->position.x = 0.f;
	camera->facing.yaw = 0.f;
	camera->facing.pitch = 0.f;
	camera->roll = 0.f;
	camera->field_of_view = DEGREES_TO_RADIANS(70);
	return;
}

void flying_camera_new_from_point_and_vector(
	struct flying_camera *camera,
	real_point3d const *position,
	real_vector3d const *forward)
{
	flying_camera_new(camera);
	camera->position = *position;
	euler_angles2d_from_vector3d(&camera->facing, forward);
	return;
}

void flying_camera_update(
	struct flying_camera *camera,
	struct flying_camera_action const *controls,
	struct camera_command *result)
{
	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 41, camera);
	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 42, controls);
	match_assert("c:\\halo\\SOURCE\\camera\\flying_camera.c", 43, result);

	if (controls->active)
	{
		camera->facing.yaw += controls->facing_delta.yaw;
		camera->facing.pitch = PIN(
			camera->facing.pitch + controls->facing_delta.pitch,
			-1.56765485f,
			1.56765485f);
		camera->roll += controls->facing_delta.roll;
	}

	if (rasterizer_debug_options.freeze_flying_camera > 0)
	{
		camera->facing.yaw = 0.f;
		camera->facing.pitch = 0.f;
		camera->roll = 0.f;
		rasterizer_debug_options.freeze_flying_camera--;
	}

	result->timer = 0.3f;
	vector3d_from_euler_angles2d(&result->forward, &camera->facing);
	observer_up_from_forward(&result->forward, &result->up);
	rotate_vector_about_axis(
		&result->up,
		&result->forward,
		sine(camera->roll),
		cosine(camera->roll));

	if (controls->active)
	{
		real cosine_yaw = cosine(camera->facing.yaw);
		real sine_yaw = sine(camera->facing.yaw);
		real_vector3d translation;
		real_point3d position;

		set_real_vector3d(
			&translation,
			cosine_yaw*controls->translation.i - sine_yaw*controls->translation.j,
			cosine_yaw*controls->translation.j + sine_yaw*controls->translation.i,
			controls->translation.k);
#ifndef HALO_CONSOLE_NO_FORGE
		/* port: Forge's monitor flies where it looks: the stick's forward
		along the camera's pitch too; the debug camera as before */
		if (forge_monitor_flying)
		{
			real cosine_pitch = cosine(camera->facing.pitch);
			real sine_pitch = sine(camera->facing.pitch);

			set_real_vector3d(
				&translation,
				cosine_pitch*cosine_yaw*controls->translation.i - sine_yaw*controls->translation.j,
				cosine_pitch*sine_yaw*controls->translation.i + cosine_yaw*controls->translation.j,
				sine_pitch*controls->translation.i + controls->translation.k);
		}
#endif
		position.x = camera->position.x + translation.i;
		position.y = camera->position.y + translation.j;
		position.z = camera->position.z + translation.k;
		camera->position = position;
	}

	result->position = camera->position;
	result->offset = *global_zero_vector3d;
	result->depth = 0.f;
	result->field_of_view = camera->field_of_view;
	result->flags = FLAG(_observer_command_valid_bit);

	match_vassert(
		"c:\\halo\\SOURCE\\camera\\flying_camera.c",
		149,
		!TEST_FLAG(result->flags, _observer_command_valid_bit) ||
		(valid_real_vector3d_axes2(&result->forward, &result->up) &&
			valid_real(result->position.x) && result->position.x>=-5000.f && result->position.x<=5000.f &&
			valid_real(result->position.y) && result->position.y>=-5000.f && result->position.y<=5000.f &&
			valid_real(result->position.z) && result->position.z>=-5000.f && result->position.z<=5000.f &&
			valid_real(result->offset.i) && result->offset.i>=-5000.f && result->offset.i<=5000.f &&
			valid_real(result->offset.j) && result->offset.j>=-5000.f && result->offset.j<=5000.f &&
			valid_real(result->offset.k) && result->offset.k>=-5000.f && result->offset.k<=5000.f &&
			valid_real_vector3d(&result->velocity) &&
			valid_real(result->depth) && result->depth>=0.f && result->depth<=5000.f &&
			valid_real(result->field_of_view) && result->field_of_view>=0.001f && result->field_of_view<=_pi / 2.f &&
			valid_real(result->timer) && result->timer>=0.f && result->timer<=3600.f),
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
			result->field_of_view,
			result->timer,
			result->flags));

	return;
}

/* ---------- private code */

#endif /* CHUPA_BLOOD_HALO_CAMERA_FLYING */
