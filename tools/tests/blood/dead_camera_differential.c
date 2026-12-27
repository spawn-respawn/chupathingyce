#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../games/halo_blood/camera/dead_camera_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#undef vfprintf

#define NONE (-1)
#define TRUE 1
#define FALSE 0

/* Self-contained mirrors of the Halo data layouts this harness touches. The
 * reference dead_camera.c and adapter are built against the real headers; the
 * harness only needs the same field offsets and function signatures. */
typedef float real;
typedef unsigned char byte;
typedef unsigned char boolean;

typedef struct dc_point3
{
	real x;
	real y;
	real z;
} dc_point3;

typedef struct dc_vector3
{
	real i;
	real j;
	real k;
} dc_vector3;

typedef struct dc_euler2
{
	real yaw;
	real pitch;
} dc_euler2;

/* dead_camera.h */
struct dead_camera
{
	dc_point3 position;
	dc_euler2 facing;
	real distance;
	real field_of_view;
	real timer;
	int32_t player_index;
	int32_t current_player_index;
	int32_t unit_index;
	real switch_timer;
};

typedef char dead_camera_c_size_check[
	sizeof(struct dead_camera) == 0x30 ? 1 : -1];

/* dead_camera.c private command layouts. */
struct camera_control
{
	int32_t unknown0;
	real seconds_elapsed;
};

struct dead_camera_command
{
	int32_t flags;
	dc_point3 position;
	dc_vector3 offset;
	real depth;
	real field_of_view;
	dc_vector3 forward;
	dc_vector3 up;
	dc_vector3 velocity;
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

/* observer.h: dead_camera_new reads position at offset zero. */
struct observer_result
{
	dc_point3 position;
};

/* players.h player_datum: team_index at 0x20, unit_index at 0x34,
 * dead_unit_index at 0x38, sizeof 0xD4. */
struct player_datum
{
	byte pad_to_team[0x20];
	int32_t team_index;
	byte pad_to_unit[0x10];
	int32_t unit_index;
	int32_t dead_unit_index;
	byte pad_tail[0x98];
};

typedef char player_datum_size_check[
	sizeof(struct player_datum) == 0xD4 ? 1 : -1];
typedef char player_datum_team_check[
	offsetof(struct player_datum, team_index) == 0x20 ? 1 : -1];
typedef char player_datum_unit_check[
	offsetof(struct player_datum, unit_index) == 0x34 ? 1 : -1];
typedef char player_datum_dead_check[
	offsetof(struct player_datum, dead_unit_index) == 0x38 ? 1 : -1];

/* objects.h object_datum: bounding_sphere_center at 0x50. */
struct object_bounding_center
{
	real x;
	real y;
	real z;
};

struct object_datum_object
{
	byte pad_to_bounding_center[0x4C];
	struct object_bounding_center bounding_sphere_center;
};

struct object_datum
{
	int32_t definition_index;
	struct object_datum_object object;
};

typedef char object_datum_center_check[
	offsetof(struct object_datum, object.bounding_sphere_center) == 0x50 ? 1 : -1];

/* data.h: the stubs only pass data_array pointers through. */
struct data_array
{
	int32_t dummy;
};

struct data_iterator
{
	struct data_array *data;
	short absolute_index;
	short pad;
	int32_t datum_index;
	uint32_t signature;
};

typedef char data_iterator_absolute_check[
	offsetof(struct data_iterator, absolute_index) == 8 ? 1 : -1];
typedef char data_iterator_datum_check[
	offsetof(struct data_iterator, datum_index) == 12 ? 1 : -1];

void dead_camera_new(
	struct dead_camera *camera,
	short local_player_index,
	int32_t unit_index);
void dead_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct dead_camera_command *result);
void ref_dead_camera_new(
	struct dead_camera *camera,
	short local_player_index,
	int32_t unit_index);
void ref_dead_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct dead_camera_command *result);

#define check(expr) do { if (!(expr)) { fail_check(#expr, __LINE__); } } while (0)

static void fail_check(const char *expression, int line)
{
	fprintf(stderr, "dead camera differential check failed at line %d: %s\n",
		line, expression);
	abort();
}

typedef char dead_camera_size_check[
	sizeof(struct chupa_halo_dead_camera) ==
	sizeof(struct dead_camera) ? 1 : -1];
typedef char dead_camera_position_offset_check[
	offsetof(struct chupa_halo_dead_camera, position) ==
	offsetof(struct dead_camera, position) ? 1 : -1];
typedef char dead_camera_facing_offset_check[
	offsetof(struct chupa_halo_dead_camera, facing) ==
	offsetof(struct dead_camera, facing) ? 1 : -1];
typedef char dead_camera_distance_offset_check[
	offsetof(struct chupa_halo_dead_camera, distance) ==
	offsetof(struct dead_camera, distance) ? 1 : -1];
typedef char dead_camera_fov_offset_check[
	offsetof(struct chupa_halo_dead_camera, field_of_view) ==
	offsetof(struct dead_camera, field_of_view) ? 1 : -1];
typedef char dead_camera_timer_offset_check[
	offsetof(struct chupa_halo_dead_camera, timer) ==
	offsetof(struct dead_camera, timer) ? 1 : -1];
typedef char dead_camera_player_offset_check[
	offsetof(struct chupa_halo_dead_camera, player_index) ==
	offsetof(struct dead_camera, player_index) ? 1 : -1];
