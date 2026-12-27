#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries/cseries.h"
#include "errors.h"
#include "camera/static_camera.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "../../../games/halo_blood/camera/following_camera_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#undef strcmp
#undef fprintf
#undef vfprintf
#undef snprintf
#undef vsnprintf
#include <string.h>
#include <stdio.h>

/* Private layouts from games/halo/camera/following_camera.c. */
struct following_camera_control
{
	short local_player_index;
	boolean active;
	byte pad3[5];
	real_euler_angles2d facing_delta;
};

struct following_camera_result
{
	struct camera_command command;
	byte parameter_flags[5];
	byte pad51[3];
	real parameter_timers[5];
};

struct camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
	int32_t unused[8];
};

struct camera_track_definition
{
	uint32_t flags;
	struct tag_block control_points;
	int32_t unused[8];
};

struct unit_camera_track
{
	struct tag_reference track;
	int32_t unused[3];
};

typedef char following_camera_adapter_track_point_size_check[
	sizeof(struct chupa_halo_following_camera_track_point) ==
	sizeof(struct camera_track_control_point) ? 1 : -1];
typedef char following_camera_adapter_track_point_position_check[
	offsetof(struct chupa_halo_following_camera_track_point, position) ==
	offsetof(struct camera_track_control_point, position) ? 1 : -1];
typedef char following_camera_adapter_track_point_orientation_check[
	offsetof(struct chupa_halo_following_camera_track_point, orientation) ==
	offsetof(struct camera_track_control_point, orientation) ? 1 : -1];
typedef char following_camera_adapter_track_point_unused_check[
	offsetof(struct chupa_halo_following_camera_track_point, unused) ==
	offsetof(struct camera_track_control_point, unused) ? 1 : -1];
typedef char following_camera_adapter_camera_size_check[
	sizeof(struct chupa_halo_following_camera) ==
	sizeof(struct following_camera) ? 1 : -1];
typedef char following_camera_adapter_camera_initialized_check[
	offsetof(struct chupa_halo_following_camera, initialized) ==
	offsetof(struct following_camera, initialized) ? 1 : -1];
typedef char following_camera_adapter_camera_confined_check[
	offsetof(struct chupa_halo_following_camera, confined) ==
	offsetof(struct following_camera, confined) ? 1 : -1];
typedef char following_camera_adapter_camera_crouched_check[
	offsetof(struct chupa_halo_following_camera, crouched) ==
	offsetof(struct following_camera, crouched) ? 1 : -1];
typedef char following_camera_adapter_camera_zoomed_check[
	offsetof(struct chupa_halo_following_camera, zoomed) ==
	offsetof(struct following_camera, zoomed) ? 1 : -1];
typedef char following_camera_adapter_camera_zoom_level_check[
	offsetof(struct chupa_halo_following_camera, zoom_level) ==
	offsetof(struct following_camera, zoom_level) ? 1 : -1];
typedef char following_camera_adapter_camera_pad6_check[
	offsetof(struct chupa_halo_following_camera, pad6) ==
	offsetof(struct following_camera, pad6) ? 1 : -1];
typedef char following_camera_adapter_camera_unit_index_check[
	offsetof(struct chupa_halo_following_camera, unit_index) ==
	offsetof(struct following_camera, unit_index) ? 1 : -1];
typedef char following_camera_adapter_camera_seat_index_check[
	offsetof(struct chupa_halo_following_camera, seat_index) ==
	offsetof(struct following_camera, seat_index) ? 1 : -1];
typedef char following_camera_adapter_camera_padE_check[
	offsetof(struct chupa_halo_following_camera, padE) ==
	offsetof(struct following_camera, padE) ? 1 : -1];
typedef char following_camera_adapter_camera_facing_offset_check[
	offsetof(struct chupa_halo_following_camera, facing_offset) ==
	offsetof(struct following_camera, facing_offset) ? 1 : -1];
typedef char following_camera_adapter_camera_distance_scale_check[
	offsetof(struct chupa_halo_following_camera, distance_scale) ==
	offsetof(struct following_camera, distance_scale) ? 1 : -1];
typedef char following_camera_adapter_control_size_check[
	sizeof(struct chupa_halo_following_camera_control) ==
	sizeof(struct following_camera_control) ? 1 : -1];
typedef char following_camera_adapter_control_player_check[
	offsetof(struct chupa_halo_following_camera_control, local_player_index) ==
	offsetof(struct following_camera_control, local_player_index) ? 1 : -1];
typedef char following_camera_adapter_control_active_check[
	offsetof(struct chupa_halo_following_camera_control, active) ==
	offsetof(struct following_camera_control, active) ? 1 : -1];
typedef char following_camera_adapter_control_pad3_check[
	offsetof(struct chupa_halo_following_camera_control, pad3) ==
	offsetof(struct following_camera_control, pad3) ? 1 : -1];
typedef char following_camera_adapter_control_facing_check[
	offsetof(struct chupa_halo_following_camera_control, facing_delta) ==
	offsetof(struct following_camera_control, facing_delta) ? 1 : -1];
typedef char following_camera_adapter_result_size_check[
	sizeof(struct chupa_halo_camera_extended_command) ==
	sizeof(struct following_camera_result) ? 1 : -1];
typedef char following_camera_adapter_result_flags_check[
	offsetof(struct chupa_halo_camera_extended_command, position_flags) ==
	offsetof(struct following_camera_result, parameter_flags) ? 1 : -1];
typedef char following_camera_adapter_result_pad_check[
	offsetof(struct chupa_halo_camera_extended_command, pad51) ==
	offsetof(struct following_camera_result, pad51) ? 1 : -1];
typedef char following_camera_adapter_result_timers_check[
	offsetof(struct chupa_halo_camera_extended_command, position_timer) ==
	offsetof(struct following_camera_result, parameter_timers) ? 1 : -1];
typedef char following_camera_adapter_input_size_check[
	sizeof(struct chupa_halo_following_camera_unit_input) == 60 ? 1 : -1];
typedef char following_camera_adapter_command_size_check[
	sizeof(struct chupa_halo_camera_extended_command) == 0x68 ? 1 : -1];

void ref_following_camera_new(struct following_camera *camera);
void ref_following_camera_update(
	struct following_camera *camera,
	struct following_camera_control const *controls,
	struct following_camera_result *result);
void ref_following_camera_deterministic(
	int32_t unit_index, real_point3d *position, real_vector3d *forward);

/* ---------- host stub state ---------- */

enum
{
	MAX_TEST_POINTS = 8,
	MAX_TEST_TRACKS = 4,
	MAX_TEST_SEATS = 4,
	TRACE_CAPACITY = 64,
};

enum host_event_kind
{
	_event_object_get = 1,
	_event_object_try,
	_event_tag_get,
	_event_scenario_globals,
	_event_unit_camera_position,
	_event_player_camera_info,
	_event_facing_angles,
	_event_object_velocities,
	_event_forge_scale,
	_event_error,
};

struct host_event
{
	int32_t kind;
	int32_t a;
	int32_t b;
	char text[192];
};

struct host_trace
{
	int32_t count;
	struct host_event events[TRACE_CAPACITY];
};

static struct host_trace trace;
static struct host_trace reference_trace;
static struct host_trace actual_trace;

