/* Blood adapter for camera/camera_scripting.c. The scripted camera mode
 * state machine, animation lookup, tick countdown, cut-code policy and command
 * construction live in games/halo_blood/camera/camera_scripting.blood; this
 * file keeps the exact C symbols and performs the host tag/scenario/object/
 * player/camera calls and side effects. */
#include "camera_scripting.h"
#include "camera/static_camera.h"
#include "dead_camera.h"
#include "director.h"
#include "first_person_camera.h"
#include "observer.h"

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "game/players.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_groups.h"
#include "spv3_mode.h"
#include "opensauce.h"
#include "opensauce_survey.h"
#include "../../camera/camera_scripting_abi.h"

/* ---------- constants */

enum
{
	_camera_script_mode_point = 0,
	_camera_script_mode_animation,
	_camera_script_mode_first_person,
	_camera_script_mode_dead,
	NUMBER_OF_CAMERA_SCRIPT_MODES,
};

enum
{
	CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE = TAG_STRING_LENGTH + 1,
};

/* ---------- structures */

struct camera_control
{
	int32_t unknown0;
	real seconds_elapsed;
};

/* dead_camera.h's private result layout; camera_scripting.c passes its own
 * 0x68-byte command to the dead camera. */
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

typedef char camera_scripting_dead_command_size_assert[
	sizeof(struct dead_camera_command) == 0x68 ? 1 : -1];
typedef char camera_scripting_control_size_assert[
	sizeof(struct camera_control) ==
	sizeof(struct chupa_halo_scripted_camera_control) ? 1 : -1];
typedef char camera_scripting_globals_size_assert[
	sizeof(struct chupa_halo_scripted_camera_globals) == 0x40 ? 1 : -1];

/* ---------- globals */

static struct chupa_halo_scripted_camera_globals camera_script_globals =
{
	.enabled = 0,
	.first_update = 0,
	.mode = NONE,
	.camera_point_index = NONE,
	.pad06 = { 0, 0 },
	.timer = 0.f,
	.point = { 0.f, 0.f, 0.f },
	.forward = { 0.f, 0.f, 1.f },
	.up = { 0.f, 1.f, 0.f },
	.field_of_view = 1.22173047f,
	.relative_object_index = NONE,
	.animation_graph_index = NONE,
	.animation_index = 0,
};

static struct chupa_halo_scripted_camera_ticks camera_script_ticks =
{
	.timer = 0.f,
	.counted_to = NONE,
};

/* ---------- private code */

static void camera_scripting_adapter_game_time(
	uint8_t *initialized,
	int32_t *now)
{
	if (game_time_initialized())
	{
		*initialized = 1;
		*now = game_time_get();
	}
	else
	{
		*initialized = 0;
		*now = NONE;
	}
}

static void camera_scripting_adapter_mark_cut(
	uint8_t when_settled)
{
	short local_player_index;

	for (local_player_index = 0;
		local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE &&
			(when_settled == 0 ||
				observer_command_has_finished(local_player_index)))
		{
			render_interpolation_camera_cut(local_player_index);
		}
	}
}

static uint8_t camera_scripting_adapter_opensauce_clamp(void)
{
#ifdef HALO_CUSTOM_EDITION
	if (spv3_mode_active() || opensauce_map_active())
		return 1;
#else
	if (spv3_mode_active())
		return 1;
#endif
	return 0;
}

static uint8_t camera_scripting_adapter_set_camera_point(
	short camera_point_index,
	word transition_time,
	int32_t relative_object_index,
	uint8_t from_script)
{
	struct scenario_cutscene_camera_point *camera_point;
	struct chupa_halo_camera_point3 abi_point;
	struct chupa_halo_camera_euler3 abi_orientation;
	uint8_t initialized;
	uint8_t opensauce_clamp;
	int32_t now;
	real effective_field_of_view;
	uint8_t cut_code;
	char what[96];

	camera_point = TAG_BLOCK_GET_ELEMENT(
		&global_scenario_get()->cutscene_camera_points,
		camera_point_index,
		struct scenario_cutscene_camera_point);
	abi_point.x = camera_point->position.x;
	abi_point.y = camera_point->position.y;
	abi_point.z = camera_point->position.z;
	abi_orientation.yaw = camera_point->orientation.yaw;
	abi_orientation.pitch = camera_point->orientation.pitch;
	abi_orientation.roll = camera_point->orientation.roll;
	effective_field_of_view = camera_point->field_of_view != 0.f
		? camera_point->field_of_view
		: 1.22173047f;
	opensauce_clamp = camera_scripting_adapter_opensauce_clamp();
	camera_scripting_adapter_game_time(&initialized, &now);
	if (from_script)
	{
		cut_code = chupa_blood_halo_scripted_camera_set_from_script_cut(
			&camera_script_globals, 1, &camera_script_ticks, 1,
			camera_point_index, transition_time, relative_object_index,
			&abi_point, 1, &abi_orientation, 1,
			camera_point->field_of_view, opensauce_clamp,
			initialized, now);
	}
	else
	{
		chupa_blood_halo_scripted_camera_set_point(
			&camera_script_globals, 1, &camera_script_ticks, 1,
			camera_point_index, transition_time, relative_object_index,
			&abi_point, 1, &abi_orientation, 1,
			camera_point->field_of_view, opensauce_clamp,
			initialized, now);
		cut_code = 0;
	}
	if (opensauce_clamp != 0 &&
		effective_field_of_view > _pi / 2.f)
	{
		snprintf(what, sizeof(what),
			"camera point %d's field of view %.3f narrowed to %.3f",
			(int)camera_point_index, effective_field_of_view, _pi / 2.f);
		opensauce_survey_note_correction(what);
	}
	director_update(0.f);
	observer_update(0.0001f);
	return cut_code;
}

