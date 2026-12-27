/* Blood adapter for camera/observer.c. The observer command, kinematics,
 * penetration, postcheck and camera state policy lives in
 * games/halo_blood/camera/observer.blood; this translation unit keeps the
 * exact C symbols, per-local-player pending command pointers/tick velocity
 * averages and the player/scenario/collision/predicted-resource host side
 * effects. */
#include "cseries/cseries.h"
#include "camera/observer.h"

#include "game/players.h"
#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
#include "game/game.h"
#endif
#include "networking/network_connection.h"
#include "cache/predicted_resources.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "stubbs_mode.h"

#include "../../camera/observer_abi.h"

/* ---------- constants ---------- */

#define CAMERA_OBSERVER_SAFE_DISTANCE 0.02f
#define CAMERA_OBSERVER_SIGNATURE 0x72616421
#define CAMERA_OBSERVER_COMMAND_FREEZE_CAMERA_BIT 32

/* ---------- private state ---------- */

static struct chupa_halo_observer_state observer_states[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static struct observer_result observer_results[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static struct observer_command *observer_pending_commands[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static struct chupa_halo_observer_tick_velocity observer_tick_velocities[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];

/* ---------- ABI conversion helpers ---------- */

static void observer_adapter_point_to_abi(
	real_point3d const *source,
	struct chupa_halo_camera_point3 *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void observer_adapter_point_from_abi(
	real_point3d *destination,
	struct chupa_halo_camera_point3 const *source)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void observer_adapter_vector_to_abi(
	real_vector3d const *source,
	struct chupa_halo_camera_vector3 *destination)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void observer_adapter_vector_from_abi(
	real_vector3d *destination,
	struct chupa_halo_camera_vector3 const *source)
{
	destination->i = source->i;
	destination->j = source->j;
	destination->k = source->k;
}

static void observer_adapter_location_to_abi(
	struct chupa_halo_observer_location *destination,
	struct location const *source)
{
	destination->leaf_index = source->leaf_index;
	destination->cluster_index = source->cluster_index;
	destination->bonus = source->bonus;
}

static void observer_adapter_location_from_abi(
	struct location *destination,
	struct chupa_halo_observer_location const *source)
{
	destination->leaf_index = source->leaf_index;
	destination->cluster_index = source->cluster_index;
	destination->bonus = source->bonus;
}

static void observer_adapter_result_from_abi(
	struct observer_result *destination,
	struct chupa_halo_observer_result const *source)
{
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->location.leaf_index = source->location.leaf_index;
	destination->location.cluster_index = source->location.cluster_index;
	destination->location.bonus = source->location.bonus;
	destination->velocity.i = source->velocity.i;
	destination->velocity.j = source->velocity.j;
	destination->velocity.k = source->velocity.k;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
	destination->up.i = source->up.i;
	destination->up.j = source->up.j;
	destination->up.k = source->up.k;
	destination->field_of_view = source->field_of_view;
}

static void observer_adapter_command_to_abi(
	struct observer_command const *source,
	struct chupa_halo_camera_extended_command *destination)
{
	destination->flags = source->flags;
	destination->position.x = source->focus_position.x;
	destination->position.y = source->focus_position.y;
	destination->position.z = source->focus_position.z;
	destination->offset.i = source->focus_offset.i;
	destination->offset.j = source->focus_offset.j;
	destination->offset.k = source->focus_offset.k;
	destination->depth = source->focus_distance;
	destination->field_of_view = source->field_of_view;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
	destination->up.i = source->up.i;
	destination->up.j = source->up.j;
	destination->up.k = source->up.k;
	destination->velocity.i = source->focus_velocity.i;
	destination->velocity.j = source->focus_velocity.j;
	destination->velocity.k = source->focus_velocity.k;
	destination->timer = source->timer;
	destination->position_flags = source->parameter_flags[0];
	destination->offset_flags = source->parameter_flags[1];
	destination->distance_flags = source->parameter_flags[2];
	destination->field_of_view_flags = source->parameter_flags[3];
	destination->orientation_flags = source->parameter_flags[4];
	destination->pad51[0] = source->pad51[0];
	destination->pad51[1] = source->pad51[1];
	destination->pad51[2] = source->pad51[2];
	destination->position_timer = source->parameter_timers[0];
	destination->offset_timer = source->parameter_timers[1];
	destination->distance_timer = source->parameter_timers[2];
	destination->field_of_view_timer = source->parameter_timers[3];
	destination->orientation_timer = source->parameter_timers[4];
}

static void observer_adapter_command_from_abi(
	struct observer_command *destination,
	struct chupa_halo_camera_extended_command const *source)
{
	destination->flags = source->flags;
	destination->focus_position.x = source->position.x;
	destination->focus_position.y = source->position.y;
	destination->focus_position.z = source->position.z;
	destination->focus_offset.i = source->offset.i;
	destination->focus_offset.j = source->offset.j;
	destination->focus_offset.k = source->offset.k;
	destination->focus_distance = source->depth;
	destination->field_of_view = source->field_of_view;
	destination->forward.i = source->forward.i;
	destination->forward.j = source->forward.j;
	destination->forward.k = source->forward.k;
	destination->up.i = source->up.i;
	destination->up.j = source->up.j;
	destination->up.k = source->up.k;
	destination->focus_velocity.i = source->velocity.i;
	destination->focus_velocity.j = source->velocity.j;
	destination->focus_velocity.k = source->velocity.k;
	destination->timer = source->timer;
	destination->parameter_flags[0] = source->position_flags;
	destination->parameter_flags[1] = source->offset_flags;
	destination->parameter_flags[2] = source->distance_flags;
	destination->parameter_flags[3] = source->field_of_view_flags;
	destination->parameter_flags[4] = source->orientation_flags;
	destination->pad51[0] = source->pad51[0];
	destination->pad51[1] = source->pad51[1];
	destination->pad51[2] = source->pad51[2];
	destination->parameter_timers[0] = source->position_timer;
	destination->parameter_timers[1] = source->offset_timer;
	destination->parameter_timers[2] = source->distance_timer;
	destination->parameter_timers[3] = source->field_of_view_timer;
	destination->parameter_timers[4] = source->orientation_timer;
}

static struct chupa_halo_observer_state *observer_adapter_get(
	short local_player_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\camera\\observer.c",
		0x72,
		local_player_index >= 0 &&
			local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	return &observer_states[local_player_index];
}

static void observer_adapter_sync_result(short local_player_index)
{
	observer_adapter_result_from_abi(
		&observer_results[local_player_index],
		&observer_states[local_player_index].result);
}

static void observer_adapter_clear_state(short local_player_index)
{
	struct chupa_halo_observer_state *state = observer_adapter_get(local_player_index);
	struct chupa_halo_camera_vector3 forward;
	struct chupa_halo_camera_vector3 up;
	struct chupa_halo_camera_point3 origin;
	struct chupa_halo_camera_vector3 zero;

	observer_adapter_vector_to_abi(global_forward3d, &forward);
	observer_adapter_vector_to_abi(global_up3d, &up);
	observer_adapter_point_to_abi(global_origin3d, &origin);
	observer_adapter_vector_to_abi(global_zero_vector3d, &zero);
	chupa_blood_halo_observer_state_clear(
		state, 1, &forward, 1, &up, 1, &origin, 1, &zero, 1);
	observer_adapter_sync_result(local_player_index);
}

#ifndef HALO_CONSOLE_NO_DEBUG_ASSERTS
static void observer_adapter_assert_valid_command(
	struct chupa_halo_camera_extended_command const *command,
	int32_t line)
{
	if (!chupa_blood_halo_observer_command_valid(command, 1))
	{
		display_assert(
			csprintf(
				temporary,
				"Invalid camera command.\nF: (%f, %f, %f) U: (%f, %f, %f)\nP: (%f, %f, %f) O: (%f, %f, %f)\nD: %f V: (%f, %f, %f), FOV: %f, T: %f, FL: %d",
				command->forward.i,
				command->forward.j,
				command->forward.k,
				command->up.i,
				command->up.j,
				command->up.k,
				command->position.x,
				command->position.y,
				command->position.z,
				command->offset.i,
				command->offset.j,
				command->offset.k,
				command->depth,
				command->velocity.i,
				command->velocity.j,
				command->velocity.k,
				command->field_of_view,
				command->timer,
				command->flags),
			"c:\\halo\\SOURCE\\camera\\observer.c",
			line,
			TRUE);
		system_exit(-1);
	}
}
#endif

static boolean observer_adapter_collision_test_with_t(
	real_point3d const *point0,
	real_point3d const *point1,
	real *t,
	boolean ignore_media)
{
	uint32_t flags = chupa_blood_halo_observer_collision_flags(
		ignore_media ? 1 : 0, stubbs_mode_active() ? 1 : 0);
	real_vector3d vector;
	struct collision_result collision;
	boolean result = FALSE;

	match_assert(
		"c:\\halo\\SOURCE\\camera\\observer.c",
		0x4B4,
		global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
	global_current_collision_users[global_current_collision_user_depth++] = _collision_user_observer;

	vector_from_points3d(point0, point1, &vector);
	if (collision_test_vector(flags, point0, &vector, NONE, &collision))
	{
		*t = collision.t;
		result = TRUE;
	}

	match_assert(
		"c:\\halo\\SOURCE\\camera\\observer.c",
		0x4BA,
		global_current_collision_user_depth > 1);
	global_current_collision_user_depth--;

	return result;
}

/* ---------- public code ---------- */

void observer_initialize(
	void)
{
	chupa_blood_halo_observer_initialize();
	return;
}

void observer_dispose_from_old_map(
	void)
{
	chupa_blood_halo_observer_dispose_from_old_map();
	return;
}

void observer_initialize_for_new_map(
	void)
{
	short local_player_index;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		local_player_index++)
	{
		observer_adapter_clear_state(local_player_index);
	}

	return;
}

void observer_reconnect_to_structure_bsp(
	void)
{
	short local_player_index;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct chupa_halo_observer_state *state = observer_adapter_get(local_player_index);
			real_point3d position;
			struct location location;

			observer_adapter_point_from_abi(&position, &state->result.position);
			observer_adapter_location_from_abi(&location, &state->result.location);
			scenario_location_from_point(&location, &position);
			observer_adapter_location_to_abi(&state->result.location, &location);
			observer_adapter_sync_result(local_player_index);
		}
	}

	return;
}

void observer_obsolete_position(
	short local_player_index)
{
	observer_adapter_clear_state(local_player_index);
	return;
}

struct observer_result const *observer_get_camera(
	short local_player_index)
{
	struct observer_result const *result = NULL;

	if (local_player_index != NONE)
	{
		struct chupa_halo_observer_state *state = observer_adapter_get(local_player_index);

		(void)state;
		result = &observer_results[local_player_index];

		match_assert(
			"c:\\halo\\SOURCE\\camera\\observer.c",
			0x12D,
			observer_results[local_player_index].location.cluster_index >= NONE &&
				observer_results[local_player_index].location.cluster_index < global_structure_bsp_get()->clusters.count);
	}

	return result;
}

boolean observer_command_has_finished(
	short local_player_index)
{
	struct chupa_halo_observer_state *state = observer_adapter_get(local_player_index);

	return chupa_blood_halo_observer_command_has_finished(&state->last_command, 1)
		? TRUE : FALSE;
}

#ifdef HALO_PORT_FRAMES_BETWEEN_TICKS
void observer_get_tick_velocity(
	short local_player_index,
	real_vector3d *velocity)
{
	struct chupa_halo_camera_vector3 abi_velocity;

	chupa_blood_halo_observer_state_get_tick_velocity(
		&observer_tick_velocities[local_player_index], 1,
		&observer_states[local_player_index], 1,
		&abi_velocity, 1);
	observer_adapter_vector_from_abi(velocity, &abi_velocity);

	return;
}

boolean observer_get_focus(
	short local_player_index,
	real_point3d *focus)
{
	struct chupa_halo_camera_point3 abi_focus;
	bool gliding;

	gliding = chupa_blood_halo_observer_get_focus(
		&observer_states[local_player_index].kinematics, 1,
		&observer_states[local_player_index].last_command, 1,
		&abi_focus, 1);
	observer_adapter_point_from_abi(focus, &abi_focus);

	return gliding ? TRUE : FALSE;
}
#endif

void observer_up_from_forward(
	real_vector3d const *forward,
	real_vector3d *up)
{
	struct chupa_halo_camera_vector3 abi_forward;
	struct chupa_halo_camera_vector3 abi_up;

	observer_adapter_vector_to_abi(forward, &abi_forward);
	chupa_blood_halo_observer_up_from_forward(
		&abi_forward, 1, &abi_up, 1);
	observer_adapter_vector_from_abi(up, &abi_up);

	return;
}

void observer_set_camera(
	short local_player_index,
	struct observer_command *command)
{
	struct chupa_halo_observer_state *state;
	struct chupa_halo_camera_extended_command abi_command;

	state = observer_adapter_get(local_player_index);
	if (command == NULL)
	{
#ifndef HALO_CONSOLE_NO_DEBUG_ASSERTS
		if (chupa_blood_halo_observer_command_valid(NULL, 0))
		{
			display_assert(
				"Invalid camera command.",
				"c:\\halo\\SOURCE\\camera\\observer.c",
				0xE9,
				TRUE);
			system_exit(-1);
		}
#endif
		return;
	}

	observer_adapter_command_to_abi(command, &abi_command);
#ifndef HALO_CONSOLE_NO_DEBUG_ASSERTS
	observer_adapter_assert_valid_command(&abi_command, 0xE9);
#endif
	observer_pending_commands[local_player_index] = command;
	chupa_blood_halo_observer_state_set_camera(
		state, 1, &abi_command, 1);
	observer_adapter_command_from_abi(command, &abi_command);

	return;
}

void observer_update(
	real time_delta_sec)
{
	short local_player_index;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct chupa_halo_observer_state *state = observer_adapter_get(local_player_index);
			struct observer_command *pending_command = observer_pending_commands[local_player_index];
			struct chupa_halo_camera_extended_command abi_pending;
			struct chupa_halo_observer_frame frame;
			struct chupa_halo_observer_postcheck_prepared prepared;
			struct chupa_halo_observer_penetration_state penetration;
			struct chupa_halo_camera_point3 abi_raw_position;
			real_point3d raw_position;
			struct location location;
			struct location final_location;
			struct chupa_halo_observer_location abi_location;
			real focus_distance;
			real water_depth;

			match_assert(
				"c:\\halo\\SOURCE\\camera\\observer.c",
				0x108,
				state->header_signature == CAMERA_OBSERVER_SIGNATURE &&
					state->trailer_signature == CAMERA_OBSERVER_SIGNATURE);
			match_assert(
				"c:\\halo\\SOURCE\\camera\\observer.c",
				0x109,
				state->updated_for_frame == 0);

			observer_adapter_command_to_abi(pending_command, &abi_pending);
#ifndef HALO_CONSOLE_NO_DEBUG_ASSERTS
			observer_adapter_assert_valid_command(&abi_pending, 0x172);
			if (time_delta_sec != 0.0f &&
				(abi_pending.flags & CAMERA_OBSERVER_COMMAND_FREEZE_CAMERA_BIT) == 0)
			{
				struct chupa_halo_camera_extended_command abi_last;
				observer_adapter_command_to_abi((struct observer_command const *)&state->last_command, &abi_last);
				observer_adapter_assert_valid_command(&abi_last, 0x1F6);
			}
#endif
			chupa_blood_halo_observer_state_begin_frame(
				state, 1, &abi_pending, 1, time_delta_sec, &frame, 1);
			observer_adapter_command_from_abi(pending_command, &abi_pending);

			chupa_blood_halo_observer_state_postcheck_prepare(
				state, 1, &prepared, 1);
			focus_distance = prepared.focus_distance;
			if (prepared.obstruction_check != 0)
			{
				real_point3d focus_point;
				struct location focus_location;
				boolean ignore_media;

				observer_adapter_point_from_abi(&focus_point, &prepared.focus_position);
				scenario_location_from_point(&focus_location, &focus_point);
				ignore_media = scenario_location_underwater(
					&focus_location, &focus_point, NULL);

				chupa_blood_halo_observer_penetration_begin(
					&prepared.focus_position, 1,
					&prepared.forward, 1,
					&prepared.up, 1,
					focus_distance,
					CAMERA_OBSERVER_SAFE_DISTANCE,
					ignore_media ? 1 : 0,
					&penetration, 1);
				while (penetration.stage != CHUPA_HALO_OBSERVER_PENETRATION_STAGE_DONE)
				{
					real_point3d query_origin;
					real_point3d query_destination;
					real collision_t = 0.0f;
					boolean hit;

					observer_adapter_point_from_abi(&query_origin, &penetration.query_origin);
					observer_adapter_point_from_abi(&query_destination, &penetration.query_destination);
					hit = observer_adapter_collision_test_with_t(
						&query_origin, &query_destination, &collision_t,
						penetration.ignore_media != 0 ? TRUE : FALSE);
					chupa_blood_halo_observer_penetration_accept(
						&penetration, 1, hit ? 1 : 0, collision_t);
				}
				focus_distance = penetration.distance;
			}

			chupa_blood_halo_observer_postcheck_position(
				&prepared, 1, focus_distance, &abi_raw_position, 1);
			observer_adapter_point_from_abi(&raw_position, &abi_raw_position);
			scenario_location_from_point(&location, &raw_position);

			final_location.leaf_index = state->result.location.leaf_index;
			final_location.cluster_index = state->result.location.cluster_index;
			final_location.bonus = state->result.location.bonus;
			if (location.cluster_index != NONE)
			{
				if (location.cluster_index != state->result.location.cluster_index)
				{
					struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(
						&global_structure_bsp_get()->clusters,
						location.cluster_index,
						struct structure_cluster);

					predicted_resources_precache(&cluster->predicted_resources);
				}
				final_location = location;
			}

			water_depth = scenario_location_water_depth(
				&final_location, &raw_position);
			observer_adapter_location_to_abi(&abi_location, &final_location);
			chupa_blood_halo_observer_state_postcheck_finish(
				state, 1, &prepared, 1, focus_distance, &abi_location, 1,
				water_depth);
			observer_adapter_sync_result(local_player_index);

			if (time_delta_sec != 0.0f)
			{
				struct chupa_halo_camera_vector3 abi_velocity;

				if (frame.frozen != 0)
				{
					observer_adapter_vector_to_abi(global_zero_vector3d, &abi_velocity);
				}
				else
				{
					abi_velocity = state->result.velocity;
				}
				chupa_blood_halo_observer_tick_velocity_add(
					&observer_tick_velocities[local_player_index], 1,
					game_time_get(),
					time_delta_sec,
					(frame.gliding != 0 && frame.frozen == 0) ? 1 : 0,
					&abi_velocity, 1);
			}

			match_assert(
				"c:\\halo\\SOURCE\\camera\\observer.c",
				0x117,
				state->header_signature == CAMERA_OBSERVER_SIGNATURE &&
					state->trailer_signature == CAMERA_OBSERVER_SIGNATURE);
		}
	}

	return;
}