static struct unit_datum test_unit;
static struct unit_datum test_vehicle;
static struct unit_definition test_unit_definition;
static struct unit_definition test_vehicle_definition;
static struct unit_seat test_seats[MAX_TEST_SEATS];
static struct tag_reference test_default_tracks[2];
static struct unit_camera_track test_unit_tracks[MAX_TEST_TRACKS];
static struct unit_camera_track test_vehicle_tracks[MAX_TEST_TRACKS];
static struct unit_camera_track test_camera_info_tracks[MAX_TEST_TRACKS];
static struct unit_camera_track test_seat_tracks[MAX_TEST_SEATS][MAX_TEST_TRACKS];
static struct camera_track_control_point test_points[MAX_TEST_POINTS];
static struct camera_track_definition test_camera_track;
static struct camera_track_definition test_zero_camera_track;
static struct game_globals test_game_globals;
static struct unit_camera test_camera_info_camera;
static int32_t test_valid_camera_track_index;
static int32_t test_vehicle_present;
static _Alignas(16) unsigned char test_zero_element[4096];

static real_point3d trap_unit_camera_position;
static real_euler_angles2d trap_facing_angles;
static real_vector3d trap_velocity;
static real trap_forge_scale;
static int32_t trap_camera_unit_index;
static short trap_camera_seat_index;
static struct unit_camera const *trap_camera;
static int trap_camera_has_camera;

char temporary[256];

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
	va_list arguments;
	int result;

	va_start(arguments, format);
	result = vfprintf(stream, format, arguments);
	va_end(arguments);
	return result;
}

int halo_linux_snprintf(char *buffer, size_t count, const char *format, ...)
{
	va_list arguments;
	int result;

	va_start(arguments, format);
	result = vsnprintf(buffer, count, format, arguments);
	va_end(arguments);
	return result;
}

int halo_linux_vsnprintf(
	char *buffer, size_t count, const char *format, va_list arguments)
{
	return vsnprintf(buffer, count, format, arguments);
}

int32_t csstrcmp(const char *s1, const char *s2)
{
	return strcmp(s1, s2);
}

static struct host_event *append_event(int32_t kind, int32_t a, int32_t b)
{
	struct host_event *event;

	if (trace.count >= TRACE_CAPACITY)
	{
		fprintf(stderr, "following camera trace overflow\n");
		abort();
	}
	event = &trace.events[trace.count++];
	memset(event, 0, sizeof *event);
	event->kind = kind;
	event->a = a;
	event->b = b;
	return event;
}

static void reset_trace(void)
{
	trace.count = 0;
}

/* ---------- host stubs ---------- */

double halo_sin(double value)
{
	return (sin)(value);
}

double halo_cos(double value)
{
	return (cos)(value);
}

double halo_asin(double value)
{
	return (asin)(value);
}

char *csprintf(char *buffer, char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	if (buffer != NULL)
		vsnprintf(buffer, 2048, format, arguments);
	va_end(arguments);
	return buffer;
}

void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
	(void)information;
	(void)file;
	(void)line;
	(void)fatal;
}

void system_exit(int32_t code)
{
	(void)code;
}

void *csmemcpy(void *destination, const void *source, uint32_t size)
{
	return memcpy(destination, source, (size_t)size);
}

void error(short priority, const char *format, ...)
{
	va_list arguments;
	char message[192];
	struct host_event *event;

	va_start(arguments, format);
	vsnprintf(message, sizeof message, format, arguments);
	va_end(arguments);
	event = append_event(_event_error, (int32_t)priority, 0);
	snprintf(event->text, sizeof event->text, "%s", message);
}

real_vector3d *vector3d_from_euler_angles2d(
	real_vector3d *vector, real_euler_angles2d const *angles)
{
	real cosine_pitch = cosine(angles->pitch);

	vector->i = cosine(angles->yaw) * cosine_pitch;
	vector->j = sine(angles->yaw) * cosine_pitch;
	vector->k = sine(angles->pitch);
	return vector;
}

void observer_up_from_forward(
	real_vector3d const *forward, real_vector3d *up)
{
	real_vector3d right;

	right.i = forward->j;
	right.j = -forward->i;
	right.k = 0.0f;
	if (normalize3d(&right) == 0.0f)
	{
		right.i = 1.0f;
		right.j = right.k = 0.0f;
	}
	cross_product3d(&right, forward, up);
}

void *object_get_and_verify_type(int32_t object_index, uint32_t valid_type_flags)
{
	append_event(_event_object_get, object_index, (int32_t)valid_type_flags);
	return &test_unit;
}

void *object_try_and_get_and_verify_type(
	int32_t object_index, uint32_t valid_type_flags)
{
	append_event(_event_object_try, object_index, (int32_t)valid_type_flags);
	return test_vehicle_present ? &test_vehicle : NULL;
}

void object_get_velocities(
	int32_t object_index,
	real_vector3d *translational_velocity,
	real_vector3d *angular_velocity)
{
	append_event(_event_object_velocities, object_index, 0);
	if (translational_velocity != NULL)
		*translational_velocity = trap_velocity;
	if (angular_velocity != NULL)
	{
		angular_velocity->i = 0.0f;
		angular_velocity->j = 0.0f;
		angular_velocity->k = 0.0f;
	}
}

void unit_get_camera_position(
	int32_t unit_index, real_point3d *camera_position)
{
	append_event(_event_unit_camera_position, unit_index, 0);
	*camera_position = trap_unit_camera_position;
}

void player_control_get_unit_camera_info(
	short local_player_index,
	struct player_control_unit_camera_info *camera_info)
{
	append_event(_event_player_camera_info, local_player_index, 0);
	camera_info->unit_index = trap_camera_unit_index;
	camera_info->seat_index = trap_camera_seat_index;
	camera_info->pad6 = 0;
	camera_info->camera = trap_camera_has_camera ? trap_camera : NULL;
	camera_info->position = trap_unit_camera_position;
}

real_euler_angles2d const *player_control_get_facing_angles(
	short local_player_index)
{
	append_event(_event_facing_angles, local_player_index, 0);
	return &trap_facing_angles;
}

real forge_flyable_camera_scale(int32_t unit_index)
{
	append_event(_event_forge_scale, unit_index, 0);
	return trap_forge_scale;
}

void *tag_get(int32_t group_tag, int32_t tag_index)
{
	append_event(_event_tag_get, group_tag, tag_index);
	if (group_tag == (int32_t)'trak')
	{
		if (tag_index == test_valid_camera_track_index)
			return &test_camera_track;
		return &test_zero_camera_track;
	}
	if (group_tag == UNIT_DEFINITION_TAG)
		return &test_unit_definition;
	if (group_tag == VEHICLE_DEFINITION_TAG)
		return &test_vehicle_definition;
	return NULL;
}

struct game_globals *scenario_get_game_globals(void)
{
	append_event(_event_scenario_globals, 0, 0);
	return &test_game_globals;
}

static void *test_block_element(
	struct tag_block const *block,
	void *base,
	int32_t index,
	int32_t element_size)
{
	if (index >= 0 && index < block->count && block->address)
		return (void *)((unsigned char *)base +
			(size_t)index * (size_t)element_size);
	return test_zero_element;
}

void *tag_block_get_element_with_size(
	struct tag_block const *block, int32_t index, int32_t element_size)
{
	int seat;

	if (block == &test_vehicle_definition.unit.seats)
		return test_block_element(block, test_seats, index, element_size);
	if (block == &test_camera_track.control_points)
		return test_block_element(block, test_points, index, element_size);
	if (block == &test_game_globals.camera)
		return test_block_element(block, test_default_tracks, index, element_size);
	if (block == &test_unit_definition.unit.camera.unit_camera_tracks)
		return test_block_element(block, test_unit_tracks, index, element_size);
	if (block == &test_vehicle_definition.unit.camera.unit_camera_tracks)
		return test_block_element(block, test_vehicle_tracks, index, element_size);
	if (block == &test_camera_info_camera.unit_camera_tracks)
		return test_block_element(block, test_camera_info_tracks, index, element_size);
	for (seat = 0; seat < MAX_TEST_SEATS; ++seat)
	{
		if (block == &test_seats[seat].camera.unit_camera_tracks)
			return test_block_element(
				block, test_seat_tracks[seat], index, element_size);
	}
	return test_zero_element;
}

