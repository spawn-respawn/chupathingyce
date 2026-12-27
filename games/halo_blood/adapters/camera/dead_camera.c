/* Blood adapter for camera/dead_camera.c. The dead/spectator camera state,
 * timers, player switching and result command policy lives in
 * games/halo_blood/camera/dead_camera.blood; this file keeps only observer/player/
 * object/config/SPV3 host calls and the original C fallback remains in #else. */
#include "dead_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "spv3_mode.h"
#include "../../camera/dead_camera_abi.h"

/* ---------- constants */

enum
{
	_dead_camera_adapter_max_players = 128,
};

/* ---------- structures */

struct camera_control
{
	int32_t unknown0;
	real seconds_elapsed;
};

struct dead_camera_command
{
	int32_t flags;
	real_point3d position;
	real_vector3d offset;
	real depth;
	real field_of_view;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d velocity;
	real timer;
	byte position_flags;
	byte offset_flags;
	byte distance_flags;
	byte field_of_view_flags;
	byte orientation_flags;
	byte pad51[3];
	real position_timer;
	real offset_timer;
	real distance_timer;
	real field_of_view_timer;
	real orientation_timer;
};

typedef char dead_camera_command_size_assert[
	sizeof(struct dead_camera_command) == 0x68 ? 1 : -1];

typedef char dead_camera_adapter_camera_layout_assert[
	sizeof(struct chupa_halo_dead_camera) ==
	sizeof(struct dead_camera) ? 1 : -1];
typedef char dead_camera_adapter_control_layout_assert[
	sizeof(struct chupa_halo_dead_camera_control) ==
	sizeof(struct camera_control) ? 1 : -1];
typedef char dead_camera_adapter_command_layout_assert[
	sizeof(struct chupa_halo_camera_extended_command) ==
	sizeof(struct dead_camera_command) ? 1 : -1];

/* ---------- globals */

/* port_config.c's (port) */
const char *config_string(const char *name);
uint32_t config_changes(void);

/* ---------- private code */

static real dead_camera_multiplayer_switch_timer(
	void)
{
	static uint32_t read_at = (uint32_t)-1;
	static boolean stays = FALSE;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		stays = !csstrcmp(config_string("display.death_camera"), "body");
	}
	return stays ? FLT_MAX : 15.f;
}

/* ---------- public code */

void dead_camera_new(
	struct dead_camera *camera,
	short local_player_index,
	int32_t unit_index)
{
	struct observer_result const *observer;
	struct chupa_halo_dead_camera abi_camera;
	struct chupa_halo_dead_camera_new_input input;
	struct chupa_halo_camera_random rng;
	boolean engine_running = FALSE;
	real multiplayer_switch_timer = 15.f;
	int32_t player_index;

	match_assert("c:\\halo\\SOURCE\\camera\\dead_camera.c", 23, camera);
	observer = observer_get_camera(local_player_index);
	input.observer_position.x = observer->position.x;
	input.observer_position.y = observer->position.y;
	input.observer_position.z = observer->position.z;
	if (unit_index == NONE)
	{
		if (game_engine_running())
		{
			engine_running = TRUE;
			multiplayer_switch_timer = dead_camera_multiplayer_switch_timer();
		}
	}
	player_index = local_player_get_player_index(local_player_index);
	input.player_index = player_index;
	if (unit_index == NONE)
	{
		input.dead_unit_index = player_get(player_index)->dead_unit_index;
	}
	else
	{
		input.dead_unit_index = NONE;
	}
	input.game_engine_running = engine_running ? 1 : 0;
	input.pad1[0] = 0;
	input.pad1[1] = 0;
	input.pad1[2] = 0;
	input.multiplayer_switch_timer = multiplayer_switch_timer;
	csmemcpy(&abi_camera, camera, sizeof(abi_camera));
	rng.seed = *get_global_local_random_seed_address();
	chupa_blood_halo_dead_camera_new(
		&abi_camera, 1, local_player_index, unit_index, &input, 1, &rng, 1);
	*get_global_local_random_seed_address() = rng.seed;
	csmemcpy(camera, &abi_camera, sizeof(abi_camera));

	return;
}

