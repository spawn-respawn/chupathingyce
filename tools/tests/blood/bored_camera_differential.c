#include <assert.h>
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
#include "camera/bored_camera.h"
#include "camera/static_camera.h"
#include "math/real_math.h"
#include "../../../games/halo_blood/camera/bored_camera_abi.h"

/* unit_definitions.h's 64-bit unit_camera layout (TAG_STRING_LENGTH is 31) and
 * players.h's player_control_unit_camera_info layout. */
struct tag_block
{
    int32_t count;
    uint32_t address;
    uint32_t definition;
};

struct unit_camera
{
    char marker_name[32];
    char submerged_marker_name[32];
    real pitch_autolevel;
    real pitch_minimum;
    real pitch_maximum;
    struct tag_block unit_camera_tracks;
};

struct player_control_unit_camera_info
{
    int32_t unit_index;
    short seat_index;
    short pad6;
    struct unit_camera const *camera;
    real_point3d position;
};

typedef char bored_unit_camera_layout_check[
    sizeof(struct unit_camera) == 88 &&
    offsetof(struct unit_camera, unit_camera_tracks) == 76 ? 1 : -1];
typedef char bored_player_camera_info_layout_check[
    sizeof(struct player_control_unit_camera_info) == 32 &&
    offsetof(struct player_control_unit_camera_info, camera) == 8 &&
    offsetof(struct player_control_unit_camera_info, position) == 16 ? 1 : -1];

void unit_get_camera_position(int32_t unit_index, real_point3d *camera_position);
void observer_up_from_forward(
    real_vector3d const *forward, real_vector3d *up);
int32_t player_control_get_aiming_unit_index(short local_player_index);
void player_control_get_unit_camera_info(
    short local_player_index,
    struct player_control_unit_camera_info *camera_info);
real_euler_angles2d const *player_control_get_facing_angles(
    short local_player_index);

#undef memset
#undef memcpy
#undef memcmp
#undef fprintf
#include <string.h>

struct camera_action
{
    short local_player_index;
};

typedef char bored_camera_size_check[
    sizeof(struct chupa_halo_bored_camera) == sizeof(struct bored_camera) ? 1 : -1];
typedef char bored_camera_align_check[
    _Alignof(struct chupa_halo_bored_camera) == _Alignof(struct bored_camera) ? 1 : -1];
typedef char bored_camera_last_update_check[
    offsetof(struct chupa_halo_bored_camera, last_update_milliseconds) ==
    offsetof(struct bored_camera, last_update_milliseconds) ? 1 : -1];
typedef char bored_camera_timer_check[
    offsetof(struct chupa_halo_bored_camera, timer_milliseconds) ==
    offsetof(struct bored_camera, timer_milliseconds) ? 1 : -1];
typedef char bored_camera_boredom_check[
    offsetof(struct chupa_halo_bored_camera, boredom_count) ==
    offsetof(struct bored_camera, boredom_count) ? 1 : -1];
typedef char bored_action_size_check[
    sizeof(struct chupa_halo_bored_camera_action) ==
    sizeof(struct camera_action) ? 1 : -1];
typedef char bored_action_align_check[
    _Alignof(struct chupa_halo_bored_camera_action) ==
    _Alignof(struct camera_action) ? 1 : -1];
typedef char bored_action_player_check[
    offsetof(struct chupa_halo_bored_camera_action, local_player_index) ==
    offsetof(struct camera_action, local_player_index) ? 1 : -1];
typedef char bored_input_size_check[
    sizeof(struct chupa_halo_bored_camera_input) == 28 ? 1 : -1];
typedef char bored_input_align_check[
    _Alignof(struct chupa_halo_bored_camera_input) == 4 ? 1 : -1];
typedef char bored_input_now_check[
    offsetof(struct chupa_halo_bored_camera_input, now_milliseconds) == 0 ? 1 : -1];
typedef char bored_input_aiming_check[
    offsetof(struct chupa_halo_bored_camera_input, aiming_unit_index) == 4 ? 1 : -1];
typedef char bored_input_position_check[
    offsetof(struct chupa_halo_bored_camera_input, camera_info_position) == 8 ? 1 : -1];