/* ---------- host configuration ---------- */

static void configure_tracks(
	struct unit_camera *camera,
	struct unit_camera_track *tracks,
	int32_t count,
	int32_t track_index)
{
	int index;
	int unused;

	camera->unit_camera_tracks.count = count;
	camera->unit_camera_tracks.address = 1;
	camera->unit_camera_tracks.definition = 0;
	for (index = 0; index < MAX_TEST_TRACKS; ++index)
	{
		memset(&tracks[index], 0, sizeof tracks[index]);
		tracks[index].track.index = NONE;
		for (unused = 0; unused < 3; ++unused)
			tracks[index].unused[unused] = 0;
	}
	if (count > 0 && count <= MAX_TEST_TRACKS)
		tracks[0].track.index = track_index;
}

static void configure_default_tracks(int32_t count, int32_t index)
{
	int i;

	test_game_globals.camera.count = count;
	test_game_globals.camera.address = 1;
	test_game_globals.camera.definition = 0;
	for (i = 0; i < 2; ++i)
	{
		memset(&test_default_tracks[i], 0, sizeof test_default_tracks[i]);
		test_default_tracks[i].index = NONE;
	}
	if (count > 0 && count <= 2)
		test_default_tracks[0].index = index;
}

static void configure_points(int32_t count, uint32_t seed)
{
	int index;

	test_camera_track.control_points.count = count;
	test_camera_track.control_points.address = 1;
	test_camera_track.control_points.definition = 0;
	for (index = 0; index < MAX_TEST_POINTS; ++index)
	{
		real base = (real)((seed + (uint32_t)index * 3u) % 9u) - 4.0f;

		memset(&test_points[index], 0, sizeof test_points[index]);
		if (index < count)
		{
			test_points[index].position.i = base + (real)index * 0.5f;
			test_points[index].position.j = base * 0.25f;
			test_points[index].position.k = 1.0f + (real)index * 0.75f;
		}
	}
}

static void configure_constant_points(real x, real y, real z)
{
	int index;

	test_camera_track.control_points.count = 4;
	test_camera_track.control_points.address = 1;
	test_camera_track.control_points.definition = 0;
	for (index = 0; index < 4; ++index)
	{
		memset(&test_points[index], 0, sizeof test_points[index]);
		test_points[index].position.i = x;
		test_points[index].position.j = y;
		test_points[index].position.k = z;
	}
}

static void configure_parent(
	int32_t parent_index,
	int vehicle_present,
	short seat_index,
	uint32_t seat_flags)
{
	test_unit.object.parent_object_index = parent_index;
	test_vehicle_present = vehicle_present;
	test_unit.unit.parent_seat_index = seat_index;
	if (seat_index >= 0 && seat_index < MAX_TEST_SEATS)
		test_seats[seat_index].flags = seat_flags;
}

static void reset_host_defaults(void)
{
	int seat;

	memset(&test_unit, 0, sizeof test_unit);
	memset(&test_vehicle, 0, sizeof test_vehicle);
	memset(&test_unit_definition, 0, sizeof test_unit_definition);
	memset(&test_vehicle_definition, 0, sizeof test_vehicle_definition);
	memset(test_seats, 0, sizeof test_seats);
	memset(test_default_tracks, 0, sizeof test_default_tracks);
	memset(test_unit_tracks, 0, sizeof test_unit_tracks);
	memset(test_vehicle_tracks, 0, sizeof test_vehicle_tracks);
	memset(test_camera_info_tracks, 0, sizeof test_camera_info_tracks);
	memset(test_seat_tracks, 0, sizeof test_seat_tracks);
	memset(test_points, 0, sizeof test_points);
	memset(&test_camera_track, 0, sizeof test_camera_track);
	memset(&test_zero_camera_track, 0, sizeof test_zero_camera_track);
	memset(&test_game_globals, 0, sizeof test_game_globals);
	memset(&test_camera_info_camera, 0, sizeof test_camera_info_camera);
	memset(test_zero_element, 0, sizeof test_zero_element);

	test_unit.definition_index = 11;
	test_unit.object.parent_object_index = NONE;
	test_unit.unit.parent_seat_index = 0;
	test_unit.unit.control_flags = 0;
	test_unit.unit.aiming_vector.i = 0.0f;
	test_unit.unit.aiming_vector.j = 0.0f;
	test_unit.unit.aiming_vector.k = 1.0f;
	test_vehicle.definition_index = 21;

	test_unit_definition.unit.seats.count = MAX_TEST_SEATS;
	test_unit_definition.unit.seats.address = 1;
	test_unit_definition.unit.camera.unit_camera_tracks.address = 1;
	test_vehicle_definition.unit.seats.count = MAX_TEST_SEATS;
	test_vehicle_definition.unit.seats.address = 1;
	test_vehicle_definition.unit.camera.unit_camera_tracks.address = 1;
	test_camera_info_camera.unit_camera_tracks.address = 1;
	for (seat = 0; seat < MAX_TEST_SEATS; ++seat)
	{
		test_seats[seat].camera.unit_camera_tracks.address = 1;
		configure_tracks(&test_seats[seat].camera, test_seat_tracks[seat], 0, NONE);
	}
	configure_tracks(
		&test_unit_definition.unit.camera, test_unit_tracks, 0, NONE);
	configure_tracks(
		&test_vehicle_definition.unit.camera, test_vehicle_tracks, 0, NONE);
	configure_tracks(&test_camera_info_camera, test_camera_info_tracks, 0, NONE);
	configure_default_tracks(1, 0);
	configure_points(4, 1);
	test_camera_track.flags = 0;
	test_valid_camera_track_index = 0;
	test_vehicle_present = 0;

	trap_unit_camera_position.x = 10.0f;
	trap_unit_camera_position.y = 20.0f;
	trap_unit_camera_position.z = 30.0f;
	trap_facing_angles.yaw = 0.25f;
	trap_facing_angles.pitch = 0.1f;
	trap_velocity.i = 4.0f;
	trap_velocity.j = 5.0f;
	trap_velocity.k = 6.0f;
	trap_forge_scale = 1.0f;
	trap_camera_unit_index = 3;
	trap_camera_seat_index = 1;
	trap_camera = &test_camera_info_camera;
	trap_camera_has_camera = 1;
}

/* ---------- comparison helpers ---------- */

static void fail_bytes(
	const char *what,
	const char *label,
	const void *expected,
	const void *actual,
	size_t size)
{
	const unsigned char *a = expected;
	const unsigned char *b = actual;
	size_t index;

	for (index = 0; index < size; ++index)
	{
		if (a[index] != b[index])
		{
			fprintf(stderr,
				"%s mismatch (%s) byte %zu: %02x != %02x\n",
				what, label, index, a[index], b[index]);
			abort();
		}
	}
}

static void assert_same_bytes(
	const char *what,
	const char *label,
	const void *expected,
	const void *actual,
	size_t size)
{
	if (memcmp(expected, actual, size) != 0)
		fail_bytes(what, label, expected, actual, size);
}