typedef char dead_camera_current_offset_check[
	offsetof(struct chupa_halo_dead_camera, current_player_index) ==
	offsetof(struct dead_camera, current_player_index) ? 1 : -1];
typedef char dead_camera_unit_offset_check[
	offsetof(struct chupa_halo_dead_camera, unit_index) ==
	offsetof(struct dead_camera, unit_index) ? 1 : -1];
typedef char dead_camera_switch_offset_check[
	offsetof(struct chupa_halo_dead_camera, switch_timer) ==
	offsetof(struct dead_camera, switch_timer) ? 1 : -1];

typedef char dead_camera_command_size_check[
	sizeof(struct dead_camera_command) == 0x68 ? 1 : -1];
typedef char dead_camera_command_abi_size_check[
	sizeof(struct chupa_halo_camera_extended_command) ==
	sizeof(struct dead_camera_command) ? 1 : -1];
typedef char dead_camera_command_flags_check[
	offsetof(struct chupa_halo_camera_extended_command, flags) ==
	offsetof(struct dead_camera_command, flags) ? 1 : -1];
typedef char dead_camera_command_position_check[
	offsetof(struct chupa_halo_camera_extended_command, position) ==
	offsetof(struct dead_camera_command, position) ? 1 : -1];
typedef char dead_camera_command_offset_check[
	offsetof(struct chupa_halo_camera_extended_command, offset) ==
	offsetof(struct dead_camera_command, offset) ? 1 : -1];
typedef char dead_camera_command_depth_check[
	offsetof(struct chupa_halo_camera_extended_command, depth) ==
	offsetof(struct dead_camera_command, depth) ? 1 : -1];
typedef char dead_camera_command_fov_check[
	offsetof(struct chupa_halo_camera_extended_command, field_of_view) ==
	offsetof(struct dead_camera_command, field_of_view) ? 1 : -1];
typedef char dead_camera_command_forward_check[
	offsetof(struct chupa_halo_camera_extended_command, forward) ==
	offsetof(struct dead_camera_command, forward) ? 1 : -1];
typedef char dead_camera_command_up_check[
	offsetof(struct chupa_halo_camera_extended_command, up) ==
	offsetof(struct dead_camera_command, up) ? 1 : -1];
typedef char dead_camera_command_velocity_check[
	offsetof(struct chupa_halo_camera_extended_command, velocity) ==
	offsetof(struct dead_camera_command, velocity) ? 1 : -1];
typedef char dead_camera_command_timer_check[
	offsetof(struct chupa_halo_camera_extended_command, timer) ==
	offsetof(struct dead_camera_command, timer) ? 1 : -1];
typedef char dead_camera_command_flags_byte_check[
	offsetof(struct chupa_halo_camera_extended_command, position_flags) ==
	offsetof(struct dead_camera_command, position_flags) ? 1 : -1];
typedef char dead_camera_command_pad_check[
	offsetof(struct chupa_halo_camera_extended_command, pad51) ==
	offsetof(struct dead_camera_command, pad51) ? 1 : -1];
typedef char dead_camera_command_timers_check[
	offsetof(struct chupa_halo_camera_extended_command, position_timer) ==
	offsetof(struct dead_camera_command, position_timer) ? 1 : -1];

typedef char dead_camera_control_size_check[
	sizeof(struct chupa_halo_dead_camera_control) ==
	sizeof(struct camera_control) ? 1 : -1];
typedef char dead_camera_control_unknown_check[
	offsetof(struct chupa_halo_dead_camera_control, unknown0) ==
	offsetof(struct camera_control, unknown0) ? 1 : -1];
typedef char dead_camera_control_elapsed_check[
	offsetof(struct chupa_halo_dead_camera_control, seconds_elapsed) ==
	offsetof(struct camera_control, seconds_elapsed) ? 1 : -1];

void ref_dead_camera_new(
	struct dead_camera *camera,
	short local_player_index,
	int32_t unit_index);
void ref_dead_camera_update(
	struct dead_camera *camera,
	struct camera_control const *controls,
	struct dead_camera_command *result);

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
	va_list arguments;
	int result;

	va_start(arguments, format);
	result = (vfprintf)(stream, format, arguments);
	va_end(arguments);
	return result;
}

double halo_sin(double value)
{
	return (sin)(value);
}

double halo_cos(double value)
{
	return (cos)(value);
}

char temporary[256];
char *csprintf(char *buffer, char *format, ...)
{
	(void)format;
	if (buffer != NULL)
		buffer[0] = 0;
	return buffer;
}

void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
	(void)information;
	(void)file;
	(void)line;
	(void)fatal;
}

void *csmemset(void *buffer, int32_t c, uint32_t size)
{
	return memset(buffer, c, (size_t)size);
}

void *csmemcpy(void *destination, const void *source, uint32_t size)
{
	return memcpy(destination, source, (size_t)size);
}

int32_t csmemcmp(const void *p1, const void *p2, uint32_t size)
{
	return memcmp(p1, p2, (size_t)size);
}

int32_t csstrcmp(const char *s1, const char *s2)
{
	while (*s1 != 0 && *s1 == *s2)
	{
		s1++;
		s2++;
	}
	return (int32_t)(unsigned char)*s1 - (int32_t)(unsigned char)*s2;
}

static uint32_t test_local_random_seed;
static dc_vector3 test_zero_vector;
const dc_vector3 *global_zero_vector3d = &test_zero_vector;

