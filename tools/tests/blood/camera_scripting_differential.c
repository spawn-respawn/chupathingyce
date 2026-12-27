#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "camera/static_camera.h"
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
#include "../../../games/halo_blood/camera/camera_scripting_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#undef strlen
#undef snprintf
#undef vsnprintf
#undef fprintf
#undef vfprintf
#undef printf
#undef vprintf
#include <string.h>

/* ---------- layouts and API declarations ---------- */

struct camera_control
{
    int32_t unknown0;
    real seconds_elapsed;
};

struct scripted_camera_command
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

typedef char scripted_command_size_check[
    sizeof(struct scripted_camera_command) == 0x68 ? 1 : -1];
typedef char dead_camera_size_check[
    sizeof(struct dead_camera) == 0x30 ? 1 : -1];
typedef char camera_command_size_check[
    sizeof(struct camera_command) == 0x4c ? 1 : -1];
typedef char extended_command_abi_size_check[
    sizeof(struct chupa_halo_camera_extended_command) ==
    sizeof(struct scripted_camera_command) ? 1 : -1];
typedef char camera_command_abi_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char camera_control_abi_size_check[
    sizeof(struct chupa_halo_scripted_camera_control) ==
    sizeof(struct camera_control) ? 1 : -1];
typedef char camera_globals_abi_size_check[
    sizeof(struct chupa_halo_scripted_camera_globals) == 0x40 ? 1 : -1];
typedef char camera_ticks_abi_size_check[
    sizeof(struct chupa_halo_scripted_camera_ticks) == 8 ? 1 : -1];
typedef char camera_matrix_abi_size_check[
    sizeof(struct chupa_halo_camera_matrix4x3) ==
    sizeof(real_matrix4x3) ? 1 : -1];

void ref_scripted_camera_enable(boolean enabled);
void ref_scripted_camera_set_animation(
    int32_t animation_graph_index, char const *animation_name);
void ref_scripted_camera_set_first_person(int32_t unit_index);
void ref_scripted_camera_set_dead(int32_t unit_index);
boolean ref_scripted_camera_object_is_first_person_camera(
    int32_t object_index);
void ref_scripted_camera_set(
    short camera_point_index, word transition_time,
    int32_t relative_object_index);
void ref_scripted_camera_set_absolute(
    short camera_point_index, word transition_time);
void ref_scripted_camera_set_camera_point_relative(
    real_point3d const *position, real_vector3d const *forward,
    real_vector3d const *up, real field_of_view, word transition_time,
    int32_t relative_object_index);
void ref_scripted_camera_set_camera_point_absolute(
    real_point3d const *position, real_vector3d const *forward,
    real_vector3d const *up, real field_of_view, word transition_time);
short ref_scripted_camera_next_camera_point(void);
int32_t ref_scripted_camera_object_relative_to(void);
short ref_scripted_camera_time(void);
void ref_scripted_camera_control_from_script(boolean scripted);
void ref_scripted_camera_set_from_script(
    short camera_point_index, word transition_time,
    int32_t relative_object_index);
void ref_scripted_camera_set_absolute_from_script(
    short camera_point_index, word transition_time);
void ref_scripted_camera_set_animation_from_script(
    int32_t animation_graph_index, char const *animation_name);
void ref_scripted_camera_set_first_person_from_script(int32_t unit_index);
void ref_scripted_camera_update(
    struct dead_camera *camera, struct camera_control const *controls,
    struct scripted_camera_command *result);

/* camera_scripting.h omits these two C entry points; camera_scripting.c
 * defines them and external callers use them. */
void scripted_camera_set_camera_point_absolute(
    real_point3d const *position, real_vector3d const *forward,
    real_vector3d const *up, real field_of_view, word transition_time);
short scripted_camera_next_camera_point(void);

struct scripted_camera_api
{
    void (*enable)(boolean enabled);
    void (*set_animation)(int32_t graph_index, char const *name);
    void (*set_first_person)(int32_t unit_index);
    void (*set_dead)(int32_t unit_index);
    boolean (*object_is_first_person_camera)(int32_t object_index);
    void (*set)(short camera_point_index, word transition_time,
                int32_t relative_object_index);
    void (*set_absolute)(short camera_point_index, word transition_time);
    void (*set_camera_point_relative)(
        real_point3d const *position, real_vector3d const *forward,
        real_vector3d const *up, real field_of_view, word transition_time,
        int32_t relative_object_index);
    void (*set_camera_point_absolute)(
        real_point3d const *position, real_vector3d const *forward,
        real_vector3d const *up, real field_of_view, word transition_time);
    short (*next_camera_point)(void);
    int32_t (*object_relative_to)(void);
    short (*time)(void);
    void (*control_from_script)(boolean scripted);
    void (*set_from_script)(short camera_point_index, word transition_time,
                            int32_t relative_object_index);
    void (*set_absolute_from_script)(short camera_point_index,
                                     word transition_time);
    void (*set_animation_from_script)(int32_t graph_index, char const *name);
    void (*set_first_person_from_script)(int32_t unit_index);
    void (*update)(struct dead_camera *camera,
                   struct camera_control const *controls,
                   struct scripted_camera_command *result);
};

static const struct scripted_camera_api reference_api =
{
    ref_scripted_camera_enable,
    ref_scripted_camera_set_animation,
    ref_scripted_camera_set_first_person,
    ref_scripted_camera_set_dead,
    ref_scripted_camera_object_is_first_person_camera,
    ref_scripted_camera_set,
    ref_scripted_camera_set_absolute,
    ref_scripted_camera_set_camera_point_relative,
    ref_scripted_camera_set_camera_point_absolute,
    ref_scripted_camera_next_camera_point,
    ref_scripted_camera_object_relative_to,
    ref_scripted_camera_time,
    ref_scripted_camera_control_from_script,
    ref_scripted_camera_set_from_script,
    ref_scripted_camera_set_absolute_from_script,
    ref_scripted_camera_set_animation_from_script,
    ref_scripted_camera_set_first_person_from_script,
    ref_scripted_camera_update,
};

static const struct scripted_camera_api adapter_api =
{
    scripted_camera_enable,
    scripted_camera_set_animation,
    scripted_camera_set_first_person,
    scripted_camera_set_dead,
    scripted_camera_object_is_first_person_camera,
    scripted_camera_set,
    scripted_camera_set_absolute,
    scripted_camera_set_camera_point_relative,
    scripted_camera_set_camera_point_absolute,
    scripted_camera_next_camera_point,
    scripted_camera_object_relative_to,
    scripted_camera_time,
    scripted_camera_control_from_script,
    scripted_camera_set_from_script,
    scripted_camera_set_absolute_from_script,
    scripted_camera_set_animation_from_script,
    scripted_camera_set_first_person_from_script,
    scripted_camera_update,
};

static const struct scripted_camera_api *test_api = &adapter_api;

/* ---------- trace plumbing ---------- */

static int trace_fd = -1;

static void trace_write(const void *data, size_t size)
{
    const unsigned char *p = (const unsigned char *)data;

    while (size > 0)
    {
        ssize_t written = write(trace_fd, p, size);

        if (written <= 0)
            abort();
        p += written;
        size -= (size_t)written;
    }
}