static void assert_same_trace(
	const struct host_trace *expected,
	const struct host_trace *actual,
	const char *label)
{
	int index;

	if (expected->count != actual->count)
	{
		fprintf(stderr,
			"host trace count mismatch (%s): %d != %d\n",
			label, expected->count, actual->count);
		abort();
	}
	for (index = 0; index < expected->count; ++index)
	{
		const struct host_event *a = &expected->events[index];
		const struct host_event *b = &actual->events[index];

		if (a->kind != b->kind || a->a != b->a || a->b != b->b ||
			strcmp(a->text, b->text) != 0)
		{
			fprintf(stderr,
				"host trace mismatch (%s) event %d: kind %d/%d a %d/%d b %d/%d text '%s'/'%s'\n",
				label, index, a->kind, b->kind, a->a, b->a, a->b, b->b,
				a->text, b->text);
			abort();
		}
	}
}

static int trace_count_kind(const struct host_trace *saved, int32_t kind)
{
	int index;
	int count = 0;

	for (index = 0; index < saved->count; ++index)
	{
		if (saved->events[index].kind == kind)
			count++;
	}
	return count;
}

/* ---------- test case runners ---------- */

static void run_new_case(
	struct following_camera const *initial, const char *label)
{
	struct following_camera reference = *initial;
	struct following_camera actual = *initial;

	reset_trace();
	ref_following_camera_new(&reference);
	assert(trace.count == 0);
	reference_trace = trace;
	reset_trace();
	following_camera_new(&actual);
	actual_trace = trace;
	assert_same_trace(&reference_trace, &actual_trace, label);
	assert_same_bytes(
		"camera", label, &reference, &actual, sizeof reference);
}

static void run_deterministic_case(int32_t unit_index, const char *label)
{
	real_point3d reference_position = { { 111.0f, 222.0f, 333.0f } };
	real_point3d actual_position = reference_position;
	real_vector3d reference_forward;
	real_vector3d actual_forward;

	reference_forward.i = 444.0f;
	reference_forward.j = 555.0f;
	reference_forward.k = 666.0f;
	actual_forward = reference_forward;

	reset_trace();
	ref_following_camera_deterministic(
		unit_index, &reference_position, &reference_forward);
	reference_trace = trace;

	reset_trace();
	following_camera_deterministic(
		unit_index, &actual_position, &actual_forward);
	actual_trace = trace;

	assert_same_trace(&reference_trace, &actual_trace, label);
	assert_same_bytes(
		"position", label,
		&reference_position, &actual_position, sizeof reference_position);
	assert_same_bytes(
		"forward", label,
		&reference_forward, &actual_forward, sizeof reference_forward);
}

static void step_update_case(
	struct following_camera *reference_camera,
	struct following_camera *actual_camera,
	struct following_camera_control const *controls,
	struct following_camera_result *reference_result,
	struct following_camera_result *actual_result,
	const char *label)
{
	reset_trace();
	ref_following_camera_update(
		reference_camera, controls, reference_result);
	reference_trace = trace;

	reset_trace();
	following_camera_update(actual_camera, controls, actual_result);
	actual_trace = trace;

	assert_same_trace(&reference_trace, &actual_trace, label);
	assert_same_bytes(
		"camera", label,
		reference_camera, actual_camera, sizeof *reference_camera);
	assert_same_bytes(
		"result", label,
		reference_result, actual_result, sizeof *reference_result);
}

static void run_update_case(
	struct following_camera const *camera_input,
	struct following_camera_control const *controls,
	struct following_camera_result const *result_input,
	const char *label)
{
	struct following_camera reference_camera = *camera_input;
	struct following_camera actual_camera = *camera_input;
	struct following_camera_result reference_result = *result_input;
	struct following_camera_result actual_result = *result_input;

	step_update_case(
		&reference_camera, &actual_camera, controls,
		&reference_result, &actual_result, label);
}

/* ---------- fixtures ---------- */

static struct following_camera make_camera_state(
	uint8_t initialized,
	int32_t unit_index,
	int16_t seat_index,
	uint8_t crouched,
	real yaw,
	real pitch,
	real distance_scale)
{
	struct following_camera camera;

	memset(&camera, 0, sizeof camera);
	camera.initialized = initialized;
	camera.confined = (uint8_t)(initialized ? 1 : 0);
	camera.crouched = crouched;
	camera.zoomed = (uint8_t)(unit_index & 1);
	camera.zoom_level = (int16_t)(unit_index % 7);
	camera.pad6 = 0x1234;
	camera.unit_index = unit_index;
	camera.seat_index = seat_index;
	camera.padE = 0x2345;
	camera.facing_offset.yaw = yaw;
	camera.facing_offset.pitch = pitch;
	camera.distance_scale = distance_scale;
	return camera;
}

static struct following_camera_control make_controls(
	short local_player_index, uint8_t active, real yaw, real pitch)
{
	struct following_camera_control controls;

	memset(&controls, 0, sizeof controls);
	controls.local_player_index = local_player_index;
	controls.active = active;
	controls.pad3[0] = 0x11;
	controls.pad3[1] = 0x22;
	controls.pad3[2] = 0x33;
	controls.pad3[3] = 0x44;
	controls.pad3[4] = 0x55;
	controls.facing_delta.yaw = yaw;
	controls.facing_delta.pitch = pitch;
	return controls;
}

static struct following_camera_result make_result_state(
	int32_t flags,
	real offset_timer,
	real orientation_timer)
{
	struct following_camera_result result;

	memset(&result, 0, sizeof result);
	result.command.flags = flags;
	result.command.position.x = 1.0f;
	result.command.position.y = 2.0f;
	result.command.position.z = 3.0f;
	result.command.offset.i = 4.0f;
	result.command.offset.j = 5.0f;
	result.command.offset.k = 6.0f;
	result.command.depth = 7.0f;
	result.command.field_of_view = 0.8f;
	result.command.forward.i = 0.0f;
	result.command.forward.j = 0.0f;
	result.command.forward.k = 1.0f;
	result.command.up.i = 0.0f;
	result.command.up.j = 1.0f;
	result.command.up.k = 0.0f;
	result.command.velocity.i = 8.0f;
	result.command.velocity.j = 9.0f;
	result.command.velocity.k = 10.0f;
	result.command.timer = 11.0f;
	result.parameter_flags[0] = 6;
	result.parameter_flags[1] = 5;
	result.parameter_flags[2] = 4;
	result.parameter_flags[3] = 3;
	result.parameter_flags[4] = 2;
	result.pad51[0] = 0x71;
	result.pad51[1] = 0x72;
	result.pad51[2] = 0x73;
	result.parameter_timers[0] = 12.0f;
	result.parameter_timers[1] = offset_timer;
	result.parameter_timers[2] = 13.0f;
	result.parameter_timers[3] = 14.0f;
	result.parameter_timers[4] = orientation_timer;
	return result;
}

static uint32_t next_random(uint32_t *state)
{
	uint32_t value = *state;

	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	*state = value;
	return value;
}

static real random_real(uint32_t *random, real range)
{
	int32_t value = (int32_t)(next_random(random) % 20001u) - 10000;

	return (real)value / 10000.0f * range;
}

/* ---------- known tests ---------- */

