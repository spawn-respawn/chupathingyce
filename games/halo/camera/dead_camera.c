#ifdef CHUPA_BLOOD_HALO_CAMERA_DEAD
/* Blood adapter for camera/dead_camera.c. The dead/spectator camera state,
 * timers, player switching and result command policy lives in
 * games/halo/blood/dead_camera.blood; this file keeps only observer/player/
 * object/config/SPV3 host calls and the original C fallback remains in #else. */
#include "dead_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "spv3_mode.h"
#include "blood/dead_camera_abi.h"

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

#else
/*
DEAD_CAMERA.C

symbols in this file:
000740B0 0070:
	_player_has_allies (0000)
00074120 00b0:
	_player_get_next_player_with_a_unit (0000)
000741D0 0120:
	_dead_camera_new (0000)
000742F0 04e0:
	_dead_camera_update (0000)
00256AE8 000c:
	_dead_camera_constants (0000)
00256AF4 0024:
	??_C@_0CE@LCNMEPOD@c?3?2halo?2SOURCE?2camera?2dead_camer@ (0000)
*/

/* ---------- headers */

#include "dead_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "spv3_mode.h" /* port: port/linux/game/spv3_mode.c */

/* ---------- constants */

/* ---------- macros */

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

struct dead_camera_constants
{
	real dead_timer;
	real multiplayer_switch_timer;
	real singleplayer_switch_timer;
};

/* ---------- prototypes */

static boolean player_has_allies(
	int32_t player_index);
static int32_t player_get_next_player_with_a_unit(
	int32_t player_index,
	int32_t old_player_index,
	boolean match_team);

/* ---------- globals */

static struct dead_camera_constants const dead_camera_constants =
{
	3.f,
	15.f,
	3.f
};

/* port_config.c's (port) */
const char *config_string(const char *name);
uint32_t config_changes(void);

/* ---------- private code */

/* port: how long a multiplayer death camera watches before it moves on to
another player: the original 15 seconds, or for ever with
display.death_camera "body" (only this machine's view) */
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
	return stays ? FLT_MAX : dead_camera_constants.multiplayer_switch_timer;
}

/* ---------- public code */

void dead_camera_new(
	struct dead_camera *camera,
	short local_player_index,
	int32_t unit_index)
{
	struct observer_result const *observer = observer_get_camera(local_player_index);
	real pitch;
	real switch_timer;

	match_assert("c:\\halo\\SOURCE\\camera\\dead_camera.c", 23, camera);
	camera->position = observer->position;
	camera->field_of_view = DEGREES_TO_RADIANS(70.f);
	camera->distance = real_local_random_range(2.f, 6.f);
	camera->facing.yaw = real_local_random_range(0.f, 2.f * _pi);
	pitch = real_local_random_range(0.47123894f, 1.0995574f);
	camera->facing.pitch = -pitch;
	camera->timer = dead_camera_constants.dead_timer;
	if (unit_index != NONE)
	{
		switch_timer = FLT_MAX;
	}
	else
	{
		switch_timer = game_engine_running()
			? dead_camera_multiplayer_switch_timer()
			: dead_camera_constants.singleplayer_switch_timer;
	}
	camera->switch_timer = switch_timer;
	camera->player_index = local_player_get_player_index(local_player_index);
	camera->unit_index = unit_index == NONE
		? player_get(camera->player_index)->dead_unit_index
		: unit_index;
	camera->current_player_index = camera->player_index;

	return;
}

