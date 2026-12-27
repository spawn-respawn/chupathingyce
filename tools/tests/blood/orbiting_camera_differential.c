#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries/cseries.h"
#include "camera/orbiting_camera.h"
#include "camera/static_camera.h"
#include "../../../games/halo_blood/camera/orbiting_camera_abi.h"

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)
#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream; (void)format;
    return 0;
}

double halo_sin(double value)
{
    return (sin)(value);
}

double halo_cos(double value)
{
    return (cos)(value);
}

double halo_atan2(double y, double x)
{
    return (atan2)(y, x);
}

char temporary[256];
char *csprintf(char *buffer, char *format, ...)
{
    (void)format;
    if (buffer != NULL) buffer[0] = 0;
    return buffer;
}

void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
    (void)information; (void)file; (void)line; (void)fatal;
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

/* The original C file uses a local 0x18-byte view of unit camera info. */
struct ref_unit_camera_info
{
    int32_t unit_index;
    byte pad4[8];
    real_point3d position;
};

struct camera_action
{
    short local_player_index;
    boolean inhibit_input;
    byte pad3[5];
    real yaw_delta;
    real pitch_delta;
    byte pad10[0x10];
    real zoom_delta;
};

/* Host layout of player_control_unit_camera_info on this 64-bit build. */
struct player_control_unit_camera_info
{
    int32_t unit_index;
    int16_t seat_index;
    int16_t pad6;
    struct unit_camera const *camera;
    real_point3d position;
};

typedef char orbiting_camera_size_check[
    sizeof(struct chupa_halo_orbiting_camera) ==
    sizeof(struct orbiting_camera) ? 1 : -1];
typedef char orbiting_camera_facing_offset_check[
    offsetof(struct chupa_halo_orbiting_camera, facing) ==
    offsetof(struct orbiting_camera, facing) ? 1 : -1];
typedef char orbiting_camera_distance_offset_check[
    offsetof(struct chupa_halo_orbiting_camera, distance) ==
    offsetof(struct orbiting_camera, distance) ? 1 : -1];
typedef char action_size_check[
    sizeof(struct chupa_halo_orbiting_camera_action) ==
    sizeof(struct camera_action) ? 1 : -1];
typedef char action_player_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_action, local_player_index) ==
    offsetof(struct camera_action, local_player_index) ? 1 : -1];
typedef char action_inhibit_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_action, inhibit_input) ==
    offsetof(struct camera_action, inhibit_input) ? 1 : -1];
typedef char action_yaw_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_action, yaw_delta) ==
    offsetof(struct camera_action, yaw_delta) ? 1 : -1];
typedef char action_pitch_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_action, pitch_delta) ==
    offsetof(struct camera_action, pitch_delta) ? 1 : -1];
typedef char action_zoom_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_action, zoom_delta) ==
    offsetof(struct camera_action, zoom_delta) ? 1 : -1];
typedef char unit_camera_info_size_check[
    sizeof(struct chupa_halo_orbiting_camera_unit_camera_info) ==
    sizeof(struct ref_unit_camera_info) ? 1 : -1];
typedef char unit_camera_info_unit_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_unit_camera_info, unit_index) ==
    offsetof(struct ref_unit_camera_info, unit_index) ? 1 : -1];
typedef char unit_camera_info_position_offset_check[
    offsetof(struct chupa_halo_orbiting_camera_unit_camera_info, position) ==
    offsetof(struct ref_unit_camera_info, position) ? 1 : -1];
typedef char command_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char command_flags_offset_check[
    offsetof(struct chupa_halo_camera_command, flags) ==
    offsetof(struct camera_command, flags) ? 1 : -1];
typedef char command_position_offset_check[
    offsetof(struct chupa_halo_camera_command, position) ==
    offsetof(struct camera_command, position) ? 1 : -1];
typedef char command_offset_offset_check[
    offsetof(struct chupa_halo_camera_command, offset) ==
    offsetof(struct camera_command, offset) ? 1 : -1];
typedef char command_depth_offset_check[
    offsetof(struct chupa_halo_camera_command, depth) ==
    offsetof(struct camera_command, depth) ? 1 : -1];