static void test_new_case(void)
{
	struct following_camera initial;

	reset_host_defaults();
	memset(&initial, 0xA5, sizeof initial);
	initial.initialized = 1;
	initial.confined = 1;
	initial.crouched = 1;
	initial.zoomed = 1;
	initial.zoom_level = -12;
	initial.pad6 = 0x3456;
	initial.unit_index = 1234;
	initial.seat_index = -7;
	initial.padE = 0x4567;
	initial.facing_offset.yaw = 0.75f;
	initial.facing_offset.pitch = -0.5f;
	initial.distance_scale = 2.25f;
	run_new_case(&initial, "known new");

	assert(initial.initialized == 1);
	{
		struct following_camera actual = initial;

		following_camera_new(&actual);
		assert(actual.initialized == 0);
		assert(actual.confined == 0);
		assert(actual.crouched == 0);
		assert(actual.zoomed == 0);
		assert(actual.zoom_level == 0);
		assert(actual.unit_index == NONE);
		assert(actual.seat_index == NONE);
		assert(actual.facing_offset.yaw == 0.0f);
		assert(actual.facing_offset.pitch == 0.0f);
		assert(actual.distance_scale == 1.0f);
		assert(actual.pad6 == 0x3456);
		assert(actual.padE == 0x4567);
	}
}

static void test_short_track_report(void)
{
	char expected[192];

	reset_host_defaults();
	configure_points(2, 3);
	reset_trace();
	run_deterministic_case(4, "short track report");
	assert(trace_count_kind(&reference_trace, _event_error) == 1);
	snprintf(expected, sizeof expected,
		"following camera: a camera track has %d control points, and the curve wants four, so the camera uses the points it has",
		2);
	assert(reference_trace.events[reference_trace.count - 1].kind ==
		_event_error);
	assert(reference_trace.events[reference_trace.count - 1].a ==
		(int32_t)_error_silent);
	assert(strcmp(
		reference_trace.events[reference_trace.count - 1].text,
		expected) == 0);

	/* The report is once per process, as in the reference's static flag. */
	configure_points(0, 4);
	run_deterministic_case(4, "second short track stays silent");
	assert(trace_count_kind(&reference_trace, _event_error) == 0);
	configure_points(1, 5);
	run_deterministic_case(4, "one point short track stays silent");
	assert(trace_count_kind(&reference_trace, _event_error) == 0);
	configure_points(3, 6);
	run_deterministic_case(4, "three point short track stays silent");
	assert(trace_count_kind(&reference_trace, _event_error) == 0);
}

static void test_deterministic_known(void)
{
	reset_host_defaults();
	configure_constant_points(1.0f, 2.0f, 3.0f);
	test_unit.unit.aiming_vector.i = 1.0f;
	test_unit.unit.aiming_vector.j = 0.0f;
	test_unit.unit.aiming_vector.k = 0.0f;
	trap_unit_camera_position.x = 10.0f;
	trap_unit_camera_position.y = 20.0f;
	trap_unit_camera_position.z = 30.0f;
	run_deterministic_case(7, "deterministic constant track");

	/* Unnormalized horizontal aim is normalized by the policy. */
	test_unit.unit.aiming_vector.i = 3.0f;
	test_unit.unit.aiming_vector.j = 4.0f;
	test_unit.unit.aiming_vector.k = 0.5f;
	run_deterministic_case(7, "deterministic normalized horizontal");

	/* Zero and tiny horizontal aim skip normalization. */
	test_unit.unit.aiming_vector.i = 0.0f;
	test_unit.unit.aiming_vector.j = 0.0f;
	test_unit.unit.aiming_vector.k = 1.0f;
	run_deterministic_case(7, "deterministic vertical aim");
	test_unit.unit.aiming_vector.i = 0.00005f;
	test_unit.unit.aiming_vector.j = 0.0f;
	test_unit.unit.aiming_vector.k = 0.0f;
	run_deterministic_case(7, "deterministic tiny horizontal");
}

static void test_track_sources(void)
{
	int seat;
	uint32_t flags[4] = {
		FLAG(_unit_seat_invisible_bit),
		FLAG(_unit_seat_driver_bit),
		FLAG(_unit_seat_third_person_camera_bit),
		FLAG(_unit_seat_driver_bit) | FLAG(_unit_seat_third_person_camera_bit),
	};

	reset_host_defaults();
	configure_points(4, 11);
	run_deterministic_case(2, "default track");

	configure_tracks(&test_unit_definition.unit.camera, test_unit_tracks, 1, 7);
	test_valid_camera_track_index = 7;
	run_deterministic_case(2, "unit camera track");

	configure_tracks(
		&test_unit_definition.unit.camera, test_unit_tracks, 1, NONE);
	configure_default_tracks(1, 0);
	test_valid_camera_track_index = 0;
	run_deterministic_case(2, "unit track none falls back to default");

	configure_default_tracks(1, 13);
	test_valid_camera_track_index = 13;
	run_deterministic_case(2, "default track index");

	configure_default_tracks(1, 99);
	test_valid_camera_track_index = 13;
	run_deterministic_case(2, "missing track index zero points");

	configure_default_tracks(1, 0);
	test_valid_camera_track_index = 0;
	configure_tracks(
		&test_unit_definition.unit.camera, test_unit_tracks, 0, NONE);
	configure_tracks(
		&test_seats[1].camera, test_seat_tracks[1], 1, 21);
	test_valid_camera_track_index = 21;
	for (seat = 0; seat < 4; ++seat)
	{
		configure_parent(42, 1, 1, flags[seat]);
		run_deterministic_case(8, "seat camera track flags");
	}
	configure_parent(42, 0, 1, flags[2]);
	run_deterministic_case(8, "missing vehicle falls back");
	configure_parent(42, 1, 1, 0);
	run_deterministic_case(8, "seat without camera falls back");

	/* Negative track count and short/boundary track lengths. */
	configure_parent(NONE, 0, 0, 0);
	configure_tracks(
		&test_unit_definition.unit.camera, test_unit_tracks, -1, 21);
	run_deterministic_case(8, "negative unit track count");

	configure_default_tracks(1, 0);
	test_valid_camera_track_index = 0;
	configure_tracks(
		&test_unit_definition.unit.camera, test_unit_tracks, 0, NONE);
	{
		static const int32_t counts[] = { -1, 0, 1, 2, 3, 4, 5, 6, 8 };
		size_t index;

		for (index = 0; index < sizeof counts / sizeof counts[0]; ++index)
		{
			configure_points(counts[index], (uint32_t)index + 20u);
			test_unit.unit.aiming_vector.i = 0.6f;
			test_unit.unit.aiming_vector.j = 0.8f;
			test_unit.unit.aiming_vector.k = 0.0f;
			run_deterministic_case(9, "track length boundary");
			test_unit.unit.aiming_vector.i = 0.0f;
			test_unit.unit.aiming_vector.j = 0.0f;
			test_unit.unit.aiming_vector.k = 1.0f;
			run_deterministic_case(9, "track length pitch high");
			test_unit.unit.aiming_vector.k = -1.0f;
			run_deterministic_case(9, "track length pitch low");
		}
	}
}