static uint32_t test_config_version;
static const char *test_death_camera_mode;
static boolean test_engine_running;
static boolean test_game_paused;
static boolean test_spv3_active;
static int32_t test_local_indices[4];
static struct observer_result test_observers[4];

static struct player_datum test_players[8];
static int32_t test_player_indices[8];
static int32_t test_player_count;
static struct data_array test_player_array;
struct data_array *player_data = &test_player_array;
static struct object_datum test_unit_object;
static boolean test_unit_found;
static int32_t test_unit_index;

struct host_trace
{
	int32_t config_changes_calls;
	int32_t config_string_calls;
	int32_t config_string_bad_name;
	int32_t engine_running_calls;
	int32_t paused_calls;
	int32_t spv3_active_calls;
	int32_t spv3_log_calls;
	int32_t observer_calls;
	int32_t local_player_calls;
	int32_t object_lookup_calls;
};

static struct host_trace trace;

uint32_t *get_global_local_random_seed_address(void)
{
	return &test_local_random_seed;
}

real real_seed_random_range(
	uint32_t *seed,
	real lower_bound,
	real upper_bound)
{
	uint32_t state = *seed;
	uint16_t sample;
	real random;

	state = state * UINT32_C(1664525) + UINT32_C(1013904223);
	*seed = state;
	sample = (uint16_t)(state >> 16);
	random = (real)sample / 65535.0f;
	return lower_bound + (upper_bound - lower_bound) * random;
}

dc_vector3 *vector3d_from_euler_angles2d(
	dc_vector3 *vector,
	dc_euler2 const *angles)
{
	real cosine_pitch = (real)halo_cos((double)angles->pitch);

	vector->i = (real)halo_cos((double)angles->yaw) * cosine_pitch;
	vector->j = (real)halo_sin((double)angles->yaw) * cosine_pitch;
	vector->k = (real)halo_sin((double)angles->pitch);
	return vector;
}

void observer_up_from_forward(
	dc_vector3 const *forward,
	dc_vector3 *up)
{
	dc_vector3 right;
	real magnitude_squared;
	real magnitude;

	right.i = forward->j;
	right.j = -forward->i;
	right.k = 0.f;
	magnitude_squared = right.i * right.i + right.j * right.j +
		right.k * right.k;
	magnitude = (real)__builtin_sqrt((double)magnitude_squared);
	if (!((double)0.0001f > __builtin_fabs((double)(magnitude - 0.f))))
	{
		real inverse = 1.f / magnitude;

		right.i *= inverse;
		right.j *= inverse;
		right.k *= inverse;
	}
	else
	{
		right.i = 1.f;
		right.j = right.k = 0.f;
	}
	up->i = right.j * forward->k - right.k * forward->j;
	up->j = right.k * forward->i - right.i * forward->k;
	up->k = right.i * forward->j - right.j * forward->i;
}

struct observer_result const *observer_get_camera(short local_player_index)
{
	trace.observer_calls++;
	return &test_observers[local_player_index & 3];
}

int32_t local_player_get_player_index(short local_player_index)
{
	trace.local_player_calls++;
	return test_local_indices[local_player_index & 3];
}

void *datum_get(struct data_array *data, int32_t index)
{
	int32_t i;

	(void)data;
	for (i = 0; i < test_player_count; i++)
	{
		if (test_player_indices[i] == index)
			return &test_players[i];
	}
	return NULL;
}

void data_iterator_new(struct data_iterator *iterator, struct data_array *data)
{
	iterator->data = data;
	iterator->absolute_index = 0;
	iterator->pad = 0;
	iterator->datum_index = NONE;
	iterator->signature = 0;
}

void *data_iterator_next(struct data_iterator *iterator)
{
	int32_t index;

	index = iterator->absolute_index;
	if (index >= test_player_count)
		return NULL;
	iterator->absolute_index = (short)(index + 1);
	iterator->datum_index = test_player_indices[index];
	return &test_players[index];
}

void *object_try_and_get_and_verify_type(
	int32_t object_index,
	uint32_t valid_type_flags)
{
	(void)valid_type_flags;
	trace.object_lookup_calls++;
	if (!test_unit_found || object_index != test_unit_index)
		return NULL;
	return &test_unit_object;
}

boolean game_engine_running(void)
{
	trace.engine_running_calls++;
	return test_engine_running;
}

boolean game_time_get_paused(void)
{
	trace.paused_calls++;
	return test_game_paused;
}

boolean spv3_mode_active(void)
{
	trace.spv3_active_calls++;
	return test_spv3_active;
}

void spv3_mode_log(char const *format, ...)
{
	(void)format;
	trace.spv3_log_calls++;
}

const char *config_string(const char *name)
{
	static const char expected[] = "display.death_camera";
	const char *a = name;
	const char *b = expected;

	trace.config_string_calls++;
	while (*a != 0 && *b != 0 && *a == *b)
	{
		a++;
		b++;
	}
	if (*a != *b)
		trace.config_string_bad_name++;
	return test_death_camera_mode;
}

uint32_t config_changes(void)
{
	trace.config_changes_calls++;
	return test_config_version;
}

static void fill_bytes(void *destination, size_t size, unsigned int seed)
{
	unsigned char *p = (unsigned char *)destination;
	size_t i;

	for (i = 0; i < size; i++)
		p[i] = (unsigned char)(seed + (unsigned int)i * 37u);
}

static void reset_trace(void)
{
	memset(&trace, 0, sizeof(trace));
}

