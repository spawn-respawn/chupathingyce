/* Blood adapter for camera/editor_flying_camera.c. The editor camera state,
 * movement/clamp policy, mode translation and scripted-camera request policy
 * live in games/halo_blood/camera/editor_flying_camera.blood; this shim keeps
 * the original C entry points, static state, host input/player/object queries
 * and console/terminal/assert side effects. */
#include "camera/editor_flying_camera.h"
#include "camera/flying_camera.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "camera/static_camera.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "objects/objects.h"
#include "../../camera/editor_flying_camera_abi.h"

enum
{
	_editor_camera_adapter_mode_flying = 0,
	_editor_camera_adapter_mode_orbiting = 1,
};

static char const *editor_adapter_mode_names[2] =
{
	"flying camera",
	"orbiting camera"
};

static char const *editor_adapter_scripted_names[2] =
{
	"exiting",
	"entering"
};

struct render_globals *editor_custom_render = &render;

static struct chupa_halo_editor_camera_state editor_adapter_state =
{
	.speed = 1.f,
	.unit_focus = NONE,
};

static struct flying_camera *editor_adapter_camera = NULL;

static void editor_adapter_camera_to_abi(
	struct flying_camera const *source,
	struct chupa_halo_flying_camera *destination)
{
	csmemset(destination, 0, sizeof(*destination));
	if (source == NULL)
		return;
	destination->position.x = source->position.x;
	destination->position.y = source->position.y;
	destination->position.z = source->position.z;
	destination->facing.yaw = source->facing.yaw;
	destination->facing.pitch = source->facing.pitch;
	destination->roll = source->roll;
	destination->field_of_view = source->field_of_view;
}

static void editor_adapter_camera_from_abi(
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

static void editor_adapter_action_to_abi(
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

static void editor_adapter_command_to_abi(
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

static void editor_adapter_command_from_abi(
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

static void editor_adapter_render_to_abi(
	struct chupa_halo_editor_render_camera *destination)
{
	struct render_camera const *camera = &editor_custom_render->camera;

	destination->position.x = camera->position.x;
	destination->position.y = camera->position.y;
	destination->position.z = camera->position.z;
	destination->forward.i = camera->forward.i;
	destination->forward.j = camera->forward.j;
	destination->forward.k = camera->forward.k;
	destination->up.i = camera->up.i;
	destination->up.j = camera->up.j;
	destination->up.k = camera->up.k;
}

static void editor_adapter_point_to_abi(
	real_point3d const *source,
	struct chupa_halo_camera_point3 *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

static void editor_adapter_point_from_abi(
	struct chupa_halo_camera_point3 const *source,
	real_point3d *destination)
{
	destination->x = source->x;
	destination->y = source->y;
	destination->z = source->z;
}

void editor_camera_new(
	struct flying_camera *camera,
	short local_player_index)
{
	struct chupa_halo_editor_camera_new_input input;
	struct chupa_halo_editor_render_camera abi_render;
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 unit_focus_position;

	csmemset(&input, 0, sizeof(input));
	if (!editor_adapter_state.initialized)
	{
		if (global_scenario_get()->players.count &&
			global_scenario_get()->players.address)
		{
			struct player_starting_location *starting_location =
				TAG_BLOCK_GET_ELEMENT(
					&global_scenario_get()->players,
					0,
					struct player_starting_location);

			input.has_starting_location = 1;
			input.starting_position.x = starting_location->position.x;
			input.starting_position.y = starting_location->position.y;
			input.starting_position.z = starting_location->position.z;
			input.starting_facing = starting_location->facing;
		}
	}
	editor_adapter_render_to_abi(&abi_render);
	editor_adapter_camera_to_abi(camera, &abi_camera);
	csmemset(&unit_focus_position, 0, sizeof(unit_focus_position));
	chupa_blood_halo_editor_camera_new(
		&editor_adapter_state, 1, &abi_camera, 1, local_player_index,
		&input, 1, &abi_render, 1, &unit_focus_position, 1);
	editor_adapter_camera_from_abi(&abi_camera, camera);
	if (!local_player_index)
		editor_adapter_camera = camera;
}

void editor_camera_get_focus(
	real_point3d *position,
	real_euler_angles2d *angles)
{
	struct chupa_halo_editor_camera_focus focus;

	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 120, position);
	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 121, angles);

	chupa_blood_halo_editor_camera_get_focus(
		&editor_adapter_state, 1, &focus, 1);
	editor_adapter_point_from_abi(&focus.position, position);
	angles->yaw = focus.angles.yaw;
	angles->pitch = focus.angles.pitch;
}

void editor_camera_set_focus(
	real_point3d const *position,
	real_euler_angles2d const *angles)
{
	struct chupa_halo_editor_camera_focus focus;

	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 129, position);
	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 130, angles);

	editor_adapter_point_to_abi(position, &focus.position);
	focus.angles.yaw = angles->yaw;
	focus.angles.pitch = angles->pitch;
	chupa_blood_halo_editor_camera_set_focus(
		&editor_adapter_state, 1, &focus, 1);
}

void editor_camera_move_to_point(
	real_point3d const *point)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 abi_point;

	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 139, point);

	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	editor_adapter_point_to_abi(point, &abi_point);
	chupa_blood_halo_editor_camera_move_to_point(
		&abi_camera, 1, &abi_point, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
}