static void test_update_known_sequence(void)
{
	struct following_camera reference_camera;
	struct following_camera actual_camera;
	struct following_camera_control controls;
	struct following_camera_result reference_result;
	struct following_camera_result actual_result;

	reset_host_defaults();
	configure_constant_points(1.0f, 2.0f, 3.0f);
	test_unit.unit.control_flags = FLAG(_unit_control_crouch_modifier_bit);
	test_unit.unit.aiming_vector.i = 0.3f;
	test_unit.unit.aiming_vector.j = 0.4f;
	test_unit.unit.aiming_vector.k = 0.5f;
	trap_unit_camera_position.x = 10.0f;
	trap_unit_camera_position.y = 20.0f;
	trap_unit_camera_position.z = 30.0f;
	trap_facing_angles.yaw = 0.25f;
	trap_facing_angles.pitch = 0.1f;
	trap_velocity.i = 4.0f;
	trap_velocity.j = 5.0f;
	trap_velocity.k = 6.0f;
	trap_forge_scale = 2.0f;
	trap_camera_unit_index = 12;
	trap_camera_seat_index = 1;
	trap_camera_has_camera = 1;
	trap_camera = &test_camera_info_camera;
	controls = make_controls(3, 1, 0.5f, -0.25f);

	reference_camera = make_camera_state(0, 9, 2, 0, 0.0f, 0.0f, 1.0f);
	actual_camera = reference_camera;
	reference_result = make_result_state(99, 0.1f, 0.1f);
	actual_result = reference_result;

	step_update_case(
		&reference_camera, &actual_camera, &controls,
		&reference_result, &actual_result, "known update first");
	assert(reference_camera.initialized == 1);
	assert(reference_camera.unit_index == 12);
	assert(reference_camera.seat_index == 1);
	assert(reference_camera.distance_scale == 2.0f);
	assert(reference_camera.crouched == 1);
	assert(reference_camera.facing_offset.yaw == 0.5f);
	assert(reference_camera.facing_offset.pitch == -0.25f);
	assert(reference_result.command.flags == 1);
	assert(reference_result.command.timer == 0.0f);
	assert(reference_result.command.field_of_view ==
		DEGREES_TO_RADIANS(70.0f));
	assert(reference_result.parameter_flags[1] == 1);
	assert(reference_result.parameter_timers[1] == 0.5f);
	assert(reference_result.parameter_flags[4] == 1);
	assert(reference_result.parameter_timers[4] == 0.4f);
	assert(reference_result.command.velocity.i == 4.0f);
	assert(reference_result.command.velocity.j == 5.0f);
	assert(reference_result.command.velocity.k == 6.0f);
	assert(reference_result.command.position.x == 10.0f);
	assert(reference_result.command.position.y == 20.0f);
	assert(reference_result.command.position.z == 30.0f);

	/* A unit/seat change cuts (timer = 1) and inactive controls clear the
	 * facing offset while leaving prior timers alone. */
	trap_camera_unit_index = 13;
	controls = make_controls(3, 0, 0.5f, -0.25f);
	test_unit.unit.control_flags = FLAG(_unit_control_jump_bit);
	step_update_case(
		&reference_camera, &actual_camera, &controls,
		&reference_result, &actual_result, "known update cut");
	assert(reference_result.command.timer == 1.0f);
	assert(reference_camera.facing_offset.yaw == 0.0f);
	assert(reference_camera.facing_offset.pitch == 0.0f);
	assert(reference_camera.unit_index == 13);
	assert(reference_result.parameter_flags[1] == 1);
	assert(reference_result.parameter_timers[1] == 0.5f);
	assert(reference_result.parameter_flags[4] == 1);
	assert(reference_result.parameter_timers[4] == 0.4f);

	/* Same unit and seat no longer cuts, crouched change toggles timer. */
	controls = make_controls(3, 0, 0.0f, 0.0f);
	test_unit.unit.control_flags = 0;
	step_update_case(
		&reference_camera, &actual_camera, &controls,
		&reference_result, &actual_result, "known update uncrouch");
	assert(reference_result.command.timer == 0.0f);
	assert(reference_camera.crouched == 0);
	assert(reference_result.parameter_flags[1] == 1);
	assert(reference_result.parameter_timers[1] == 0.5f);

	/* No camera leaves the command orientation/offset/velocity alone. */
	trap_camera_has_camera = 0;
	trap_camera_unit_index = 20;
	trap_camera_seat_index = 5;
	reference_result.command.forward.i = 0.0f;
	reference_result.command.forward.j = 0.0f;
	reference_result.command.forward.k = 1.0f;
	reference_result.command.offset.i = 7.0f;
	reference_result.command.offset.j = 8.0f;
	reference_result.command.offset.k = 9.0f;
	reference_result.command.velocity.i = 1.0f;
	reference_result.command.velocity.j = 2.0f;
	reference_result.command.velocity.k = 3.0f;
	actual_result = reference_result;
	controls = make_controls(3, 1, 0.75f, 0.5f);
	step_update_case(
		&reference_camera, &actual_camera, &controls,
		&reference_result, &actual_result, "known update no camera");
	assert(reference_camera.facing_offset.yaw == 0.0f);
	assert(reference_camera.facing_offset.pitch == 0.0f);
	assert(reference_result.command.flags == 0);
	assert(reference_result.command.offset.i == 7.0f);
	assert(reference_result.command.offset.j == 8.0f);
	assert(reference_result.command.offset.k == 9.0f);
	assert(reference_result.command.velocity.i == 1.0f);
	assert(reference_result.command.velocity.j == 2.0f);
	assert(reference_result.command.velocity.k == 3.0f);
	assert(reference_result.command.forward.k == 1.0f);
	assert(reference_result.command.timer == 1.0f);
}

static void test_update_pitch_clamp(void)
{
	struct following_camera camera;
	struct following_camera_control controls;
	struct following_camera_result result;

	reset_host_defaults();
	configure_constant_points(1.0f, 2.0f, 3.0f);
	camera = make_camera_state(1, 4, 2, 0, 0.7f, -0.4f, 0.5f);
	controls = make_controls(1, 0, 0.2f, 0.3f);
	result = make_result_state(0x5a5a5a5a, 0.9f, 0.9f);
	trap_camera_unit_index = 4;
	trap_camera_seat_index = 2;
	trap_camera_has_camera = 1;
	trap_facing_angles.yaw = 0.0f;
	trap_facing_angles.pitch = 3.0f;
	run_update_case(&camera, &controls, &result, "pitch clamp high");
	assert(camera.facing_offset.yaw == 0.0f);
	assert(camera.facing_offset.pitch == 0.0f);
	assert(result.command.flags == 1);
	assert(result.command.timer == 0.0f);
	assert(result.command.forward.k > 0.9999f);
	assert(result.command.forward.k < 1.0001f);

	camera = make_camera_state(1, 4, 2, 0, 0.0f, 0.0f, 1.0f);
	trap_facing_angles.pitch = -3.0f;
	run_update_case(&camera, &controls, &result, "pitch clamp low");
	assert(result.command.forward.k < -0.9999f);
	assert(result.command.forward.k > -1.0001f);

	/* Inactive controls keep a zero facing offset but still reset none. */
	controls = make_controls(1, 0, 0.0f, 0.0f);
	camera = make_camera_state(1, 4, 2, 0, 0.0f, 0.0f, 1.0f);
	trap_facing_angles.yaw = 1.3f;
	trap_facing_angles.pitch = 0.7f;
	run_update_case(&camera, &controls, &result, "inactive no offset");
	assert(camera.facing_offset.yaw == 0.0f);
	assert(camera.facing_offset.pitch == 0.0f);
}

static real random_angle_fixed(size_t a, size_t b)
{
	static const real angles[] = { -3.5f, -1.5707964f, -0.5f, 0.0f, 0.5f, 1.5707964f, 3.5f };

	return angles[(a + b) % (sizeof angles / sizeof angles[0])];
}

