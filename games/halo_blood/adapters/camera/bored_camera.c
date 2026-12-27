/* Blood adapter for camera/bored_camera.c. The boredom timer, random look
 * direction, shot timing and command validation policy live in
 * games/halo_blood/camera/bored_camera.blood; this file gathers the player, time and
 * random host state and performs the debug-assert side effect. The original C
 * fallback remains verbatim in #else. */
#include "bored_camera.h"
#include "camera/static_camera.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "math/real_math.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "../../camera/bored_camera_abi.h"

struct camera_action
{
	short local_player_index;
};

struct unit_camera_track
{
	struct tag_reference track;
	int32_t unused[3];
};

static void bored_camera_abi_load(
	struct chupa_halo_bored_camera *abi,
	struct bored_camera const *camera)
{
	abi->last_update_milliseconds = camera->last_update_milliseconds;
	abi->timer_milliseconds = camera->timer_milliseconds;
	abi->boredom_count = camera->boredom_count;
}

static void bored_camera_abi_store(
	struct bored_camera *camera,
	struct chupa_halo_bored_camera const *abi)
{
	camera->last_update_milliseconds = abi->last_update_milliseconds;
	camera->timer_milliseconds = abi->timer_milliseconds;
	camera->boredom_count = abi->boredom_count;
}

static void bored_camera_command_abi_load(
	struct chupa_halo_camera_command *abi,
	struct camera_command const *result)
{
	abi->flags = result->flags;
	abi->position.x = result->position.x;
	abi->position.y = result->position.y;
	abi->position.z = result->position.z;
	abi->offset.i = result->offset.i;
	abi->offset.j = result->offset.j;
	abi->offset.k = result->offset.k;
	abi->depth = result->depth;
	abi->field_of_view = result->field_of_view;
	abi->forward.i = result->forward.i;
	abi->forward.j = result->forward.j;
	abi->forward.k = result->forward.k;
	abi->up.i = result->up.i;
	abi->up.j = result->up.j;
	abi->up.k = result->up.k;
	abi->velocity.i = result->velocity.i;
	abi->velocity.j = result->velocity.j;
	abi->velocity.k = result->velocity.k;
	abi->timer = result->timer;
}

static void bored_camera_command_abi_store(
	struct camera_command *result,
	struct chupa_halo_camera_command const *abi)
{
	result->flags = abi->flags;
	result->position.x = abi->position.x;
	result->position.y = abi->position.y;
	result->position.z = abi->position.z;
	result->offset.i = abi->offset.i;
	result->offset.j = abi->offset.j;
	result->offset.k = abi->offset.k;
	result->depth = abi->depth;
	result->field_of_view = abi->field_of_view;
	result->forward.i = abi->forward.i;
	result->forward.j = abi->forward.j;
	result->forward.k = abi->forward.k;
	result->up.i = abi->up.i;
	result->up.j = abi->up.j;
	result->up.k = abi->up.k;
	result->velocity.i = abi->velocity.i;
	result->velocity.j = abi->velocity.j;
	result->velocity.k = abi->velocity.k;
	result->timer = abi->timer;
}

void bored_camera_new(
	struct bored_camera *camera)
{
	struct chupa_halo_bored_camera abi_camera;

	bored_camera_abi_load(&abi_camera, camera);
	chupa_blood_halo_bored_camera_new(&abi_camera, 1, system_milliseconds());
	bored_camera_abi_store(camera, &abi_camera);
}

void bored_camera_update(
	struct bored_camera *camera,
	struct camera_action const *action,
	struct camera_command *result)
{
	struct chupa_halo_bored_camera abi_camera;
	struct chupa_halo_bored_camera_action abi_action;
	struct chupa_halo_bored_camera_input abi_input;
	struct chupa_halo_camera_random abi_rng;
	struct chupa_halo_camera_command abi_result;
	struct player_control_unit_camera_info camera_info;
	real_euler_angles2d const *facing_angles;
	real_point3d unit_camera_position;
	int32_t aiming_unit_index;
	uint32_t *local_random_seed;
	uint32_t now;
	bool command_valid;

	now = system_milliseconds();
	match_assert("c:\\halo\\SOURCE\\camera\\bored_camera.c", 51, camera);
	match_assert("c:\\halo\\SOURCE\\camera\\bored_camera.c", 52, result);

	aiming_unit_index = player_control_get_aiming_unit_index(
		action->local_player_index);
	camera_info.camera = NULL;
	camera_info.position.x = 0.0f;
	camera_info.position.y = 0.0f;
	camera_info.position.z = 0.0f;
	player_control_get_unit_camera_info(
		action->local_player_index, &camera_info);

	abi_action.local_player_index = action->local_player_index;
	abi_input.now_milliseconds = now;
	abi_input.aiming_unit_index = aiming_unit_index;
	abi_input.camera_info_position.x = camera_info.position.x;
	abi_input.camera_info_position.y = camera_info.position.y;
	abi_input.camera_info_position.z = camera_info.position.z;
	abi_input.facing_angles.yaw = 0.0f;
	abi_input.facing_angles.pitch = 0.0f;

	if (aiming_unit_index != NONE)
	{
		if (camera_info.camera != NULL &&
			camera_info.camera->unit_camera_tracks.count)
		{
			TAG_BLOCK_GET_ELEMENT(
				&camera_info.camera->unit_camera_tracks,
				0,
				struct unit_camera_track);
		}

		facing_angles = player_control_get_facing_angles(
			action->local_player_index);
		if (facing_angles != NULL)
		{
			abi_input.facing_angles.yaw = facing_angles->yaw;
			abi_input.facing_angles.pitch = facing_angles->pitch;
		}

		unit_get_camera_position(aiming_unit_index, &unit_camera_position);
	}

	local_random_seed = get_global_local_random_seed_address();
	abi_rng.seed = *local_random_seed;
	bored_camera_abi_load(&abi_camera, camera);
	bored_camera_command_abi_load(&abi_result, result);

	command_valid = chupa_blood_halo_bored_camera_update_checked(
		&abi_camera, 1, &abi_action, 1, &abi_input, 1, &abi_rng, 1,
		&abi_result, 1);

	*local_random_seed = abi_rng.seed;
	bored_camera_abi_store(camera, &abi_camera);
	bored_camera_command_abi_store(result, &abi_result);

	if (!command_valid)
	{
		int32_t flags = result->flags;

		display_assert(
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
				flags),
			"c:\\halo\\SOURCE\\camera\\bored_camera.c",
			95,
			TRUE);
		system_exit(-1);
	}
}

boolean is_bored(
	void)
{
	return chupa_blood_halo_is_bored() != 0;
}

boolean is_still_bored(
	void)
{
	return chupa_blood_halo_is_still_bored() != 0;
}