typedef char command_fov_offset_check[
    offsetof(struct chupa_halo_camera_command, field_of_view) ==
    offsetof(struct camera_command, field_of_view) ? 1 : -1];
typedef char command_forward_offset_check[
    offsetof(struct chupa_halo_camera_command, forward) ==
    offsetof(struct camera_command, forward) ? 1 : -1];
typedef char command_up_offset_check[
    offsetof(struct chupa_halo_camera_command, up) ==
    offsetof(struct camera_command, up) ? 1 : -1];
typedef char command_velocity_offset_check[
    offsetof(struct chupa_halo_camera_command, velocity) ==
    offsetof(struct camera_command, velocity) ? 1 : -1];
typedef char command_timer_offset_check[
    offsetof(struct chupa_halo_camera_command, timer) ==
    offsetof(struct camera_command, timer) ? 1 : -1];

void ref_orbiting_camera_new(
    struct orbiting_camera *camera,
    real distance,
    real_vector3d const *forward);
void ref_orbiting_camera_update(
    struct orbiting_camera *camera,
    struct camera_action const *action,
    struct camera_command *result);

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;

struct host_trace
{
    int unit_info_calls;
    short unit_info_local_player;
    int velocity_calls;
    int32_t velocity_object_index;
    int inhibit_calls;
    short inhibit_local_player;
};

static struct host_trace trace;
static int32_t test_unit_index;
static struct chupa_halo_camera_point3 test_camera_position;
static real_vector3d test_velocity;

static void reset_trace(void)
{
    memset(&trace, 0, sizeof trace);
    trace.unit_info_local_player = (short)-999;
    trace.inhibit_local_player = (short)-999;
}

void ref_player_control_get_unit_camera_info(
    short local_player_index,
    struct ref_unit_camera_info *camera_info)
{
    trace.unit_info_calls++;
    trace.unit_info_local_player = local_player_index;
    camera_info->unit_index = test_unit_index;
    memset(camera_info->pad4, 0, sizeof camera_info->pad4);
    camera_info->position.x = test_camera_position.x;
    camera_info->position.y = test_camera_position.y;
    camera_info->position.z = test_camera_position.z;
}

void player_control_get_unit_camera_info(
    short local_player_index,
    struct player_control_unit_camera_info *camera_info)
{
    trace.unit_info_calls++;
    trace.unit_info_local_player = local_player_index;
    camera_info->unit_index = test_unit_index;
    camera_info->seat_index = (short)-1;
    camera_info->pad6 = 0;
    camera_info->camera = NULL;
    camera_info->position.x = test_camera_position.x;
    camera_info->position.y = test_camera_position.y;
    camera_info->position.z = test_camera_position.z;
}

void ref_object_get_velocities(
    int32_t object_index,
    real_vector3d *translational_velocity,
    real_vector3d *angular_velocity)
{
    trace.velocity_calls++;
    trace.velocity_object_index = object_index;
    if (translational_velocity != NULL)
    {
        translational_velocity->i = test_velocity.i;
        translational_velocity->j = test_velocity.j;
        translational_velocity->k = test_velocity.k;
    }
    if (angular_velocity != NULL)
    {
        angular_velocity->i = 0.0f;
        angular_velocity->j = 0.0f;
        angular_velocity->k = 0.0f;
    }
}

void object_get_velocities(
    int32_t object_index,
    real_vector3d *translational_velocity,
    real_vector3d *angular_velocity)
{
    trace.velocity_calls++;
    trace.velocity_object_index = object_index;
    if (translational_velocity != NULL)
    {
        translational_velocity->i = test_velocity.i;
        translational_velocity->j = test_velocity.j;
        translational_velocity->k = test_velocity.k;
    }
    if (angular_velocity != NULL)
    {
        angular_velocity->i = 0.0f;
        angular_velocity->j = 0.0f;
        angular_velocity->k = 0.0f;
    }
}

void ref_director_inhibit_input(short local_player_index)
{
    trace.inhibit_calls++;
    trace.inhibit_local_player = local_player_index;
}