static void test_update_boundaries(void)
{
	static const real distances[] = { -1.0f, 0.0f, 0.25f, 1.0f, 2.0f, 100.0f };
	static const real positions[] = { -5000.0f, 0.0f, 5000.0f, 5001.0f };
	static const real timers[] = { -1.0f, 0.0f, 0.3f, 0.4f, 0.5f, 1.0f, 10.0f };
	static const int32_t flags[] = { 0, 1, -1, 0x40000000, 0x7fffffff };
	size_t di, pi, ti, fi;

	for (di = 0; di < sizeof distances / sizeof distances[0]; ++di)
	{
		for (pi = 0; pi < sizeof positions / sizeof positions[0]; ++pi)
		{
			for (ti = 0; ti < sizeof timers / sizeof timers[0]; ++ti)
			{
				for (fi = 0; fi < sizeof flags / sizeof flags[0]; ++fi)
				{
					struct following_camera camera;
					struct following_camera_control controls;
					struct following_camera_result result;

					reset_host_defaults();
					configure_points(4, (uint32_t)(di + pi + ti + fi));
					camera = make_camera_state(
						(uint8_t)(fi & 1), (int32_t)(pi * 10 + di),
						(int16_t)(ti + 1), (uint8_t)(fi & 1),
						random_angle_fixed(ti, fi), timers[ti], 1.0f);
					controls = make_controls(
						(short)(ti + pi), (uint8_t)(fi & 1),
						timers[ti], -timers[ti]);
					result = make_result_state(flags[fi], timers[ti], timers[ti]);
					result.command.position.x = positions[pi];
					trap_unit_camera_position.x = positions[pi];
					trap_unit_camera_position.y = positions[pi];
					trap_unit_camera_position.z = positions[pi];
					trap_forge_scale = distances[di];
					trap_camera_unit_index = (int32_t)(di + pi);
					trap_camera_seat_index = (short)(ti + fi);
					trap_camera_has_camera = (int)(fi & 1);
					trap_camera = &test_camera_info_camera;
					test_unit.unit.control_flags = (uint32_t)(fi * 3u);
					run_update_case(
						&camera, &controls, &result,
						"update boundary values");
				}
			}
		}
	}
}

static void test_deterministic_boundaries(void)
{
	static const real aims[] = {
		0.0f, 0.00001f, 0.00005f, 0.0001f, 0.0002f,
		0.5f, 1.0f, -1.0f, 3.0f, -4.0f,
	};
	size_t ai, ai2, ki;

	for (ai = 0; ai < sizeof aims / sizeof aims[0]; ++ai)
	{
		for (ai2 = 0; ai2 < sizeof aims / sizeof aims[0]; ++ai2)
		{
			for (ki = 0; ki < sizeof aims / sizeof aims[0]; ++ki)
			{
				real z = aims[ki];

				if (z < -1.0f || z > 1.0f)
					continue;
				reset_host_defaults();
				configure_points(4, (uint32_t)(ai * 17 + ai2 * 3 + ki));
				test_unit.unit.aiming_vector.i = aims[ai];
				test_unit.unit.aiming_vector.j = aims[ai2];
				test_unit.unit.aiming_vector.k = z;
				trap_unit_camera_position.x = (real)((ai % 3) - 1) * 5000.0f;
				trap_unit_camera_position.y = (real)((ai2 % 3) - 1) * 5000.0f;
				trap_unit_camera_position.z = (real)((ki % 3) - 1) * 5000.0f;
				run_deterministic_case(
					(int32_t)(ai + ai2 + ki), "deterministic boundary");
			}
		}
	}
}

/* ---------- random differential ---------- */

static void randomize_host(uint32_t *random)
{
	int seat;

	reset_host_defaults();
	test_unit.unit.aiming_vector.i = random_real(random, 6.0f);
	test_unit.unit.aiming_vector.j = random_real(random, 6.0f);
	test_unit.unit.aiming_vector.k = random_real(random, 1.0f);
	test_unit.unit.control_flags = next_random(random) & 0xffffu;
	if ((next_random(random) & 3u) == 0u)
		configure_parent(
			(int32_t)(next_random(random) % 100u) + 1,
			(int)(next_random(random) & 1u),
			(short)(next_random(random) % MAX_TEST_SEATS),
			next_random(random) & 0x1fu);
	else
		configure_parent(NONE, 0, 0, 0);
	for (seat = 0; seat < MAX_TEST_SEATS; ++seat)
	{
		if ((next_random(random) & 1u) != 0u)
			configure_tracks(
				&test_seats[seat].camera,
				test_seat_tracks[seat],
				(int32_t)(next_random(random) % 3u),
				(next_random(random) & 1u) ? NONE :
					(int32_t)(next_random(random) % 32u));
		else
			configure_tracks(
				&test_seats[seat].camera, test_seat_tracks[seat], 0, NONE);
	}
	if ((next_random(random) & 1u) != 0u)
		configure_tracks(
			&test_unit_definition.unit.camera, test_unit_tracks,
			(int32_t)(next_random(random) % 3u),
			(next_random(random) & 1u) ? NONE :
				(int32_t)(next_random(random) % 32u));
	if ((next_random(random) & 1u) != 0u)
		configure_tracks(
			&test_camera_info_camera, test_camera_info_tracks,
			(int32_t)(next_random(random) % 3u),
			(next_random(random) & 1u) ? NONE :
				(int32_t)(next_random(random) % 32u));
	configure_default_tracks(
		1, (next_random(random) & 3u) == 0u ?
			NONE : (int32_t)(next_random(random) % 32u));
	test_valid_camera_track_index = (int32_t)(next_random(random) % 32u);
	configure_points(
		(int32_t)(next_random(random) % (MAX_TEST_POINTS + 1u)),
		next_random(random));
	trap_unit_camera_position.x = random_real(random, 6000.0f);
	trap_unit_camera_position.y = random_real(random, 6000.0f);
	trap_unit_camera_position.z = random_real(random, 6000.0f);
	trap_facing_angles.yaw = random_real(random, 8.0f);
	trap_facing_angles.pitch = random_real(random, 8.0f);
	trap_velocity.i = random_real(random, 5000.0f);
	trap_velocity.j = random_real(random, 5000.0f);
	trap_velocity.k = random_real(random, 5000.0f);
	trap_forge_scale = random_real(random, 4.0f);
	trap_camera_unit_index =
		(next_random(random) & 7u) == 0u ? NONE :
		(int32_t)(next_random(random) % 64u);
	trap_camera_seat_index =
		(short)((int32_t)(next_random(random) % 16u) - 1);
	trap_camera_has_camera = (int)(next_random(random) & 1u);
	trap_camera = &test_camera_info_camera;
}