void editor_camera_set_position(
	real_point3d const *point,
	real_euler_angles2d const *angles)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 abi_point;
	struct chupa_halo_camera_euler2 abi_angles;

	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 148, point);
	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 149, angles);

	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	editor_adapter_point_to_abi(point, &abi_point);
	abi_angles.yaw = angles->yaw;
	abi_angles.pitch = angles->pitch;
	chupa_blood_halo_editor_camera_set_position(
		&editor_adapter_state, 1, &abi_camera, 1, &abi_point, 1,
		&abi_angles, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
}

void editor_camera_set_position_and_roll(
	real_point3d const *point,
	real_euler_angles3d const *angles)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 abi_point;
	struct chupa_halo_camera_euler3 abi_angles;

	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 169, point);
	match_assert("c:\\halo\\SOURCE\\camera\\editor_flying_camera.c", 170, angles);

	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	editor_adapter_point_to_abi(point, &abi_point);
	abi_angles.yaw = angles->yaw;
	abi_angles.pitch = angles->pitch;
	abi_angles.roll = angles->roll;
	chupa_blood_halo_editor_camera_set_position_and_roll(
		&editor_adapter_state, 1, &abi_camera, 1, &abi_point, 1,
		&abi_angles, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
}

void editor_camera_set_unit_focus(
	int32_t unit_index)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_camera_point3 unit_position;

	csmemset(&unit_position, 0, sizeof(unit_position));
	if (editor_adapter_camera != NULL && unit_index != NONE)
	{
		struct object_datum *unit = object_get(unit_index);

		unit_position.x = unit->object.bounding_sphere_center.x;
		unit_position.y = unit->object.bounding_sphere_center.y;
		unit_position.z = unit->object.bounding_sphere_center.z;
	}
	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	chupa_blood_halo_editor_camera_set_unit_focus(
		&editor_adapter_state, 1, &abi_camera, 1, unit_index,
		&unit_position, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
}

void editor_camera_bump_speed(
	void)
{
	chupa_blood_halo_editor_camera_bump_speed(&editor_adapter_state, 1);
	terminal_printf(
		global_real_argb_white,
		"speed is now x%f",
		editor_adapter_state.speed);
}

int32_t editor_camera_get_speed(
	void)
{
	return chupa_blood_halo_editor_camera_get_speed(
		&editor_adapter_state, 1);
}

boolean editor_camera_use_roll(
	boolean new_use_roll)
{
	struct chupa_halo_flying_camera abi_camera;
	uint8_t previous_use_roll;

	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	previous_use_roll = chupa_blood_halo_editor_camera_use_roll(
		&editor_adapter_state, 1, &abi_camera, 1, (uint8_t)new_use_roll);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
	return (boolean)previous_use_roll;
}

int32_t editor_camera_get_unit_focus(
	void)
{
	return chupa_blood_halo_editor_camera_get_unit_focus(
		&editor_adapter_state, 1);
}

short editor_camera_get_mode(
	void)
{
	return chupa_blood_halo_editor_camera_get_mode(
		&editor_adapter_state, 1);
}

boolean editor_camera_get_scripted(
	void)
{
	return chupa_blood_halo_editor_camera_get_scripted(
		&editor_adapter_state, 1);
}

real editor_camera_get_field_of_view(
	void)
{
	return chupa_blood_halo_editor_camera_get_field_of_view(
		&editor_adapter_state, 1);
}