typedef char bored_input_facing_check[
    offsetof(struct chupa_halo_bored_camera_input, facing_angles) == 20 ? 1 : -1];
typedef char bored_command_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char bored_command_align_check[
    _Alignof(struct chupa_halo_camera_command) ==
    _Alignof(struct camera_command) ? 1 : -1];
typedef char bored_command_flags_check[
    offsetof(struct chupa_halo_camera_command, flags) ==
    offsetof(struct camera_command, flags) ? 1 : -1];
typedef char bored_command_position_check[
    offsetof(struct chupa_halo_camera_command, position) ==
    offsetof(struct camera_command, position) ? 1 : -1];
typedef char bored_command_offset_check[
    offsetof(struct chupa_halo_camera_command, offset) ==
    offsetof(struct camera_command, offset) ? 1 : -1];
typedef char bored_command_depth_check[
    offsetof(struct chupa_halo_camera_command, depth) ==
    offsetof(struct camera_command, depth) ? 1 : -1];
typedef char bored_command_fov_check[
    offsetof(struct chupa_halo_camera_command, field_of_view) ==
    offsetof(struct camera_command, field_of_view) ? 1 : -1];
typedef char bored_command_forward_check[
    offsetof(struct chupa_halo_camera_command, forward) ==
    offsetof(struct camera_command, forward) ? 1 : -1];
typedef char bored_command_up_check[
    offsetof(struct chupa_halo_camera_command, up) ==
    offsetof(struct camera_command, up) ? 1 : -1];
typedef char bored_command_velocity_check[
    offsetof(struct chupa_halo_camera_command, velocity) ==
    offsetof(struct camera_command, velocity) ? 1 : -1];
typedef char bored_command_timer_check[
    offsetof(struct chupa_halo_camera_command, timer) ==
    offsetof(struct camera_command, timer) ? 1 : -1];

boolean ref_is_bored(void);
boolean ref_is_still_bored(void);
void ref_bored_camera_new(struct bored_camera *camera);
void ref_bored_camera_update(
    struct bored_camera *camera, struct camera_action const *action,
    struct camera_command *result);

static real_vector3d zero_vector;
static real_rgb_color zero_color;
const real_vector3d *global_zero_vector3d = &zero_vector;
const real_argb_color *global_real_argb_red = (real_argb_color const *)&zero_color;
const real_argb_color *global_real_argb_cyan = (real_argb_color const *)&zero_color;

static uint32_t test_now;
static int32_t test_aiming_unit[4];
static real_point3d test_camera_position[4];
static real_euler_angles2d test_facing_angles[4];
static real_point3d test_unit_camera_position;
static int test_camera_is_null[4];
static int32_t test_tracks_count;
static uint32_t test_local_seed;
static int test_assert_count;
static int test_exit_count;
static int32_t test_exit_code;
static const char *test_assert_file;
static int32_t test_assert_line;
static boolean test_assert_fatal;
static int test_tag_lookups;

struct unit_camera test_unit_camera;
static unsigned char fake_track[64];

static void reset_assert_state(void)
{
    test_assert_count = 0;
    test_exit_count = 0;
    test_exit_code = 0;
    test_assert_file = NULL;
    test_assert_line = 0;
    test_assert_fatal = FALSE;
    test_tag_lookups = 0;
}

static int player_slot(short local_player_index)
{
    return ((unsigned int)(int)local_player_index) & 3u;
}

uint32_t system_milliseconds(void)
{
    return test_now;
}

int32_t player_control_get_aiming_unit_index(short local_player_index)
{
    return test_aiming_unit[player_slot(local_player_index)];
}

void player_control_get_unit_camera_info(
    short local_player_index,
    struct player_control_unit_camera_info *camera_info)
{
    int slot = player_slot(local_player_index);

    camera_info->unit_index = (int32_t)local_player_index;
    camera_info->seat_index = 0;
    camera_info->pad6 = 0;
    camera_info->camera = test_camera_is_null[slot] ? NULL : &test_unit_camera;
    camera_info->position = test_camera_position[slot];
}