static int32_t test_iteration = -1;

static void assert_same_camera(
	struct dead_camera const *expected,
	struct dead_camera const *actual,
	const char *name)
{
	if (memcmp(expected, actual, sizeof(*expected)) != 0)
	{
		fprintf(stderr, "camera mismatch: %s (iteration %d)\n",
			name, test_iteration);
		fprintf(stderr,
			"  position %g %g %g vs %g %g %g\n"
			"  facing %g %g vs %g %g\n"
			"  distance %g vs %g fov %g vs %g timer %g vs %g\n"
			"  players %d/%d/%d vs %d/%d/%d switch %g vs %g\n",
			expected->position.x, expected->position.y, expected->position.z,
			actual->position.x, actual->position.y, actual->position.z,
			expected->facing.yaw, expected->facing.pitch,
			actual->facing.yaw, actual->facing.pitch,
			expected->distance, actual->distance,
			expected->field_of_view, actual->field_of_view,
			expected->timer, actual->timer,
			expected->player_index, expected->current_player_index,
			expected->unit_index,
			actual->player_index, actual->current_player_index,
			actual->unit_index,
			expected->switch_timer, actual->switch_timer);
		{
			int32_t dump_i;
			for (dump_i = 0; dump_i < test_player_count; dump_i++)
			{
				fprintf(stderr, "    player %d: index %d team %d unit %d dead %d\n",
					dump_i, test_player_indices[dump_i],
					test_players[dump_i].team_index,
					test_players[dump_i].unit_index,
					test_players[dump_i].dead_unit_index);
			}
		}
		abort();
	}
}

static void assert_same_command(
	struct dead_camera_command const *expected,
	struct dead_camera_command const *actual,
	const char *name)
{
	if (memcmp(expected, actual, sizeof(*expected)) != 0)
	{
		fprintf(stderr, "command mismatch: %s (iteration %d)\n",
			name, test_iteration);
		fprintf(stderr,
			"  flags %d vs %d pos %g %g %g vs %g %g %g\n"
			"  offset %g %g %g vs %g %g %g depth %g vs %g\n"
			"  fov %g vs %g forward %g %g %g vs %g %g %g\n"
			"  up %g %g %g vs %g %g %g velocity %g %g %g vs %g %g %g\n"
			"  timer %g vs %g flags %u/%u/%u/%u/%u vs %u/%u/%u/%u/%u\n"
			"  timers %g/%g/%g/%g/%g vs %g/%g/%g/%g/%g\n",
			expected->flags, actual->flags,
			expected->position.x, expected->position.y, expected->position.z,
			actual->position.x, actual->position.y, actual->position.z,
			expected->offset.i, expected->offset.j, expected->offset.k,
			actual->offset.i, actual->offset.j, actual->offset.k,
			expected->depth, actual->depth,
			expected->field_of_view, actual->field_of_view,
			expected->forward.i, expected->forward.j, expected->forward.k,
			actual->forward.i, actual->forward.j, actual->forward.k,
			expected->up.i, expected->up.j, expected->up.k,
			actual->up.i, actual->up.j, actual->up.k,
			expected->velocity.i, expected->velocity.j, expected->velocity.k,
			actual->velocity.i, actual->velocity.j, actual->velocity.k,
			expected->timer, actual->timer,
			(unsigned)expected->position_flags,
			(unsigned)expected->offset_flags,
			(unsigned)expected->distance_flags,
			(unsigned)expected->field_of_view_flags,
			(unsigned)expected->orientation_flags,
			(unsigned)actual->position_flags,
			(unsigned)actual->offset_flags,
			(unsigned)actual->distance_flags,
			(unsigned)actual->field_of_view_flags,
			(unsigned)actual->orientation_flags,
			expected->position_timer, expected->offset_timer,
			expected->distance_timer, expected->field_of_view_timer,
			expected->orientation_timer,
			actual->position_timer, actual->offset_timer,
			actual->distance_timer, actual->field_of_view_timer,
			actual->orientation_timer);
		abort();
	}
}

static void assert_same_trace(
	struct host_trace const *expected,
	struct host_trace const *actual,
	const char *name)
{
	if (memcmp(expected, actual, sizeof(*expected)) != 0)
	{
		fprintf(stderr, "host trace mismatch: %s\n", name);
		abort();
	}
}

static void clear_players(void)
{
	int32_t i;

	test_player_count = 0;
	for (i = 0; i < 8; i++)
	{
		memset(&test_players[i], 0, sizeof(test_players[i]));
		test_player_indices[i] = NONE;
	}
}

static void add_player(
	int32_t index,
	int32_t team_index,
	int32_t unit_index,
	int32_t dead_unit_index)
{
	int32_t slot = test_player_count;

	check(slot < 8);
	test_player_indices[slot] = index;
	test_players[slot].team_index = team_index;
	test_players[slot].unit_index = unit_index;
	test_players[slot].dead_unit_index = dead_unit_index;
	test_player_count++;
}

static struct dead_camera_command make_result_sentinel(void)
{
	struct dead_camera_command result;

	fill_bytes(&result, sizeof(result), 0x33);
	return result;
}

static struct camera_control make_control(int32_t unknown0, real elapsed)
{
	struct camera_control controls;

	controls.unknown0 = unknown0;
	controls.seconds_elapsed = elapsed;
	return controls;
}

static struct dead_camera make_camera(void)
{
	struct dead_camera camera;