void editor_camera_set_mode(
	short mode)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_editor_render_camera abi_render;
	struct chupa_halo_camera_point3 unit_focus_position;

	csmemset(&unit_focus_position, 0, sizeof(unit_focus_position));
	if (editor_adapter_camera != NULL &&
		editor_adapter_state.camera_mode != mode)
	{
		if (editor_adapter_state.camera_mode)
		{
			match_dassert(
				"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
				302,
				editor_adapter_state.camera_mode ==
					_editor_camera_adapter_mode_orbiting,
				"translate_funcs[camera_mode][_translate_from]");
			if (editor_adapter_state.unit_focus != NONE)
			{
				struct object_datum *unit =
					object_get(editor_adapter_state.unit_focus);

				unit_focus_position.x = unit->object.bounding_sphere_center.x;
				unit_focus_position.y = unit->object.bounding_sphere_center.y;
				unit_focus_position.z = unit->object.bounding_sphere_center.z;
			}
		}
		if (mode)
		{
			match_dassert(
				"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
				308,
				mode == _editor_camera_adapter_mode_orbiting,
				"translate_funcs[mode][_translate_to]");
		}
	}
	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	editor_adapter_render_to_abi(&abi_render);
	chupa_blood_halo_editor_camera_set_mode(
		&editor_adapter_state, 1, &abi_camera, 1, mode,
		&abi_render, 1, &unit_focus_position, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
	console_printf(FALSE, editor_adapter_mode_names[mode]);
}

void editor_camera_update(
	struct flying_camera *camera,
	struct flying_camera_action const *controls,
	struct camera_command *result)
{
	struct chupa_halo_editor_camera_update_input input;
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_flying_camera abi_attached;
	struct chupa_halo_flying_camera_action abi_controls;
	struct chupa_halo_camera_command abi_result;
	struct player_control_unit_camera_info camera_info;
	real_vector3d velocity;
	boolean scripted;
	boolean active;
	boolean will_update;
	boolean orbiting;
	int32_t unit_focus;
	int32_t incoming_flags;
	uint8_t status;
	uint8_t invalid;

	match_dassert(
		"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
		340,
		editor_adapter_state.camera_mode ==
			_editor_camera_adapter_mode_flying ||
			editor_adapter_state.camera_mode ==
			_editor_camera_adapter_mode_orbiting,
		"update_funcs[camera_mode]");

	scripted = editor_adapter_state.is_scripted ? TRUE : FALSE;
	active = controls->active ? TRUE : FALSE;
	will_update = !(scripted && !active);
	orbiting = editor_adapter_state.camera_mode ==
		_editor_camera_adapter_mode_orbiting ? TRUE : FALSE;
	unit_focus = editor_adapter_state.unit_focus;
	incoming_flags = result->flags;

	csmemset(&input, 0, sizeof(input));
	editor_adapter_render_to_abi(&input.render);
	input.camera_info_unit_index = NONE;

	if (will_update)
	{
		if (scripted && active)
		{
			if (editor_adapter_state.camera_attached != 0 &&
				unit_focus != NONE)
			{
				struct object_datum *unit = object_get(unit_focus);

				input.unit_focus_position.x =
					unit->object.bounding_sphere_center.x;
				input.unit_focus_position.y =
					unit->object.bounding_sphere_center.y;
				input.unit_focus_position.z =
					unit->object.bounding_sphere_center.z;
			}
			if (editor_adapter_state.camera_mode)
			{
				match_dassert(
					"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
					356,
					editor_adapter_state.camera_mode ==
						_editor_camera_adapter_mode_orbiting,
					"translate_funcs[camera_mode][_translate_from]");
			}
		}
		if (orbiting)
		{
			player_control_get_unit_camera_info(
				controls->local_player_index,
				&camera_info);
			input.camera_info_unit_index = camera_info.unit_index;
			input.camera_info_position.x = camera_info.position.x;
			input.camera_info_position.y = camera_info.position.y;
			input.camera_info_position.z = camera_info.position.z;
			if (camera_info.unit_index != NONE)
			{
				object_get_velocities(
					camera_info.unit_index,
					&velocity,
					NULL);
				input.unit_velocity.i = velocity.i;
				input.unit_velocity.j = velocity.j;
				input.unit_velocity.k = velocity.k;
			}
		}
		else if (unit_focus != NONE)
		{
			struct object_datum *unit = object_try_and_get(unit_focus);

			if (unit != NULL)
			{
				struct object_datum *focus_unit = object_get(unit_focus);

				input.unit_focus_valid = 1;
				input.unit_focus_position.x =
					focus_unit->object.bounding_sphere_center.x;
				input.unit_focus_position.y =
					focus_unit->object.bounding_sphere_center.y;
				input.unit_focus_position.z =
					focus_unit->object.bounding_sphere_center.z;
			}
		}
	}