void dead_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct dead_camera_command *result)
{
	struct object_datum *unit;
	struct chupa_halo_dead_camera abi_camera;
	struct chupa_halo_dead_camera_control abi_control;
	struct chupa_halo_dead_camera_update_input input;
	struct chupa_halo_dead_camera_player players[_dead_camera_adapter_max_players];
	struct chupa_halo_camera_extended_command abi_result;
	struct data_iterator iterator;
	struct player_datum *player;
	int32_t initial_unit_index;
	int32_t player_count;
	real switch_timer_after;

	initial_unit_index = camera->unit_index;
	unit = initial_unit_index == NONE
		? NULL
		: object_try_and_get(initial_unit_index);
	input.unit_found = unit != NULL ? 1 : 0;
	if (unit != NULL)
	{
		input.unit_bounding_sphere_center.x = unit->object.bounding_sphere_center.x;
		input.unit_bounding_sphere_center.y = unit->object.bounding_sphere_center.y;
		input.unit_bounding_sphere_center.z = unit->object.bounding_sphere_center.z;
	}
	else
	{
		input.unit_bounding_sphere_center.x = 0.f;
		input.unit_bounding_sphere_center.y = 0.f;
		input.unit_bounding_sphere_center.z = 0.f;
	}
	input.spv3_mode_active = spv3_mode_active() ? 1 : 0;
	if (input.spv3_mode_active != 0)
	{
		real_point3d const *p = unit != NULL
			? &unit->object.bounding_sphere_center
			: &camera->position;

		if (!(valid_real(p->x) && p->x >= -5000.f && p->x <= 5000.f &&
			valid_real(p->y) && p->y >= -5000.f && p->y <= 5000.f &&
			valid_real(p->z) && p->z >= -5000.f && p->z <= 5000.f))
		{
			static int32_t logged_unit_index = NONE;

			if (logged_unit_index != initial_unit_index)
			{
				spv3_mode_log("dead camera: the body left the world; the view stays where the player died");
				logged_unit_index = initial_unit_index;
			}
		}
	}
	input.pad4[0] = 0;
	input.pad4[1] = 0;
	input.pad4[2] = 0;
	input.pad4[3] = 0;
	input.game_time_paused = 0;
	input.game_engine_running = 0;
	input.multiplayer_switch_timer = 15.f;
	player_count = 0;
	switch_timer_after = MAX(0.f, camera->switch_timer - controls->seconds_elapsed);
	if (0.f == switch_timer_after)
	{
		input.game_time_paused = game_time_get_paused() ? 1 : 0;
		if (input.game_time_paused == 0)
		{
			data_iterator_new(&iterator, player_data);
			while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
			{
				if (player_count < _dead_camera_adapter_max_players)
				{
					players[player_count].index = iterator.datum_index;
					players[player_count].team_index = player->team_index;
					players[player_count].unit_index = player->unit_index;
					players[player_count].dead_unit_index = player->dead_unit_index;
					player_count++;
				}
			}
			if (game_engine_running())
			{
				input.game_engine_running = 1;
				input.multiplayer_switch_timer = dead_camera_multiplayer_switch_timer();
			}
		}
	}
	csmemcpy(&abi_camera, camera, sizeof(abi_camera));
	csmemcpy(&abi_control, controls, sizeof(abi_control));
	csmemcpy(&abi_result, result, sizeof(abi_result));
	chupa_blood_halo_dead_camera_update(
		&abi_camera, 1, &abi_control, 1, &input, 1,
		players, (size_t)player_count, &abi_result, 1);
	csmemcpy(camera, &abi_camera, sizeof(abi_camera));
	csmemcpy(result, &abi_result, sizeof(abi_result));

	return;
}

