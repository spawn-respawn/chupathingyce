#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries/cseries.h"
#include "camera/flying_camera.h"
#include "camera/static_camera.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "../../../games/halo_blood/camera/flying_camera_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>
#undef fprintf
#undef vfprintf

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    va_list arguments;
    int result;

    va_start(arguments, format);
    result = vfprintf(stream, format, arguments);
    va_end(arguments);
    return result;
}

double halo_sin(double x)
{
    return (sin)(x);
}

double halo_cos(double x)
{
    return (cos)(x);
}

double halo_atan2(double y, double x)
{
    return (atan2)(y, x);
}

void observer_up_from_forward(
    real_vector3d const *forward, real_vector3d *up);
void ref_flying_camera_new(struct flying_camera *camera);
void ref_flying_camera_new_from_point_and_vector(
    struct flying_camera *camera, real_point3d const *position,
    real_vector3d const *forward);
void ref_flying_camera_update(
    struct flying_camera *camera,
    struct flying_camera_action const *controls,
    struct camera_command *result);

typedef char flying_camera_size_check[
    sizeof(struct chupa_halo_flying_camera) ==
    sizeof(struct flying_camera) ? 1 : -1];
typedef char flying_camera_align_check[
    _Alignof(struct chupa_halo_flying_camera) ==
    _Alignof(struct flying_camera) ? 1 : -1];
typedef char flying_camera_position_check[
    offsetof(struct chupa_halo_flying_camera, position) ==
    offsetof(struct flying_camera, position) ? 1 : -1];
typedef char flying_camera_facing_check[
    offsetof(struct chupa_halo_flying_camera, facing) ==
    offsetof(struct flying_camera, facing) ? 1 : -1];
typedef char flying_camera_roll_check[
    offsetof(struct chupa_halo_flying_camera, roll) ==
    offsetof(struct flying_camera, roll) ? 1 : -1];
typedef char flying_camera_fov_check[
    offsetof(struct chupa_halo_flying_camera, field_of_view) ==
    offsetof(struct flying_camera, field_of_view) ? 1 : -1];

typedef char flying_camera_action_size_check[
    sizeof(struct chupa_halo_flying_camera_action) ==
    sizeof(struct flying_camera_action) ? 1 : -1];
typedef char flying_camera_action_align_check[
    _Alignof(struct chupa_halo_flying_camera_action) ==
    _Alignof(struct flying_camera_action) ? 1 : -1];
typedef char flying_camera_action_player_check[
    offsetof(struct chupa_halo_flying_camera_action, local_player_index) ==
    offsetof(struct flying_camera_action, local_player_index) ? 1 : -1];
typedef char flying_camera_action_active_check[
    offsetof(struct chupa_halo_flying_camera_action, active) ==
    offsetof(struct flying_camera_action, active) ? 1 : -1];
typedef char flying_camera_action_pad_check[
    offsetof(struct chupa_halo_flying_camera_action, pad3) ==
    offsetof(struct flying_camera_action, pad3) ? 1 : -1];
typedef char flying_camera_action_delta_check[
    offsetof(struct chupa_halo_flying_camera_action, facing_delta) ==
    offsetof(struct flying_camera_action, facing_delta) ? 1 : -1];
typedef char flying_camera_action_translation_check[
    offsetof(struct chupa_halo_flying_camera_action, translation) ==
    offsetof(struct flying_camera_action, translation) ? 1 : -1];
typedef char flying_camera_action_wheel_check[
    offsetof(struct chupa_halo_flying_camera_action, wheel_delta) ==
    offsetof(struct flying_camera_action, wheel_delta) ? 1 : -1];

typedef char command_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char command_flags_check[
    offsetof(struct chupa_halo_camera_command, flags) ==
    offsetof(struct camera_command, flags) ? 1 : -1];
typedef char command_position_check[
    offsetof(struct chupa_halo_camera_command, position) ==
    offsetof(struct camera_command, position) ? 1 : -1];
typedef char command_offset_check[
    offsetof(struct chupa_halo_camera_command, offset) ==
    offsetof(struct camera_command, offset) ? 1 : -1];