static uint8_t camera_scripting_adapter_set_animation(
	int32_t animation_graph_index,
	char const *animation_name,
	uint8_t from_script)
{
	uint8_t names_flat[
		MAXIMUM_ANIMATIONS_PER_GRAPH *
		CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE];
	int32_t frame_counts[MAXIMUM_ANIMATIONS_PER_GRAPH];
	struct animation_graph *graph;
	int32_t animation_count;
	int32_t animation_index;
	int32_t node_count;
	uint8_t initialized;
	uint32_t name_length;
	int32_t now;

	if (animation_graph_index == NONE)
		return 0;
	graph = animation_graph_definition_get(animation_graph_index);
	node_count = graph->nodes.count;
	if (node_count != 1)
		return 0;
	animation_count = graph->animations.count;
	if (animation_count < 0)
		animation_count = 0;
	if (animation_count > MAXIMUM_ANIMATIONS_PER_GRAPH)
		animation_count = MAXIMUM_ANIMATIONS_PER_GRAPH;
	for (animation_index = 0;
		animation_index < animation_count;
		animation_index++)
	{
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(
			&graph->animations,
			animation_index,
			struct animation);

		csmemcpy(
			&names_flat[
				animation_index *
				CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE],
			animation->name,
			CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE);
		frame_counts[animation_index] = animation->frame_count;
	}
	camera_scripting_adapter_game_time(&initialized, &now);
	name_length = csstrlen(animation_name);
	if (from_script)
	{
		return chupa_blood_halo_scripted_camera_set_animation_by_name_from_script_cut(
			&camera_script_globals, 1,
			&camera_script_ticks, 1,
			animation_graph_index, node_count,
			names_flat,
			(size_t)animation_count *
				CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE,
			(uint64_t)CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE,
			(const uint8_t *)animation_name, (size_t)name_length,
			frame_counts, (size_t)animation_count,
			initialized, now);
	}
	chupa_blood_halo_scripted_camera_set_animation_by_name(
		&camera_script_globals, 1,
		&camera_script_ticks, 1,
		animation_graph_index, node_count,
		names_flat,
		(size_t)animation_count *
			CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE,
		(uint64_t)CAMERA_SCRIPTING_ADAPTER_ANIMATION_NAME_SIZE,
		(const uint8_t *)animation_name, (size_t)name_length,
		frame_counts, (size_t)animation_count,
		initialized, now);
	return 0;
}

/* ---------- public code */

void scripted_camera_enable(
	boolean enabled)
{
	uint8_t initialized;
	int32_t now;

	camera_scripting_adapter_game_time(&initialized, &now);
	chupa_blood_halo_scripted_camera_enable(
		&camera_script_globals, 1,
		&camera_script_ticks, 1,
		enabled ? 1 : 0, initialized, now);
}

void scripted_camera_set_animation(
	int32_t animation_graph_index,
	char const *animation_name)
{
	camera_scripting_adapter_set_animation(
		animation_graph_index, animation_name, 0);
}

void scripted_camera_set_first_person(
	int32_t unit_index)
{
	if (!chupa_blood_halo_scripted_camera_set_first_person(
			&camera_script_globals, 1, unit_index))
	{
		error(
			_error_silent,
			"cannot set first person camera on a unit that doesn't exist.");
	}
}

void scripted_camera_set_dead(
	int32_t unit_index)
{
	if (!chupa_blood_halo_scripted_camera_set_dead(
			&camera_script_globals, 1, unit_index))
	{
		error(
			_error_silent,
			"cannot set first person camera on a unit that doesn't exist.");
	}
}

boolean scripted_camera_object_is_first_person_camera(
	int32_t object_index)
{
	return chupa_blood_halo_scripted_camera_object_is_first_person_camera(
		&camera_script_globals, 1, object_index) ? 1 : 0;
}

