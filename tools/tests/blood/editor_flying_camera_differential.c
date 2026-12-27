#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif

#include "cseries/cseries.h"
#include "camera/editor_flying_camera.h"
#include "camera/flying_camera.h"
#include "camera/static_camera.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/players.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "render/render.h"
#include "objects/objects.h"
#include "../../../games/halo_blood/camera/editor_flying_camera_abi.h"
#undef vsnprintf /* Use libc, not the port's formatting shim. */
#undef fprintf

/* cseries.h replaces assert and the C memory/string calls with the game's
 * release-checked versions; the harness compares the reference and adapter
 * directly, so restore aborting assertions and the host C library. */
#undef assert
#define assert(expr) do { if (!(expr)) { \
    fprintf(stderr, "assert failed %s:%d: %s\n", __FILE__, __LINE__, #expr); \
    abort(); } } while (0)
#undef memcmp
#undef memmove
#undef memset
#undef strcat
#undef strcmp
#undef strncat
#undef strncmp
#undef strncpy
#undef strtok
#undef strlen
#undef strcpy
#undef memcpy
#undef match_malloc
#undef match_free
#undef match_realloc
#undef malloc
#undef free
#undef realloc
#include <string.h>

void ref_editor_camera_new(struct flying_camera *camera,
                           short local_player_index);
void ref_editor_camera_update(
    struct flying_camera *camera,
    struct flying_camera_action const *controls,
    struct camera_command *result);
void ref_editor_camera_get_focus(real_point3d *position,
                                 real_euler_angles2d *angles);
void ref_editor_camera_set_focus(real_point3d const *position,
                                 real_euler_angles2d const *angles);
void ref_editor_camera_set_position(real_point3d const *point,
                                    real_euler_angles2d const *angles);
void ref_editor_camera_move_to_point(real_point3d const *point);
void ref_editor_camera_set_position_and_roll(
    real_point3d const *point, real_euler_angles3d const *angles);
void ref_editor_camera_set_unit_focus(int32_t unit_index);
void ref_editor_camera_bump_speed(void);
boolean ref_editor_camera_use_roll(boolean new_use_roll);
void ref_editor_camera_set_mode(short mode);
int32_t ref_editor_camera_get_speed(void);
int32_t ref_editor_camera_get_unit_focus(void);
short ref_editor_camera_get_mode(void);
boolean ref_editor_camera_get_scripted(void);
void ref_editor_camera_set_scripted(boolean scripted);
real ref_editor_camera_get_field_of_view(void);

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;
static const real_argb_color test_white_color = { { 1.0f, 1.0f, 1.0f, 1.0f } };
const real_argb_color *global_real_argb_white = &test_white_color;

char temporary[256];

/* Host-side fixtures shared by the reference and adapter stubs. */
static struct render_globals render;
static struct scenario test_scenario;
static struct player_starting_location test_starting_location;
static struct object_datum test_object;
static real_vector3d test_velocity;
static int32_t test_player_unit_index = NONE;
static real_point3d test_camera_info_position;
static boolean test_object_try_present = FALSE;

struct host_trace
{
    int global_scenario_calls;
    int tag_block_calls;
    int32_t tag_block_index;
    int32_t tag_block_element_size;
    int object_get_calls;
    int32_t object_get_index;
    int try_get_calls;
    int32_t try_get_index;
    int velocity_calls;
    int32_t velocity_object_index;
    int unit_info_calls;
    short unit_info_local_player;
    int inhibit_calls;
    short inhibit_local_player;
    int scripted_update_calls;
    int scripted_update_null_camera;
    int scripted_update_null_controls;
    int scripted_update_null_result;
    int scripted_set_calls;
    real_point3d scripted_position;
    real_vector3d scripted_forward;
    real_vector3d scripted_up;
    real scripted_fov;
    word scripted_transition;
    int32_t scripted_relative_index;
    int terminal_calls;
    int terminal_white;
    char terminal_message[256];
    int console_calls;
    int console_clear;
    char console_message[256];
    int display_assert_calls;
    char assert_information[256];
    char assert_file[256];
    int32_t assert_line;
    int assert_fatal;
    int system_exit_calls;
    int32_t system_exit_code;
};

static struct host_trace trace;

static void reset_trace(void)
{
    memset(&trace, 0, sizeof trace);
    trace.object_get_index = -999;
    trace.try_get_index = -999;
    trace.velocity_object_index = -999;
    trace.unit_info_local_player = (short)-999;
    trace.inhibit_local_player = (short)-999;
    trace.scripted_relative_index = -999;
    trace.assert_line = -999;
    trace.system_exit_code = -999;
}

static void copy_text(char *destination, size_t capacity, char const *source)
{
    size_t length;

    if (source == NULL)
        source = "";
    length = strlen(source);
    if (length >= capacity)
        length = capacity - 1;
    memcpy(destination, source, length);
    destination[length] = 0;
}

static void format_text(char *destination, size_t capacity,
                        char const *format, va_list args)
{
    vsnprintf(destination, capacity, format, args);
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

double halo_acos(double value)
{
    return (acos)(value);
}

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream;
    (void)format;
    return 0;
}

char *csprintf(char *buffer, char *format, ...)
{
    va_list args;

    if (buffer == NULL)
        return buffer;
    va_start(args, format);
    format_text(buffer, 256, format, args);
    va_end(args);
    return buffer;
}

void *csmemset(void *buffer, int32_t c, uint32_t size)
{
    return memset(buffer, c, (size_t)size);
}

void display_assert(char *information, char *file, int32_t line,
                    boolean fatal)
{
    trace.display_assert_calls++;
    copy_text(trace.assert_information, sizeof trace.assert_information,
        information);
    copy_text(trace.assert_file, sizeof trace.assert_file, file);
    trace.assert_line = line;
    trace.assert_fatal = fatal ? 1 : 0;
}

void system_exit(int32_t code)
{
    trace.system_exit_calls++;
    trace.system_exit_code = code;
}

void console_printf(boolean clear, const char *format, ...)
{
    va_list args;

    trace.console_calls++;
    trace.console_clear = clear ? 1 : 0;
    va_start(args, format);
    format_text(trace.console_message, sizeof trace.console_message,
        format, args);
    va_end(args);
}

void terminal_printf(real_argb_color const *color, char const *format, ...)
{
    va_list args;

    trace.terminal_calls++;
    trace.terminal_white = color == global_real_argb_white ? 1 : 0;
    va_start(args, format);
    format_text(trace.terminal_message, sizeof trace.terminal_message,
        format, args);
    va_end(args);
}

struct scenario *global_scenario_get(void)
{
    trace.global_scenario_calls++;
    return &test_scenario;
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    trace.tag_block_calls++;
    trace.tag_block_index = index;
    trace.tag_block_element_size = element_size;
    (void)block;
    return (byte *)&test_starting_location +
        (size_t)index * (size_t)element_size;
}

void *object_get_and_verify_type(int32_t object_index,
                                 uint32_t valid_type_flags)
{
    (void)valid_type_flags;
    trace.object_get_calls++;
    trace.object_get_index = object_index;
    return &test_object;
}

void *object_try_and_get_and_verify_type(int32_t object_index,
                                         uint32_t valid_type_flags)
{
    (void)valid_type_flags;
    trace.try_get_calls++;
    trace.try_get_index = object_index;
    return test_object_try_present ? &test_object : NULL;
}

void object_get_velocities(int32_t object_index,
                           real_vector3d *translational_velocity,
                           real_vector3d *angular_velocity)
{
    trace.velocity_calls++;
    trace.velocity_object_index = object_index;
    if (translational_velocity != NULL)
        *translational_velocity = test_velocity;
    if (angular_velocity != NULL)
    {
        angular_velocity->i = 0.0f;
        angular_velocity->j = 0.0f;
        angular_velocity->k = 0.0f;
    }
}