static void trace_u8(uint8_t value)
{
    trace_write(&value, sizeof(value));
}

static void trace_u32(uint32_t value)
{
    trace_write(&value, sizeof(value));
}

static void trace_i32(int32_t value)
{
    trace_write(&value, sizeof(value));
}

static void trace_u64(uint64_t value)
{
    trace_write(&value, sizeof(value));
}

static void trace_f32(float value)
{
    uint32_t bits;

    memcpy(&bits, &value, sizeof(bits));
    trace_write(&bits, sizeof(bits));
}

static void trace_string(const char *text)
{
    size_t length = strlen(text);

    trace_u32((uint32_t)length);
    trace_write(text, length);
}

enum trace_event
{
    EV_SCENARIO_GET = 1,
    EV_TAG_GET,
    EV_ANIM_ROOT,
    EV_INTERPOLATION,
    EV_OBJECT_GET,
    EV_DIRECTOR_UPDATE,
    EV_OBSERVER_UPDATE,
    EV_DIRECTOR_SCRIPT,
    EV_LOCAL_PLAYER,
    EV_OBSERVER_FINISHED,
    EV_CAMERA_CUT,
    EV_SPV3,
    EV_OPENSAUCE,
    EV_SURVEY,
    EV_ERROR,
    EV_DEAD_NEW,
    EV_DEAD_UPDATE,
    EV_FIRST_PERSON,
    EV_QUERY,
    EV_TIME,
    EV_COMMAND,
    EV_DEAD_CAMERA,
};

/* ---------- synthetic host state ---------- */

enum
{
    TEST_MAX_CAMERA_POINTS = 4,
    TEST_MAX_ANIMATIONS = 4,
    TEST_MAX_FRAMES = 8,
    TEST_ZERO_ELEMENT_SIZE = 512,
};

static struct scenario test_scenario;
static struct scenario_cutscene_camera_point test_camera_points[
    TEST_MAX_CAMERA_POINTS];
static struct animation_graph test_graph;
static struct animation_graph test_zero_graph;
static struct animation test_animations[TEST_MAX_ANIMATIONS];
static byte test_zero_element[TEST_ZERO_ELEMENT_SIZE];
static struct object_datum test_object;
static real_point3d test_origin;
static real_point3d test_zero_point;
static real_vector3d test_zero_vector;
const real_point3d *global_origin3d = &test_origin;
const real_vector3d *global_zero_vector3d = &test_zero_vector;