void director_inhibit_input(short local_player_index)
{
    trace.inhibit_calls++;
    trace.inhibit_local_player = local_player_index;
}

real_euler_angles2d *ref_euler_angles2d_from_vector3d(
    real_euler_angles2d *angles,
    real_vector3d const *vector)
{
    angles->yaw = (real)atan2((double)vector->j, (double)vector->i);
    angles->pitch = (real)atan2((double)vector->k,
        (double)(real)sqrt((double)(vector->i * vector->i +
            vector->j * vector->j)));
    return angles;
}

real_vector3d *ref_vector3d_from_euler_angles2d(
    real_vector3d *vector,
    real_euler_angles2d const *angles)
{
    real cosine_pitch = (real)cos((double)angles->pitch);
    vector->i = (real)((real)cos((double)angles->yaw) * cosine_pitch);
    vector->j = (real)((real)sin((double)angles->yaw) * cosine_pitch);
    vector->k = (real)sin((double)angles->pitch);
    return vector;
}

void ref_observer_up_from_forward(
    real_vector3d const *forward,
    real_vector3d *up)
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

static void assert_same_camera(
    const char *name,
    struct orbiting_camera const *expected,
    struct orbiting_camera const *actual)
{
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "camera mismatch: %s\n", name);
        abort();
    }
}

static void assert_same_result(
    const char *name,
    struct camera_command const *expected,
    struct camera_command const *actual)
{
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "result mismatch: %s\n", name);
        abort();
    }
}

static void assert_same_trace(
    const char *name,
    const struct host_trace *expected,
    const struct host_trace *actual)
{
    assert(expected->unit_info_calls == actual->unit_info_calls);
    assert(expected->unit_info_local_player == actual->unit_info_local_player);
    assert(expected->velocity_calls == actual->velocity_calls);
    assert(expected->velocity_object_index == actual->velocity_object_index);
    assert(expected->inhibit_calls == actual->inhibit_calls);
    assert(expected->inhibit_local_player == actual->inhibit_local_player);
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "trace mismatch: %s\n", name);
        abort();
    }
}

static struct orbiting_camera make_camera(
    real yaw,
    real pitch,
    real distance)
{
    struct orbiting_camera camera;
    camera.facing.yaw = yaw;
    camera.facing.pitch = pitch;
    camera.distance = distance;
    return camera;
}

static struct camera_action make_action(
    short local_player_index,
    byte inhibit_input,
    real yaw_delta,
    real pitch_delta,
    real zoom_delta)
{
    struct camera_action action;
    memset(&action, 0, sizeof action);
    action.local_player_index = local_player_index;
    action.inhibit_input = inhibit_input;
    action.yaw_delta = yaw_delta;
    action.pitch_delta = pitch_delta;
    action.zoom_delta = zoom_delta;
    return action;
}

static struct camera_command make_command(void)
{
    struct camera_command result;
    memset(&result, 0, sizeof result);
    result.offset.i = result.offset.j = result.offset.k = 0.0f;
    return result;
}

static void test_new_case(
    const char *name,
    real distance,
    real_vector3d const *forward)
{
    struct orbiting_camera reference = make_camera(9.0f, -3.0f, -7.0f);
    struct orbiting_camera actual = reference;

    ref_orbiting_camera_new(&reference, distance, forward);
    orbiting_camera_new(&actual, distance, forward);
    assert_same_camera(name, &reference, &actual);
}

static void run_update_case(
    const char *name,
    struct orbiting_camera initial_camera,
    struct camera_action action,
    int32_t unit_index,
    struct chupa_halo_camera_point3 camera_position,
    real_vector3d velocity,
    struct camera_command initial_result)
{
    struct orbiting_camera reference = initial_camera;
    struct orbiting_camera actual = initial_camera;
    struct camera_command reference_result = initial_result;
    struct camera_command actual_result = initial_result;
    struct host_trace reference_trace;
    struct host_trace actual_trace;

    test_unit_index = unit_index;
    test_camera_position = camera_position;
    test_velocity = velocity;

    reset_trace();
    ref_orbiting_camera_update(&reference, &action, &reference_result);
    reference_trace = trace;