static void test_random_differential(void)
{
	uint32_t random = UINT32_C(0x5eedc0de);
	int iteration;

	for (iteration = 0; iteration < 512; ++iteration)
	{
		randomize_host(&random);
		run_deterministic_case(
			(int32_t)(next_random(&random) % 128u) - 1,
			"random deterministic");
	}

	for (iteration = 0; iteration < 512; ++iteration)
	{
		struct following_camera reference_camera;
		struct following_camera actual_camera;
		struct following_camera_result reference_result;
		struct following_camera_result actual_result;
		int steps;
		int step;

		randomize_host(&random);
		reference_camera = make_camera_state(
			(uint8_t)(next_random(&random) & 1u),
			(int32_t)(next_random(&random) % 64u) - 1,
			(short)((int32_t)(next_random(&random) % 16u) - 1),
			(uint8_t)(next_random(&random) & 1u),
			random_real(&random, 4.0f),
			random_real(&random, 4.0f),
			random_real(&random, 4.0f));
		actual_camera = reference_camera;
		reference_result = make_result_state(
			(int32_t)next_random(&random),
			random_real(&random, 4.0f),
			random_real(&random, 4.0f));
		actual_result = reference_result;
		steps = 1 + (int)(next_random(&random) % 4u);
		for (step = 0; step < steps; ++step)
		{
			struct following_camera_control controls;

			if (step == 0 || (next_random(&random) & 3u) == 0u)
				randomize_host(&random);
			else
			{
				trap_unit_camera_position.x = random_real(&random, 6000.0f);
				trap_unit_camera_position.y = random_real(&random, 6000.0f);
				trap_unit_camera_position.z = random_real(&random, 6000.0f);
				trap_facing_angles.yaw = random_real(&random, 8.0f);
				trap_facing_angles.pitch = random_real(&random, 8.0f);
				trap_camera_has_camera = (int)(next_random(&random) & 1u);
				trap_camera_unit_index =
					(next_random(&random) & 3u) == 0u ? NONE :
					(int32_t)(next_random(&random) % 64u);
				trap_camera_seat_index =
					(short)((int32_t)(next_random(&random) % 16u) - 1);
				test_unit.unit.control_flags =
					next_random(&random) & 0xffffu;
			}
			controls = make_controls(
				(short)((int32_t)(next_random(&random) % 16u) - 1),
				(uint8_t)(next_random(&random) & 1u),
				random_real(&random, 3.0f),
				random_real(&random, 3.0f));
			step_update_case(
				&reference_camera, &actual_camera, &controls,
				&reference_result, &actual_result,
				"random update differential");
		}
	}

	for (iteration = 0; iteration < 256; ++iteration)
	{
		randomize_host(&random);
		run_update_case(
			&(struct following_camera){
				.initialized = (uint8_t)(next_random(&random) & 1u),
				.crouched = (uint8_t)(next_random(&random) & 1u),
				.zoom_level = (int16_t)(next_random(&random) % 16u),
				.pad6 = 0x1111,
				.unit_index = (int32_t)(next_random(&random) % 64u) - 1,
				.seat_index = (int16_t)((int32_t)(next_random(&random) % 16u) - 1),
				.padE = 0x2222,
				.facing_offset = {
					random_real(&random, 4.0f),
					random_real(&random, 4.0f),
				},
				.distance_scale = random_real(&random, 4.0f),
			},
			&(struct following_camera_control){
				.local_player_index = (short)((int32_t)(next_random(&random) % 16u) - 1),
				.active = (uint8_t)(next_random(&random) & 1u),
				.facing_delta = {
					random_real(&random, 3.0f),
					random_real(&random, 3.0f),
				},
			},
			&(struct following_camera_result){
				.command = {
					.flags = (int32_t)next_random(&random),
					.position = { random_real(&random, 6000.0f),
						random_real(&random, 6000.0f),
						random_real(&random, 6000.0f) },
					.offset = { random_real(&random, 6000.0f),
						random_real(&random, 6000.0f),
						random_real(&random, 6000.0f) },
					.depth = random_real(&random, 6000.0f),
					.field_of_view = random_real(&random, 2.0f),
					.forward = { random_real(&random, 1.0f),
						random_real(&random, 1.0f),
						random_real(&random, 1.0f) },
					.up = { random_real(&random, 1.0f),
						random_real(&random, 1.0f),
						random_real(&random, 1.0f) },
					.velocity = { random_real(&random, 5000.0f),
						random_real(&random, 5000.0f),
						random_real(&random, 5000.0f) },
					.timer = random_real(&random, 100.0f),
				},
				.parameter_flags = {
					(uint8_t)next_random(&random),
					(uint8_t)next_random(&random),
					(uint8_t)next_random(&random),
					(uint8_t)next_random(&random),
					(uint8_t)next_random(&random),
				},
				.pad51 = { 1, 2, 3 },
				.parameter_timers = {
					random_real(&random, 4.0f),
					random_real(&random, 4.0f),
					random_real(&random, 4.0f),
					random_real(&random, 4.0f),
					random_real(&random, 4.0f),
				},
			},
			"random one-shot update differential");
	}
}

/* ---------- ABI edge tests ---------- */

static void test_abi_edges(void)
{
	struct chupa_halo_following_camera camera;
	struct chupa_halo_following_camera camera_before;
	struct chupa_halo_following_camera_control controls;
	struct chupa_halo_following_camera_unit_input input;
	struct chupa_halo_camera_extended_command result;
	struct chupa_halo_camera_point3 position;
	struct chupa_halo_camera_vector3 forward;
	struct chupa_halo_following_camera_track_point point;

	memset(&camera, 0xA5, sizeof camera);
	camera_before = camera;
	chupa_blood_halo_following_camera_new(NULL, 0);
	chupa_blood_halo_following_camera_new(&camera, 0);
	assert(memcmp(&camera, &camera_before, sizeof camera) == 0);

	memset(&controls, 0xA5, sizeof controls);
	memset(&input, 0xA5, sizeof input);
	memset(&result, 0xA5, sizeof result);
	memset(&position, 0xA5, sizeof position);
	memset(&forward, 0xA5, sizeof forward);
	memset(&point, 0xA5, sizeof point);

	chupa_blood_halo_following_camera_deterministic(
		NULL, 0, &point, 1, &position, 1, &forward, 1);
	chupa_blood_halo_following_camera_deterministic(
		&input, 0, &point, 1, &position, 1, &forward, 1);
	chupa_blood_halo_following_camera_deterministic(
		&input, 1, &point, 1, NULL, 0, &forward, 1);
	chupa_blood_halo_following_camera_deterministic(
		&input, 1, &point, 1, &position, 1, NULL, 0);
	{
		struct chupa_halo_camera_point3 unchanged_position = position;
		struct chupa_halo_camera_vector3 unchanged_forward = forward;

		assert(memcmp(&position, &unchanged_position, sizeof position) == 0);
		assert(memcmp(&forward, &unchanged_forward, sizeof forward) == 0);
	}

	chupa_blood_halo_following_camera_update(
		NULL, 0, &controls, 1, &input, 1, &point, 1, &result, 1);
	chupa_blood_halo_following_camera_update(
		&camera, 0, &controls, 1, &input, 1, &point, 1, &result, 1);
	chupa_blood_halo_following_camera_update(
		&camera, 1, NULL, 0, &input, 1, &point, 1, &result, 1);
	chupa_blood_halo_following_camera_update(
		&camera, 1, &controls, 1, NULL, 0, &point, 1, &result, 1);
	chupa_blood_halo_following_camera_update(
		&camera, 1, &controls, 1, &input, 1, &point, 1, NULL, 0);
	assert(memcmp(&camera, &camera_before, sizeof camera) == 0);

	/* Empty track list is a valid short track (zero offset) through the API. */
	memset(&input, 0, sizeof input);
	input.has_camera = 1;
	input.unit_index = 2;
	input.seat_index = 1;
	input.position.x = 10.0f;
	input.position.y = 20.0f;
	input.position.z = 30.0f;
	input.facing_angles.yaw = 0.0f;
	input.facing_angles.pitch = 0.0f;
	input.distance_scale = 1.0f;
	memset(&result, 0, sizeof result);
	memset(&controls, 0, sizeof controls);
	chupa_blood_halo_following_camera_update(
		&camera, 1, &controls, 1, &input, 1, NULL, 0, &result, 1);
	assert(camera.initialized == 1);
	assert(result.flags == 1);
	assert(result.offset.i == 0.0f && result.offset.j == 0.0f &&
		result.offset.k == 0.0f);
	assert(result.depth == 0.6f);
}

int main(void)
{
	reset_host_defaults();
	test_new_case();
	test_short_track_report();
	test_deterministic_known();
	test_track_sources();
	test_update_known_sequence();
	test_update_pitch_clamp();
	test_deterministic_boundaries();
	test_update_boundaries();
	test_random_differential();
	test_abi_edges();
	puts("following_camera differential ok");
	return 0;
}