void scripted_camera_set(
	short camera_point_index,
	word transition_time,
	int32_t relative_object_index)
{
	camera_scripting_adapter_set_camera_point(
		camera_point_index, transition_time, relative_object_index, 0);
}

void scripted_camera_set_absolute(
	short camera_point_index,
	word transition_time)
{
	camera_scripting_adapter_set_camera_point(
		camera_point_index, transition_time, NONE, 0);
}

void scripted_camera_set_camera_point_relative(
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up,
	real field_of_view,
	word transition_time,
	int32_t relative_object_index)
{
	struct chupa_halo_camera_point3 abi_point;
	struct chupa_halo_camera_vector3 abi_forward;
	struct chupa_halo_camera_vector3 abi_up;
	uint8_t initialized;
	int32_t now;

	abi_point.x = position->x;
	abi_point.y = position->y;
	abi_point.z = position->z;
	abi_forward.i = forward->i;
	abi_forward.j = forward->j;
	abi_forward.k = forward->k;
	abi_up.i = up->i;
	abi_up.j = up->j;
	abi_up.k = up->k;
	camera_scripting_adapter_game_time(&initialized, &now);
	chupa_blood_halo_scripted_camera_set_point_relative(
		&camera_script_globals, 1,
		&camera_script_ticks, 1,
		&abi_point, 1, &abi_forward, 1, &abi_up, 1,
		field_of_view, transition_time, relative_object_index,
		initialized, now);
	director_update(0.f);
	observer_update(0.0001f);
}

void scripted_camera_set_camera_point_absolute(
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up,
	real field_of_view,
	word transition_time)
{
	scripted_camera_set_camera_point_relative(
		position, forward, up, field_of_view, transition_time, NONE);
}

short scripted_camera_next_camera_point(
	void)
{
	return chupa_blood_halo_scripted_camera_next_camera_point(
		&camera_script_globals, 1);
}

int32_t scripted_camera_object_relative_to(
	void)
{
	return chupa_blood_halo_scripted_camera_object_relative_to(
		&camera_script_globals, 1);
}

short scripted_camera_time(
	void)
{
	uint8_t initialized;
	int32_t now;

	camera_scripting_adapter_game_time(&initialized, &now);
	return chupa_blood_halo_scripted_camera_time(
		&camera_script_ticks, 1, now);
}

/* camera_control */
void scripted_camera_control_from_script(
	boolean scripted)
{
	uint8_t was_scripted = camera_script_globals.enabled;
	uint8_t cut_code;

	director_script_camera(scripted);
	cut_code = chupa_blood_halo_scripted_camera_control_cut_code(
		scripted ? 1 : 0,
		was_scripted ? 1 : 0,
		camera_script_globals.enabled,
		camera_script_globals.timer);
	if (cut_code == 1)
		camera_scripting_adapter_mark_cut(0);
	else if (cut_code == 2)
		camera_scripting_adapter_mark_cut(1);
}

void scripted_camera_set_from_script(
	short camera_point_index,
	word transition_time,
	int32_t relative_object_index)
{
	uint8_t cut_code = camera_scripting_adapter_set_camera_point(
		camera_point_index, transition_time, relative_object_index, 1);

	if (cut_code == 2)
		camera_scripting_adapter_mark_cut(1);
}

void scripted_camera_set_absolute_from_script(
	short camera_point_index,
	word transition_time)
{
	scripted_camera_set_from_script(
		camera_point_index, transition_time, NONE);
}

void scripted_camera_set_animation_from_script(
	int32_t animation_graph_index,
	char const *animation_name)
{
	uint8_t cut_code = camera_scripting_adapter_set_animation(
		animation_graph_index, animation_name, 1);

	if (cut_code == 1)
		camera_scripting_adapter_mark_cut(0);
}

void scripted_camera_set_first_person_from_script(
	int32_t unit_index)
{
	uint8_t cut_code;

	if (unit_index == NONE)
	{
		error(
			_error_silent,
			"cannot set first person camera on a unit that doesn't exist.");
		return;
	}
	cut_code = chupa_blood_halo_scripted_camera_set_first_person_from_script_cut(
		&camera_script_globals, 1, unit_index);
	if (cut_code == 2)
		camera_scripting_adapter_mark_cut(1);
}

