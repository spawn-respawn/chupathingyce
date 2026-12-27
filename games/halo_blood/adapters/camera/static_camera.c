/* Blood adapter for camera/static_camera.c. The static camera policy lives in
 * games/halo_blood/camera/static_camera.blood; this file keeps only the ABI bridge
 * and the original C fallback remains in #else. */
#include "camera/static_camera.h"
#include "../../camera/static_camera_abi.h"

void static_camera_new(
	struct static_camera *camera,
	real_point3d const *position,
	int32_t location,
	real_vector3d const *forward,
	real_vector3d const *up,
	real field_of_view,
	int32_t timer,
	int32_t flags)
{
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_forward;
	struct chupa_halo_camera_vector3 abi_up;

	abi_position.x = position->x;
	abi_position.y = position->y;
	abi_position.z = position->z;
	abi_forward.i = forward->i;
	abi_forward.j = forward->j;
	abi_forward.k = forward->k;
	abi_up.i = up->i;
	abi_up.j = up->j;
	abi_up.k = up->k;
	chupa_blood_halo_static_camera_new(
		(struct chupa_halo_static_camera *)camera, 1,
		&abi_position, 1, location,
		&abi_forward, 1, &abi_up, 1,
		field_of_view, timer, flags);
}

void static_camera_update(
	struct static_camera *camera,
	void const *action,
	struct camera_command *result)
{
	chupa_blood_halo_static_camera_update(
		(struct chupa_halo_static_camera *)camera, 1,
		(struct chupa_halo_camera_command *)result, 1,
		(uint64_t)(uintptr_t)action);
}