    reset_trace();
    orbiting_camera_update(&actual, &action, &actual_result);
    actual_trace = trace;

    assert_same_camera(name, &reference, &actual);
    assert_same_result(name, &reference_result, &actual_result);
    assert_same_trace(name, &reference_trace, &actual_trace);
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

static float random_float(uint32_t *random)
{
    int32_t value = (int32_t)(next_random(random) % 20001) - 10000;
    return (float)value / 64.0f;
}

static real_point3d random_point(uint32_t *random)
{
    real_point3d point;
    point.x = random_float(random);
    point.y = random_float(random);
    point.z = random_float(random);
    return point;
}

static real_vector3d random_vector(uint32_t *random)
{
    real_vector3d vector;
    vector.i = random_float(random);
    vector.j = random_float(random);
    vector.k = random_float(random);
    return vector;
}

static struct camera_command random_command(uint32_t *random)
{
    struct camera_command result;
    result.flags = (int32_t)next_random(random);
    result.position = random_point(random);
    result.offset = random_vector(random);
    result.depth = random_float(random);
    result.field_of_view = random_float(random);
    result.forward = random_vector(random);
    result.up = random_vector(random);
    result.velocity = random_vector(random);
    result.timer = random_float(random);
    return result;
}

static void test_known_cases(real const pitch_limit)
{
    real_vector3d forward;
    struct orbiting_camera camera;
    struct camera_command result;

    forward.i = 1.0f;
    forward.j = 1.0f;
    forward.k = 0.0f;
    test_new_case("new diagonal forward", 4.0f, &forward);
    forward.i = 0.0f;
    forward.j = 0.0f;
    forward.k = 0.0f;
    test_new_case("new zero forward", 0.0f, &forward);
    forward.i = 0.0f;
    forward.j = 0.0f;
    forward.k = 2.0f;
    test_new_case("new vertical up forward", 5.0f, &forward);
    forward.i = 0.0f;
    forward.j = 0.0f;
    forward.k = -2.0f;
    test_new_case("new vertical down forward", 5.0f, &forward);
    forward.i = 0.0f;
    forward.j = -3.0f;
    forward.k = 4.0f;
    test_new_case("new negative y forward", -5.0f, &forward);

    struct chupa_halo_camera_point3 point = { 1.0f, 2.0f, 3.0f };
    real_vector3d velocity = { { 0.5f, 0.25f, 0.0f } };
    struct camera_action action;

    camera = make_camera(0.7f, 0.2f, 4.0f);
    action = make_action(2, 1, 0.25f, 2.0f, 30.0f);
    result = make_command();
    result.offset.i = 9.0f;
    result.depth = 99.0f;
    run_update_case("inhibit clamps pitch low and distance floor", camera,
        action, 7, point, velocity, result);

    camera = make_camera(1.5f, 0.0f, 1.0f);
    action = make_action(3, 1, -0.5f, -5.0f, -9.0f);
    result = make_command();
    run_update_case("inhibit clamps pitch high and expands distance", camera,
        action, 8, point, velocity, result);

    camera = make_camera(-0.5f, 0.25f, 2.0f);
    action = make_action(-4, 0, 5.0f, 5.0f, 3.0f);
    result = make_command();
    run_update_case("no inhibit keeps facing and updates zoom", camera,
        action, 0, point, velocity, result);

    camera = make_camera(0.0f, 0.0f, 2.0f);
    action = make_action(5, 1, 0.25f, 0.5f, 1.5f);
    result = make_command();
    result.flags = 9;
    result.position.x = 10.0f;
    result.position.y = 20.0f;
    result.position.z = 30.0f;
    result.offset.i = 2.0f;
    result.offset.j = 3.0f;
    result.offset.k = 4.0f;
    result.depth = 8.0f;
    result.field_of_view = 0.25f;
    result.forward.i = 0.3f;
    result.forward.j = 0.4f;
    result.forward.k = 0.5f;
    result.up.i = 0.6f;
    result.up.j = 0.7f;
    result.up.k = 0.8f;
    result.velocity.i = 5.0f;
    result.velocity.j = 6.0f;
    result.velocity.k = 7.0f;
    result.timer = 9.0f;
    run_update_case("absent unit preserves command orientation", camera,
        action, (int32_t)-1, point, velocity, result);

    camera = make_camera(0.0f, 0.0f, 2.0f);
    action = make_action(6, 0, 1.0f, 1.0f, 0.0f);
    result = make_command();
    result.flags = 0x12345678;
    result.forward.i = 0.7f;
    result.up.j = 0.8f;
    result.velocity.k = 0.9f;
    run_update_case("absent unit no inhibit preserves everything", camera,
        action, (int32_t)-1, point, velocity, result);

    camera = make_camera(0.0f, 0.0f, 2.0f);
    action = make_action(7, 0, 0.0f, 0.0f, 0.0f);
    result = make_command();
    result.flags = 7;
    run_update_case("noncanonical inhibit byte is truthy", camera,
        make_action(7, 7, 0.25f, 0.0f, 0.0f),
        2, point, velocity, result);
    (void)action;

    camera = make_camera(0.0f, 0.0f, 2.0f);
    action = make_action(8, 0, 0.0f, 0.0f, 0.0f);
    result = make_command();
    run_update_case("distance floor from below", camera, action, 4, point,
        velocity, result);

    camera = make_camera(0.0f, 0.0f, 1.0f);
    action = make_action(9, 0, 0.0f, 0.0f, 1.2f);
    result = make_command();
    run_update_case("distance exactly at floor", camera, action, 4, point,
        velocity, result);

    camera = make_camera(0.25f, pitch_limit, 3.0f);
    action = make_action(10, 1, 0.0f, -1.0f, 0.0f);
    result = make_command();
    run_update_case("pitch clamped at positive boundary", camera, action, 4,
        point, velocity, result);

    camera = make_camera(0.25f, -pitch_limit, 3.0f);
    action = make_action(11, 1, 0.0f, 1.0f, 0.0f);
    result = make_command();
    run_update_case("pitch clamped at negative boundary", camera, action, 4,
        point, velocity, result);

    forward.i = 0.0f;
    forward.j = 0.0f;
    forward.k = 1.0f;
    ref_orbiting_camera_new(&camera, 2.0f, &forward);
    action = make_action(12, 0, 0.0f, 0.0f, 0.0f);
    result = make_command();
    run_update_case("vertical forward stable up", camera, action, 5, point,
        velocity, result);

    forward.k = -1.0f;
    ref_orbiting_camera_new(&camera, 2.0f, &forward);
    run_update_case("vertical backward stable up", camera, action, 5, point,
        velocity, result);

    camera = make_camera(0.0f, 0.0f, 0.2f);
    action = make_action(13, 1, 0.0f, 0.0f, -9.0f);
    result = make_command();
    run_update_case("distance format boundary with negative zoom", camera,
        action, 5, point, velocity, result);
}

static void test_random_cases(void)
{
    uint32_t random = UINT32_C(0x0b17ca11);
    for (uint32_t iteration = 0; iteration < 512; ++iteration)
    {
        struct orbiting_camera camera = make_camera(
            random_float(&random), random_float(&random),
            random_float(&random));
        struct camera_action action = make_action(
            (short)(int16_t)next_random(&random),
            (byte)(next_random(&random) % 4 == 0 ? 0 :
                (next_random(&random) % 3 == 0 ? 7 : 1)),
            random_float(&random), random_float(&random),
            random_float(&random));
        int32_t unit_index = (next_random(&random) % 3 == 0)
            ? (int32_t)-1 : (int32_t)(next_random(&random) % 1000);
        struct chupa_halo_camera_point3 point = {
            random_float(&random), random_float(&random),
            random_float(&random) };
        real_vector3d velocity = random_vector(&random);
        struct camera_command result = random_command(&random);
        (void)iteration;
        run_update_case("random case", camera, action, unit_index, point,
            velocity, result);
    }
}

int main(void)
{
    real const pitch_limit = DEGREES_TO_RADIANS(72.0f);
    test_known_cases(pitch_limit);
    test_random_cases();
    puts("orbiting_camera differential ok");
    return 0;
}