real_euler_angles2d const *player_control_get_facing_angles(
    short local_player_index)
{
    return &test_facing_angles[player_slot(local_player_index)];
}

void unit_get_camera_position(int32_t unit_index, real_point3d *camera_position)
{
    (void)unit_index;
    *camera_position = test_unit_camera_position;
    camera_position->x += 0.125f;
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

real_vector3d *vector3d_from_euler_angles2d(
    real_vector3d *vector, real_euler_angles2d const *angles)
{
    real cosine_pitch = cosine(angles->pitch);

    vector->i = cosine(angles->yaw) * cosine_pitch;
    vector->j = sine(angles->yaw) * cosine_pitch;
    vector->k = sine(angles->pitch);
    return vector;
}

double halo_sin(double value)
{
    return __builtin_sin(value);
}

double halo_cos(double value)
{
    return __builtin_cos(value);
}

uint32_t *get_global_local_random_seed_address(void)
{
    return &test_local_seed;
}

real real_seed_random(uint32_t *seed)
{
    uint32_t state = *seed;
    uint16_t sample;

    state = state * UINT32_C(1664525) + UINT32_C(1013904223);
    sample = (uint16_t)(state >> 16);
    *seed = state;
    return (real)sample / 65535.0f;
}

real real_seed_random_range(uint32_t *seed, real lower_bound, real upper_bound)
{
    real random = real_seed_random(seed);

    return lower_bound + (upper_bound - lower_bound) * random;
}

void *tag_block_get_element_with_size(
    struct tag_block const *block, int32_t index, int32_t element_size)
{
    (void)block;
    (void)index;
    (void)element_size;
    test_tag_lookups++;
    return fake_track;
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
    (void)information;
    test_assert_count++;
    test_assert_file = file;
    test_assert_line = line;
    test_assert_fatal = fatal;
}

void system_exit(int32_t code)
{
    test_exit_count++;
    test_exit_code = code;
}

static void assert_same_bytes(
    void const *reference, void const *actual, size_t size, const char *what)
{
    if (memcmp(reference, actual, size) != 0)
    {
        size_t index;
        const unsigned char *a = (const unsigned char *)reference;
        const unsigned char *b = (const unsigned char *)actual;
        for (index = 0; index < size; ++index)
        {
            if (a[index] != b[index])
            {
                fprintf(stderr, "%s mismatch at byte %zu: %02x != %02x\n",
                        what, index, a[index], b[index]);
                break;
            }
        }
        abort();
    }
}

struct bored_side
{
    struct bored_camera camera;
    struct camera_command result;
    uint32_t seed;
};

static void set_host_defaults(void)
{
    int slot;
    for (slot = 0; slot < 4; ++slot)
    {
        test_aiming_unit[slot] = -1;
        test_camera_position[slot].x = 1.0f + (real)slot;
        test_camera_position[slot].y = 2.0f;
        test_camera_position[slot].z = 3.0f;
        test_facing_angles[slot].yaw = 0.25f + (real)slot * 0.125f;
        test_facing_angles[slot].pitch = 0.1f;
        test_camera_is_null[slot] = 0;
    }
    test_unit_camera_position.x = -3.0f;
    test_unit_camera_position.y = 4.0f;
    test_unit_camera_position.z = 5.0f;
    test_unit_camera.unit_camera_tracks.count = 0;
    test_unit_camera.unit_camera_tracks.address = 0;
    test_unit_camera.unit_camera_tracks.definition = 0;
    test_tracks_count = 0;
}

static void reset_side(
    struct bored_side *side, uint32_t seed, uint8_t pattern)
{
    memset(&side->camera, pattern, sizeof(side->camera));
    memset(&side->result, pattern, sizeof(side->result));
    side->seed = seed;
}

static void assert_predicates(void)
{
    assert(ref_is_bored() == is_bored());
    assert(ref_is_still_bored() == is_still_bored());
}

static void run_new_case(
    struct bored_side *reference, struct bored_side *actual, uint32_t now,
    const char *label)
{
    test_now = now;
    ref_bored_camera_new(&reference->camera);
    test_now = now;
    bored_camera_new(&actual->camera);
    assert_same_bytes(&reference->camera, &actual->camera,
                      sizeof(reference->camera), label);
    assert_predicates();
}

static void run_update_case(
    struct bored_side *reference, struct bored_side *actual,
    struct camera_action const *action, uint32_t now, const char *label)
{
    int ref_asserts;
    int ref_exits;
    int32_t ref_exit_code;
    const char *ref_assert_file;
    int32_t ref_assert_line;
    boolean ref_assert_fatal;

    test_now = now;
    test_local_seed = reference->seed;
    reset_assert_state();
    ref_bored_camera_update(&reference->camera, action, &reference->result);
    reference->seed = test_local_seed;
    ref_asserts = test_assert_count;
    ref_exits = test_exit_count;
    ref_exit_code = test_exit_code;
    ref_assert_file = test_assert_file;
    ref_assert_line = test_assert_line;
    ref_assert_fatal = test_assert_fatal;

    test_now = now;
    test_local_seed = actual->seed;
    reset_assert_state();
    bored_camera_update(&actual->camera, action, &actual->result);
    actual->seed = test_local_seed;

    assert_same_bytes(&reference->camera, &actual->camera,
                      sizeof(reference->camera), label);
    assert_same_bytes(&reference->result, &actual->result,
                      sizeof(reference->result), label);
    assert(reference->seed == actual->seed);
    assert(ref_asserts == test_assert_count);
    assert(ref_exits == test_exit_count);
    assert(ref_exit_code == test_exit_code);
    assert(ref_assert_line == test_assert_line);
    assert(ref_assert_fatal == test_assert_fatal);
    if (ref_assert_file != NULL || test_assert_file != NULL)
    {
        assert(ref_assert_file != NULL && test_assert_file != NULL);
        assert(strcmp(ref_assert_file, test_assert_file) == 0);
    }
    assert_predicates();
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

static float random_float(uint32_t *state, float scale)
{
    int32_t value = (int32_t)(next_random(state) % 20001) - 10000;
    return (float)value / 64.0f * scale;
}

static float random_angle(uint32_t *state)
{
    int32_t value = (int32_t)(next_random(state) % 62833) - 31416;
    return (float)value / 10000.0f;
}

static uint32_t random_bits(uint32_t *state, const uint32_t *specials,
                            size_t special_count)
{
    if ((next_random(state) & 7u) == 0u)
    {
        return specials[next_random(state) % special_count];
    }
    return next_random(state);
}

static void test_known_sequence(void)
{
    struct bored_side reference;
    struct bored_side actual;
    struct camera_action action;
    const uint32_t specials[] = {
        0u, 1u, UINT32_C(0xffffffff), UINT32_C(0x80000000),
        1000u, 1100u, 20000u, 40000u, 70000u,
    };

    set_host_defaults();
    reset_side(&reference, UINT32_C(0x12345678), 0xa5);
    reset_side(&actual, UINT32_C(0x12345678), 0xa5);
    action.local_player_index = 2;
    run_new_case(&reference, &actual, 1000u, "known new");
    assert(reference.camera.last_update_milliseconds == 1000u);
    assert(reference.camera.timer_milliseconds == 0);
    assert(reference.camera.boredom_count == 0);

    set_host_defaults();
    run_update_case(&reference, &actual, &action, 900u, "known idle earlier");
    assert(reference.camera.timer_milliseconds == 100);
    assert(reference.camera.boredom_count == 0);

    test_aiming_unit[2] = -1;
    run_update_case(&reference, &actual, &action, 1100u,
                    "known idle aiming none");
    assert(reference.camera.timer_milliseconds == -100);
    assert(reference.camera.boredom_count == 0);
    assert(reference.result.position.x == 3.0f);
    assert(reference.result.flags == -1515870811); /* 0xa5a5a5a5 */

    test_aiming_unit[2] = 5;
    test_camera_position[2].x = 7.5f;
    test_camera_position[2].y = -8.25f;
    test_camera_position[2].z = 9.125f;
    test_facing_angles[2].yaw = -0.75f;
    test_facing_angles[2].pitch = 0.35f;
    test_unit_camera.unit_camera_tracks.count = 2;
    run_update_case(&reference, &actual, &action, 1100u, "known first shot");
    assert(reference.camera.boredom_count == 1);
    assert(reference.camera.timer_milliseconds == 10000);
    assert(reference.result.flags == 1);
    assert(reference.result.timer == 10000.0f);
    assert(reference.seed != UINT32_C(0x12345678));

    run_update_case(&reference, &actual, &action, 1100u, "known cooldown");
    assert(reference.camera.boredom_count == 1);
    assert(reference.camera.timer_milliseconds == 10000);

    test_aiming_unit[2] = 6;
    run_update_case(&reference, &actual, &action, 20000u, "known second shot");
    assert(reference.camera.boredom_count == 2);
    assert(reference.camera.timer_milliseconds == 20000);
    assert(reference.result.timer == 20000.0f);

    run_update_case(&reference, &actual, &action, 40000u, "known third shot");
    assert(reference.camera.boredom_count == 3);
    assert(reference.camera.timer_milliseconds == 30000);
    assert(reference.result.timer == 30000.0f);

    run_update_case(&reference, &actual, &action, 70000u, "known fourth shot");
    assert(reference.camera.boredom_count == 4);
    assert(reference.camera.timer_milliseconds == 30000);
    assert(reference.result.timer == 30000.0f);

    test_aiming_unit[2] = -1;
    test_camera_is_null[2] = 1;
    run_update_case(&reference, &actual, &action, 100000u,
                    "known null camera aiming none");
    assert(reference.camera.boredom_count == 4);
    assert(reference.camera.timer_milliseconds == 30000);

    (void)specials;
}

static void test_random_differential(void)
{
    struct bored_side reference;
    struct bored_side actual;
    struct camera_action action;
    uint32_t generator = UINT32_C(0x5eedc0de);
    const uint32_t special_times[] = {
        0u, 1u, 2u, 900u, 1000u, 1100u, 3600u, 9999u, 10000u, 20000u,
        30000u, 40000u, 70000u, UINT32_C(0x7fffffff),
        UINT32_C(0x80000000), UINT32_C(0xfffffffe), UINT32_C(0xffffffff),
    };
    const uint32_t special_seeds[] = {
        0u, 1u, 2u, 123u, UINT32_C(0x12345678), UINT32_C(0x7fffffff),
        UINT32_C(0x80000000), UINT32_C(0xfffffffe), UINT32_C(0xffffffff),
    };
    const int32_t special_aiming[] = {
        -1, -1, -2, 0, 1, 5, 100, 32767, -32768,
    };
    uint32_t iteration;

    for (iteration = 0; iteration < 4096u; ++iteration)
    {
        int slot;
        int update_count;
        int update_index;

        set_host_defaults();
        for (slot = 0; slot < 4; ++slot)
        {
            test_aiming_unit[slot] =
                special_aiming[next_random(&generator) %
                               (sizeof(special_aiming) / sizeof(special_aiming[0]))];
            test_camera_position[slot].x =
                random_float(&generator, 8.0f);
            test_camera_position[slot].y =
                random_float(&generator, 8.0f);
            test_camera_position[slot].z =
                random_float(&generator, 8.0f);
            if ((next_random(&generator) & 63u) == 0u)
                test_camera_position[slot].x = 5001.0f;
            if ((next_random(&generator) & 63u) == 1u)
                test_camera_position[slot].y = -5001.0f;
            test_facing_angles[slot].yaw = random_angle(&generator);
            test_facing_angles[slot].pitch = random_angle(&generator);
            test_camera_is_null[slot] =
                test_aiming_unit[slot] == -1 &&
                (next_random(&generator) & 3u) == 0u;
        }
        test_unit_camera_position.x = random_float(&generator, 20.0f);
        test_unit_camera_position.y = random_float(&generator, 20.0f);
        test_unit_camera_position.z = random_float(&generator, 20.0f);
        test_tracks_count = (next_random(&generator) & 1u) ? 2 : 0;
        test_unit_camera.unit_camera_tracks.count = test_tracks_count;

        action.local_player_index =
            (short)(next_random(&generator) & 0xffffu);

        reset_side(&reference, 0u, 0xa5);
        reset_side(&actual, 0u, 0xa5);
        reference.camera.last_update_milliseconds =
            random_bits(&generator, special_times,
                        sizeof(special_times) / sizeof(special_times[0]));
        reference.camera.timer_milliseconds =
            (int32_t)random_bits(&generator, special_times,
                                 sizeof(special_times) / sizeof(special_times[0]));
        reference.camera.boredom_count =
            (int32_t)(next_random(&generator) % 7u) - 1;
        if ((next_random(&generator) & 15u) == 0u)
            reference.camera.timer_milliseconds =
                (int32_t)next_random(&generator);
        if ((next_random(&generator) & 31u) == 0u)
            reference.camera.last_update_milliseconds =
                (uint32_t)next_random(&generator);
        actual.camera = reference.camera;
        reference.seed = random_bits(&generator, special_seeds,
                                     sizeof(special_seeds) / sizeof(special_seeds[0]));
        actual.seed = reference.seed;
        {
            size_t index;
            uint32_t *result_words = (uint32_t *)&reference.result;
            size_t result_word_count =
                sizeof(reference.result) / sizeof(uint32_t);
            for (index = 0; index < result_word_count; ++index)
            {
                result_words[index] = next_random(&generator);
            }
            actual.result = reference.result;
        }
        assert_predicates();

        update_count = 1 + (int)(next_random(&generator) % 5u);
        for (update_index = 0; update_index < update_count; ++update_index)
        {
            uint32_t now =
                random_bits(&generator, special_times,
                            sizeof(special_times) / sizeof(special_times[0]));
            if ((next_random(&generator) & 3u) != 0u && update_index > 0)
            {
                int32_t delta =
                    (int32_t)(next_random(&generator) % 50000u) - 10000;
                now = (uint32_t)((int64_t)test_now + delta);
            }
            run_update_case(&reference, &actual, &action, now,
                            "random differential");
        }
    }
}

static void test_predicate_and_export_edges(void)
{
    assert(ref_is_bored() == FALSE);
    assert(ref_is_still_bored() == FALSE);
    assert(is_bored() == 0);
    assert(is_still_bored() == 0);
    chupa_blood_halo_is_bored();
    chupa_blood_halo_is_still_bored();
    assert(chupa_blood_halo_is_bored() == 0);
    assert(chupa_blood_halo_is_still_bored() == 0);

    /* Empty-slice calls leave state untouched and report no command error. */
    {
        struct chupa_halo_bored_camera camera;
        struct chupa_halo_bored_camera before;
        struct chupa_halo_bored_camera_action action;
        struct chupa_halo_bored_camera_input input;
        struct chupa_halo_camera_random rng;
        struct chupa_halo_camera_command result;
        memset(&camera, 0xa5, sizeof camera);
        before = camera;
        memset(&action, 0, sizeof action);
        memset(&input, 0, sizeof input);
        memset(&rng, 0xa5, sizeof rng);
        memset(&result, 0xa5, sizeof result);
        chupa_blood_halo_bored_camera_new(NULL, 0, 42u);
        assert(memcmp(&camera, &before, sizeof camera) == 0);
        assert(chupa_blood_halo_bored_camera_update_checked(
            &camera, 0, &action, 1, &input, 1, &rng, 1, &result, 1));
        assert(memcmp(&camera, &before, sizeof camera) == 0);
        chupa_blood_halo_bored_camera_update(
            &camera, 1, &action, 0, &input, 1, &rng, 1, &result, 1);
        assert(memcmp(&camera, &before, sizeof camera) == 0);
    }
}

int main(void)
{
    zero_vector.i = 0.0f;
    zero_vector.j = 0.0f;
    zero_vector.k = 0.0f;
    memset(&zero_color, 0, sizeof zero_color);
    memset(&test_unit_camera, 0, sizeof test_unit_camera);
    memset(&test_unit_camera_position, 0, sizeof test_unit_camera_position);
    reset_assert_state();
    test_predicate_and_export_edges();
    test_known_sequence();
    test_random_differential();
    puts("bored_camera differential ok");
    return 0;
}