void player_control_get_unit_camera_info(
    short local_player_index,
    struct player_control_unit_camera_info *camera_info)
{
    trace.unit_info_calls++;
    trace.unit_info_local_player = local_player_index;
    camera_info->unit_index = test_player_unit_index;
    camera_info->seat_index = (short)-1;
    camera_info->pad6 = 0;
    camera_info->camera = NULL;
    camera_info->position = test_camera_info_position;
}

void director_inhibit_input(short local_player_index)
{
    trace.inhibit_calls++;
    trace.inhibit_local_player = local_player_index;
}

void scripted_camera_update(struct dead_camera *camera,
                            struct camera_control const *controls,
                            struct scripted_camera_command *result)
{
    trace.scripted_update_calls++;
    trace.scripted_update_null_camera = camera == NULL ? 1 : 0;
    trace.scripted_update_null_controls = controls == NULL ? 1 : 0;
    trace.scripted_update_null_result = result == NULL ? 1 : 0;
}

void scripted_camera_set_camera_point_relative(
    real_point3d const *position,
    real_vector3d const *forward,
    real_vector3d const *up,
    real field_of_view,
    word transition_time,
    int32_t relative_object_index)
{
    trace.scripted_set_calls++;
    if (position != NULL)
        trace.scripted_position = *position;
    if (forward != NULL)
        trace.scripted_forward = *forward;
    if (up != NULL)
        trace.scripted_up = *up;
    trace.scripted_fov = field_of_view;
    trace.scripted_transition = transition_time;
    trace.scripted_relative_index = relative_object_index;
}

/* Math implementations mirroring the inline/external Halo C helpers. */
real_vector3d *vector3d_from_euler_angles2d(
    real_vector3d *vector,
    real_euler_angles2d const *angles)
{
    real cosine_pitch = cosine(angles->pitch);

    vector->i = cosine(angles->yaw) * cosine_pitch;
    vector->j = sine(angles->yaw) * cosine_pitch;
    vector->k = sine(angles->pitch);
    return vector;
}

real_euler_angles2d *euler_angles2d_from_vector3d(
    real_euler_angles2d *angles,
    real_vector3d const *vector)
{
    angles->yaw = arctangent(vector->j, vector->i);
    angles->pitch = arctangent(vector->k,
        square_root(vector->i * vector->i + vector->j * vector->j));
    return angles;
}

void flying_camera_new_from_point_and_vector(
    struct flying_camera *camera,
    real_point3d const *position,
    real_vector3d const *forward)
{
    camera->position.y = 0.0f;
    camera->position.x = 0.0f;
    camera->facing.yaw = 0.0f;
    camera->facing.pitch = 0.0f;
    camera->roll = 0.0f;
    camera->field_of_view = DEGREES_TO_RADIANS(70.f);
    camera->position = *position;
    euler_angles2d_from_vector3d(&camera->facing, forward);
}

void matrix4x3_rotation_from_angles(
    real_matrix4x3 *matrix,
    real yaw,
    real pitch,
    real roll)
{
    real cosine_roll = cosine(roll);
    real sine_roll = sine(roll);
    real cosine_pitch = cosine(pitch);
    real sine_pitch = sine(pitch);
    real cosine_yaw = cosine(yaw);
    real sine_yaw = sine(yaw);
    real sine_pitch_cosine_roll = sine_pitch * cosine_roll;
    real sine_pitch_sine_roll = sine_pitch * sine_roll;

    matrix->scale = 1.0f;
    set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
    matrix->n[0][0] = cosine_yaw * cosine_pitch;
    matrix->n[0][1] = sine_yaw * cosine_roll -
        cosine_yaw * sine_pitch_sine_roll;
    matrix->n[0][2] = cosine_yaw * sine_pitch_cosine_roll +
        sine_yaw * sine_roll;
    matrix->n[1][0] = -(sine_yaw * cosine_pitch);
    matrix->n[1][1] = sine_yaw * sine_pitch_sine_roll +
        cosine_yaw * cosine_roll;
    matrix->n[1][2] = cosine_yaw * sine_roll -
        sine_yaw * sine_pitch_cosine_roll;
    matrix->n[2][0] = -sine_pitch;
    matrix->n[2][1] = -(cosine_pitch * sine_roll);
    matrix->n[2][2] = cosine_pitch * cosine_roll;
}

real_vector3d *rotate_vector_about_axis(
    real_vector3d *v,
    real_vector3d const *n,
    real sine,
    real cosine)
{
    real one_minus_cosine_times_v_dot_n = dot_product3d(n, v) * (1.0f - cosine);
    real v_cross_n_i = n->k * v->j - v->k * n->j;
    real v_cross_n_j = n->i * v->k - v->i * n->k;
    real v_cross_n_k = n->j * v->i - v->j * n->i;

    v->i = cosine * v->i + one_minus_cosine_times_v_dot_n * n->i -
        sine * v_cross_n_i;
    v->j = cosine * v->j + one_minus_cosine_times_v_dot_n * n->j -
        sine * v_cross_n_j;
    v->k = cosine * v->k + one_minus_cosine_times_v_dot_n * n->k -
        sine * v_cross_n_k;
    return v;
}

real angle_between_vectors3d(
    real_vector3d const *a,
    real_vector3d const *b)
{
    real angle = 0.0f;
    real aa_bb = (a->i * a->i + a->j * a->j + a->k * a->k) *
        (b->i * b->i + b->j * b->j + b->k * b->k);

    if (aa_bb != 0.0f)
    {
        real ab = dot_product3d(a, b);
        real c = PIN((ab / aa_bb * ab) + (ab / aa_bb * ab) - 1.0f,
            -1.0f, 1.0f);

        angle = arccosine(c) * 0.5f;
        if (ab < 0.0f)
            angle = _pi - angle;
    }
    return angle;
}

void observer_up_from_forward(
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

/* Comparison helpers. */
static void assert_same_camera(const char *name,
                               struct flying_camera const *expected,
                               struct flying_camera const *actual)
{
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "camera mismatch: %s\n", name);
        abort();
    }
}

static void assert_same_command(const char *name,
                                struct camera_command const *expected,
                                struct camera_command const *actual)
{
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "command mismatch: %s\n", name);
        abort();
    }
}

static void assert_same_trace(const char *name,
                              struct host_trace const *expected,
                              struct host_trace const *actual)
{
    if (memcmp(expected, actual, sizeof *expected) != 0)
    {
        fprintf(stderr, "host trace mismatch: %s\n", name);
        fprintf(stderr, "  scenario calls %d/%d object get %d/%d try %d/%d "
            "velocity %d/%d info %d/%d inhibit %d/%d scripted set %d/%d "
            "assert %d/%d exit %d/%d\n",
            expected->global_scenario_calls, actual->global_scenario_calls,
            expected->object_get_calls, actual->object_get_calls,
            expected->try_get_calls, actual->try_get_calls,
            expected->velocity_calls, actual->velocity_calls,
            expected->unit_info_calls, actual->unit_info_calls,
            expected->inhibit_calls, actual->inhibit_calls,
            expected->scripted_set_calls, actual->scripted_set_calls,
            expected->display_assert_calls, actual->display_assert_calls,
            expected->system_exit_calls, actual->system_exit_calls);
        fprintf(stderr, "  console '%s' / '%s'\n",
            expected->console_message, actual->console_message);
        fprintf(stderr, "  terminal '%s' / '%s'\n",
            expected->terminal_message, actual->terminal_message);
        fprintf(stderr, "  assert '%s' / '%s'\n",
            expected->assert_information, actual->assert_information);
        abort();
    }
}