static int32_t test_graph_index = 7;
static int32_t test_object_index = 100;
static boolean test_object_found;
static boolean test_game_time_initialized;
static int32_t test_game_time;
static boolean test_game_paused;
static real test_game_speed;
static boolean test_spv3_active;
static boolean test_opensauce_active;
static boolean test_interpolation_enabled;
static int32_t test_local_players[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static boolean test_observer_finished[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static real_matrix4x3 test_frames[TEST_MAX_FRAMES];
static int32_t test_frame_count;

/* ---------- host trace helpers ---------- */

static double test_sin(double value)
{
    return (sin)(value);
}

static double test_cos(double value)
{
    return (cos)(value);
}

static double test_atan2(double y, double x)
{
    return (atan2)(y, x);
}

double halo_sin(double value)
{
    return test_sin(value);
}

double halo_cos(double value)
{
    return test_cos(value);
}

double halo_atan2(double y, double x)
{
    return test_atan2(y, x);
}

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

int halo_linux_vsnprintf(char *buffer, size_t count, const char *format,
                         va_list arguments)
{
    return vsnprintf(buffer, count, format, arguments);
}

int halo_linux_printf(const char *format, ...)
{
    va_list arguments;
    int result;

    va_start(arguments, format);
    result = vprintf(format, arguments);
    va_end(arguments);
    return result;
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

void system_exit(int32_t code)
{
    (void)code;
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

uint32_t csstrlen(const char *s)
{
    return (uint32_t)strlen(s);
}

int _stricmp(const char *a, const char *b)
{
    while (*a != 0 && *b != 0)
    {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;

        if (ca >= 'A' && ca <= 'Z')
            ca = (unsigned char)(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z')
            cb = (unsigned char)(cb + ('a' - 'A'));
        if (ca != cb)
            return (int32_t)ca - (int32_t)cb;
        a++;
        b++;
    }
    return (int32_t)(unsigned char)*a - (int32_t)(unsigned char)*b;
}

void vectors3d_from_euler_angles3d(
    real_vector3d *forward, real_vector3d *up,
    real_euler_angles3d const *angles)
{
    real cosine_roll = (real)test_cos((double)angles->roll);
    real sine_roll = (real)test_sin((double)angles->roll);
    real cosine_pitch = (real)test_cos((double)angles->pitch);
    real sine_pitch = (real)test_sin((double)angles->pitch);
    real cosine_yaw = (real)test_cos((double)angles->yaw);
    real sine_yaw = (real)test_sin((double)angles->yaw);
    real sine_pitch_cosine_roll = sine_pitch * cosine_roll;
    real sine_pitch_sine_roll = sine_pitch * sine_roll;

    forward->i = cosine_yaw * cosine_pitch;
    forward->j = sine_yaw * cosine_roll -
        cosine_yaw * sine_pitch_sine_roll;
    forward->k = cosine_yaw * sine_pitch_cosine_roll +
        sine_yaw * sine_roll;
    up->i = -sine_pitch;
    up->j = -(cosine_pitch * sine_roll);
    up->k = cosine_pitch * cosine_roll;
}

static uint8_t animation_marker(struct animation const *animation)
{
    int32_t index;

    for (index = 0; index < TEST_MAX_ANIMATIONS; index++)
    {
        if (animation == &test_animations[index])
            return (uint8_t)index;
    }
    if ((byte const *)animation >= test_zero_element &&
        (byte const *)animation < test_zero_element + TEST_ZERO_ELEMENT_SIZE)
        return 0x7f;
    return 0x7e;
}

struct scenario *global_scenario_get(void)
{
    trace_u8(EV_SCENARIO_GET);
    return &test_scenario;
}

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    trace_u8(EV_TAG_GET);
    trace_i32(group_tag);
    trace_i32(tag_index);
    if (tag_index == test_graph_index)
        return &test_graph;
    return &test_zero_graph;
}

void *tag_block_get_element_with_size(
    struct tag_block const *block, int32_t index, int32_t element_size)
{
    (void)element_size;
    if (block == &test_scenario.cutscene_camera_points)
    {
        if (index >= 0 && index < block->count &&
            index < TEST_MAX_CAMERA_POINTS)
            return &test_camera_points[index];
        return test_zero_element;
    }
    if (block == &test_graph.animations)
    {
        if (index >= 0 && index < block->count &&
            index < TEST_MAX_ANIMATIONS)
            return &test_animations[index];
        return test_zero_element;
    }
    return test_zero_element;
}

void *object_try_and_get_and_verify_type(
    int32_t object_index, uint32_t valid_type_flags)
{
    trace_u8(EV_OBJECT_GET);
    trace_i32(object_index);
    trace_u32(valid_type_flags);
    if (test_object_found && object_index != NONE &&
        object_index == test_object_index)
        return &test_object;
    return NULL;
}

void animation_get_root_matrix(
    struct model const *model, struct animation const *animation,
    short frame_index, real_matrix4x3 *root_matrix)
{
    trace_u8(EV_ANIM_ROOT);
    trace_i32((int32_t)frame_index);
    trace_u8(animation_marker(animation));
    trace_u8(model == NULL ? 1 : 0);
    if (test_frame_count > 0 &&
        frame_index >= 0 && frame_index < test_frame_count)
        *root_matrix = test_frames[frame_index];
    else if (test_frame_count > 0)
        *root_matrix = test_frames[0];
    else
        memset(root_matrix, 0, sizeof(*root_matrix));
}

int halo_interpolation_enabled(void)
{
    trace_u8(EV_INTERPOLATION);
    return test_interpolation_enabled ? 1 : 0;
}

boolean game_time_initialized(void)
{
    return test_game_time_initialized;
}

int32_t game_time_get(void)
{
    return test_game_time;
}

boolean game_time_get_paused(void)
{
    return test_game_paused;
}

real game_time_get_speed(void)
{
    return test_game_speed;
}

void director_update(real time_delta_sec)
{
    trace_u8(EV_DIRECTOR_UPDATE);
    trace_f32(time_delta_sec);
}

void observer_update(real time_delta_sec)
{
    trace_u8(EV_OBSERVER_UPDATE);
    trace_f32(time_delta_sec);
}

void director_script_camera(boolean scripted)
{
    int32_t local_player_index;

    trace_u8(EV_DIRECTOR_SCRIPT);
    trace_u8(scripted ? 1 : 0);
    for (local_player_index = 0;
        local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
        local_player_index++)
    {
        test_api->enable(scripted);
    }
}

int32_t local_player_get_player_index(short local_player_index)
{
    trace_u8(EV_LOCAL_PLAYER);
    trace_i32((int32_t)local_player_index);
    trace_i32(test_local_players[local_player_index & 3]);
    return test_local_players[local_player_index & 3];
}

boolean observer_command_has_finished(short local_player_index)
{
    trace_u8(EV_OBSERVER_FINISHED);
    trace_i32((int32_t)local_player_index);
    return test_observer_finished[local_player_index & 3] ? 1 : 0;
}

void render_interpolation_camera_cut(short local_player_index)
{
    trace_u8(EV_CAMERA_CUT);
    trace_i32((int32_t)local_player_index);
}

boolean spv3_mode_active(void)
{
    trace_u8(EV_SPV3);
    return test_spv3_active ? 1 : 0;
}

boolean opensauce_map_active(void)
{
    trace_u8(EV_OPENSAUCE);
    return test_opensauce_active ? 1 : 0;
}

void opensauce_survey_note_correction(char const *what)
{
    trace_u8(EV_SURVEY);
    trace_string(what);
}

void error(short priority, const char *format, ...)
{
    char message[256];
    va_list arguments;
    int length;

    va_start(arguments, format);
    length = vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);
    if (length < 0)
        length = 0;
    if ((size_t)length >= sizeof(message))
        length = (int)(sizeof(message) - 1);
    trace_u8(EV_ERROR);
    trace_i32((int32_t)priority);
    trace_u32((uint32_t)length);
    trace_write(message, (size_t)length);
}

void dead_camera_new(
    struct dead_camera *camera, short local_player_index, int32_t unit_index)
{
    trace_u8(EV_DEAD_NEW);
    trace_i32((int32_t)local_player_index);
    trace_i32(unit_index);
    if (camera == NULL)
        return;
    camera->position.x = (real)unit_index;
    camera->position.y = (real)local_player_index;
    camera->position.z = 42.0f;
    camera->facing.yaw = 0.5f;
    camera->facing.pitch = -0.25f;
    camera->distance = 4.5f;
    camera->field_of_view = 1.1f;
    camera->timer = 3.0f;
    camera->player_index = (int32_t)local_player_index;
    camera->current_player_index = (int32_t)local_player_index;
    camera->unit_index = unit_index;
    camera->switch_timer = 15.0f;
}

void dead_camera_update(
    struct dead_camera *camera, struct camera_control const *controls,
    struct dead_camera_command *result)
{
    trace_u8(EV_DEAD_UPDATE);
    trace_i32(controls->unknown0);
    trace_f32(controls->seconds_elapsed);
    if (camera != NULL)
    {
        trace_f32(camera->position.x);
        trace_f32(camera->position.y);
        trace_f32(camera->position.z);
        trace_f32(camera->distance);
        trace_f32(camera->field_of_view);
        trace_f32(camera->timer);
        trace_i32(camera->unit_index);
        trace_i32(camera->current_player_index);
    }
    if (result == NULL)
        return;
    result->flags = 1;
    if (camera != NULL)
    {
        result->position = camera->position;
        result->depth = camera->distance;
        result->field_of_view = camera->field_of_view;
        result->timer = camera->timer + controls->seconds_elapsed;
        camera->timer -= controls->seconds_elapsed;
        camera->switch_timer = 12.5f;
    }
    result->forward.i = 0.0f;
    result->forward.j = 0.0f;
    result->forward.k = 1.0f;
    result->up.i = 0.0f;
    result->up.j = 1.0f;
    result->up.k = 0.0f;
    result->position_flags = 3;
    result->position_timer = controls->seconds_elapsed;
}

void first_person_camera_fake(
    int32_t unit_index, struct camera_command *result)
{
    trace_u8(EV_FIRST_PERSON);
    trace_i32(unit_index);
    if (result == NULL)
        return;
    result->flags = 1;
    result->position.x = (real)unit_index + 1.0f;
    result->position.y = -2.0f;
    result->position.z = 3.0f;
    result->offset = test_zero_vector;
    result->depth = 0.0f;
    result->field_of_view = 1.2f;
    result->forward.i = 1.0f;
    result->forward.j = 0.0f;
    result->forward.k = 0.0f;
    result->up.i = 0.0f;
    result->up.j = 1.0f;
    result->up.k = 0.0f;
    result->velocity.i = 0.25f;
    result->velocity.j = 0.0f;
    result->velocity.k = 0.0f;
    result->timer = 0.0f;
}

/* ---------- deterministic scenario helpers ---------- */

static void reset_host(void)
{
    int32_t index;

    memset(&test_scenario, 0, sizeof(test_scenario));
    memset(test_camera_points, 0, sizeof(test_camera_points));
    memset(&test_graph, 0, sizeof(test_graph));
    memset(&test_zero_graph, 0, sizeof(test_zero_graph));
    memset(test_animations, 0, sizeof(test_animations));
    memset(test_zero_element, 0, sizeof(test_zero_element));
    memset(&test_object, 0, sizeof(test_object));
    memset(&test_origin, 0, sizeof(test_origin));
    memset(&test_zero_point, 0, sizeof(test_zero_point));
    memset(&test_zero_vector, 0, sizeof(test_zero_vector));
    memset(test_frames, 0, sizeof(test_frames));
    test_graph_index = 7;
    test_object_index = 100;
    test_object_found = 0;
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_game_paused = 0;
    test_game_speed = 1.0f;
    test_spv3_active = 0;
    test_opensauce_active = 0;
    test_interpolation_enabled = 1;
    test_frame_count = 0;
    for (index = 0; index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; index++)
    {
        test_local_players[index] = NONE;
        test_observer_finished[index] = 1;
    }
    test_scenario.cutscene_camera_points.count = 0;
    test_graph.nodes.count = 0;
    test_graph.animations.count = 0;
}

static void reset_api(void)
{
}

static void set_camera_point_count(int32_t count)
{
    test_scenario.cutscene_camera_points.count = count;
}

static void set_camera_point(
    int32_t index, real x, real y, real z,
    real yaw, real pitch, real roll, real field_of_view)
{
    struct scenario_cutscene_camera_point *point = &test_camera_points[index];

    point->position.x = x;
    point->position.y = y;
    point->position.z = z;
    point->orientation.yaw = yaw;
    point->orientation.pitch = pitch;
    point->orientation.roll = roll;
    point->field_of_view = field_of_view;
}

static void set_animation(
    int32_t index, char const *name, short frame_count)
{
    struct animation *animation = &test_animations[index];
    int32_t i = 0;

    memset(animation, 0, sizeof(*animation));
    while (name[i] != 0 && i < TAG_STRING_LENGTH + 1)
    {
        animation->name[i] = name[i];
        i++;
    }
    animation->frame_count = frame_count;
}

static void set_graph(int32_t index, int32_t node_count, int32_t animation_count)
{
    test_graph_index = index;
    test_graph.nodes.count = node_count;
    test_graph.animations.count = animation_count;
}

static void set_frame(
    int32_t index, real px, real py, real pz,
    real fx, real fy, real fz, real ux, real uy, real uz)
{
    real_matrix4x3 *matrix = &test_frames[index];

    memset(matrix, 0, sizeof(*matrix));
    matrix->scale = 1.0f;
    matrix->position.x = px;
    matrix->position.y = py;
    matrix->position.z = pz;
    matrix->forward.i = fx;
    matrix->forward.j = fy;
    matrix->forward.k = fz;
    matrix->up.i = ux;
    matrix->up.j = uy;
    matrix->up.k = uz;
    matrix->left.i = uy * fz - uz * fy;
    matrix->left.j = uz * fx - ux * fz;
    matrix->left.k = ux * fy - uy * fx;
}

static void record_queries(void)
{
    int32_t index;

    trace_u8(EV_QUERY);
    trace_i32((int32_t)test_api->next_camera_point());
    trace_i32(test_api->object_relative_to());
    for (index = 0; index < 4; index++)
        trace_u8(test_api->object_is_first_person_camera(index) ? 1 : 0);
}

static void record_time(void)
{
    trace_u8(EV_TIME);
    trace_i32((int32_t)test_api->time());
}

static void record_command(struct scripted_camera_command const *command)
{
    trace_u8(EV_COMMAND);
    trace_write(command, sizeof(*command));
}

static void record_camera(struct dead_camera const *camera)
{
    trace_u8(EV_DEAD_CAMERA);
    trace_write(camera, sizeof(*camera));
}

static void fill_sentinel(void *destination, size_t size, unsigned int seed)
{
    byte *p = (byte *)destination;
    size_t i;

    for (i = 0; i < size; i++)
        p[i] = (byte)(seed + (unsigned int)i * 37u);
}

static struct camera_control make_control(int32_t unknown0, real elapsed)
{
    struct camera_control controls;

    controls.unknown0 = unknown0;
    controls.seconds_elapsed = elapsed;
    return controls;
}

static void call_update(
    struct dead_camera *camera, struct camera_control const *controls,
    struct scripted_camera_command *result)
{
    test_api->update(camera, controls, result);
    record_command(result);
    if (camera != NULL)
        record_camera(camera);
}

/* ---------- scenarios ---------- */

static void scenario_initial_and_enable(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    reset_api();
    record_queries();
    record_time();
    test_game_time_initialized = 0;
    test_api->enable(1);
    record_queries();
    record_time();
    test_game_time_initialized = 1;
    test_game_time = 100;
    test_api->enable(1);
    record_time();
    test_game_time = 110;
    record_time();
    test_game_time = 105;
    record_time();
    test_api->enable(0);
    test_game_time = 140;
    record_time();
    test_api->enable(0);
    record_queries();
    record_time();

    /* Initial mode NONE update. */
    test_game_time_initialized = 1;
    test_game_time = 200;
    test_game_paused = 0;
    test_game_speed = 1.0f;
    memset(&camera, 0, sizeof(camera));
    controls = make_control(-1, 0.0f);
    fill_sentinel(&result, sizeof(result), 0x51);
    call_update(&camera, &controls, &result);
    test_game_paused = 1;
    controls = make_control(-1, 0.25f);
    fill_sentinel(&result, sizeof(result), 0x52);
    call_update(&camera, &controls, &result);
    test_game_paused = 0;
}

static void scenario_point_set_and_queries(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    set_camera_point_count(4);
    set_camera_point(0, 1.5f, -2.5f, 3.25f, 0.25f, -0.5f, 0.1f, 0.9f);
    set_camera_point(1, -10.0f, 20.0f, 30.0f, 1.0f, 0.0f, 0.0f, 0.0f);
    set_camera_point(2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5707963f);
    set_camera_point(3, 5.0f, 6.0f, 7.0f, -0.75f, 0.5f, -0.25f, 1.5707964f);

    test_local_players[0] = 10;
    test_local_players[1] = NONE;
    test_local_players[2] = 30;
    test_local_players[3] = 40;
    test_game_time_initialized = 1;
    test_game_time = 50;
    test_api->enable(1);
    test_api->set(0, 0, 77);
    record_queries();
    record_time();
    test_api->set(0, 90, NONE);
    record_queries();
    record_time();
    test_api->set(1, 30, 7);
    record_queries();
    test_api->set(1, 65535, -5);
    record_queries();
    record_time();
    test_api->set(2, 1, NONE);
    record_queries();
    test_api->set(3, 32767, NONE);
    record_queries();
    test_api->set(3, 32768, 12);
    record_queries();
    record_time();

    test_api->set_absolute(0, 60);
    record_queries();
    record_time();

    /* Out-of-range point index returns the empty element. */
    test_api->set(-1, 0, NONE);
    record_queries();
    test_api->set(4, 15, 9);
    record_queries();
    test_api->set(100, 15, NONE);
    record_queries();

    test_api->set(0, 90, NONE);
    test_game_speed = 1.5f;
    controls = make_control(-1, 0.1f);
    memset(&camera, 0, sizeof(camera));
    fill_sentinel(&result, sizeof(result), 0x34);
    call_update(&camera, &controls, &result);
    test_game_speed = 0.0f;
    controls = make_control(-1, 0.2f);
    fill_sentinel(&result, sizeof(result), 0x35);
    call_update(&camera, &controls, &result);
}

static void scenario_point_boundaries(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;
    real_point3d position;
    real_vector3d forward;
    real_vector3d up;
    static const word transitions[] = {
        0, 1, 29, 30, 31, 32767, 32768, 65534, 65535,
    };
    size_t i;

    reset_host();
    test_game_time_initialized = 1;
    test_game_time = 10;
    test_api->enable(1);
    test_local_players[0] = 1;
    test_local_players[1] = 2;
    test_local_players[2] = NONE;
    test_local_players[3] = 4;
    test_observer_finished[0] = 1;
    test_observer_finished[1] = 0;
    test_observer_finished[2] = 1;
    test_observer_finished[3] = 1;

    position.x = 11.0f;
    position.y = -12.0f;
    position.z = 13.0f;
    forward.i = 0.0f;
    forward.j = 0.0f;
    forward.k = 1.0f;
    up.i = 0.0f;
    up.j = 1.0f;
    up.k = 0.0f;
    for (i = 0; i < sizeof(transitions) / sizeof(transitions[0]); i++)
    {
        test_api->set_camera_point_relative(
            &position, &forward, &up, 0.0f, transitions[i], 42);
        record_queries();
        record_time();
    }
    test_api->set_camera_point_absolute(
        &position, &forward, &up, 1.2f, 30);
    record_queries();
    record_time();

    /* FOV boundaries and clamping (spv3 off/on). */
    set_camera_point_count(4);
    set_camera_point(0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.001f);
    set_camera_point(1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5707963f);
    set_camera_point(2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5707964f);
    set_camera_point(3, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.5f);
    test_game_time = 20;
    test_spv3_active = 0;
    test_api->set(0, 30, NONE);
    test_api->set(1, 30, NONE);
    test_api->set(2, 30, NONE);
    test_api->set(3, 30, NONE);
    record_queries();
    test_spv3_active = 1;
    test_api->set(0, 30, NONE);
    test_api->set(1, 30, NONE);
    test_api->set(2, 30, NONE);
    record_queries();
    test_api->set(3, 30, NONE);
    record_queries();
    test_spv3_active = 0;

    /* Update point boundaries with valid command values. */
    position.x = -5000.0f;
    position.y = 5000.0f;
    position.z = 0.0f;
    forward.i = 1.0f;
    forward.j = 0.0f;
    forward.k = 0.0f;
    up.i = 0.0f;
    up.j = 1.0f;
    up.k = 0.0f;
    test_api->set_camera_point_relative(&position, &forward, &up,
        1.5707963f, 30, NONE);
    controls = make_control(-1, 0.0f);
    memset(&camera, 0, sizeof(camera));
    fill_sentinel(&result, sizeof(result), 0x71);
    call_update(&camera, &controls, &result);
    controls = make_control(-1, 2.0f);
    fill_sentinel(&result, sizeof(result), 0x72);
    call_update(&camera, &controls, &result);
}

static void scenario_animation_lookup(void)
{
    reset_host();
    set_animation(0, "Cam", 0);
    set_animation(1, "Track", 90);
    set_animation(2, "long_animation_name_1234567890", 29);
    set_animation(3, "Other", 30);
    set_graph(7, 1, 4);
    test_game_time_initialized = 1;
    test_game_time = 50;
    test_local_players[0] = 1;
    test_local_players[1] = 2;
    test_local_players[2] = NONE;
    test_local_players[3] = 3;
    test_observer_finished[0] = 0;
    test_observer_finished[1] = 1;
    test_observer_finished[2] = 1;
    test_observer_finished[3] = 0;
    test_api->enable(1);

    test_api->set_animation(7, "Track");
    record_queries();
    record_time();
    test_api->set_animation(7, "tRaCk");
    record_queries();
    test_api->set_animation(7, "missing");
    record_queries();
    test_api->set_animation(7, "");
    record_queries();
    test_api->set_animation(7, "Cam");
    record_queries();
    record_time();
    test_api->set_animation(7, "long_animation_name_1234567890");
    record_queries();
    test_api->set_animation(7, "long_animation_name_12345678901");
    record_queries();
    test_api->set_animation(7, "other");
    record_queries();
    test_api->set_animation(NONE, "Track");
    record_queries();
    test_api->set_animation(8, "Track");
    record_queries();
    set_graph(7, 0, 4);
    test_api->set_animation(7, "Track");
    record_queries();
    set_graph(7, 2, 4);
    test_api->set_animation(7, "Track");
    record_queries();
    set_graph(7, 1, 0);
    test_api->set_animation(7, "Track");
    record_queries();

    /* from-script behavior, including first_update restore on miss. */
    set_graph(7, 1, 4);
    test_api->set(0, 30, NONE);
    test_api->set_first_person(5);
    test_api->set_animation_from_script(7, "missing");
    record_queries();
    test_observer_finished[0] = 0;
    test_observer_finished[1] = 1;
    test_observer_finished[2] = 1;
    test_observer_finished[3] = 0;
    test_api->set_animation_from_script(7, "Track");
    record_queries();
    record_time();
    test_api->enable(0);
    test_api->set_animation_from_script(7, "Track");
    record_queries();
    test_api->set_animation_from_script(NONE, "Track");
    record_queries();
}

static void scenario_modes_and_cut_codes(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    set_camera_point_count(4);
    set_camera_point(0, 2.0f, 3.0f, 4.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    set_animation(0, "Track", 60);
    set_graph(7, 1, 1);
    test_game_time_initialized = 1;
    test_game_time = 100;
    test_local_players[0] = 1;
    test_local_players[1] = 2;
    test_local_players[2] = NONE;
    test_local_players[3] = 4;
    test_observer_finished[0] = 0;
    test_observer_finished[1] = 1;
    test_observer_finished[2] = 0;
    test_observer_finished[3] = 1;

    test_api->set_first_person(NONE);
    test_api->set_dead(NONE);
    record_queries();
    test_api->set_first_person(5);
    record_queries();
    test_api->enable(1);
    trace_u8(test_api->object_is_first_person_camera(5) ? 1 : 0);
    trace_u8(test_api->object_is_first_person_camera(6) ? 1 : 0);
    test_api->set_dead(6);
    record_queries();
    trace_u8(test_api->object_is_first_person_camera(5) ? 1 : 0);
    trace_u8(test_api->object_is_first_person_camera(6) ? 1 : 0);
    test_api->set_first_person(5);
    record_queries();
    trace_u8(test_api->object_is_first_person_camera(5) ? 1 : 0);
    test_api->enable(0);
    trace_u8(test_api->object_is_first_person_camera(5) ? 1 : 0);
    test_api->enable(1);

    test_api->set_first_person_from_script(NONE);
    record_queries();
    test_api->set_first_person_from_script(5);
    record_queries();
    test_api->enable(0);
    test_api->set_first_person_from_script(5);
    record_queries();
    test_api->enable(1);

    /* control_from_script transitions and cut codes. */
    test_api->control_from_script(1);
    record_queries();
    test_api->control_from_script(1);
    record_queries();
    test_api->control_from_script(0);
    record_queries();
    test_api->control_from_script(0);
    record_queries();
    test_api->set(0, 60, NONE);
    test_api->control_from_script(0);
    test_api->control_from_script(1);
    record_queries();
    test_observer_finished[1] = 0;
    test_api->control_from_script(0);
    record_queries();
    test_api->enable(1);

    /* set_from_script / absolute_from_script. */
    test_api->set(0, 30, 9);
    test_api->set_from_script(0, 60, 9);
    record_queries();
    test_api->set_absolute_from_script(0, 60);
    record_queries();
    test_api->enable(0);
    test_api->set_from_script(0, 60, 9);
    record_queries();
    test_api->set_absolute_from_script(0, 60);
    record_queries();
    test_api->enable(1);

    /* dead mode: first_update runs new once, then only update. */
    test_object_found = 1;
    test_object_index = 9;
    test_object.object.type = 1;
    test_api->set_dead(9);
    controls = make_control(321, 0.1f);
    memset(&camera, 0, sizeof(camera));
    fill_sentinel(&result, sizeof(result), 0x22);
    call_update(&camera, &controls, &result);
    controls = make_control(321, 0.2f);
    fill_sentinel(&result, sizeof(result), 0x23);
    call_update(&camera, &controls, &result);
    test_object_found = 0;
    controls = make_control(-7, 0.3f);
    fill_sentinel(&result, sizeof(result), 0x24);
    call_update(&camera, &controls, &result);
    test_object_found = 1;
    controls = make_control(65536 + 42, 0.4f);
    fill_sentinel(&result, sizeof(result), 0x25);
    call_update(&camera, &controls, &result);
    test_object_found = 0;
}

static void scenario_update_point_modes(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    set_camera_point_count(2);
    set_camera_point(0, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.1f);
    set_camera_point(1, -5.0f, 6.0f, 7.0f, 3.1415927f, 0.0f, 0.0f, 0.7f);
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_api->enable(1);
    test_object_found = 1;
    test_object_index = 55;
    test_object.object.bounding_sphere_center.x = 100.0f;
    test_object.object.bounding_sphere_center.y = -200.0f;
    test_object.object.bounding_sphere_center.z = 300.0f;

    test_api->set(0, 90, NONE);
    controls = make_control(-1, 0.0f);
    memset(&camera, 0, sizeof(camera));
    fill_sentinel(&result, sizeof(result), 0x10);
    call_update(&camera, &controls, &result);

    /* Point relative to an object found and not found. */
    test_api->set(0, 90, 55);
    fill_sentinel(&result, sizeof(result), 0x11);
    call_update(&camera, &controls, &result);
    test_object_found = 0;
    fill_sentinel(&result, sizeof(result), 0x12);
    call_update(&camera, &controls, &result);
    test_object_found = 1;

    /* Different forward directions and dot-sign cases. */
    test_api->set(1, 90, 55);
    fill_sentinel(&result, sizeof(result), 0x13);
    call_update(&camera, &controls, &result);
    set_camera_point(0, -10.0f, 0.0f, 0.0f, 1.5707963f, 0.0f, 0.0f, 1.0f);
    test_api->set(0, 0, 55);
    fill_sentinel(&result, sizeof(result), 0x14);
    call_update(&camera, &controls, &result);
    set_camera_point(0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    test_api->set(0, 0, 55);
    fill_sentinel(&result, sizeof(result), 0x15);
    call_update(&camera, &controls, &result);

    /* Explicit camera point relative object. */
    {
        real_point3d position;
        real_vector3d forward;
        real_vector3d up;

        position.x = 1.0f;
        position.y = 2.0f;
        position.z = 3.0f;
        forward.i = 0.0f;
        forward.j = 1.0f;
        forward.k = 0.0f;
        up.i = 0.0f;
        up.j = 0.0f;
        up.k = 1.0f;
        test_api->set_camera_point_relative(
            &position, &forward, &up, 0.0f, 30, 55);
        test_game_speed = 2.0f;
        controls = make_control(-1, 0.5f);
        fill_sentinel(&result, sizeof(result), 0x16);
        call_update(&camera, &controls, &result);
        test_game_speed = 0.0f;
        controls = make_control(-1, 0.25f);
        fill_sentinel(&result, sizeof(result), 0x17);
        call_update(&camera, &controls, &result);
    }

    /* Point mode with NULL camera (editor flying camera path). */
    test_api->set(0, 60, 55);
    test_game_paused = 1;
    controls = make_control(-1, 0.1f);
    fill_sentinel(&result, sizeof(result), 0x18);
    test_api->update(NULL, &controls, &result);
    record_command(&result);
}

static void scenario_update_animation(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    set_animation(0, "Track", 5);
    set_graph(7, 1, 1);
    set_frame(0, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(1, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(2, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    set_frame(3, 2.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 0.0f, 0.0f);
    set_frame(4, 6.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    test_frame_count = 5;
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_api->enable(1);
    memset(&camera, 0, sizeof(camera));
    controls = make_control(-1, 0.0f);

    test_api->set_animation(7, "Track");
    fill_sentinel(&result, sizeof(result), 0x40);
    call_update(&camera, &controls, &result);
    test_interpolation_enabled = 0;
    fill_sentinel(&result, sizeof(result), 0x41);
    call_update(&camera, &controls, &result);
    test_interpolation_enabled = 1;

    /* Fractional frame positions: timer 5/30 down through the animation. */
    {
        real elapsed_values[] = {
            0.0f, 1.0f / 60.0f, 0.0f, 1.0f / 60.0f,
            1.0f / 30.0f, 0.0f, 1.0f / 20.0f, 0.5f,
            1.0f, 10.0f,
        };
        size_t i;

        for (i = 0; i < sizeof(elapsed_values) / sizeof(elapsed_values[0]); i++)
        {
            fill_sentinel(&result, sizeof(result),
                (unsigned int)(0x50 + i));
            controls = make_control(-1, elapsed_values[i]);
            call_update(&camera, &controls, &result);
        }
    }

    /* Frame count 150 gives enough timer for overlapping fractional steps. */
    set_animation(0, "Track", 150);
    test_frame_count = 5;
    set_frame(0, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(1, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(2, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    set_frame(3, 2.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 0.0f, 0.0f);
    set_frame(4, 1.5f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    test_api->set_animation(7, "Track");
    {
        int step;
        for (step = 0; step < 12; step++)
        {
            fill_sentinel(&result, sizeof(result),
                (unsigned int)(0x60 + step));
            controls = make_control(-1, (real)step * (1.0f / 30.0f));
            call_update(&camera, &controls, &result);
        }
    }

    /* Frame count boundaries. */
    set_animation(0, "Track", 2);
    test_frame_count = 2;
    set_frame(0, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(1, 0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    test_api->set_animation(7, "Track");
    controls = make_control(-1, 0.01f);
    fill_sentinel(&result, sizeof(result), 0x78);
    call_update(&camera, &controls, &result);
    set_animation(0, "Track", 1);
    test_api->set_animation(7, "Track");
    fill_sentinel(&result, sizeof(result), 0x79);
    call_update(&camera, &controls, &result);
    set_animation(0, "Track", 0);
    test_api->set_animation(7, "Track");
    fill_sentinel(&result, sizeof(result), 0x7a);
    call_update(&camera, &controls, &result);

    /* Rejected interpolation: moved too far, dot too low, along zero. */
    set_animation(0, "Track", 5);
    test_frame_count = 5;
    set_frame(0, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(1, 5.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(2, 5.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(3, 5.1f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    set_frame(4, 5.2f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    test_api->set_animation(7, "Track");
    controls = make_control(-1, 1.0f / 60.0f);
    fill_sentinel(&result, sizeof(result), 0x7b);
    call_update(&camera, &controls, &result);
    controls = make_control(-1, 0.0f);
    fill_sentinel(&result, sizeof(result), 0x7c);
    call_update(&camera, &controls, &result);

    /* Negative frame count boundary. */
    set_animation(0, "Track", -1);
    test_api->set_animation(7, "Track");
    fill_sentinel(&result, sizeof(result), 0x7d);
    call_update(&camera, &controls, &result);

    /* Animation update with NULL camera. */
    set_animation(0, "Track", 5);
    test_api->set_animation(7, "Track");
    fill_sentinel(&result, sizeof(result), 0x7e);
    test_api->update(NULL, &controls, &result);
    record_command(&result);
}

static void scenario_update_first_person(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;
    static const byte extension_seed[] = { 0x91, 0x92 };

    reset_host();
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_api->enable(1);
    test_object_found = 1;
    test_object_index = 12;
    test_api->set_first_person(12);
    record_queries();

    memset(&camera, 0, sizeof(camera));
    controls = make_control(-1, 0.1f);
    fill_sentinel(&result, sizeof(result), 0x81);
    call_update(&camera, &controls, &result);
    fill_sentinel(&result, sizeof(result), (unsigned int)extension_seed[0]);
    call_update(NULL, &controls, &result);

    test_object_found = 0;
    test_game_paused = 1;
    fill_sentinel(&result, sizeof(result), 0x83);
    call_update(&camera, &controls, &result);

    test_object_found = 1;
    test_game_paused = 0;
    test_api->set_first_person(13);
    fill_sentinel(&result, sizeof(result), 0x84);
    call_update(&camera, &controls, &result);

    /* A first-person mode with no object (index NONE cannot be set through
     * set_first_person, so switch only after forcing no object). */
    test_object_found = 0;
    test_api->set_dead(14);
    fill_sentinel(&result, sizeof(result), 0x85);
    call_update(&camera, &controls, &result);
    (void)extension_seed[1];
}

static void scenario_update_dead_modes(void)
{
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;

    reset_host();
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_api->enable(1);
    test_object_found = 1;
    test_object_index = 5;
    test_api->set_dead(5);
    record_queries();

    memset(&camera, 0, sizeof(camera));
    controls = make_control(321, 0.1f);
    fill_sentinel(&result, sizeof(result), 0x21);
    call_update(&camera, &controls, &result);
    controls = make_control(-123, 0.2f);
    fill_sentinel(&result, sizeof(result), 0x22);
    call_update(&camera, &controls, &result);

    test_object_found = 0;
    controls = make_control(-7, 0.3f);
    fill_sentinel(&result, sizeof(result), 0x23);
    call_update(&camera, &controls, &result);
    test_object_found = 1;
    controls = make_control(65536 + 42, 0.4f);
    fill_sentinel(&result, sizeof(result), 0x24);
    call_update(&camera, &controls, &result);

    /* A fresh set_dead sets first_update again; a missing unit clears it. */
    test_api->set_dead(5);
    test_object_found = 0;
    controls = make_control(5, 0.5f);
    fill_sentinel(&result, sizeof(result), 0x25);
    call_update(&camera, &controls, &result);
    test_object_found = 1;
    fill_sentinel(&result, sizeof(result), 0x26);
    call_update(&camera, &controls, &result);

    /* Dead mode after set_dead with a unit not present, then present. */
    test_api->set_dead(99);
    test_object_index = 99;
    test_object_found = 1;
    controls = make_control(INT32_MIN, -0.25f);
    fill_sentinel(&result, sizeof(result), 0x27);
    call_update(&camera, &controls, &result);
}

static uint32_t random_next(uint32_t *state)
{
    uint32_t value = *state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static real random_real(uint32_t *state, real lower, real upper)
{
    uint32_t sample = random_next(state) % 20001u;

    return lower + (upper - lower) * ((real)sample / 20000.0f);
}

static void scenario_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    struct dead_camera camera;
    struct camera_control controls;
    struct scripted_camera_command result;
    int32_t step;

    reset_host();
    set_camera_point_count(4);
    set_graph(7, 1, 2);
    set_animation(0, "Walk", 5);
    set_animation(1, "Run", 90);
    set_frame(0, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(1, 0.7f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(2, 1.4f, 0.2f, 0.0f, 0.8f, 0.6f, 0.0f,
        0.0f, 1.0f, 0.0f);
    set_frame(3, 2.0f, 0.3f, 0.0f, 0.6f, 0.8f, 0.0f,
        0.0f, 0.0f, 1.0f);
    set_frame(4, 2.5f, 0.4f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f);
    test_frame_count = 5;
    test_game_time_initialized = 1;
    test_game_time = 0;
    test_game_speed = 1.0f;
    test_local_players[0] = 1;
    test_local_players[1] = NONE;
    test_local_players[2] = 3;
    test_local_players[3] = 4;
    test_observer_finished[0] = 1;
    test_observer_finished[1] = 0;
    test_observer_finished[2] = 1;
    test_observer_finished[3] = 0;
    test_api->enable(1);
    test_object_found = 0;
    memset(&camera, 0, sizeof(camera));

    for (step = 0; step < 400; step++)
    {
        uint32_t choice = random_next(&random) % 13;
        int32_t point_index = (int32_t)(random_next(&random) % 4);
        real x = random_real(&random, -100.0f, 100.0f);
        real y = random_real(&random, -100.0f, 100.0f);
        real z = random_real(&random, -100.0f, 100.0f);
        real yaw = random_real(&random, -3.0f, 3.0f);
        real pitch = random_real(&random, -1.4f, 1.4f);
        real roll = random_real(&random, -1.4f, 1.4f);
        real fov = random_real(&random, 0.001f, 1.5707963f);

        set_camera_point(point_index, x, y, z, yaw, pitch, roll,
            (random_next(&random) & 1) != 0 ? fov : 0.0f);
        test_game_time += (int32_t)(random_next(&random) % 3);
        test_game_time_initialized = (random_next(&random) & 3) != 0;
        test_game_paused = (random_next(&random) & 1) != 0;
        test_game_speed = ((random_next(&random) % 5)) == 0
            ? 0.0f : random_real(&random, -1.0f, 4.0f);
        test_spv3_active = (random_next(&random) & 3) == 0;
        test_interpolation_enabled = (random_next(&random) & 1) != 0;
        test_object_found = (random_next(&random) & 1) != 0;
        test_object_index = (int32_t)(random_next(&random) % 20);
        test_object.object.bounding_sphere_center.x = x;
        test_object.object.bounding_sphere_center.y = y;
        test_object.object.bounding_sphere_center.z = z;

        switch (choice)
        {
        case 0:
        case 1:
            test_api->enable((random_next(&random) & 1) != 0);
            break;
        case 2:
            test_api->set((short)point_index,
                (word)(random_next(&random) & 0xffff),
                test_object_found ? test_object_index : NONE);
            break;
        case 3:
            test_api->set_absolute((short)point_index,
                (word)(random_next(&random) & 0xffff));
            break;
        case 4:
        {
            real_point3d position;
            real_vector3d forward;
            real_vector3d up;
            real angle = yaw;
            real cosine_pitch = (real)test_cos((double)pitch);

            position.x = x;
            position.y = y;
            position.z = z;
            forward.i = (real)test_cos((double)angle) * cosine_pitch;
            forward.j = (real)test_sin((double)angle) * cosine_pitch;
            forward.k = (real)test_sin((double)pitch);
            up.i = 0.0f;
            up.j = 1.0f;
            up.k = 0.0f;
            test_api->set_camera_point_relative(
                &position, &forward, &up, fov,
                (word)(random_next(&random) & 0xffff),
                test_object_found ? test_object_index : NONE);
            break;
        }
        case 5:
        {
            static const char *names[] = {
                "Walk", "walk", "Run", "missing", "",
            };
            const char *name = names[random_next(&random) % 5];

            test_api->set_animation(
                (random_next(&random) & 1) != 0 ? 7 : 8, name);
            break;
        }
        case 6:
        {
            static const char *names[] = {
                "Walk", "rUn", "missing", "",
            };
            const char *name = names[random_next(&random) % 4];

            test_api->set_animation_from_script(
                (random_next(&random) & 1) != 0 ? 7 : 8, name);
            break;
        }
        case 7:
            test_api->set_first_person(
                (random_next(&random) & 3) == 0 ? NONE : test_object_index);
            break;
        case 8:
            test_api->set_dead(
                (random_next(&random) & 3) == 0 ? NONE : test_object_index);
            break;
        case 9:
            test_api->set_first_person_from_script(
                (random_next(&random) & 3) == 0 ? NONE : test_object_index);
            break;
        case 10:
            test_api->control_from_script((random_next(&random) & 1) != 0);
            break;
        case 11:
        {
            real_point3d position;
            real_vector3d forward;
            real_vector3d up;

            position.x = x;
            position.y = y;
            position.z = z;
            forward.i = 1.0f;
            forward.j = 0.0f;
            forward.k = 0.0f;
            up.i = 0.0f;
            up.j = 1.0f;
            up.k = 0.0f;
            test_api->set_camera_point_absolute(
                &position, &forward, &up, fov,
                (word)(random_next(&random) & 0xffff));
            break;
        }
        case 12:
            controls = make_control(
                (int32_t)random_next(&random),
                random_real(&random, 0.0f, 0.5f));
            fill_sentinel(&result, sizeof(result),
                (unsigned int)(0x20 + (step & 0x1f)));
            if ((random_next(&random) & 3) == 0)
            {
                test_api->update(NULL, &controls, &result);
                record_command(&result);
            }
            else
                call_update(&camera, &controls, &result);
            break;
        default:
            break;
        }
        if ((step % 7) == 0)
        {
            record_queries();
            record_time();
        }
    }
    record_queries();
    record_time();
}

/* ---------- driver ---------- */

struct scenario_entry
{
    const char *name;
    void (*run)(void);
};

static const struct scenario_entry scenarios[] =
{
    { "initial and enable", scenario_initial_and_enable },
    { "point set and queries", scenario_point_set_and_queries },
    { "point boundaries", scenario_point_boundaries },
    { "animation lookup", scenario_animation_lookup },
    { "modes and cut codes", scenario_modes_and_cut_codes },
    { "update point modes", scenario_update_point_modes },
    { "update animation", scenario_update_animation },
    { "update first person", scenario_update_first_person },
    { "update dead modes", scenario_update_dead_modes },
    { "random differential", scenario_random_differential },
};

struct captured_trace
{
    byte *data;
    size_t size;
    int status;
};

static struct captured_trace capture_child(
    const struct scripted_camera_api *api, void (*run)(void))
{
    int descriptors[2];
    pid_t child;
    struct captured_trace result;
    byte buffer[4096];

    memset(&result, 0, sizeof(result));
    if (pipe(descriptors) != 0)
        abort();
    child = fork();
    if (child < 0)
        abort();
    if (child == 0)
    {
        close(descriptors[0]);
        trace_fd = descriptors[1];
        test_api = api;
        run();
        close(descriptors[1]);
        _exit(0);
    }
    close(descriptors[1]);
    for (;;)
    {
        ssize_t got = read(descriptors[0], buffer, sizeof(buffer));

        if (got < 0)
            abort();
        if (got == 0)
            break;
        result.data = (byte *)realloc(result.data, result.size + (size_t)got);
        if (result.data == NULL)
            abort();
        memcpy(result.data + result.size, buffer, (size_t)got);
        result.size += (size_t)got;
    }
    close(descriptors[0]);
    if (waitpid(child, &result.status, 0) != child)
        abort();
    return result;
}

int main(void)
{
    size_t scenario_index;

    for (scenario_index = 0;
        scenario_index < sizeof(scenarios) / sizeof(scenarios[0]);
        scenario_index++)
    {
        const struct scenario_entry *entry = &scenarios[scenario_index];
        struct captured_trace reference = capture_child(
            &reference_api, entry->run);
        struct captured_trace adapter = capture_child(
            &adapter_api, entry->run);

        if (!WIFEXITED(reference.status) ||
            WEXITSTATUS(reference.status) != 0)
        {
            fprintf(stderr,
                "camera_scripting %s: reference child failed (status %d)\n",
                entry->name, reference.status);
            return 1;
        }
        if (!WIFEXITED(adapter.status) ||
            WEXITSTATUS(adapter.status) != 0)
        {
            fprintf(stderr,
                "camera_scripting %s: adapter child failed (status %d)\n",
                entry->name, adapter.status);
            return 1;
        }
        if (reference.size != adapter.size ||
            (reference.size != 0 &&
             memcmp(reference.data, adapter.data, reference.size) != 0))
        {
            size_t limit = reference.size < adapter.size
                ? reference.size : adapter.size;
            size_t offset;

            for (offset = 0; offset < limit; offset++)
            {
                if (reference.data[offset] != adapter.data[offset])
                    break;
            }
            fprintf(stderr,
                "camera_scripting %s: trace mismatch reference=%zu adapter=%zu at byte %zu\n",
                entry->name, reference.size, adapter.size, offset);
            if (offset < limit)
            {
                size_t show = limit - offset < 16 ? limit - offset : 16;
                size_t i;

                fprintf(stderr, "  reference:");
                for (i = 0; i < show; i++)
                    fprintf(stderr, " %02x", reference.data[offset + i]);
                fprintf(stderr, "\n  adapter  :");
                for (i = 0; i < show; i++)
                    fprintf(stderr, " %02x", adapter.data[offset + i]);
                fprintf(stderr, "\n");
            }
            free(reference.data);
            free(adapter.data);
            return 1;
        }
        free(reference.data);
        free(adapter.data);
    }
    printf("camera_scripting differential ok (%zu scenarios)\n",
        sizeof(scenarios) / sizeof(scenarios[0]));
    return 0;
}
