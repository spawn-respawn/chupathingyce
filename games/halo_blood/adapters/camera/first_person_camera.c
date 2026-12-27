/* Blood adapter for camera/first_person_camera.c. The first-person camera
 * command, orientation, validation and FOV transition policy lives in
 * games/halo_blood/camera/first_person_camera.blood; this file keeps the exact
 * C symbols and gathers host player/unit/object/tag/marker state. */
#include "first_person_camera.h"
#include "observer.h"
#include "static_camera.h"
#include "game/players.h"
#include "objects/objects.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "../../camera/first_person_camera_abi.h"

/* ---------- structures */

struct first_person_camera_action
{
	short local_player_index;
};

struct first_person_camera_result
{
	struct camera_command command;
	byte reserved4C[3];
	boolean field_4F;
	byte reserved50[0x10];
	real transition_time;
};

typedef char first_person_camera_command_size_assert[
	sizeof(struct chupa_halo_camera_command) ==
	sizeof(struct camera_command) ? 1 : -1];
typedef char first_person_camera_result_size_assert[
	sizeof(struct chupa_halo_first_person_camera_result) ==
	sizeof(struct first_person_camera_result) ? 1 : -1];
typedef char first_person_camera_result_command_assert[
	offsetof(struct chupa_halo_first_person_camera_result, command) ==
	offsetof(struct first_person_camera_result, command) ? 1 : -1];
typedef char first_person_camera_result_reserved4c_assert[
	offsetof(struct chupa_halo_first_person_camera_result, reserved_4c) ==
	offsetof(struct first_person_camera_result, reserved4C) ? 1 : -1];
typedef char first_person_camera_result_field4f_assert[
	offsetof(struct chupa_halo_first_person_camera_result, field_4f) ==
	offsetof(struct first_person_camera_result, field_4F) ? 1 : -1];
typedef char first_person_camera_result_reserved50_assert[
	offsetof(struct chupa_halo_first_person_camera_result, reserved_50) ==
	offsetof(struct first_person_camera_result, reserved50) ? 1 : -1];
typedef char first_person_camera_result_transition_assert[
	offsetof(struct chupa_halo_first_person_camera_result, transition_time) ==
	offsetof(struct first_person_camera_result, transition_time) ? 1 : -1];

/* ---------- private code */