struct flying_pair
{
    struct flying_camera reference;
    struct flying_camera adapter;
};

static struct flying_pair subject;
static struct host_trace expected_trace;
static struct host_trace observed_trace;

#define REF_CALL(...) do { reset_trace(); __VA_ARGS__; expected_trace = trace; } while (0)
#define ADP_CALL(...) do { reset_trace(); __VA_ARGS__; observed_trace = trace; } while (0)
#define CHECK_TRACE(name) assert_same_trace(name, &expected_trace, &observed_trace)

static void assert_shared_getters(const char *name)
{
    int32_t ref_speed = ref_editor_camera_get_speed();
    int32_t adp_speed = editor_camera_get_speed();
    int32_t ref_focus = ref_editor_camera_get_unit_focus();
    int32_t adp_focus = editor_camera_get_unit_focus();
    short ref_mode = ref_editor_camera_get_mode();
    short adp_mode = editor_camera_get_mode();
    boolean ref_scripted = ref_editor_camera_get_scripted();
    boolean adp_scripted = editor_camera_get_scripted();
    real ref_fov = ref_editor_camera_get_field_of_view();
    real adp_fov = editor_camera_get_field_of_view();
    real_point3d ref_position;
    real_point3d adp_position;
    real_euler_angles2d ref_angles;
    real_euler_angles2d adp_angles;

    if (ref_speed != adp_speed || ref_focus != adp_focus ||
        ref_mode != adp_mode || ref_scripted != adp_scripted ||
        memcmp(&ref_fov, &adp_fov, sizeof ref_fov) != 0)
    {
        fprintf(stderr, "getter mismatch: %s\n", name);
        abort();
    }
    ref_editor_camera_get_focus(&ref_position, &ref_angles);
    editor_camera_get_focus(&adp_position, &adp_angles);
    if (memcmp(&ref_position, &adp_position, sizeof ref_position) != 0 ||
        memcmp(&ref_angles, &adp_angles, sizeof ref_angles) != 0)
    {
        fprintf(stderr, "focus mismatch: %s\n", name);
        abort();
    }
}

static void assert_subject(const char *name)
{
    assert_same_camera(name, &subject.reference, &subject.adapter);
    assert_shared_getters(name);
}

static void reset_host(void)
{
    reset_trace();
    memset(&test_scenario, 0, sizeof test_scenario);
    memset(&test_starting_location, 0, sizeof test_starting_location);
    memset(&test_object, 0, sizeof test_object);
    memset(&test_velocity, 0, sizeof test_velocity);
    memset(&test_camera_info_position, 0, sizeof test_camera_info_position);
    test_player_unit_index = NONE;
    test_object_try_present = FALSE;
    render.camera.position.x = 0.0f;
    render.camera.position.y = 0.0f;
    render.camera.position.z = 0.0f;
    render.camera.forward.i = 1.0f;
    render.camera.forward.j = 0.0f;
    render.camera.forward.k = 0.0f;
    render.camera.up.i = 0.0f;
    render.camera.up.j = 0.0f;
    render.camera.up.k = 1.0f;
}

static void set_point(real_point3d *point, real x, real y, real z)
{
    point->x = x;
    point->y = y;
    point->z = z;
}

static void set_vector(real_vector3d *vector, real i, real j, real k)
{
    vector->i = i;
    vector->j = j;
    vector->k = k;
}

static struct camera_command make_command(real x, real y, real z)
{
    struct camera_command command;

    memset(&command, 0, sizeof command);
    command.flags = 1;
    set_point(&command.position, x, y, z);
    set_vector(&command.offset, 0.0f, 0.0f, 0.0f);
    command.depth = 0.0f;
    command.field_of_view = 1.0f;
    set_vector(&command.forward, 1.0f, 0.0f, 0.0f);
    set_vector(&command.up, 0.0f, 1.0f, 0.0f);
    set_vector(&command.velocity, 0.0f, 0.0f, 0.0f);
    command.timer = 1.0f;
    return command;
}

static struct flying_camera_action make_action(void)
{
    struct flying_camera_action action;

    memset(&action, 0, sizeof action);
    action.local_player_index = 0;
    action.active = 0;
    action.facing_delta.yaw = 0.0f;
    action.facing_delta.pitch = 0.0f;
    action.facing_delta.roll = 0.0f;
    set_vector(&action.translation, 0.0f, 0.0f, 0.0f);
    action.wheel_delta = 0.0f;
    return action;
}

static void pair_new(short local_player_index)
{
    memset(&subject, 0xA5, sizeof subject);
    REF_CALL(ref_editor_camera_new(&subject.reference, local_player_index));
    ADP_CALL(editor_camera_new(&subject.adapter, local_player_index));
    CHECK_TRACE("new pair");
    assert_subject("new pair");
}

/* Scenario: new uses the first scenario starting location. */
static void scenario_new_starting(void)
{
    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.5f;
    render.camera.position.x = 4.0f;
    render.camera.position.y = 5.0f;
    render.camera.position.z = 6.0f;
    set_vector(&render.camera.forward, 0.0f, 1.0f, 0.0f);

    pair_new(0);
    assert(expected_trace.global_scenario_calls == 3);
    assert(expected_trace.tag_block_calls == 1);
    assert(expected_trace.tag_block_index == 0);
    assert(expected_trace.tag_block_element_size == 0x34);
    assert(subject.reference.position.x == 10.0f &&
        subject.reference.position.y == 20.0f &&
        subject.reference.position.z == 30.0f);
    assert(subject.reference.facing.yaw == 0.5f);
    assert(subject.reference.field_of_view ==
        DEGREES_TO_RADIANS(70.f));
    assert(ref_editor_camera_get_speed() == 1);
    assert(ref_editor_camera_get_unit_focus() == NONE);
    assert(ref_editor_camera_get_mode() == 0);
    assert(ref_editor_camera_get_scripted() == FALSE);
    assert(ref_editor_camera_get_field_of_view() ==
        DEGREES_TO_RADIANS(70.f));
}

/* Scenario: new without players, with null address, and repeated new. */
static void scenario_new_empty_and_repeat(void)
{
    reset_host();
    pair_new(0);
    assert(expected_trace.global_scenario_calls == 1);
    assert(subject.reference.position.x == 0.0f &&
        subject.reference.position.y == 0.0f &&
        subject.reference.position.z == 0.0f);

    /* players.count set but address NULL short-circuits the block read. */
    test_scenario.players.count = 1;
    test_scenario.players.address = 0u;
    test_scenario.players.address = 0u;
    set_point(&test_starting_location.position, 7.0f, 8.0f, 9.0f);
    test_starting_location.facing = 1.0f;
    render.camera.position.x = 3.0f;
    render.camera.position.y = 2.0f;
    render.camera.position.z = 1.0f;
    set_vector(&render.camera.forward, 0.0f, 0.0f, 1.0f);
    REF_CALL(ref_editor_camera_new(&subject.reference, 0));
    ADP_CALL(editor_camera_new(&subject.adapter, 0));
    CHECK_TRACE("new initialized repeat");
    assert(expected_trace.global_scenario_calls == 0);
    assert_subject("new initialized repeat");
    real_point3d position;
    real_euler_angles2d angles;
    ref_editor_camera_get_focus(&position, &angles);
    assert(position.x == 0.0f && position.y == 0.0f && position.z == 0.0f);
    assert(angles.yaw == 0.0f && angles.pitch == 0.0f);
}