	memset(&camera, 0, sizeof(camera));
	camera.position.x = 12.5f;
	camera.position.y = -3.25f;
	camera.position.z = 7.75f;
	camera.facing.yaw = 1.0f;
	camera.facing.pitch = -0.5f;
	camera.distance = 4.0f;
	camera.field_of_view = 0.8f;
	camera.timer = 3.0f;
	camera.player_index = 1;
	camera.current_player_index = 1;
	camera.unit_index = 10;
	camera.switch_timer = 5.0f;
	return camera;
}

static void check_new_case(
	short local_player_index,
	int32_t unit_index,
	uint32_t seed,
	const char *name)
{
	struct dead_camera ref_camera;
	struct dead_camera abi_camera;
	struct host_trace ref_trace;
	uint32_t ref_seed;

	fill_bytes(&ref_camera, sizeof(ref_camera), 0x51);
	fill_bytes(&abi_camera, sizeof(abi_camera), 0x51);

	test_local_random_seed = seed;
	reset_trace();
	ref_dead_camera_new(&ref_camera, local_player_index, unit_index);
	ref_trace = trace;
	ref_seed = test_local_random_seed;

	test_local_random_seed = seed;
	reset_trace();
	dead_camera_new(&abi_camera, local_player_index, unit_index);
	if (test_local_random_seed != ref_seed)
	{
		fprintf(stderr, "random seed mismatch: %s\n", name);
		abort();
	}
	assert_same_trace(&ref_trace, &trace, name);
	assert_same_camera(&ref_camera, &abi_camera, name);
}

static void check_update_case(
	struct dead_camera const *initial_camera,
	struct camera_control const *controls,
	struct dead_camera_command const *initial_result,
	const char *name)
{
	struct dead_camera ref_camera = *initial_camera;
	struct dead_camera abi_camera = *initial_camera;
	struct dead_camera_command ref_result = *initial_result;
	struct dead_camera_command abi_result = *initial_result;
	struct host_trace ref_trace;

	reset_trace();
	ref_dead_camera_update(&ref_camera, controls, &ref_result);
	ref_trace = trace;

	reset_trace();
	dead_camera_update(&abi_camera, controls, &abi_result);
	assert_same_trace(&ref_trace, &trace, name);
	assert_same_camera(&ref_camera, &abi_camera, name);
	assert_same_command(&ref_result, &abi_result, name);
}

static void init_globals(void)
{
	memset(&test_zero_vector, 0, sizeof(test_zero_vector));
	memset(test_observers, 0, sizeof(test_observers));
	memset(test_local_indices, 0, sizeof(test_local_indices));
	memset(&test_unit_object, 0, sizeof(test_unit_object));
	memset(&test_player_array, 0, sizeof(test_player_array));
	test_local_indices[0] = 1;
	test_local_indices[1] = 2;
	test_local_indices[2] = 3;
	test_local_indices[3] = NONE;
	test_observers[0].position.x = 10.0f;
	test_observers[0].position.y = 20.0f;
	test_observers[0].position.z = 30.0f;
	test_observers[1].position.x = -1.5f;
	test_observers[1].position.y = 2.25f;
	test_observers[1].position.z = -3.75f;
	test_config_version = 1;
	test_death_camera_mode = "default";
	test_engine_running = FALSE;
	test_game_paused = FALSE;
	test_spv3_active = FALSE;
	test_unit_found = FALSE;
	test_unit_index = NONE;
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 1, 20, 200);
	add_player(3, 0, NONE, 300);
	reset_trace();
}

static void test_initialization(void)
{
	struct observer_result const *ignored = NULL;

	(void)ignored;
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 1, 20, 200);
	add_player(3, 0, NONE, 300);
	test_engine_running = FALSE;
	test_spv3_active = FALSE;
	test_config_version = 1;
	test_death_camera_mode = "default";

	check_new_case(0, 555, 12345u, "new explicit unit");
	check_new_case(0, NONE, 54321u, "new none singleplayer");
	check_new_case(0, NONE, 0u, "new none singleplayer zero seed");
	check_new_case(0, NONE, UINT32_MAX, "new none singleplayer max seed");

	test_engine_running = TRUE;
	check_new_case(1, NONE, 99u, "new none multiplayer default timer");
	check_new_case(1, NONE, 100u, "new none multiplayer cached default timer");

	test_config_version = 2;
	test_death_camera_mode = "body";
	check_new_case(1, NONE, 101u, "new none multiplayer body timer");
	check_new_case(1, NONE, 102u, "new none multiplayer cached body timer");

	test_config_version = 3;
	test_death_camera_mode = "default";
	check_new_case(2, NONE, 103u, "new none multiplayer config reverts");
	check_new_case(2, 700, 104u, "new explicit unit ignores engine timer");

	test_engine_running = FALSE;
	check_new_case(0, 701, 105u, "new explicit unit singleplayer ignores engine");
}