typedef char command_depth_check[
    offsetof(struct chupa_halo_camera_command, depth) ==
    offsetof(struct camera_command, depth) ? 1 : -1];
typedef char command_fov_check[
    offsetof(struct chupa_halo_camera_command, field_of_view) ==
    offsetof(struct camera_command, field_of_view) ? 1 : -1];
typedef char command_forward_check[
    offsetof(struct chupa_halo_camera_command, forward) ==
    offsetof(struct camera_command, forward) ? 1 : -1];
typedef char command_up_check[
    offsetof(struct chupa_halo_camera_command, up) ==
    offsetof(struct camera_command, up) ? 1 : -1];
typedef char command_velocity_check[
    offsetof(struct chupa_halo_camera_command, velocity) ==
    offsetof(struct camera_command, velocity) ? 1 : -1];
typedef char command_timer_check[
    offsetof(struct chupa_halo_camera_command, timer) ==
    offsetof(struct camera_command, timer) ? 1 : -1];

typedef char env_size_check[
    sizeof(struct chupa_halo_flying_camera_env) == 4 ? 1 : -1];
typedef char env_freeze_check[
    offsetof(struct chupa_halo_flying_camera_env, freeze_flying_camera) ==
    0 ? 1 : -1];
typedef char env_forge_check[
    offsetof(struct chupa_halo_flying_camera_env, forge_monitor_flying) ==
    2 ? 1 : -1];

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;
struct rasterizer_debug_options rasterizer_debug_options;
int forge_monitor_flying;