/* Scenario: new with a non-zero local player leaves the editor pointer null. */
static void scenario_new_unattached(void)
{
    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.25f;
    pair_new(1);
    assert(subject.reference.position.x == 10.0f);

    real_point3d point;
    real_euler_angles2d angles;
    set_point(&point, 4.0f, 5.0f, 6.0f);
    angles.yaw = 0.75f;
    angles.pitch = -0.25f;
    struct flying_camera unchanged = subject.reference;
    REF_CALL(ref_editor_camera_set_position(&point, &angles));
    ADP_CALL(editor_camera_set_position(&point, &angles));
    CHECK_TRACE("set position unattached");
    assert_subject("set position unattached");
    assert(memcmp(&unchanged, &subject.reference,
        sizeof unchanged) == 0);
    ref_editor_camera_get_focus(&point, &angles);
    assert(point.x == 4.0f && point.y == 5.0f && point.z == 6.0f);
    assert(angles.yaw == 0.75f && angles.pitch == -0.25f);
}

/* Scenario: public operations on a never-attached camera pointer. */
static void scenario_unattached_operations(void)
{
    real_point3d point;
    real_euler_angles2d angles;
    real_euler_angles3d angles3;
    boolean previous;

    reset_host();
    set_point(&point, 1.0f, 2.0f, 3.0f);
    angles.yaw = 0.5f;
    angles.pitch = -0.25f;
    REF_CALL(ref_editor_camera_set_focus(&point, &angles));
    ADP_CALL(editor_camera_set_focus(&point, &angles));
    CHECK_TRACE("unattached set focus");
    assert_shared_getters("unattached set focus");

    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("unattached set unit focus");
    assert(expected_trace.object_get_calls == 0);
    assert_shared_getters("unattached set unit focus");

    REF_CALL(ref_editor_camera_set_position(&point, &angles));
    ADP_CALL(editor_camera_set_position(&point, &angles));
    CHECK_TRACE("unattached set position");
    assert_shared_getters("unattached set position");

    set_point(&point, -4.0f, -5.0f, -6.0f);
    angles3.yaw = 0.75f;
    angles3.pitch = 0.25f;
    angles3.roll = 1.25f;
    REF_CALL(ref_editor_camera_set_position_and_roll(&point, &angles3));
    ADP_CALL(editor_camera_set_position_and_roll(&point, &angles3));
    CHECK_TRACE("unattached set position and roll");
    assert_shared_getters("unattached set position and roll");
    ref_editor_camera_get_focus(&point, &angles);
    assert(point.x == -4.0f && angles.yaw == 0.75f && angles.pitch == 0.25f);

    boolean ref_prev = ref_editor_camera_use_roll(TRUE);
    boolean adp_prev = editor_camera_use_roll(TRUE);
    assert(ref_prev == adp_prev);
    assert_shared_getters("unattached use roll");
    ref_prev = ref_editor_camera_use_roll(FALSE);
    adp_prev = editor_camera_use_roll(FALSE);
    assert(ref_prev == adp_prev);
    assert_shared_getters("unattached use roll off");

    REF_CALL(ref_editor_camera_bump_speed());
    ADP_CALL(editor_camera_bump_speed());
    CHECK_TRACE("unattached bump speed");
    assert(expected_trace.terminal_calls == 1);
    assert(strcmp(expected_trace.terminal_message, "speed is now x5.000000") == 0);
    assert_shared_getters("unattached bump speed");

    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("unattached set mode orbiting");
    assert(strcmp(expected_trace.console_message, "orbiting camera") == 0);
    assert_shared_getters("unattached set mode orbiting");
    assert(ref_editor_camera_get_field_of_view() ==
        DEGREES_TO_RADIANS(70.f));

    REF_CALL(ref_editor_camera_get_field_of_view());
    ADP_CALL(editor_camera_get_field_of_view());
    CHECK_TRACE("unattached get fov");

    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("unattached same mode");
    assert_shared_getters("unattached same mode");

    REF_CALL(ref_editor_camera_set_mode(0));
    ADP_CALL(editor_camera_set_mode(0));
    CHECK_TRACE("unattached set mode flying");
    assert(strcmp(expected_trace.console_message, "flying camera") == 0);
    assert_shared_getters("unattached set mode flying");

    REF_CALL(ref_editor_camera_set_unit_focus(NONE));
    ADP_CALL(editor_camera_set_unit_focus(NONE));
    CHECK_TRACE("unattached clear unit focus");

    /* Scripted entry with no attached camera and flying mode updates focus. */
    render.camera.position.x = 2.0f;
    render.camera.position.y = 3.0f;
    render.camera.position.z = 4.0f;
    set_vector(&render.camera.forward, 0.0f, 1.0f, 0.0f);
    set_vector(&render.camera.up, 0.0f, 0.0f, 1.0f);
    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("unattached set scripted");
    assert(expected_trace.scripted_set_calls == 1);
    assert(expected_trace.scripted_relative_index == NONE);
    assert(expected_trace.scripted_position.x == 2.0f);
    assert(expected_trace.scripted_fov == DEGREES_TO_RADIANS(70.f));
    assert_shared_getters("unattached set scripted");
    assert(ref_editor_camera_get_scripted() == TRUE);
    ref_editor_camera_get_focus(&point, &angles);
    assert(point.x == 2.0f && point.y == 3.0f && point.z == 4.0f);
}

/* Scenario: focus, positioning and roll math. */
static void scenario_positioning(void)
{
    real_point3d point;
    real_euler_angles2d angles;
    real_euler_angles3d angles3;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.25f;
    pair_new(0);

    set_point(&point, 1.5f, -2.5f, 3.25f);
    angles.yaw = -0.75f;
    angles.pitch = 0.5f;
    REF_CALL(ref_editor_camera_set_focus(&point, &angles));
    ADP_CALL(editor_camera_set_focus(&point, &angles));
    CHECK_TRACE("set focus");
    assert_subject("set focus");

    set_point(&point, -4.0f, 5.0f, 6.0f);
    REF_CALL(ref_editor_camera_move_to_point(&point));
    ADP_CALL(editor_camera_move_to_point(&point));
    CHECK_TRACE("move to point");
    assert_subject("move to point");

    /* move_to_point preserves facing and uses the current camera facing. */
    set_point(&subject.reference, 0.0f, 0.0f, 0.0f);
    set_point(&subject.adapter, 0.0f, 0.0f, 0.0f);
    subject.reference.facing.yaw = 1.1f;
    subject.reference.facing.pitch = -0.2f;
    subject.adapter = subject.reference;
    set_point(&point, 7.0f, -8.0f, 9.0f);
    REF_CALL(ref_editor_camera_move_to_point(&point));
    ADP_CALL(editor_camera_move_to_point(&point));
    CHECK_TRACE("move to point rotated");
    assert_subject("move to point rotated");

    set_point(&point, 12.0f, 13.0f, 14.0f);
    angles.yaw = 0.4f;
    angles.pitch = -0.6f;
    REF_CALL(ref_editor_camera_set_position(&point, &angles));
    ADP_CALL(editor_camera_set_position(&point, &angles));
    CHECK_TRACE("set position");
    assert_subject("set position");

    angles3.yaw = 0.75f;
    angles3.pitch = 0.25f;
    angles3.roll = 1.0f;
    REF_CALL(ref_editor_camera_set_position_and_roll(&point, &angles3));
    ADP_CALL(editor_camera_set_position_and_roll(&point, &angles3));
    CHECK_TRACE("set position and roll no unit");
    assert_subject("set position and roll no unit");

    test_object.object.bounding_sphere_center.x = 4.0f;
    test_object.object.bounding_sphere_center.y = 5.0f;
    test_object.object.bounding_sphere_center.z = 6.0f;
    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("set unit focus");
    assert_subject("set unit focus");

    /* With a unit focus, set_position_and_roll updates unit_offset to point. */
    set_point(&point, -1.0f, 2.0f, -3.0f);
    angles3.yaw = -1.2f;
    angles3.pitch = -0.4f;
    angles3.roll = -0.6f;
    REF_CALL(ref_editor_camera_set_position_and_roll(&point, &angles3));
    ADP_CALL(editor_camera_set_position_and_roll(&point, &angles3));
    CHECK_TRACE("set position and roll unit");
    assert_subject("set position and roll unit");

    /* Roll clearing through use_roll. */
    REF_CALL(ref_editor_camera_use_roll(TRUE));
    ADP_CALL(editor_camera_use_roll(TRUE));
    CHECK_TRACE("use roll on");
    assert_subject("use roll on");
    set_point(&point, 2.0f, 3.0f, 4.0f);
    angles3.yaw = 0.6f;
    angles3.pitch = 0.3f;
    angles3.roll = 0.9f;
    REF_CALL(ref_editor_camera_set_position_and_roll(&point, &angles3));
    ADP_CALL(editor_camera_set_position_and_roll(&point, &angles3));
    CHECK_TRACE("set position and roll rolled");
    assert_subject("set position and roll rolled");
    assert(subject.reference.roll != 0.0f);
    REF_CALL(ref_editor_camera_use_roll(FALSE));
    ADP_CALL(editor_camera_use_roll(FALSE));
    CHECK_TRACE("use roll off");
    assert_subject("use roll off");
    assert(subject.reference.roll == 0.0f);
    /* A non-boolean roll flag is stored as passed. */
    REF_CALL(ref_editor_camera_use_roll(2));
    ADP_CALL(editor_camera_use_roll(2));
    CHECK_TRACE("use roll 2");
    assert_subject("use roll 2");
}