static void test_update_basics(void)
{
	struct dead_camera camera;
	struct camera_control controls;
	struct dead_camera_command result;

	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 0, 20, 200);
	add_player(3, 1, 30, 300);
	test_engine_running = FALSE;
	test_game_paused = FALSE;
	test_spv3_active = FALSE;
	test_unit_found = TRUE;
	test_unit_index = 10;
	test_unit_object.object.bounding_sphere_center.x = 100.0f;
	test_unit_object.object.bounding_sphere_center.y = 200.0f;
	test_unit_object.object.bounding_sphere_center.z = 300.0f;

	camera = make_camera();
	controls = make_control(-1, 0.5f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "timer equals dead timer");

	camera = make_camera();
	camera.timer = 2.5f;
	camera.distance = 7.25f;
	controls = make_control(-1, 0.75f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "timer normal decrement");

	camera = make_camera();
	camera.timer = 0.0f;
	controls = make_control(-1, 0.0f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "timer zero elapsed zero");

	camera = make_camera();
	camera.timer = -2.0f;
	controls = make_control(-1, 0.25f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "timer negative clamps");

	camera = make_camera();
	camera.timer = 2.9999998f;
	controls = make_control(-1, 0.25f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "timer near dead timer");

	camera = make_camera();
	test_unit_found = FALSE;
	controls = make_control(-1, 1.0f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "unit not found uses camera position");

	camera = make_camera();
	camera.unit_index = NONE;
	controls = make_control(-1, 1.0f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "unit index none uses camera position");

	test_unit_found = TRUE;
	test_unit_index = 10;
	camera = make_camera();
	controls = make_control(-1, 0.0f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "zero elapsed");
}

static void test_spv3_positions(void)
{
	struct dead_camera camera;
	struct camera_control controls;
	struct dead_camera_command result;

	clear_players();
	add_player(1, 0, 10, 100);
	test_engine_running = FALSE;
	test_game_paused = FALSE;
	test_unit_found = TRUE;
	test_spv3_active = TRUE;

	test_unit_index = 10;
	camera = make_camera();
	camera.unit_index = 10;
	camera.switch_timer = 25.0f;
	camera.timer = 2.0f;
	controls = make_control(0, 0.5f);
	result = make_result_sentinel();
	test_unit_object.object.bounding_sphere_center.x = 123.0f;
	test_unit_object.object.bounding_sphere_center.y = -456.0f;
	test_unit_object.object.bounding_sphere_center.z = 789.0f;
	check_update_case(&camera, &controls, &result, "spv3 valid unit position");

	test_unit_object.object.bounding_sphere_center.x = -5000.0f;
	test_unit_object.object.bounding_sphere_center.y = 5000.0f;
	test_unit_object.object.bounding_sphere_center.z = -5000.0f;
	camera = make_camera();
	camera.unit_index = 10;
	camera.switch_timer = 25.0f;
	check_update_case(&camera, &controls, &result, "spv3 boundary valid position");

	test_unit_index = 42;
	camera.unit_index = 42;
	camera.position.x = 50.0f;
	camera.position.y = 60.0f;
	camera.position.z = 70.0f;
	camera.switch_timer = 25.0f;
	test_unit_object.object.bounding_sphere_center.x = 5000.5f;
	test_unit_object.object.bounding_sphere_center.y = 0.0f;
	test_unit_object.object.bounding_sphere_center.z = 0.0f;
	check_update_case(&camera, &controls, &result, "spv3 out of range logs and keeps view");
	check_update_case(&camera, &controls, &result, "spv3 repeated invalid unit no duplicate log");

	test_unit_index = 43;
	camera.unit_index = 43;
	test_unit_object.object.bounding_sphere_center.x = 0.0f;
	test_unit_object.object.bounding_sphere_center.y = -5000.5f;
	test_unit_object.object.bounding_sphere_center.z = 0.0f;
	check_update_case(&camera, &controls, &result, "spv3 new invalid unit logs again");

	test_unit_index = 44;
	camera.unit_index = 44;
	test_unit_object.object.bounding_sphere_center.x = (real)NAN;
	test_unit_object.object.bounding_sphere_center.y = 0.0f;
	test_unit_object.object.bounding_sphere_center.z = 0.0f;
	check_update_case(&camera, &controls, &result, "spv3 NaN center invalid");

	test_unit_index = 45;
	camera.unit_index = 45;
	test_unit_object.object.bounding_sphere_center.x = 0.0f;
	test_unit_object.object.bounding_sphere_center.y = (real)INFINITY;
	test_unit_object.object.bounding_sphere_center.z = 0.0f;
	check_update_case(&camera, &controls, &result, "spv3 infinity center invalid");

	test_unit_index = 46;
	camera.unit_index = 46;
	test_unit_found = FALSE;
	camera.position.x = 12.0f;
	camera.position.y = 13.0f;
	camera.position.z = 14.0f;
	check_update_case(&camera, &controls, &result, "spv3 missing unit valid camera position");

	test_unit_index = 47;
	camera.unit_index = 47;
	camera.position.x = -6000.0f;
	test_unit_found = FALSE;
	check_update_case(&camera, &controls, &result, "spv3 missing unit invalid camera position");

	test_unit_found = TRUE;
	test_unit_index = 48;
	camera.unit_index = 48;
	camera.position.x = 0.0f;
	test_unit_object.object.bounding_sphere_center.x = 6000.0f;
	check_update_case(&camera, &controls, &result, "spv3 out of range restores previous view");

	test_spv3_active = FALSE;
	test_unit_found = TRUE;
	test_unit_index = 10;
	camera = make_camera();
	camera.unit_index = 10;
	camera.switch_timer = 25.0f;
	test_unit_object.object.bounding_sphere_center.x = 9999.0f;
	check_update_case(&camera, &controls, &result, "non spv3 accepts out of range position");
}