void dead_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct dead_camera_command *result)
{
	struct object_datum *unit;

	unit = camera->unit_index == NONE
		? NULL
		: object_try_and_get(camera->unit_index);
	if (unit)
	{
		result->position = unit->object.bounding_sphere_center;
	}
	else
	{
		result->position = camera->position;
	}
	/* port: SPV3's trap for cheat_all_weapons (cheats.c) throws the dead
	body about 1e12 units out of the world. Halo PC's release build has no
	check here and goes on; in SPV3 mode the camera stays at the last place
	the body was in the world (where the player died) instead of halting.
	Stock maps keep the check. */
	if (spv3_mode_active())
	{
		real_point3d const *p = &result->position;

		if (valid_real(p->x) && p->x >= -5000.f && p->x <= 5000.f &&
			valid_real(p->y) && p->y >= -5000.f && p->y <= 5000.f &&
			valid_real(p->z) && p->z >= -5000.f && p->z <= 5000.f)
		{
			camera->position = *p;
		}
		else
		{
			static int32_t logged_unit_index = NONE;

			if (logged_unit_index != camera->unit_index)
			{
				spv3_mode_log("dead camera: the body left the world; the view stays where the player died");
				logged_unit_index = camera->unit_index;
			}
			result->position = camera->position;
		}
	}

	result->depth = camera->distance;
	vector3d_from_euler_angles2d(&result->forward, &camera->facing);
	observer_up_from_forward(&result->forward, &result->up);
	result->field_of_view = camera->field_of_view;
	result->offset = *global_zero_vector3d;
	result->velocity = *global_zero_vector3d;
	result->flags = FLAG(0);
	result->timer = MAX(0.f, camera->timer);
	result->position_timer = 0.f;
	result->position_flags = 3;

	if (camera->timer == dead_camera_constants.dead_timer)
	{
		result->depth = 0.5f;
		result->distance_timer = 0.f;
		result->distance_flags = 3;
	}

	camera->timer -= controls->seconds_elapsed;
	camera->switch_timer = MAX(
		0.f,
		camera->switch_timer - controls->seconds_elapsed);

	if (0.f == camera->switch_timer && !game_time_get_paused())
	{
		int32_t next_player_index;
		int32_t next_unit_index;
		boolean match_team;

		match_team = player_has_allies(camera->player_index);
		next_player_index = player_get_next_player_with_a_unit(
			camera->player_index,
			camera->current_player_index,
			match_team);
		camera->current_player_index = next_player_index;

		if (next_player_index != NONE)
		{
			next_unit_index = player_get(next_player_index)->unit_index;
		}
		else
		{
			next_unit_index = NONE;
		}
		/* With no living player, keep observing the dead unit/current position. */

		if (next_unit_index != camera->unit_index && next_unit_index != NONE)
		{
			camera->timer = dead_camera_constants.dead_timer;
			camera->unit_index = next_unit_index;
		}

		camera->switch_timer = game_engine_running()
			? dead_camera_multiplayer_switch_timer()
			: dead_camera_constants.singleplayer_switch_timer;
	}

	match_vassert(
		"c:\\halo\\SOURCE\\camera\\dead_camera.c",
		158,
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

static boolean player_has_allies(
	int32_t player_index)
{
	struct data_iterator iterator;
	struct player_datum *player;
	int32_t team_index;
	boolean found;

	team_index = player_get(player_index)->team_index;
	found = FALSE;
	data_iterator_new(&iterator, player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.datum_index != player_index && player->team_index == team_index)
		{
			found = TRUE;
			break;
		}
	}

	return found;
}

static int32_t player_get_next_player_with_a_unit(
	int32_t player_index,
	int32_t old_player_index,
	boolean match_team)
{
	struct data_iterator iterator;
	struct player_datum *player;
	int32_t first_player_index;
	int32_t next_player_index;
	int32_t team_index;

	team_index = match_team ? player_get(player_index)->team_index : NONE;
	first_player_index = NONE;
	data_iterator_new(&iterator, player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.datum_index != player_index &&
			player->unit_index != NONE &&
			(!match_team || player->team_index == team_index))
		{
			if (first_player_index == NONE)
			{
				first_player_index = iterator.datum_index;
			}
			else if ((iterator.datum_index & 0xFFFF) >
				(old_player_index & 0xFFFF))
			{
				first_player_index = iterator.datum_index;
				break;
			}
		}
	}

	next_player_index = first_player_index == NONE
		? old_player_index
		: first_player_index;
	return next_player_index;
}

#endif /* CHUPA_BLOOD_HALO_CAMERA_DEAD */