static void first_person_camera_adapter_command_to_abi(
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

static void first_person_camera_adapter_command_from_abi(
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

static void first_person_camera_adapter_result_to_abi(
	struct first_person_camera_result const *source,
	struct chupa_halo_first_person_camera_result *destination)
{
	int32_t index;

	first_person_camera_adapter_command_to_abi(
		&source->command, &destination->command);
	for (index = 0; index < 3; index++)
		destination->reserved_4c[index] = source->reserved4C[index];
	destination->field_4f = source->field_4F ? 1 : 0;
	for (index = 0; index < 16; index++)
		destination->reserved_50[index] = source->reserved50[index];
	destination->transition_time = source->transition_time;
}

static void first_person_camera_adapter_result_from_abi(
	struct chupa_halo_first_person_camera_result const *source,
	struct first_person_camera_result *destination)
{
	int32_t index;

	first_person_camera_adapter_command_from_abi(
		&source->command, &destination->command);
	for (index = 0; index < 3; index++)
		destination->reserved4C[index] = source->reserved_4c[index];
	destination->field_4F = source->field_4f ? TRUE : FALSE;
	for (index = 0; index < 16; index++)
		destination->reserved50[index] = source->reserved_50[index];
	destination->transition_time = source->transition_time;
}

static void first_person_camera_adapter_data_clear(
	struct chupa_halo_first_person_unit_data *data)
{
	csmemset(data, 0, (uint32_t)sizeof(*data));
}

static void first_person_camera_adapter_fill_parent(
	struct unit_datum const *unit,
	struct chupa_halo_first_person_unit_data *data)
{
	int32_t parent_index = unit->object.parent_object_index;
	struct unit_datum *vehicle;
	struct unit_definition *definition;
	struct unit_seat *seat;
	struct object_marker marker;

	if (parent_index == NONE)
		return;

	vehicle = vehicle_try_and_get(parent_index);
	if (vehicle == NULL)
		return;

	data->has_parent = 1;

	definition = vehicle_definition_get(vehicle->definition_index);
	seat = TAG_BLOCK_GET_ELEMENT(
		&definition->unit.seats,
		unit->unit.parent_seat_index,
		struct unit_seat);
	data->seat_first_person_camera =
		TEST_FLAG(seat->flags, _unit_seat_first_person_camera_bit) ? 1 : 0;
	data->vehicle_position.x = vehicle->object.position.x;
	data->vehicle_position.y = vehicle->object.position.y;
	data->vehicle_position.z = vehicle->object.position.z;
	data->vehicle_forward.i = vehicle->object.forward.i;
	data->vehicle_forward.j = vehicle->object.forward.j;
	data->vehicle_forward.k = vehicle->object.forward.k;
	data->vehicle_up.i = vehicle->object.up.i;
	data->vehicle_up.j = vehicle->object.up.j;
	data->vehicle_up.k = vehicle->object.up.k;

	if (data->seat_first_person_camera != 0)
	{
		if (object_get_marker_by_name(
			parent_index,
			"primary trigger",
			&marker,
			1))
		{
			data->marker_found = 1;
			data->marker_position.x = marker.matrix.position.x;
			data->marker_position.y = marker.matrix.position.y;
			data->marker_position.z = marker.matrix.position.z;
			data->marker_forward.i = marker.matrix.forward.i;
			data->marker_forward.j = marker.matrix.forward.j;
			data->marker_forward.k = marker.matrix.forward.k;
			data->marker_up.i = marker.matrix.up.i;
			data->marker_up.j = marker.matrix.up.j;
			data->marker_up.k = marker.matrix.up.k;
		}
	}
}

static void first_person_camera_adapter_gather_private(
	int32_t unit_index,
	struct chupa_halo_first_person_unit_data *data)
{
	struct unit_datum *unit;
	real_point3d camera_position;
	real_vector3d velocity;

	if (unit_index == NONE)
		return;

	unit = unit_get(unit_index);
	unit_get_camera_position(unit_index, &camera_position);
	data->camera_position.x = camera_position.x;
	data->camera_position.y = camera_position.y;
	data->camera_position.z = camera_position.z;
	object_get_velocities(unit_index, &velocity, NULL);
	data->velocity.i = velocity.i;
	data->velocity.j = velocity.j;
	data->velocity.k = velocity.k;
	first_person_camera_adapter_fill_parent(unit, data);
}

static void first_person_camera_adapter_assert_status(
	uint32_t status,
	struct camera_command const *result,
	bool update)
{
	const char *source = "c:\\halo\\SOURCE\\camera\\first_person_camera.c";

	if ((status & CHUPA_HALO_FIRST_PERSON_CAMERA_AXES_VALID) == 0)
	{
		display_assert(
			"valid_real_vector3d_axes2(&result->forward, &result->up)",
			(char *)source,
			82,
			TRUE);
		system_exit(-1);
	}

	if ((status & CHUPA_HALO_FIRST_PERSON_CAMERA_COMMAND_VALID) == 0)
	{
		struct camera_command validation = *result;

		if (update)
		{
			validation.field_of_view = DEGREES_TO_RADIANS(70.f);
		}
		display_assert(
			csprintf(
				temporary,
				"Invalid camera command.\nF: (%f, %f, %f) U: (%f, %f, %f)\nP: (%f, %f, %f) O: (%f, %f, %f)\nD: %f V: (%f, %f, %f), FOV: %f, T: %f, FL: %d",
				validation.forward.i,
				validation.forward.j,
				validation.forward.k,
				validation.up.i,
				validation.up.j,
				validation.up.k,
				validation.position.x,
				validation.position.y,
				validation.position.z,
				validation.offset.i,
				validation.offset.j,
				validation.offset.k,
				validation.depth,
				validation.velocity.i,
				validation.velocity.j,
				validation.velocity.k,
				validation.field_of_view,
				validation.timer,
				validation.flags),
			(char *)source,
			133,
			TRUE);
		system_exit(-1);
	}
}

/* ---------- public code */

void first_person_camera_new(
	struct first_person_camera *camera)
{
	struct chupa_halo_first_person_camera abi_camera;

	match_assert("c:\\halo\\SOURCE\\camera\\first_person_camera.c", 24, camera);
	abi_camera.field_of_view = 0.f;
	chupa_blood_halo_first_person_camera_new(&abi_camera, 1);
	camera->field_of_view = abi_camera.field_of_view;
}

void first_person_camera_deterministic(
	int32_t unit_index,
	real_point3d *position,
	real_vector3d *forward)
{
	struct unit_datum *unit;
	struct chupa_halo_first_person_unit_data data;
	struct chupa_halo_camera_point3 abi_position;
	struct chupa_halo_camera_vector3 abi_forward;
	real_point3d camera_position;

	unit = unit_get(unit_index);
	first_person_camera_adapter_data_clear(&data);
	unit_get_camera_position(unit_index, &camera_position);
	data.camera_position.x = camera_position.x;
	data.camera_position.y = camera_position.y;
	data.camera_position.z = camera_position.z;
	data.aiming_vector.i = unit->unit.aiming_vector.i;
	data.aiming_vector.j = unit->unit.aiming_vector.j;
	data.aiming_vector.k = unit->unit.aiming_vector.k;
	first_person_camera_adapter_fill_parent(unit, &data);

	abi_position.x = position->x;
	abi_position.y = position->y;
	abi_position.z = position->z;
	abi_forward.i = forward->i;
	abi_forward.j = forward->j;
	abi_forward.k = forward->k;
	chupa_blood_halo_first_person_camera_deterministic(
		unit_index, &data, 1, &abi_position, 1, &abi_forward, 1);
	position->x = abi_position.x;
	position->y = abi_position.y;
	position->z = abi_position.z;
	forward->i = abi_forward.i;
	forward->j = abi_forward.j;
	forward->k = abi_forward.k;
}

void first_person_camera_fake(
	int32_t unit_index,
	struct camera_command *result)
{
	struct unit_datum *unit;
	struct chupa_halo_first_person_unit_data data;
	struct chupa_halo_camera_command abi_result;
	uint32_t status;

	first_person_camera_adapter_data_clear(&data);
	unit = unit_get(unit_index);
	data.aiming_vector.i = unit->unit.aiming_vector.i;
	data.aiming_vector.j = unit->unit.aiming_vector.j;
	data.aiming_vector.k = unit->unit.aiming_vector.k;
	first_person_camera_adapter_gather_private(unit_index, &data);

	first_person_camera_adapter_command_to_abi(result, &abi_result);
	status = chupa_blood_halo_first_person_camera_fake_checked(
		unit_index, &data, 1, &abi_result, 1);
	first_person_camera_adapter_command_from_abi(&abi_result, result);
	first_person_camera_adapter_assert_status(status, result, false);
}

void first_person_camera_update(
	struct first_person_camera *camera,
	struct first_person_camera_action const *action,
	struct first_person_camera_result *result)
{
	int32_t unit_index;
	real_vector3d facing_direction;
	struct chupa_halo_first_person_camera abi_camera;
	struct chupa_halo_first_person_camera_update_input abi_input;
	struct chupa_halo_first_person_unit_data data;
	struct chupa_halo_first_person_camera_result abi_result;
	uint32_t status;

	unit_index = player_control_get_unit_index(action->local_player_index);
	match_assert("c:\\halo\\SOURCE\\camera\\first_person_camera.c", 157, camera);
	match_assert("c:\\halo\\SOURCE\\camera\\first_person_camera.c", 158, result);
	player_control_get_facing_direction(
		action->local_player_index, &facing_direction);
	first_person_camera_adapter_data_clear(&data);
	first_person_camera_adapter_gather_private(unit_index, &data);

	abi_camera.field_of_view = camera->field_of_view;
	abi_input.unit_index = unit_index;
	abi_input.facing_direction.i = facing_direction.i;
	abi_input.facing_direction.j = facing_direction.j;
	abi_input.facing_direction.k = facing_direction.k;
	abi_input.field_of_view =
		player_control_get_field_of_view(action->local_player_index);
	first_person_camera_adapter_result_to_abi(result, &abi_result);
	status = chupa_blood_halo_first_person_camera_update_checked(
		&abi_camera, 1, &abi_input, 1, &data, 1, &abi_result, 1);
	camera->field_of_view = abi_camera.field_of_view;
	first_person_camera_adapter_result_from_abi(&abi_result, result);
	first_person_camera_adapter_assert_status(status, &result->command, true);
}