static void test_switch_cases(void)
{
	struct dead_camera camera;
	struct camera_control controls;
	struct dead_camera_command result;

	test_spv3_active = FALSE;
	test_unit_found = TRUE;
	test_unit_index = 10;
	test_unit_object.object.bounding_sphere_center.x = 5.0f;
	test_unit_object.object.bounding_sphere_center.y = 6.0f;
	test_unit_object.object.bounding_sphere_center.z = 7.0f;

	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 0, 20, 200);
	add_player(3, 1, 30, 300);
	test_engine_running = FALSE;
	test_game_paused = FALSE;
	test_config_version = 10;
	test_death_camera_mode = "default";

	camera = make_camera();
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 0.5f);
	result = make_result_sentinel();
	check_update_case(&camera, &controls, &result, "switch to same team ally");

	camera = make_camera();
	camera.switch_timer = 0.25f;
	camera.current_player_index = 3;
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch old current index");

	clear_players();
	add_player(1, 0, 10, 100);
	add_player(3, 1, 30, 300);
	test_engine_running = TRUE;
	camera = make_camera();
	camera.switch_timer = 0.5f;
	camera.current_player_index = 1;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch multiplayer default timer");

	test_config_version = 11;
	test_death_camera_mode = "body";
	camera = make_camera();
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch multiplayer body timer");

	test_config_version = 12;
	test_death_camera_mode = "default";
	test_engine_running = FALSE;

	/* Next unit equals current unit: timer is not reset. */
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 0, 10, 200);
	camera = make_camera();
	camera.unit_index = 10;
	camera.timer = 2.0f;
	camera.switch_timer = 0.5f;
	camera.current_player_index = 1;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch next unit same as current");

	/* No other living player: keeps observing the current unit. */
	clear_players();
	add_player(1, 0, 10, 100);
	camera = make_camera();
	camera.switch_timer = 0.5f;
	camera.current_player_index = 1;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch no living player keeps unit");

	/* No living player and NONE current old index. */
	clear_players();
	add_player(1, 0, 10, 100);
	camera = make_camera();
	camera.switch_timer = 0.5f;
	camera.current_player_index = NONE;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch no living player none current");

	/* Paused: switch timer clamps to zero and waits. */
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 0, 20, 200);
	test_game_paused = TRUE;
	camera = make_camera();
	camera.switch_timer = 0.25f;
	camera.timer = 2.0f;
	camera.current_player_index = 1;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "paused switch deferred");
	test_game_paused = FALSE;
	camera.timer = 2.0f;
	camera.switch_timer = 0.0f;
	camera.current_player_index = 1;
	controls = make_control(-1, 0.0f);
	check_update_case(&camera, &controls, &result, "unpaused zero switch timer switches");

	/* Old current low half compared with candidates. */
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(0x00020005, 0, 20, 200);
	add_player(0x00030003, 0, 30, 300);
	camera = make_camera();
	camera.player_index = 1;
	camera.current_player_index = 0x00000004;
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch old index below second candidate");

	camera = make_camera();
	camera.player_index = 1;
	camera.current_player_index = 0x00000002;
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 0.5f);
	check_update_case(&camera, &controls, &result, "switch old index above second candidate");

	/* Elapsed negative and large clamp edges. */
	clear_players();
	add_player(1, 0, 10, 100);
	add_player(2, 0, 20, 200);
	test_engine_running = FALSE;
	camera = make_camera();
	camera.current_player_index = 1;
	camera.switch_timer = 0.5f;
	controls = make_control(-1, -1.0f);
	check_update_case(&camera, &controls, &result, "negative elapsed grows timers");

	camera = make_camera();
	camera.current_player_index = 1;
	camera.switch_timer = 0.5f;
	controls = make_control(-1, 100.0f);
	check_update_case(&camera, &controls, &result, "large elapsed clamps switch timer");
}

static uint32_t next_test_random(uint32_t *state)
{
	uint32_t value = *state;

	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	*state = value;
	return value;
}

static real test_random_range(real lower, real upper, uint32_t *state)
{
	int32_t raw = (int32_t)(next_test_random(state) % 20001u) - 10000;
	real fraction = (real)raw / 10000.0f;
	return lower + (upper - lower) * fraction;
}

static void setup_random_players(uint32_t *random, int32_t *max_slot)
{
	int32_t count;
	int32_t i;

	clear_players();
	count = (int32_t)(next_test_random(random) % 6u) + 1u;
	add_player(1, (int32_t)(next_test_random(random) % 3u),
		next_test_random(random) % 4u == 0u
			? NONE
			: (int32_t)(next_test_random(random) % 5u) * 10 + 10,
		(int32_t)(next_test_random(random) % 5u) * 10 + 100);
	for (i = 1; i < count; i++)
	{
		int32_t index;
		int32_t attempt;

		index = 1;
		for (attempt = 0; attempt < 8; attempt++)
		{
			index = 1 + (int32_t)(next_test_random(random) % 15u);
			if ((next_test_random(random) & 1u) != 0u)
				index |= (int32_t)((next_test_random(random) % 7u) + 1u) << 16;
			if (index != 0)
				break;
		}
		if (index == 0)
			index = 1 + i;
		add_player(index,
			(int32_t)(next_test_random(random) % 3u),
			next_test_random(random) % 4u == 0u
				? NONE
				: (int32_t)(next_test_random(random) % 5u) * 10 + 10,
			(int32_t)(next_test_random(random) % 5u) * 10 + 100);
	}
	*max_slot = test_player_count;
}

static int32_t random_player_index(uint32_t *random, int32_t max_slot)
{
	return test_player_indices[next_test_random(random) % (uint32_t)max_slot];
}