/* Minimal math stubs matching source/math/real_math.c and observer.c. */
real_euler_angles2d *euler_angles2d_from_vector3d(
    real_euler_angles2d *angles, real_vector3d const *vector)
{
    angles->yaw = arctangent(vector->j, vector->i);
    angles->pitch = arctangent(vector->k,
        square_root(vector->i * vector->i + vector->j * vector->j));
    return angles;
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

real_vector3d *rotate_vector_about_axis(
    real_vector3d *v, real_vector3d const *n,
    real sine_value, real cosine_value)
{
    real one_minus_cosine_times_v_dot_n =
        dot_product3d(n, v) * (1.0f - cosine_value);
    real v_cross_n_i = n->k * v->j - v->k * n->j;
    real v_cross_n_j = n->i * v->k - v->i * n->k;
    real v_cross_n_k = n->j * v->i - v->j * n->i;

    v->i = cosine_value * v->i +
        one_minus_cosine_times_v_dot_n * n->i - sine_value * v_cross_n_i;
    v->j = cosine_value * v->j +
        one_minus_cosine_times_v_dot_n * n->j - sine_value * v_cross_n_j;
    v->k = cosine_value * v->k +
        one_minus_cosine_times_v_dot_n * n->k - sine_value * v_cross_n_k;
    return v;
}

static void set_host_state(short freeze, int forge)
{
    memset(&rasterizer_debug_options, 0, sizeof(rasterizer_debug_options));
    rasterizer_debug_options.freeze_flying_camera = freeze;
    rasterizer_debug_options.zsprite_enabled = 1;
    rasterizer_debug_options.statistics_mode = 7;
    forge_monitor_flying = forge;
}

static void fail_bytes(const char *what, const char *name)
{
    fprintf(stderr, "flying camera differential mismatch: %s (%s)\n",
        what, name);
    abort();
}

static void assert_same_bytes(const char *what, const char *name,
    const void *expected, const void *actual, size_t size)
{
    const unsigned char *expected_bytes = expected;
    const unsigned char *actual_bytes = actual;
    size_t index;

    for (index = 0; index < size; index++)
    {
        if (expected_bytes[index] != actual_bytes[index])
        {
            fprintf(stderr,
                "flying camera differential mismatch: %s (%s) byte %zu: %02x != %02x\n",
                what, name, index, expected_bytes[index], actual_bytes[index]);
            abort();
        }
    }
}

static void assert_same_camera(
    struct flying_camera const *expected, struct flying_camera const *actual,
    const char *name)
{
    assert_same_bytes("camera", name, expected, actual, sizeof *expected);
}

static void assert_same_action(
    struct flying_camera_action const *expected,
    struct flying_camera_action const *actual, const char *name)
{
    assert_same_bytes("action", name, expected, actual, sizeof *expected);
}

static void assert_same_command(
    struct camera_command const *expected, struct camera_command const *actual,
    const char *name)
{
    if (memcmp(expected, actual, sizeof *expected) == 0)
        return;
    fprintf(stderr, "command expected forward=(%a,%a,%a) up=(%a,%a,%a) pos=(%a,%a,%a) offset=(%a,%a,%a) v=(%a,%a,%a) flags=%d depth=%a fov=%a timer=%a\n",
        expected->forward.i, expected->forward.j, expected->forward.k,
        expected->up.i, expected->up.j, expected->up.k,
        expected->position.x, expected->position.y, expected->position.z,
        expected->offset.i, expected->offset.j, expected->offset.k,
        expected->velocity.i, expected->velocity.j, expected->velocity.k,
        expected->flags, expected->depth, expected->field_of_view,
        expected->timer);
    fprintf(stderr, "command actual   forward=(%a,%a,%a) up=(%a,%a,%a) pos=(%a,%a,%a) offset=(%a,%a,%a) v=(%a,%a,%a) flags=%d depth=%a fov=%a timer=%a\n",
        actual->forward.i, actual->forward.j, actual->forward.k,
        actual->up.i, actual->up.j, actual->up.k,
        actual->position.x, actual->position.y, actual->position.z,
        actual->offset.i, actual->offset.j, actual->offset.k,
        actual->velocity.i, actual->velocity.j, actual->velocity.k,
        actual->flags, actual->depth, actual->field_of_view,
        actual->timer);
    assert_same_bytes("result", name, expected, actual, sizeof *expected);
}

static void run_new_case(struct flying_camera const *input, const char *name)
{
    struct flying_camera reference = *input;
    struct flying_camera actual = *input;

    ref_flying_camera_new(&reference);
    flying_camera_new(&actual);
    assert_same_camera(&reference, &actual, name);
}

static void run_new_from_point_case(
    struct flying_camera const *input, real_point3d const *position,
    real_vector3d const *forward, const char *name)
{
    struct flying_camera reference = *input;
    struct flying_camera actual = *input;

    ref_flying_camera_new_from_point_and_vector(
        &reference, position, forward);
    flying_camera_new_from_point_and_vector(&actual, position, forward);
    assert_same_camera(&reference, &actual, name);
}

static void run_update_case(
    struct flying_camera const *camera_input,
    struct flying_camera_action const *action_input,
    struct camera_command const *result_input,
    short freeze_input, int forge_input, const char *name)
{
    struct flying_camera reference_camera = *camera_input;
    struct flying_camera actual_camera = *camera_input;
    struct flying_camera_action reference_action = *action_input;
    struct flying_camera_action actual_action = *action_input;
    struct camera_command reference_result = *result_input;
    struct camera_command actual_result = *result_input;
    struct rasterizer_debug_options reference_options;
    int reference_forge;

    set_host_state(freeze_input, forge_input);
    ref_flying_camera_update(
        &reference_camera, &reference_action, &reference_result);
    reference_options = rasterizer_debug_options;
    reference_forge = forge_monitor_flying;

    set_host_state(freeze_input, forge_input);
    flying_camera_update(&actual_camera, &actual_action, &actual_result);

    assert_same_camera(&reference_camera, &actual_camera, name);
    assert_same_action(&reference_action, &actual_action, name);
    assert_same_command(&reference_result, &actual_result, name);
    assert_same_bytes("rasterizer debug options", name,
        &reference_options, &rasterizer_debug_options,
        sizeof reference_options);
    if (reference_forge != forge_monitor_flying)
        fail_bytes("forge state", name);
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

static float random_float(uint32_t *random, float range)
{
    int32_t value = (int32_t)(next_random(random) % 4001) - 2000;

    return (float)value * range / 2000.0f;
}

static struct flying_camera random_camera(uint32_t *random)
{
    struct flying_camera camera;

    camera.position.x = random_float(random, 20.0f);
    camera.position.y = random_float(random, 20.0f);
    camera.position.z = random_float(random, 20.0f);
    camera.facing.yaw = random_float(random, 4.0f);
    camera.facing.pitch = random_float(random, 4.0f);
    camera.roll = random_float(random, 4.0f);
    camera.field_of_view = random_float(random, 2.0f);
    return camera;
}

static struct flying_camera_action random_action(
    uint32_t *random, int active)
{
    struct flying_camera_action action;
    int32_t index;

    action.local_player_index =
        (short)((int32_t)(next_random(random) % 9) - 4);
    action.active = (boolean)(active ? 1 : 0);
    for (index = 0; index < 5; index++)
        action.pad3[index] = (byte)next_random(random);
    action.facing_delta.yaw = random_float(random, 4.0f);
    action.facing_delta.pitch = random_float(random, 4.0f);
    action.facing_delta.roll = random_float(random, 4.0f);
    action.translation.i = random_float(random, 5.0f);
    action.translation.j = random_float(random, 5.0f);
    action.translation.k = random_float(random, 5.0f);
    action.wheel_delta = random_float(random, 2.0f);
    return action;
}

static struct camera_command random_command(uint32_t *random)
{
    struct camera_command command;

    command.flags = (int32_t)next_random(random);
    command.position.x = random_float(random, 20.0f);
    command.position.y = random_float(random, 20.0f);
    command.position.z = random_float(random, 20.0f);
    command.offset.i = random_float(random, 20.0f);
    command.offset.j = random_float(random, 20.0f);
    command.offset.k = random_float(random, 20.0f);
    command.depth = random_float(random, 20.0f);
    command.field_of_view = random_float(random, 2.0f);
    command.forward.i = random_float(random, 2.0f);
    command.forward.j = random_float(random, 2.0f);
    command.forward.k = random_float(random, 2.0f);
    command.up.i = random_float(random, 2.0f);
    command.up.j = random_float(random, 2.0f);
    command.up.k = random_float(random, 2.0f);
    command.velocity.i = random_float(random, 5.0f);
    command.velocity.j = random_float(random, 5.0f);
    command.velocity.k = random_float(random, 5.0f);
    command.timer = random_float(random, 2.0f);
    return command;
}

static void test_new_cases(void)
{
    struct flying_camera camera;

    memset(&camera, 0, sizeof camera);
    camera.position.x = 4.0f;
    camera.position.y = -5.0f;
    camera.position.z = 6.0f;
    camera.facing.yaw = 0.75f;
    camera.facing.pitch = -0.5f;
    camera.roll = 0.25f;
    camera.field_of_view = 0.1f;
    run_new_case(&camera, "new preserves z and resets orientation");
}

static void test_new_from_point_cases(void)
{
    static const float directions[][3] = {
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },
        { -1.0f, 0.0f, 0.0f },
        { 1.0f, 2.0f, 3.0f },
        { 0.0f, 0.0f, 0.0f },
    };
    struct flying_camera input;
    int32_t index;

    memset(&input, 0, sizeof input);
    input.position.x = 9.0f;
    input.position.y = 8.0f;
    input.position.z = 7.0f;
    input.facing.yaw = 1.0f;
    input.facing.pitch = 0.5f;
    input.roll = 0.25f;
    input.field_of_view = 0.7f;
    for (index = 0; index < (int32_t)(sizeof directions / sizeof directions[0]);
         index++)
    {
        real_point3d position = { { 1.5f, -2.5f, 3.25f } };
        real_vector3d forward = { {
            directions[index][0], directions[index][1],
            directions[index][2] } };

        position.x += (float)index;
        run_new_from_point_case(&input, &position, &forward,
            "new from point and vector");
    }
}

static void test_directed_update_cases(void)
{
    struct flying_camera camera;
    struct flying_camera_action action;
    struct camera_command command;

    memset(&camera, 0, sizeof camera);
    camera.position.x = 2.0f;
    camera.position.y = 3.0f;
    camera.position.z = 4.0f;
    camera.facing.yaw = 0.4f;
    camera.facing.pitch = -0.3f;
    camera.roll = 0.2f;
    camera.field_of_view = 0.9f;
    memset(&action, 0, sizeof action);
    action.active = TRUE;
    action.facing_delta.yaw = 0.5f;
    action.facing_delta.pitch = 0.25f;
    action.facing_delta.roll = 0.1f;
    action.translation.i = 1.0f;
    action.translation.j = 2.0f;
    action.translation.k = 3.0f;
    action.wheel_delta = 0.5f;
    memset(&command, 0x37, sizeof command);
    command.position.x = 9.0f;
    command.velocity.j = 8.0f;

    run_update_case(&camera, &action, &command, 0, 0,
        "active controls rotate and translate");
    action.active = FALSE;
    run_update_case(&camera, &action, &command, 0, 0,
        "inactive controls leave camera unchanged");
    run_update_case(&camera, &action, &command, 1, 0,
        "inactive controls still consume freeze");
    run_update_case(&camera, &action, &command, 2, 1,
        "inactive controls still consume freeze with forge");

    action.active = TRUE;
    action.facing_delta.pitch = 10.0f;
    run_update_case(&camera, &action, &command, 0, 0,
        "active controls clamp positive pitch");
    action.facing_delta.pitch = -10.0f;
    run_update_case(&camera, &action, &command, 0, 0,
        "active controls clamp negative pitch");
    action.facing_delta.pitch = 0.0f;
    action.facing_delta.yaw = 0.0f;
    action.facing_delta.roll = 1.5f;
    action.translation.i = 0.0f;
    action.translation.j = 0.0f;
    action.translation.k = 0.0f;
    run_update_case(&camera, &action, &command, 0, 0,
        "active controls accumulate roll");

    action.facing_delta.yaw = 0.25f;
    action.facing_delta.pitch = 0.25f;
    action.facing_delta.roll = -0.25f;
    action.translation.i = 1.0f;
    action.translation.j = 2.0f;
    action.translation.k = 3.0f;
    run_update_case(&camera, &action, &command, 0, 1,
        "forge monitor flies along camera pitch");
    run_update_case(&camera, &action, &command, 2, 1,
        "freeze resets rotation before forge translation");
    run_update_case(&camera, &action, &command, 1, 0,
        "freeze resets rotation before level translation");

    camera.facing.pitch = 0.0f;
    camera.facing.yaw = 0.0f;
    camera.roll = 0.0f;
    action.facing_delta.yaw = 0.0f;
    action.facing_delta.pitch = 0.0f;
    action.facing_delta.roll = 0.0f;
    action.translation.i = 1.0f;
    action.translation.j = 0.0f;
    action.translation.k = 0.0f;
    run_update_case(&camera, &action, &command, 0, 0,
        "level translation straight ahead");
    run_update_case(&camera, &action, &command, 0, 1,
        "forge translation straight ahead at zero pitch");
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    uint32_t iteration;

    for (iteration = 0; iteration < 1024; iteration++)
    {
        struct flying_camera camera = random_camera(&random);
        real_point3d position;
        real_vector3d forward;

        run_new_case(&camera, "random new");
        position.x = random_float(&random, 20.0f);
        position.y = random_float(&random, 20.0f);
        position.z = random_float(&random, 20.0f);
        forward.i = random_float(&random, 4.0f);
        forward.j = random_float(&random, 4.0f);
        forward.k = random_float(&random, 4.0f);
        run_new_from_point_case(&camera, &position, &forward,
            "random new from point and vector");
    }

    for (iteration = 0; iteration < 4096; iteration++)
    {
        struct flying_camera camera = random_camera(&random);
        struct flying_camera_action action =
            random_action(&random, (int)(next_random(&random) & 1));
        struct camera_command command = random_command(&random);
        short freeze = (short)((int32_t)(next_random(&random) % 7) - 2);
        int forge = (int)(next_random(&random) & 1);

        run_update_case(&camera, &action, &command, freeze, forge,
            "random update");
    }
}

int main(void)
{
    test_new_cases();
    test_new_from_point_cases();
    test_directed_update_cases();
    test_random_differential();
    puts("flying_camera differential ok");
    return 0;
}