void scripted_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct scripted_camera_command *result)
{
	struct chupa_halo_camera_extended_command *abi_result =
		(struct chupa_halo_camera_extended_command *)result;
	struct chupa_halo_scripted_camera_host_update input;
	int16_t mode;

	csmemset(&input, 0, (uint32_t)sizeof(input));
	input.speed = game_time_get_speed();
	input.paused = game_time_get_paused() ? 1 : 0;
	mode = camera_script_globals.mode;
	if (mode == _camera_script_mode_point)
	{
		if (camera_script_globals.relative_object_index != NONE)
		{
			struct object_datum *object;

			object = object_try_and_get_and_verify_type(
				camera_script_globals.relative_object_index,
				_object_mask_all);
			if (object)
			{
				input.point_object_valid = 1;
				input.point_object_position.x =
					object->object.bounding_sphere_center.x;
				input.point_object_position.y =
					object->object.bounding_sphere_center.y;
				input.point_object_position.z =
					object->object.bounding_sphere_center.z;
			}
		}
	}
	else if (mode == _camera_script_mode_animation)
	{
		struct animation_graph *graph;
		struct animation *animation;
		struct chupa_halo_scripted_camera_animation_plan plan;
		real_matrix4x3 current_matrix;
		real_matrix4x3 next_matrix;

		graph = animation_graph_definition_get(
			camera_script_globals.animation_graph_index);
		animation = TAG_BLOCK_GET_ELEMENT(
			&graph->animations,
			camera_script_globals.animation_index,
			struct animation);
		input.animation_frame_count = animation->frame_count;
		chupa_blood_halo_scripted_camera_animation_plan(
			camera_script_globals.timer,
			input.animation_frame_count,
			&plan, 1);
		animation_get_root_matrix(
			NULL,
			animation,
			(short)plan.frame_index,
			&current_matrix);
		input.animation_current.scale = current_matrix.scale;
		input.animation_current.forward.i = current_matrix.forward.i;
		input.animation_current.forward.j = current_matrix.forward.j;
		input.animation_current.forward.k = current_matrix.forward.k;
		input.animation_current.left.i = current_matrix.left.i;
		input.animation_current.left.j = current_matrix.left.j;
		input.animation_current.left.k = current_matrix.left.k;
		input.animation_current.up.i = current_matrix.up.i;
		input.animation_current.up.j = current_matrix.up.j;
		input.animation_current.up.k = current_matrix.up.k;
		input.animation_current.position.x = current_matrix.position.x;
		input.animation_current.position.y = current_matrix.position.y;
		input.animation_current.position.z = current_matrix.position.z;
		input.interpolation_enabled = halo_interpolation_enabled() ? 1 : 0;
		if (input.interpolation_enabled != 0 &&
			plan.next_needed != 0)
		{
			animation_get_root_matrix(
				NULL,
				animation,
				(short)plan.next_frame_index,
				&next_matrix);
			input.animation_next.scale = next_matrix.scale;
			input.animation_next.forward.i = next_matrix.forward.i;
			input.animation_next.forward.j = next_matrix.forward.j;
			input.animation_next.forward.k = next_matrix.forward.k;
			input.animation_next.left.i = next_matrix.left.i;
			input.animation_next.left.j = next_matrix.left.j;
			input.animation_next.left.k = next_matrix.left.k;
			input.animation_next.up.i = next_matrix.up.i;
			input.animation_next.up.j = next_matrix.up.j;
			input.animation_next.up.k = next_matrix.up.k;
			input.animation_next.position.x = next_matrix.position.x;
			input.animation_next.position.y = next_matrix.position.y;
			input.animation_next.position.z = next_matrix.position.z;
			input.animation_next_valid = 1;
		}
	}
	else if (mode == _camera_script_mode_first_person)
	{
		if (object_try_and_get_and_verify_type(
				camera_script_globals.relative_object_index,
				_object_mask_unit))
		{
			struct camera_command command;

			csmemcpy(&command, abi_result, (uint32_t)sizeof(command));
			first_person_camera_fake(
				camera_script_globals.relative_object_index,
				&command);
			input.first_person_valid = 1;
			csmemcpy(
				&input.first_person_command,
				&command,
				(uint32_t)sizeof(input.first_person_command));
		}
	}
	else if (mode == _camera_script_mode_dead)
	{
		if (object_try_and_get_and_verify_type(
				camera_script_globals.relative_object_index,
				_object_mask_unit))
		{
			struct dead_camera_command command;

			input.dead_unit_valid = 1;
			if (camera_script_globals.first_update != 0)
			{
				dead_camera_new(
					camera,
					(short)controls->unknown0,
					camera_script_globals.relative_object_index);
			}
			csmemcpy(&command, abi_result, (uint32_t)sizeof(command));
			dead_camera_update(camera, controls, &command);
			csmemcpy(
				&input.dead_command,
				&command,
				(uint32_t)sizeof(input.dead_command));
		}
	}
	chupa_blood_halo_scripted_camera_update_resolved(
		&camera_script_globals, 1,
		(const struct chupa_halo_scripted_camera_control *)controls, 1,
		&input, 1,
		abi_result, 1);
}