static void test_random_differential(void)
{
	uint32_t random = UINT32_C(0x5eedd3ad);
	int32_t iteration;

	for (iteration = 0; iteration < 300; iteration++)
	{
		int32_t max_slot;

		test_iteration = iteration;
		struct dead_camera camera;
		struct camera_control controls;
		struct dead_camera_command result;
		uint32_t seed;
		int32_t choice;

		setup_random_players(&random, &max_slot);
		if ((next_test_random(&random) % 11u) == 0u)
		{
			test_config_version++;
			test_death_camera_mode =
				(next_test_random(&random) % 2u) == 0u ? "body" : "default";
		}
		test_engine_running = (next_test_random(&random) % 2u) != 0u;
		test_game_paused = (next_test_random(&random) % 5u) == 0u;
		test_spv3_active = (next_test_random(&random) % 3u) == 0u;

		test_unit_index = 10 + (int32_t)(next_test_random(&random) % 60u);
		test_unit_found = (next_test_random(&random) % 4u) != 0u;
		test_unit_object.object.bounding_sphere_center.x =
			test_random_range(-6000.0f, 6000.0f, &random);
		test_unit_object.object.bounding_sphere_center.y =
			test_random_range(-6000.0f, 6000.0f, &random);
		test_unit_object.object.bounding_sphere_center.z =
			test_random_range(-6000.0f, 6000.0f, &random);
		choice = (int32_t)(next_test_random(&random) % 20u);
		if (choice == 0)
			test_unit_object.object.bounding_sphere_center.x = (real)NAN;
		else if (choice == 1)
			test_unit_object.object.bounding_sphere_center.y = (real)INFINITY;
		else if (choice == 2)
			test_unit_object.object.bounding_sphere_center.z = 5000.0f;
		else if (choice == 3)
			test_unit_object.object.bounding_sphere_center.z = -5000.0f;

		test_local_indices[0] = test_player_indices[(uint32_t)next_test_random(&random) % (uint32_t)max_slot];
		test_local_indices[1] = test_player_indices[(uint32_t)next_test_random(&random) % (uint32_t)max_slot];
		test_observers[0].position.x = test_random_range(-500.0f, 500.0f, &random);
		test_observers[0].position.y = test_random_range(-500.0f, 500.0f, &random);
		test_observers[0].position.z = test_random_range(-500.0f, 500.0f, &random);
		test_observers[1].position.x = test_random_range(-500.0f, 500.0f, &random);
		test_observers[1].position.y = test_random_range(-500.0f, 500.0f, &random);
		test_observers[1].position.z = test_random_range(-500.0f, 500.0f, &random);

		seed = next_test_random(&random);
		choice = (int32_t)(next_test_random(&random) % 3u);
		if (choice == 0)
			check_new_case(
				(short)(next_test_random(&random) % 2u),
				NONE, seed, "random new none");
		else if (choice == 1)
			check_new_case(
				(short)(next_test_random(&random) % 2u),
				test_unit_index, seed, "random new explicit unit");
		else
			check_new_case(
				(short)(next_test_random(&random) % 2u),
				NONE, next_test_random(&random), "random new none second seed");

		camera = make_camera();
		camera.position.x = test_random_range(-7000.0f, 7000.0f, &random);
		camera.position.y = test_random_range(-7000.0f, 7000.0f, &random);
		camera.position.z = test_random_range(-7000.0f, 7000.0f, &random);
		camera.facing.yaw = test_random_range(-10.0f, 10.0f, &random);
		camera.facing.pitch = test_random_range(-2.0f, 2.0f, &random);
		camera.distance = test_random_range(-1.0f, 10.0f, &random);
		camera.field_of_view = test_random_range(0.01f, 2.0f, &random);
		camera.timer = test_random_range(-2.0f, 5.0f, &random);
		choice = (int32_t)(next_test_random(&random) % 10u);
		if (choice == 0)
			camera.timer = 3.0f;
		else if (choice == 1)
			camera.timer = 2.9999998f;
		else if (choice == 2)
			camera.timer = 0.0f;
		camera.player_index = test_player_indices[0];
		camera.current_player_index =
			(next_test_random(&random) % 3u) == 0u
				? NONE
				: random_player_index(&random, max_slot);
		choice = (int32_t)(next_test_random(&random) % 3u);
		camera.unit_index = choice == 0 ? NONE : test_unit_index;
		if ((next_test_random(&random) % 4u) == 0u)
			camera.unit_index = 10 + (int32_t)(next_test_random(&random) % 60u);
		camera.switch_timer = test_random_range(-1.0f, 5.0f, &random);
		if ((next_test_random(&random) % 6u) == 0u)
			camera.switch_timer = 0.0f;

		controls = make_control(
			(int32_t)(next_test_random(&random) % 5u) - 2,
			test_random_range(-1.0f, 5.0f, &random));
		if ((next_test_random(&random) % 12u) == 0u)
			controls.seconds_elapsed = 0.0f;
		result = make_result_sentinel();
		fill_bytes(&result, sizeof(result), next_test_random(&random));
		check_update_case(&camera, &controls, &result, "random update");
	}
	test_iteration = -1;
}

int main(void)
{
	init_globals();
	test_initialization();
	test_update_basics();
	test_spv3_positions();
	test_switch_cases();
	test_random_differential();
	puts("dead_camera differential ok");
	return 0;
}