/* Scenario: flying update, speed steps, rotation and clamp behavior. */
static void scenario_flying_update(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.5f;
    pair_new(0);

    /* Speed step wrap. */
    for (int step = 0; step < 7; step++)
    {
        int32_t expected_speed;
        REF_CALL(ref_editor_camera_bump_speed());
        expected_speed = ref_editor_camera_get_speed();
        ADP_CALL(editor_camera_bump_speed());
        CHECK_TRACE("bump speed");
        assert(editor_camera_get_speed() == expected_speed);
        assert_shared_getters("bump speed");
    }

    action = make_action();
    action.active = 1;
    action.facing_delta.yaw = 0.35f;
    action.facing_delta.pitch = 0.15f;
    action.facing_delta.roll = 0.25f;
    set_vector(&action.translation, 1.0f, -2.0f, 0.5f);
    preseed = make_command(9.0f, 9.0f, 9.0f);
    preseed.velocity.i = 0.25f;
    preseed.velocity.j = -0.5f;
    preseed.velocity.k = 0.75f;

    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying active update");
    assert_same_command("flying active update", &reference_result,
        &adapter_result);
    assert_subject("flying active update");

    /* Inactive controls still fill the command but leave the camera. */
    action = make_action();
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying inactive update");
    assert_same_command("flying inactive update", &reference_result,
        &adapter_result);
    assert_subject("flying inactive update");

    /* Roll follows use_roll and is cleared when disabled. */
    boolean previous = ref_editor_camera_use_roll(TRUE);
    assert(previous == editor_camera_use_roll(TRUE));
    action = make_action();
    action.active = 1;
    action.facing_delta.roll = 0.75f;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying rolled update");
    assert_same_command("flying rolled update", &reference_result,
        &adapter_result);
    assert_subject("flying rolled update");
    assert(subject.reference.roll != 0.0f);

    previous = ref_editor_camera_use_roll(FALSE);
    assert(previous == editor_camera_use_roll(FALSE));
    assert(subject.reference.roll == 0.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying unrolled update");
    assert_same_command("flying unrolled update", &reference_result,
        &adapter_result);
    assert_subject("flying unrolled update");

    /* Pitch clamps at both limits. */
    subject.reference.facing.pitch = 1.5f;
    subject.adapter = subject.reference;
    action = make_action();
    action.active = 1;
    action.facing_delta.pitch = 10.0f;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying pitch upper clamp");
    assert_same_command("flying pitch upper clamp", &reference_result,
        &adapter_result);
    assert_subject("flying pitch upper clamp");
    assert(subject.reference.facing.pitch == 1.56765485f);

    subject.reference.facing.pitch = -1.5f;
    subject.adapter = subject.reference;
    action.facing_delta.pitch = -10.0f;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying pitch lower clamp");
    assert_same_command("flying pitch lower clamp", &reference_result,
        &adapter_result);
    assert_subject("flying pitch lower clamp");
    assert(subject.reference.facing.pitch == -1.56765485f);

    /* Vertical facing exercises the right-vector fallback. */
    subject.reference.facing.pitch = 1.57079637f;
    subject.reference.facing.yaw = 0.0f;
    subject.adapter = subject.reference;
    action = make_action();
    action.active = 0;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying vertical fallback");
    assert_same_command("flying vertical fallback", &reference_result,
        &adapter_result);
    assert_subject("flying vertical fallback");

    /* Boundary speed 60 and translation while active. */
    action = make_action();
    action.active = 1;
    set_vector(&action.translation, -0.5f, 1.25f, 0.75f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("flying boundary speed update");
    assert_same_command("flying boundary speed update", &reference_result,
        &adapter_result);
    assert_subject("flying boundary speed update");
}

/* Scenario: unit focus offsets during flying updates. */
static void scenario_unit_focus(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.0f;
    pair_new(0);
    test_object.object.bounding_sphere_center.x = 4.0f;
    test_object.object.bounding_sphere_center.y = 5.0f;
    test_object.object.bounding_sphere_center.z = 6.0f;
    test_object_try_present = TRUE;

    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("unit focus set");
    assert_subject("unit focus set");

    action = make_action();
    action.active = 1;
    set_vector(&action.translation, 1.0f, 2.0f, 3.0f);
    preseed = make_command(0.0f, 0.0f, 0.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("unit focus present update");
    assert_same_command("unit focus present update", &reference_result,
        &adapter_result);
    assert_subject("unit focus present update");

    /* Try-get failure leaves unit_offset untouched and moves the camera. */
    test_object_try_present = FALSE;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("unit focus missing update");
    assert_same_command("unit focus missing update", &reference_result,
        &adapter_result);
    assert_subject("unit focus missing update");

    /* Clearing the focus zeroes unit_offset. */
    REF_CALL(ref_editor_camera_set_unit_focus(NONE));
    ADP_CALL(editor_camera_set_unit_focus(NONE));
    CHECK_TRACE("unit focus clear");
    assert_subject("unit focus clear");

    test_object_try_present = TRUE;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("unit focus cleared update");
    assert_same_command("unit focus cleared update", &reference_result,
        &adapter_result);
    assert_subject("unit focus cleared update");
}

/* Scenario: orbiting update, wheel clamp and mode persistence. */
static void scenario_orbiting_and_mode(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 2.0f, 3.0f, 4.0f);
    test_starting_location.facing = 0.25f;
    render.camera.position.x = 10.0f;
    render.camera.position.y = 11.0f;
    render.camera.position.z = 12.0f;
    set_vector(&render.camera.forward, 1.0f, 0.0f, 0.0f);
    set_vector(&render.camera.up, 0.0f, 1.0f, 0.0f);
    pair_new(0);

    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("set mode orbiting");
    assert(strcmp(expected_trace.console_message, "orbiting camera") == 0);
    assert_subject("set mode orbiting");
    assert(subject.reference.position.x == 0.0f &&
        subject.reference.position.y == 1.0f &&
        subject.reference.position.z == 0.0f);
    assert_shared_getters("set mode orbiting");
    assert(ref_editor_camera_get_field_of_view() ==
        DEGREES_TO_RADIANS(70.f));

    /* Same-mode call only logs. */
    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("set same mode");
    assert_subject("set same mode");

    test_player_unit_index = 7;
    test_camera_info_position.x = 5.0f;
    test_camera_info_position.y = 6.0f;
    test_camera_info_position.z = 7.0f;
    test_velocity.i = 0.5f;
    test_velocity.j = 0.25f;
    test_velocity.k = 0.125f;
    action = make_action();
    action.active = 1;
    action.facing_delta.yaw = -0.5f;
    action.facing_delta.pitch = -10.0f;
    action.wheel_delta = 30.0f;
    preseed = make_command(1.0f, 2.0f, 3.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("orbiting active unit update");
    assert(expected_trace.unit_info_calls == 1);
    assert(expected_trace.inhibit_calls == 1);
    assert(expected_trace.velocity_calls == 1);
    assert_same_command("orbiting active unit update", &reference_result,
        &adapter_result);
    assert_subject("orbiting active unit update");
    assert(subject.reference.position.y == 0.6f);

    /* Absent unit preserves incoming command orientation fields and flags. */
    test_player_unit_index = NONE;
    action = make_action();
    action.active = 0;
    action.wheel_delta = -30.0f;
    preseed = make_command(8.0f, 9.0f, 10.0f);
    preseed.flags = 0x21;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("orbiting inactive no unit update");
    assert(expected_trace.inhibit_calls == 0);
    assert_same_command("orbiting inactive no unit update",
        &reference_result, &adapter_result);
    assert_subject("orbiting inactive no unit update");

    /* Active no-unit update inhibits input and clamps the height floor. */
    action = make_action();
    action.active = 1;
    action.facing_delta.yaw = 0.25f;
    action.facing_delta.pitch = 20.0f;
    action.wheel_delta = 300.0f;
    preseed = make_command(4.0f, 5.0f, 6.0f);
    preseed.flags = 0;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("orbiting active no unit update");
    assert(expected_trace.inhibit_calls == 1);
    assert_same_command("orbiting active no unit update",
        &reference_result, &adapter_result);
    assert_subject("orbiting active no unit update");
    assert(subject.reference.position.y == 0.6f);

    /* Return to flying translates from render and updates unit focus. */
    test_object.object.bounding_sphere_center.x = 4.0f;
    test_object.object.bounding_sphere_center.y = 5.0f;
    test_object.object.bounding_sphere_center.z = 6.0f;
    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("mode unit focus");
    assert_subject("mode unit focus");

    REF_CALL(ref_editor_camera_set_mode(0));
    ADP_CALL(editor_camera_set_mode(0));
    CHECK_TRACE("set mode flying");
    assert(strcmp(expected_trace.console_message, "flying camera") == 0);
    assert(expected_trace.object_get_calls == 1);
    assert_subject("set mode flying");
    assert(subject.reference.position.x == 10.0f &&
        subject.reference.position.y == 11.0f &&
        subject.reference.position.z == 12.0f);

    /* Returning to orbiting restores the persisted orbiting camera. */
    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("set mode orbiting restore");
    assert_subject("set mode orbiting restore");
    assert(subject.reference.position.y == 0.6f);
}

/* Scenario: scripted entry/exit in flying mode. */
static void scenario_scripted_flying(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    test_starting_location.facing = 0.0f;
    render.camera.position.x = 1.0f;
    render.camera.position.y = 2.0f;
    render.camera.position.z = 3.0f;
    set_vector(&render.camera.forward, 0.0f, 1.0f, 0.0f);
    set_vector(&render.camera.up, 0.0f, 0.0f, 1.0f);
    pair_new(0);
    test_object.object.bounding_sphere_center.x = 4.0f;
    test_object.object.bounding_sphere_center.y = 5.0f;
    test_object.object.bounding_sphere_center.z = 6.0f;
    test_object_try_present = TRUE;

    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("scripted unit focus");
    assert_subject("scripted unit focus");

    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("set scripted entering");
    assert(strcmp(expected_trace.console_message,
        "entering scripted camera mode") == 0);
    assert(expected_trace.scripted_set_calls == 1);
    assert(expected_trace.scripted_relative_index == 7);
    assert(expected_trace.scripted_position.x == 6.0f &&
        expected_trace.scripted_position.y == 15.0f &&
        expected_trace.scripted_position.z == 24.0f);
    assert(expected_trace.scripted_fov == DEGREES_TO_RADIANS(70.f));
    assert_subject("set scripted entering");

    /* Inactive controls delegate to scripted_camera_update. */
    action = make_action();
    preseed = make_command(9.0f, 9.0f, 9.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("scripted inactive update");
    assert(expected_trace.scripted_update_calls == 1);
    assert(expected_trace.scripted_update_null_camera == 1);
    assert_same_command("scripted inactive update", &reference_result,
        &adapter_result);
    assert_subject("scripted inactive update");

    /* Active scripted update pulls the render camera and forces flags/timer. */
    action = make_action();
    action.active = 1;
    action.facing_delta.yaw = 0.1f;
    set_vector(&action.translation, 1.0f, 0.0f, 0.0f);
    preseed = make_command(0.0f, 0.0f, 0.0f);
    preseed.flags = 0;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("scripted active update");
    assert(expected_trace.scripted_update_calls == 0);
    assert_same_command("scripted active update", &reference_result,
        &adapter_result);
    assert_subject("scripted active update");
    assert(reference_result.flags == (1 | 8));
    assert(reference_result.timer == 0.0f);

    REF_CALL(ref_editor_camera_set_scripted(FALSE));
    ADP_CALL(editor_camera_set_scripted(FALSE));
    CHECK_TRACE("set scripted exiting");
    assert(strcmp(expected_trace.console_message,
        "exiting scripted camera mode") == 0);
    assert(expected_trace.scripted_set_calls == 0);
    assert_subject("set scripted exiting");
}

/* Scenario: scripted entry/exit across orbiting mode. */
static void scenario_scripted_orbiting(void)
{
    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 2.0f, 3.0f, 4.0f);
    test_starting_location.facing = 0.25f;
    render.camera.position.x = 10.0f;
    render.camera.position.y = 11.0f;
    render.camera.position.z = 12.0f;
    set_vector(&render.camera.forward, 1.0f, 0.0f, 0.0f);
    set_vector(&render.camera.up, 0.0f, 1.0f, 0.0f);
    pair_new(0);
    test_object.object.bounding_sphere_center.x = 4.0f;
    test_object.object.bounding_sphere_center.y = 5.0f;
    test_object.object.bounding_sphere_center.z = 6.0f;
    test_object_try_present = TRUE;

    REF_CALL(ref_editor_camera_set_unit_focus(7));
    ADP_CALL(editor_camera_set_unit_focus(7));
    CHECK_TRACE("scripted orbit unit focus");
    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("scripted orbit set mode");
    assert_subject("scripted orbit set mode");

    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("scripted orbit entering");
    assert(expected_trace.scripted_set_calls == 1);
    assert(expected_trace.scripted_relative_index == 7);
    assert(expected_trace.scripted_position.x == 6.0f &&
        expected_trace.scripted_position.y == 6.0f &&
        expected_trace.scripted_position.z == 6.0f);
    assert_subject("scripted orbit entering");
    assert(ref_editor_camera_get_mode() == 1);
    assert(ref_editor_camera_get_scripted() == TRUE);

    REF_CALL(ref_editor_camera_set_scripted(FALSE));
    ADP_CALL(editor_camera_set_scripted(FALSE));
    CHECK_TRACE("scripted orbit exiting");
    assert_subject("scripted orbit exiting");
    assert(ref_editor_camera_get_scripted() == FALSE);
    assert(subject.reference.position.x == 0.0f &&
        subject.reference.position.y == 1.0f &&
        subject.reference.position.z == 0.0f);
}

/* Scenario: active scripted update writes the attached camera, not the
 * separate update camera argument. */
static void scenario_scripted_mismatched_camera(void)
{
    struct flying_camera reference_argument;
    struct flying_camera adapter_argument;
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 10.0f, 20.0f, 30.0f);
    render.camera.position.x = 1.0f;
    render.camera.position.y = 2.0f;
    render.camera.position.z = 3.0f;
    set_vector(&render.camera.forward, 0.0f, 1.0f, 0.0f);
    pair_new(0);

    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("mismatch set scripted");
    assert_subject("mismatch set scripted");

    memset(&reference_argument, 0x11, sizeof reference_argument);
    memset(&adapter_argument, 0x11, sizeof adapter_argument);
    set_point(&reference_argument.position, 50.0f, 60.0f, 70.0f);
    reference_argument.facing.yaw = 0.5f;
    reference_argument.facing.pitch = 0.25f;
    reference_argument.roll = 0.125f;
    reference_argument.field_of_view = 0.75f;
    adapter_argument = reference_argument;

    action = make_action();
    action.active = 1;
    action.facing_delta.yaw = 0.25f;
    set_vector(&action.translation, 1.0f, 0.0f, 0.0f);
    preseed = make_command(0.0f, 0.0f, 0.0f);
    preseed.flags = 0;
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&reference_argument, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&adapter_argument, &action,
        &adapter_result));
    CHECK_TRACE("mismatch scripted update");
    assert_same_command("mismatch scripted update", &reference_result,
        &adapter_result);
    assert_same_camera("mismatch update argument", &reference_argument,
        &adapter_argument);
    assert_same_camera("mismatch attached camera", &subject.reference,
        &subject.adapter);
    assert_shared_getters("mismatch scripted update");
}