	editor_adapter_camera_to_abi(camera, &abi_camera);
	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_attached);
	editor_adapter_action_to_abi(controls, &abi_controls);
	editor_adapter_command_to_abi(result, &abi_result);
	status = chupa_blood_halo_editor_camera_update(
		&editor_adapter_state, 1, &abi_camera, 1,
		&abi_controls, 1, &input, 1, &abi_result, 1,
		&abi_attached, 1);
	editor_adapter_camera_from_abi(&abi_camera, camera);
	editor_adapter_command_from_abi(&abi_result, result);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_attached, editor_adapter_camera);

	if ((status & 1) != 0)
	{
		scripted_camera_update(NULL, controls, result);
		return;
	}
	if ((status & 2) != 0)
		director_inhibit_input(controls->local_player_index);
	invalid = (uint8_t)((status >> 2) & 3);
	if (invalid != 0)
	{
		int32_t message_flags = result->flags;
		real message_timer = result->timer;

		if (scripted && active)
		{
			message_timer = orbiting ? 0.5f : 0.3f;
			if (orbiting)
				message_flags = input.camera_info_unit_index != NONE
					? 1
					: incoming_flags;
			else
				message_flags = 1;
		}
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
				message_timer,
				message_flags),
			"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
			invalid == 2 ? 571 : 518,
			TRUE);
		system_exit(-1);
	}
}

void editor_camera_set_scripted(
	boolean scripted)
{
	struct chupa_halo_flying_camera abi_camera;
	struct chupa_halo_editor_render_camera abi_render;
	struct chupa_halo_camera_point3 unit_focus_position;
	struct chupa_halo_editor_camera_script_request request;
	uint8_t unit_focus_valid = 0;
	boolean needs_object;

	csmemset(&unit_focus_position, 0, sizeof(unit_focus_position));
	needs_object = editor_adapter_camera != NULL &&
		editor_adapter_state.unit_focus != NONE &&
		(!scripted ||
			editor_adapter_state.camera_mode ==
				_editor_camera_adapter_mode_orbiting);
	if (needs_object)
	{
		struct object_datum *unit =
			object_get(editor_adapter_state.unit_focus);

		unit_focus_valid = 1;
		unit_focus_position.x = unit->object.bounding_sphere_center.x;
		unit_focus_position.y = unit->object.bounding_sphere_center.y;
		unit_focus_position.z = unit->object.bounding_sphere_center.z;
	}
	if (scripted)
	{
		if (editor_adapter_state.camera_mode)
		{
			match_dassert(
				"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
				387,
				editor_adapter_state.camera_mode ==
					_editor_camera_adapter_mode_orbiting,
				"translate_funcs[camera_mode][_translate_from]");
		}
	}
	else if (editor_adapter_state.camera_mode)
	{
		match_dassert(
			"c:\\halo\\SOURCE\\camera\\editor_flying_camera.c",
			414,
			editor_adapter_state.camera_mode ==
				_editor_camera_adapter_mode_orbiting,
			"translate_funcs[camera_mode][_translate_from]");
	}
	editor_adapter_camera_to_abi(editor_adapter_camera, &abi_camera);
	editor_adapter_render_to_abi(&abi_render);
	csmemset(&request, 0, sizeof(request));
	chupa_blood_halo_editor_camera_set_scripted(
		&editor_adapter_state, 1, &abi_camera, 1, (uint8_t)scripted,
		&abi_render, 1, unit_focus_valid, &unit_focus_position, 1,
		&request, 1);
	if (editor_adapter_camera != NULL)
		editor_adapter_camera_from_abi(&abi_camera, editor_adapter_camera);
	if (request.active != 0)
	{
		real_point3d position;
		real_vector3d forward;
		real_vector3d up;

		editor_adapter_point_from_abi(&request.position, &position);
		forward.i = request.forward.i;
		forward.j = request.forward.j;
		forward.k = request.forward.k;
		up.i = request.up.i;
		up.j = request.up.j;
		up.k = request.up.k;
		scripted_camera_set_camera_point_relative(
			&position,
			&forward,
			&up,
			request.field_of_view,
			request.transition_time,
			request.relative_object_index);
	}
	console_printf(
		FALSE,
		"%s scripted camera mode",
		editor_adapter_scripted_names[scripted ? 1 : 0]);
}