/* Scenario: command validation failures trigger the same debug side effects. */
static void scenario_validation(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;
    real_point3d point;
    real_euler_angles2d angles;

    reset_host();
    pair_new(0);

    set_point(&point, 5000.0f, 0.0f, 0.0f);
    angles.yaw = 0.0f;
    angles.pitch = 0.0f;
    REF_CALL(ref_editor_camera_set_position(&point, &angles));
    ADP_CALL(editor_camera_set_position(&point, &angles));
    CHECK_TRACE("validation boundary position");
    assert_subject("validation boundary position");

    /* Exactly at the bound with zero translation is valid. */
    action = make_action();
    preseed = make_command(0.0f, 0.0f, 0.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("validation valid boundary");
    assert(expected_trace.display_assert_calls == 0);
    assert_same_command("validation valid boundary", &reference_result,
        &adapter_result);
    assert_subject("validation valid boundary");

    /* Pushing past the world bound reports line 518. */
    action = make_action();
    action.active = 1;
    set_vector(&action.translation, 10.0f, 0.0f, 0.0f);
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("validation invalid flying bound");
    assert(expected_trace.display_assert_calls == 1);
    assert(expected_trace.assert_line == 518);
    assert(expected_trace.system_exit_calls == 1);
    assert(expected_trace.system_exit_code == -1);
    assert_same_command("validation invalid flying bound",
        &reference_result, &adapter_result);
    assert_subject("validation invalid flying bound");

    /* NaN velocity preserved by flying update reports line 518. */
    set_point(&point, 0.0f, 0.0f, 0.0f);
    angles.yaw = 0.0f;
    angles.pitch = 0.0f;
    REF_CALL(ref_editor_camera_set_position(&point, &angles));
    ADP_CALL(editor_camera_set_position(&point, &angles));
    CHECK_TRACE("validation reset position");
    action = make_action();
    action.active = 0;
    preseed = make_command(0.0f, 0.0f, 0.0f);
    preseed.velocity.i = __builtin_nanf("");
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("validation invalid nan velocity");
    assert(expected_trace.display_assert_calls == 1);
    assert(expected_trace.assert_line == 518);
    assert_same_command("validation invalid nan velocity",
        &reference_result, &adapter_result);
    assert_subject("validation invalid nan velocity");

    /* Orbiting validation reports line 571 when the valid bit is set. */
    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("validation mode orbiting");
    test_player_unit_index = NONE;
    action = make_action();
    action.active = 0;
    preseed = make_command(1.0f, 2.0f, 3.0f);
    preseed.flags = 1;
    preseed.velocity.j = __builtin_nanf("");
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("validation invalid orbiting");
    assert(expected_trace.display_assert_calls == 1);
    assert(expected_trace.assert_line == 571);
    assert_same_command("validation invalid orbiting", &reference_result,
        &adapter_result);
    assert_subject("validation invalid orbiting");

    /* With the valid bit cleared, the command is skipped by validation. */
    preseed.flags = 0;
    preseed.velocity.j = __builtin_nanf("");
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("validation orbiting valid bit clear");
    assert(expected_trace.display_assert_calls == 0);
    assert_same_command("validation orbiting valid bit clear",
        &reference_result, &adapter_result);
    assert_subject("validation orbiting valid bit clear");
}

/* Scenario: active scripted validation messages use pre-post flags/timer. */
static void scenario_scripted_validation(void)
{
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;

    reset_host();
    pair_new(0);
    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("scripted validation entry");
    assert_subject("scripted validation entry");

    action = make_action();
    action.active = 1;
    preseed = make_command(0.0f, 0.0f, 0.0f);
    preseed.velocity.i = __builtin_nanf("");
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("scripted validation flying invalid");
    assert(expected_trace.display_assert_calls == 1);
    assert(expected_trace.assert_line == 518);
    assert_same_command("scripted validation flying invalid",
        &reference_result, &adapter_result);
    assert_subject("scripted validation flying invalid");

    /* Orbiting scripted active validation uses the orbiting line and timer. */
    REF_CALL(ref_editor_camera_set_scripted(FALSE));
    ADP_CALL(editor_camera_set_scripted(FALSE));
    CHECK_TRACE("scripted validation exit");
    REF_CALL(ref_editor_camera_set_mode(1));
    ADP_CALL(editor_camera_set_mode(1));
    CHECK_TRACE("scripted validation mode");
    REF_CALL(ref_editor_camera_set_scripted(TRUE));
    ADP_CALL(editor_camera_set_scripted(TRUE));
    CHECK_TRACE("scripted validation orbit entry");
    test_player_unit_index = NONE;
    action = make_action();
    action.active = 1;
    preseed = make_command(0.0f, 0.0f, 0.0f);
    preseed.flags = 1;
    preseed.velocity.i = __builtin_nanf("");
    reference_result = preseed;
    adapter_result = preseed;
    REF_CALL(ref_editor_camera_update(&subject.reference, &action,
        &reference_result));
    ADP_CALL(editor_camera_update(&subject.adapter, &action,
        &adapter_result));
    CHECK_TRACE("scripted validation orbit invalid");
    assert(expected_trace.display_assert_calls == 1);
    assert(expected_trace.assert_line == 571);
    assert_same_command("scripted validation orbit invalid",
        &reference_result, &adapter_result);
    assert_subject("scripted validation orbit invalid");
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

    return (float)value / 256.0f;
}

/* Scenario: randomized sequence over all public operations. */
static void scenario_random(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    struct flying_camera_action action;
    struct camera_command reference_result;
    struct camera_command adapter_result;
    struct camera_command preseed;
    real_point3d point;
    real_euler_angles2d angles;
    real_euler_angles3d angles3;

    reset_host();
    test_scenario.players.count = 1;
    test_scenario.players.address = 1u;
    set_point(&test_starting_location.position, 1.0f, 2.0f, 3.0f);
    test_starting_location.facing = 0.25f;
    pair_new(0);

    for (uint32_t iteration = 0; iteration < 400; iteration++)
    {
        uint32_t operation = next_random(&random) % 11;

        render.camera.position.x = random_float(&random);
        render.camera.position.y = random_float(&random);
        render.camera.position.z = random_float(&random);
        render.camera.forward.i = random_float(&random);
        render.camera.forward.j = random_float(&random);
        render.camera.forward.k = random_float(&random);
        render.camera.up.i = random_float(&random);
        render.camera.up.j = random_float(&random);
        render.camera.up.k = random_float(&random);
        test_object.object.bounding_sphere_center.x = random_float(&random);
        test_object.object.bounding_sphere_center.y = random_float(&random);
        test_object.object.bounding_sphere_center.z = random_float(&random);
        test_velocity.i = random_float(&random);
        test_velocity.j = random_float(&random);
        test_velocity.k = random_float(&random);
        test_camera_info_position.x = random_float(&random);
        test_camera_info_position.y = random_float(&random);
        test_camera_info_position.z = random_float(&random);
        test_object_try_present = (next_random(&random) & 1) != 0;
        test_player_unit_index = (next_random(&random) & 1) != 0
            ? 7 : NONE;

        switch (operation)
        {
        case 0:
            set_point(&point, random_float(&random), random_float(&random),
                random_float(&random));
            angles.yaw = random_float(&random);
            angles.pitch = random_float(&random);
            REF_CALL(ref_editor_camera_set_focus(&point, &angles));
            ADP_CALL(editor_camera_set_focus(&point, &angles));
            CHECK_TRACE("random set focus");
            break;
        case 1:
            set_point(&point, random_float(&random), random_float(&random),
                random_float(&random));
            angles.yaw = random_float(&random);
            angles.pitch = random_float(&random);
            REF_CALL(ref_editor_camera_set_position(&point, &angles));
            ADP_CALL(editor_camera_set_position(&point, &angles));
            CHECK_TRACE("random set position");
            break;
        case 2:
            set_point(&point, random_float(&random), random_float(&random),
                random_float(&random));
            angles3.yaw = random_float(&random);
            angles3.pitch = random_float(&random);
            angles3.roll = random_float(&random);
            REF_CALL(ref_editor_camera_set_position_and_roll(&point,
                &angles3));
            ADP_CALL(editor_camera_set_position_and_roll(&point, &angles3));
            CHECK_TRACE("random set position and roll");
            break;
        case 3:
            set_point(&point, random_float(&random), random_float(&random),
                random_float(&random));
            REF_CALL(ref_editor_camera_move_to_point(&point));
            ADP_CALL(editor_camera_move_to_point(&point));
            CHECK_TRACE("random move to point");
            break;
        case 4:
            REF_CALL(ref_editor_camera_bump_speed());
            ADP_CALL(editor_camera_bump_speed());
            CHECK_TRACE("random bump speed");
            break;
        case 5:
            {
                boolean flag = (next_random(&random) & 1) != 0
                    ? TRUE : FALSE;
                boolean ref_previous;
                boolean adp_previous;

                REF_CALL(ref_previous = ref_editor_camera_use_roll(flag));
                ADP_CALL(adp_previous = editor_camera_use_roll(flag));
                CHECK_TRACE("random use roll");
                assert(ref_previous == adp_previous);
            }
            break;
        case 6:
            {
                int32_t unit = (next_random(&random) & 1) != 0 ? 7 : NONE;

                REF_CALL(ref_editor_camera_set_unit_focus(unit));
                ADP_CALL(editor_camera_set_unit_focus(unit));
                CHECK_TRACE("random set unit focus");
            }
            break;
        case 7:
            {
                short mode = (next_random(&random) & 1) != 0 ? 1 : 0;

                REF_CALL(ref_editor_camera_set_mode(mode));
                ADP_CALL(editor_camera_set_mode(mode));
                CHECK_TRACE("random set mode");
            }
            break;
        case 8:
            {
                boolean scripted = (next_random(&random) & 1) != 0
                    ? TRUE : FALSE;

                REF_CALL(ref_editor_camera_set_scripted(scripted));
                ADP_CALL(editor_camera_set_scripted(scripted));
                CHECK_TRACE("random set scripted");
            }
            break;
        case 9:
            action = make_action();
            action.local_player_index =
                (short)(next_random(&random) % 2);
            action.active = (next_random(&random) & 1) != 0 ? 1 : 0;
            action.facing_delta.yaw = random_float(&random);
            action.facing_delta.pitch = random_float(&random);
            action.facing_delta.roll = random_float(&random);
            set_vector(&action.translation, random_float(&random),
                random_float(&random), random_float(&random));
            action.wheel_delta = random_float(&random);
            preseed = make_command(random_float(&random),
                random_float(&random), random_float(&random));
            preseed.flags = (next_random(&random) & 1) != 0 ? 1 : 0;
            preseed.velocity.i = random_float(&random);
            preseed.velocity.j = random_float(&random);
            preseed.velocity.k = random_float(&random);
            reference_result = preseed;
            adapter_result = preseed;
            REF_CALL(ref_editor_camera_update(&subject.reference, &action,
                &reference_result));
            ADP_CALL(editor_camera_update(&subject.adapter, &action,
                &adapter_result));
            CHECK_TRACE("random update");
            assert_same_command("random update", &reference_result,
                &adapter_result);
            break;
        default:
            {
                real_point3d ref_position;
                real_point3d adp_position;
                real_euler_angles2d ref_angles;
                real_euler_angles2d adp_angles;

                REF_CALL(ref_editor_camera_get_focus(&ref_position,
                    &ref_angles));
                ADP_CALL(editor_camera_get_focus(&adp_position,
                    &adp_angles));
                CHECK_TRACE("random get focus");
                assert(memcmp(&ref_position, &adp_position,
                    sizeof ref_position) == 0);
                assert(memcmp(&ref_angles, &adp_angles,
                    sizeof ref_angles) == 0);
            }
            break;
        }
        assert_subject("random iteration");
    }
}

typedef void (*scenario_function)(void);

struct scenario_entry
{
    const char *name;
    scenario_function function;
};

static void run_scenario(struct scenario_entry const *entry)
{
    pid_t child = fork();
    int status = 0;

    if (child < 0)
    {
        fprintf(stderr, "fork failed for %s\n", entry->name);
        abort();
    }
    if (child == 0)
    {
        entry->function();
        _exit(0);
    }
    if (waitpid(child, &status, 0) < 0)
    {
        fprintf(stderr, "waitpid failed for %s\n", entry->name);
        abort();
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
    {
        fprintf(stderr, "scenario failed: %s (status 0x%x)\n",
            entry->name, (unsigned)status);
        abort();
    }
}

int main(void)
{
    static struct scenario_entry const scenarios[] =
    {
        { "new starting location", scenario_new_starting },
        { "new empty and repeat", scenario_new_empty_and_repeat },
        { "new unattached", scenario_new_unattached },
        { "unattached operations", scenario_unattached_operations },
        { "positioning and roll", scenario_positioning },
        { "flying update", scenario_flying_update },
        { "unit focus", scenario_unit_focus },
        { "orbiting and mode", scenario_orbiting_and_mode },
        { "scripted flying", scenario_scripted_flying },
        { "scripted orbiting", scenario_scripted_orbiting },
        { "scripted mismatched camera", scenario_scripted_mismatched_camera },
        { "validation", scenario_validation },
        { "scripted validation", scenario_scripted_validation },
        { "random sequence", scenario_random },
    };
    size_t count = sizeof scenarios / sizeof scenarios[0];

    for (size_t index = 0; index < count; index++)
        run_scenario(&scenarios[index]);
    puts("editor_flying_camera differential ok");
    return 0;
}
