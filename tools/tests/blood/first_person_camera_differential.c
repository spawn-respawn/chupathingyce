#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../games/halo_blood/camera/first_person_camera_abi.h"
#undef vsnprintf /* Use libc, not the port's formatting shim. */
#undef fprintf

/* Self-contained mirrors of the Halo layouts the untouched C reference and
 * the adapter exchange with host stubs. Offsets are pinned against the real
 * headers by the assertions below. */
typedef float real;
typedef unsigned char byte;
typedef unsigned char boolean;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef NONE
#define NONE (-1)
#endif

#define TEST_PI 3.14159265358979323846f
#define TEST_DEGREES_TO_RADIANS(angle) ((real)(((real)(angle)) * TEST_PI / 180.f))
#define TEST_FLAG_FIRST_PERSON_CAMERA 7u
#define TEST_FLAG_SEAT_GUNNER 3u
#define TEST_SEAT_FIRST_PERSON_BIT (1u << TEST_FLAG_FIRST_PERSON_CAMERA)
#define TEST_SEAT_GUNNER_BIT (1u << TEST_FLAG_SEAT_GUNNER)

typedef struct
{
    real x;
    real y;
    real z;
} real_point3d;

typedef struct
{
    real i;
    real j;
    real k;
} real_vector3d;

typedef struct
{
    real scale;
    real_vector3d forward;
    real_vector3d left;
    real_vector3d up;
    real_point3d position;
} real_matrix4x3;

struct camera_command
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
};

struct first_person_camera
{
    real field_of_view;
};

struct camera_action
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

struct tag_block
{
    int32_t count;
    uint32_t address;
    uint32_t definition;
};

struct unit_seat
{
    uint32_t flags;
    byte tail[280];
};

typedef char real_point3d_size_check[sizeof(real_point3d) == 12 ? 1 : -1];
typedef char real_vector3d_size_check[sizeof(real_vector3d) == 12 ? 1 : -1];
typedef char real_matrix4x3_size_check[sizeof(real_matrix4x3) == 52 ? 1 : -1];
typedef char camera_command_size_check[sizeof(struct camera_command) == 76 ? 1 : -1];

typedef char command_abi_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char point_abi_size_check[
    sizeof(struct chupa_halo_camera_point3) == sizeof(real_point3d) ? 1 : -1];
typedef char vector_abi_size_check[
    sizeof(struct chupa_halo_camera_vector3) == sizeof(real_vector3d) ? 1 : -1];
typedef char action_size_check[
    sizeof(struct chupa_halo_first_person_camera_action) ==
    sizeof(struct camera_action) ? 1 : -1];
typedef char camera_size_check[
    sizeof(struct chupa_halo_first_person_camera) ==
    sizeof(struct first_person_camera) ? 1 : -1];
typedef char result_size_check[
    sizeof(struct chupa_halo_first_person_camera_result) ==
    sizeof(struct first_person_camera_result) ? 1 : -1];
typedef char result_command_offset_check[
    offsetof(struct chupa_halo_first_person_camera_result, command) ==
    offsetof(struct first_person_camera_result, command) ? 1 : -1];
typedef char result_reserved4c_offset_check[
    offsetof(struct chupa_halo_first_person_camera_result, reserved_4c) ==
    offsetof(struct first_person_camera_result, reserved4C) ? 1 : -1];
typedef char result_field4f_offset_check[
    offsetof(struct chupa_halo_first_person_camera_result, field_4f) ==
    offsetof(struct first_person_camera_result, field_4F) ? 1 : -1];
typedef char result_reserved50_offset_check[
    offsetof(struct chupa_halo_first_person_camera_result, reserved_50) ==
    offsetof(struct first_person_camera_result, reserved50) ? 1 : -1];
typedef char result_transition_offset_check[
    offsetof(struct chupa_halo_first_person_camera_result, transition_time) ==
    offsetof(struct first_person_camera_result, transition_time) ? 1 : -1];
typedef char unit_data_size_check[
    sizeof(struct chupa_halo_first_person_unit_data) == 112 ? 1 : -1];
typedef char update_input_size_check[
    sizeof(struct chupa_halo_first_person_camera_update_input) == 20 ? 1 : -1];
typedef char tag_block_size_check[sizeof(struct tag_block) == 12 ? 1 : -1];
typedef char unit_seat_size_check[sizeof(struct unit_seat) == 284 ? 1 : -1];

/* Partial mirrors of objects/objects.h, units/units.h and
 * units/unit_definitions.h for the fields first_person_camera.c reads. */
struct object_marker
{
    int16_t node_index;
    uint16_t pad;
    real_matrix4x3 node_matrix;
    real_matrix4x3 matrix;
};

typedef char object_marker_size_check[sizeof(struct object_marker) == 108 ? 1 : -1];
typedef char object_marker_matrix_offset_check[
    offsetof(struct object_marker, matrix) == 56 ? 1 : -1];
typedef char object_marker_matrix_position_offset_check[
    offsetof(struct object_marker, matrix.position) == 96 ? 1 : -1];

struct unit_object_mirror
{
    byte pad_to_position[8];
    real_point3d position;
    byte pad_to_forward[12];
    real_vector3d forward;
    real_vector3d up;
    byte pad_to_parent[144];
    int32_t parent_object_index;
    byte tail[212];
};

struct unit_unit_mirror
{
    byte pad_to_aiming[72];
    real_vector3d aiming_vector;
    byte pad_to_parent_seat[168];
    int16_t parent_seat_index;
    byte tail[386];
};

struct unit_datum
{
    int32_t definition_index;
    struct unit_object_mirror object;
    struct unit_unit_mirror unit;
};

typedef char unit_datum_size_check[sizeof(struct unit_datum) == 1060 ? 1 : -1];
typedef char unit_datum_object_offset_check[
    offsetof(struct unit_datum, object) == 4 ? 1 : -1];
typedef char unit_datum_unit_offset_check[
    offsetof(struct unit_datum, unit) == 420 ? 1 : -1];
typedef char unit_datum_position_offset_check[
    offsetof(struct unit_datum, object.position) == 12 ? 1 : -1];
typedef char unit_datum_forward_offset_check[
    offsetof(struct unit_datum, object.forward) == 36 ? 1 : -1];
typedef char unit_datum_up_offset_check[
    offsetof(struct unit_datum, object.up) == 48 ? 1 : -1];
typedef char unit_datum_parent_offset_check[
    offsetof(struct unit_datum, object.parent_object_index) == 204 ? 1 : -1];
typedef char unit_datum_aiming_offset_check[
    offsetof(struct unit_datum, unit.aiming_vector) == 492 ? 1 : -1];
typedef char unit_datum_seat_offset_check[
    offsetof(struct unit_datum, unit.parent_seat_index) == 672 ? 1 : -1];

struct unit_definition
{
    byte bytes[752];
};

typedef char unit_definition_size_check[sizeof(struct unit_definition) == 752 ? 1 : -1];

static struct tag_block *unit_definition_seats(struct unit_definition *definition)
{
    return (struct tag_block *)(void *)(definition->bytes + 740);
}

static struct tag_block const *unit_definition_seats_const(
    struct unit_definition const *definition)
{
    return (struct tag_block const *)(void const *)(definition->bytes + 740);
}

static void fail_check(const char *expression, const char *label, int line)
{
    fprintf(stderr, "first person camera differential check failed at line %d "
                    "(%s): %s\n", line, label ? label : "", expression);
    abort();
}

#define check(expr) do { if (!(expr)) fail_check(#expr, label, __LINE__); } while (0)

void ref_first_person_camera_new(struct first_person_camera *camera);
void ref_first_person_camera_deterministic(
    int32_t unit_index, real_point3d *position, real_vector3d *forward);
void ref_first_person_camera_fake(
    int32_t unit_index, struct camera_command *result);
void ref_first_person_camera_update(
    struct first_person_camera *camera,
    struct camera_action const *action,
    struct first_person_camera_result *result);

void first_person_camera_new(struct first_person_camera *camera);
void first_person_camera_deterministic(
    int32_t unit_index, real_point3d *position, real_vector3d *forward);
void first_person_camera_fake(
    int32_t unit_index, struct camera_command *result);
void first_person_camera_update(
    struct first_person_camera *camera,
    struct camera_action const *action,
    struct first_person_camera_result *result);

/* ---------- host state and effect log ---------- */

#define TEST_SLOT_CAPACITY 8
#define TEST_DEFINITION_COUNT 4
#define TEST_SEAT_COUNT 2
#define TEST_HOST_CALL_CAPACITY 128
#define TEST_ASSERT_CAPACITY 8

struct test_slot
{
    int used;
    int32_t index;
    struct unit_datum datum;
    real_point3d camera_position;
    real_vector3d velocity;
};

static struct test_slot test_slots[TEST_SLOT_CAPACITY];
static int test_slot_count;
static struct unit_datum test_fallback_unit;
static struct unit_definition test_definitions[TEST_DEFINITION_COUNT];
static struct unit_seat test_seats[TEST_DEFINITION_COUNT][TEST_SEAT_COUNT];
static struct unit_seat test_fallback_seat;
static int test_seat_counts[TEST_DEFINITION_COUNT];
static real_point3d test_default_camera_position;
static real_vector3d test_angular_velocity;
static struct object_marker test_marker;
static int test_marker_found;
static int32_t test_player_unit[4];
static real_vector3d test_facing_direction[4];
static real test_field_of_view[4];

enum host_call_kind
{
    host_call_object_get = 1,
    host_call_object_try_get,
    host_call_unit_camera_position,
    host_call_object_velocities,
    host_call_tag_get,
    host_call_tag_block_get,
    host_call_marker_by_name,
    host_call_player_unit_index,
    host_call_player_facing_direction,
    host_call_player_field_of_view,
};

struct host_call
{
    int kind;
    int32_t a;
    int32_t b;
    int32_t c;
    char text[32];
};

struct assert_record
{
    char information[256];
    char file[128];
    int32_t line;
    boolean fatal;
};

struct log_snapshot
{
    int host_count;
    struct host_call host[TEST_HOST_CALL_CAPACITY];
    int assert_count;
    struct assert_record asserts[TEST_ASSERT_CAPACITY];
    int exit_count;
    int32_t exits[TEST_ASSERT_CAPACITY];
};

static struct log_snapshot current_log;

static void reset_log(void)
{
    memset(&current_log, 0, sizeof current_log);
}

static void record_host_call(int kind, int32_t a, int32_t b, int32_t c,
                             const char *text)
{
    if (current_log.host_count < TEST_HOST_CALL_CAPACITY)
    {
        struct host_call *call = &current_log.host[current_log.host_count++];

        call->kind = kind;
        call->a = a;
        call->b = b;
        call->c = c;
        if (text != NULL)
        {
            size_t index = 0;

            for (; index + 1 < sizeof call->text && text[index] != '\0'; ++index)
                call->text[index] = text[index];
            call->text[index] = '\0';
        }
    }
}

static void capture_log(struct log_snapshot *snapshot)
{
    *snapshot = current_log;
}

char temporary[256];

char *csprintf(char *buffer, char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    if (buffer != NULL)
        vsnprintf(buffer, 256, format, arguments);
    va_end(arguments);
    return buffer;
}

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream;
    (void)format;
    return 0;
}

void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
    if (current_log.assert_count < TEST_ASSERT_CAPACITY)
    {
        struct assert_record *record =
            &current_log.asserts[current_log.assert_count++];

        if (information != NULL)
        {
            size_t index = 0;

            for (; index + 1 < sizeof record->information &&
                information[index] != '\0'; ++index)
                record->information[index] = information[index];
            record->information[index] = '\0';
        }
        if (file != NULL)
        {
            size_t index = 0;

            for (; index + 1 < sizeof record->file &&
                file[index] != '\0'; ++index)
                record->file[index] = file[index];
            record->file[index] = '\0';
        }
        record->line = line;
        record->fatal = fatal;
    }
}

void system_exit(int32_t code)
{
    if (current_log.exit_count < TEST_ASSERT_CAPACITY)
        current_log.exits[current_log.exit_count++] = code;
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

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;

static struct test_slot *find_slot(int32_t index)
{
    int index_loop;

    for (index_loop = 0; index_loop < test_slot_count; ++index_loop)
    {
        if (test_slots[index_loop].used &&
            test_slots[index_loop].index == index)
            return &test_slots[index_loop];
    }
    return NULL;
}

static struct test_slot *add_slot(int32_t index)
{
    struct test_slot *slot;

    if (test_slot_count >= TEST_SLOT_CAPACITY)
    {
        fprintf(stderr, "first person camera differential: slot capacity\n");
        abort();
    }
    slot = &test_slots[test_slot_count++];
    memset(slot, 0, sizeof *slot);
    slot->used = 1;
    slot->index = index;
    slot->datum.object.parent_object_index = NONE;
    slot->datum.unit.parent_seat_index = NONE;
    return slot;
}

static int player_slot(short local_player_index)
{
    return ((unsigned int)(int)local_player_index) & 3u;
}

void *object_get_and_verify_type(int32_t object_index,
                                 uint32_t valid_type_flags)
{
    struct test_slot *slot;

    record_host_call(host_call_object_get, object_index,
        (int32_t)valid_type_flags, 0, NULL);
    (void)valid_type_flags;
    slot = find_slot(object_index);
    if (slot != NULL)
        return &slot->datum;
    return &test_fallback_unit;
}

void *object_try_and_get_and_verify_type(int32_t object_index,
                                         uint32_t valid_type_flags)
{
    struct test_slot *slot;

    record_host_call(host_call_object_try_get, object_index,
        (int32_t)valid_type_flags, 0, NULL);
    (void)valid_type_flags;
    slot = find_slot(object_index);
    if (slot != NULL)
        return &slot->datum;
    return NULL;
}

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    record_host_call(host_call_tag_get, group_tag, tag_index, 0, NULL);
    if (tag_index >= 0 && tag_index < TEST_DEFINITION_COUNT)
        return &test_definitions[tag_index];
    return &test_definitions[0];
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    int32_t definition_index = -1;
    int loop;

    for (loop = 0; loop < TEST_DEFINITION_COUNT; ++loop)
    {
        if (block == unit_definition_seats_const(&test_definitions[loop]))
        {
            definition_index = loop;
            break;
        }
    }
    record_host_call(host_call_tag_block_get, definition_index, index,
        element_size, NULL);
    if (definition_index >= 0 && index >= 0 &&
        index < test_seat_counts[definition_index])
        return &test_seats[definition_index][index];
    return &test_fallback_seat;
}

void unit_get_camera_position(int32_t unit_index, real_point3d *camera_position)
{
    struct test_slot *slot;

    record_host_call(host_call_unit_camera_position, unit_index, 0, 0, NULL);
    slot = find_slot(unit_index);
    *camera_position = slot != NULL
        ? slot->camera_position : test_default_camera_position;
}

void object_get_velocities(int32_t object_index,
                           real_vector3d *translational_velocity,
                           real_vector3d *angular_velocity)
{
    struct test_slot *slot;

    record_host_call(host_call_object_velocities, object_index,
        translational_velocity != NULL, angular_velocity != NULL, NULL);
    slot = find_slot(object_index);
    if (translational_velocity != NULL)
    {
        *translational_velocity = slot != NULL
            ? slot->velocity : test_zero_vector;
    }
    if (angular_velocity != NULL)
        *angular_velocity = test_angular_velocity;
}

short object_get_marker_by_name(int32_t object_index, char const *name,
                                struct object_marker *markers,
                                short maximum_marker_count)
{
    record_host_call(host_call_marker_by_name, object_index,
        maximum_marker_count, 0, name);
    if (test_marker_found && maximum_marker_count >= 1 && name != NULL &&
        strcmp(name, "primary trigger") == 0)
    {
        markers[0] = test_marker;
        return 1;
    }
    return 0;
}

int32_t player_control_get_unit_index(short local_player_index)
{
    record_host_call(host_call_player_unit_index, local_player_index, 0, 0,
        NULL);
    return test_player_unit[player_slot(local_player_index)];
}

real_vector3d *player_control_get_facing_direction(
    short local_player_index, real_vector3d *facing_direction)
{
    record_host_call(host_call_player_facing_direction, local_player_index,
        0, 0, NULL);
    if (facing_direction != NULL)
        *facing_direction = test_facing_direction[player_slot(local_player_index)];
    return facing_direction;
}

real player_control_get_field_of_view(short local_player_index)
{
    record_host_call(host_call_player_field_of_view, local_player_index, 0, 0,
        NULL);
    return test_field_of_view[player_slot(local_player_index)];
}

/* Pure math host calls stay in the reference's translation unit; the Blood
 * adapter replaces them with shared Blood math. */
static real test_magnitude_squared(real_vector3d const *v)
{
    return v->i * v->i + v->j * v->j + v->k * v->k;
}

static real test_normalize3d(real_vector3d *v)
{
    real magnitude = (real)sqrt((double)test_magnitude_squared(v));

    if (!(0.0001f > (real)fabs((double)(magnitude - 0.0f))))
    {
        v->i *= 1.0f / magnitude;
        v->j *= 1.0f / magnitude;
        v->k *= 1.0f / magnitude;
    }
    else
    {
        magnitude = 0.0f;
    }
    return magnitude;
}

static void test_cross_product3d(real_vector3d const *a,
                                 real_vector3d const *b,
                                 real_vector3d *result)
{
    real k = a->i * b->j - a->j * b->i;
    real j = a->k * b->i - a->i * b->k;
    real i = a->j * b->k - a->k * b->j;

    result->i = i;
    result->j = j;
    result->k = k;
}

void observer_up_from_forward(real_vector3d const *forward,
                              real_vector3d *up)
{
    real_vector3d right;

    right.i = forward->j;
    right.j = -forward->i;
    right.k = 0.0f;
    if (test_normalize3d(&right) == 0.0f)
    {
        right.i = 1.0f;
        right.j = right.k = 0.0f;
    }
    test_cross_product3d(&right, forward, up);
}

void matrix4x3_from_point_and_vectors(
    real_matrix4x3 *matrix, real_point3d const *point,
    real_vector3d const *forward, real_vector3d const *up)
{
    matrix->scale = 1.0f;
    matrix->forward = *forward;
    test_cross_product3d(up, forward, &matrix->left);
    matrix->up = *up;
    matrix->position = *point;
}

struct test_vec3
{
    real x;
    real y;
    real z;
};

struct test_mat3
{
    struct test_vec3 x_axis;
    struct test_vec3 y_axis;
    struct test_vec3 z_axis;
};

static struct test_vec3 test_mat3_apply(struct test_mat3 matrix,
                                        struct test_vec3 value)
{
    struct test_vec3 result;

    result.x = value.x * matrix.x_axis.x + value.y * matrix.y_axis.x +
        value.z * matrix.z_axis.x;
    result.y = value.x * matrix.x_axis.y + value.y * matrix.y_axis.y +
        value.z * matrix.z_axis.y;
    result.z = value.x * matrix.x_axis.z + value.y * matrix.y_axis.z +
        value.z * matrix.z_axis.z;
    return result;
}

static struct test_mat3 test_mat3_transpose(struct test_mat3 matrix)
{
    struct test_mat3 result;

    result.x_axis.x = matrix.x_axis.x;
    result.x_axis.y = matrix.y_axis.x;
    result.x_axis.z = matrix.z_axis.x;
    result.y_axis.x = matrix.x_axis.y;
    result.y_axis.y = matrix.y_axis.y;
    result.y_axis.z = matrix.z_axis.y;
    result.z_axis.x = matrix.x_axis.z;
    result.z_axis.y = matrix.y_axis.z;
    result.z_axis.z = matrix.z_axis.z;
    return result;
}

static struct test_mat3 test_basis(real_matrix4x3 const *matrix)
{
    struct test_mat3 basis;

    basis.x_axis.x = matrix->forward.i;
    basis.x_axis.y = matrix->forward.j;
    basis.x_axis.z = matrix->forward.k;
    basis.y_axis.x = matrix->left.i;
    basis.y_axis.y = matrix->left.j;
    basis.y_axis.z = matrix->left.k;
    basis.z_axis.x = matrix->up.i;
    basis.z_axis.y = matrix->up.j;
    basis.z_axis.z = matrix->up.k;
    return basis;
}

real_vector3d *matrix4x3_transform_normal(
    real_matrix4x3 const *matrix, real_vector3d const *normal,
    real_vector3d *result)
{
    struct test_mat3 basis = test_basis(matrix);
    struct test_vec3 value = { normal->i, normal->j, normal->k };
    struct test_vec3 transformed = test_mat3_apply(basis, value);

    result->i = transformed.x;
    result->j = transformed.y;
    result->k = transformed.z;
    return result;
}

real_vector3d *matrix4x3_inverse_transform_normal(
    real_matrix4x3 const *matrix, real_vector3d const *normal,
    real_vector3d *result)
{
    struct test_mat3 basis = test_basis(matrix);
    struct test_vec3 value = { normal->i, normal->j, normal->k };
    struct test_vec3 transformed =
        test_mat3_apply(test_mat3_transpose(basis), value);

    result->i = transformed.x;
    result->j = transformed.y;
    result->k = transformed.z;
    return result;
}

static void reset_host_defaults(void)
{
    int index;

    memset(test_slots, 0, sizeof test_slots);
    test_slot_count = 0;
    memset(&test_fallback_unit, 0, sizeof test_fallback_unit);
    test_fallback_unit.object.parent_object_index = NONE;
    test_fallback_unit.unit.parent_seat_index = NONE;
    memset(test_definitions, 0, sizeof test_definitions);
    memset(test_seats, 0, sizeof test_seats);
    memset(&test_fallback_seat, 0, sizeof test_fallback_seat);
    test_default_camera_position.x = 0.0f;
    test_default_camera_position.y = 0.0f;
    test_default_camera_position.z = 0.0f;
    test_angular_velocity.i = 0.0f;
    test_angular_velocity.j = 0.0f;
    test_angular_velocity.k = 0.0f;
    memset(&test_marker, 0, sizeof test_marker);
    test_marker_found = 0;
    for (index = 0; index < TEST_DEFINITION_COUNT; ++index)
    {
        struct tag_block *seats =
            unit_definition_seats(&test_definitions[index]);

        seats->count = TEST_SEAT_COUNT;
        seats->address = 1;
        test_seat_counts[index] = TEST_SEAT_COUNT;
    }
    for (index = 0; index < 4; ++index)
    {
        test_player_unit[index] = NONE;
        test_facing_direction[index].i = 0.0f;
        test_facing_direction[index].j = 1.0f;
        test_facing_direction[index].k = 0.0f;
        test_field_of_view[index] = TEST_DEGREES_TO_RADIANS(70.0f);
    }
    add_slot(NONE);
}

/* ---------- log and byte comparison ---------- */

static void fail_bytes(const char *label, const char *what,
                       const void *reference, const void *actual, size_t size)
{
    const unsigned char *a = (const unsigned char *)reference;
    const unsigned char *b = (const unsigned char *)actual;
    size_t index;

    for (index = 0; index < size; ++index)
    {
        if (a[index] != b[index])
        {
            fprintf(stderr, "first person camera differential: %s %s "
                            "mismatch at byte %zu (%02x != %02x)\n",
                label, what, index, a[index], b[index]);
            abort();
        }
    }
}

static void check_same_bytes(const char *label, const char *what,
                             const void *reference, const void *actual,
                             size_t size)
{
    if (memcmp(reference, actual, size) != 0)
        fail_bytes(label, what, reference, actual, size);
}

static void check_logs(const char *label,
                       const struct log_snapshot *expected)
{
    int index;

    if (expected->host_count != current_log.host_count)
    {
        fprintf(stderr, "first person camera differential: %s host call "
                        "count %d != %d\n", label, expected->host_count,
            current_log.host_count);
        abort();
    }
    for (index = 0; index < expected->host_count; ++index)
    {
        const struct host_call *a = &expected->host[index];
        const struct host_call *b = &current_log.host[index];

        if (a->kind != b->kind || a->a != b->a || a->b != b->b ||
            a->c != b->c || strcmp(a->text, b->text) != 0)
        {
            fprintf(stderr, "first person camera differential: %s host call "
                            "%d mismatch: (%d,%d,%d,%d,\"%s\") != "
                            "(%d,%d,%d,%d,\"%s\")\n",
                label, index, a->kind, a->a, a->b, a->c, a->text,
                b->kind, b->a, b->b, b->c, b->text);
            abort();
        }
    }
    if (expected->assert_count != current_log.assert_count ||
        expected->exit_count != current_log.exit_count)
    {
        fprintf(stderr, "first person camera differential: %s assert count "
                        "%d/%d != %d/%d\n", label, expected->assert_count,
            expected->exit_count, current_log.assert_count,
            current_log.exit_count);
        abort();
    }
    for (index = 0; index < expected->assert_count; ++index)
    {
        const struct assert_record *a = &expected->asserts[index];
        const struct assert_record *b = &current_log.asserts[index];

        if (a->line != b->line || a->fatal != b->fatal ||
            strcmp(a->file, b->file) != 0 ||
            strcmp(a->information, b->information) != 0)
        {
            fprintf(stderr, "first person camera differential: %s assert %d "
                            "mismatch: line %d/%d fatal %d/%d file \"%s\"/"
                            "\"%s\" info \"%s\"/\"%s\"\n",
                label, index, a->line, b->line, a->fatal, b->fatal,
                a->file, b->file, a->information, b->information);
            abort();
        }
    }
    for (index = 0; index < expected->exit_count; ++index)
    {
        if (expected->exits[index] != current_log.exits[index])
        {
            fprintf(stderr, "first person camera differential: %s exit %d "
                            "%d != %d\n", label, index,
                expected->exits[index], current_log.exits[index]);
            abort();
        }
    }
}

/* ---------- differential runners ---------- */

static void run_new_case(real initial_fov, uint8_t pattern, const char *label)
{
    struct first_person_camera reference;
    struct first_person_camera actual;
    struct log_snapshot expected;

    memset(&reference, pattern, sizeof reference);
    reference.field_of_view = initial_fov;
    reset_log();
    ref_first_person_camera_new(&reference);
    capture_log(&expected);

    reset_log();
    memset(&actual, pattern, sizeof actual);
    actual.field_of_view = initial_fov;
    first_person_camera_new(&actual);
    check_same_bytes(label, "new camera", &reference, &actual,
        sizeof reference);
    check(actual.field_of_view == 0.0f);
    check_logs(label, &expected);
}

static void run_deterministic_case(int32_t unit_index, const char *label)
{
    real_point3d reference_position;
    real_point3d actual_position;
    real_vector3d reference_forward;
    real_vector3d actual_forward;
    struct log_snapshot expected;

    memset(&reference_position, 0x3C, sizeof reference_position);
    memset(&reference_forward, 0x7E, sizeof reference_forward);
    reset_log();
    ref_first_person_camera_deterministic(unit_index, &reference_position,
        &reference_forward);
    capture_log(&expected);

    memset(&actual_position, 0x3C, sizeof actual_position);
    memset(&actual_forward, 0x7E, sizeof actual_forward);
    reset_log();
    first_person_camera_deterministic(unit_index, &actual_position,
        &actual_forward);
    check_same_bytes(label, "deterministic position", &reference_position,
        &actual_position, sizeof reference_position);
    check_same_bytes(label, "deterministic forward", &reference_forward,
        &actual_forward, sizeof reference_forward);
    check_logs(label, &expected);
}

static void make_preseed_command(struct camera_command *command, uint8_t value)
{
    memset(command, value, sizeof *command);
}

static void run_fake_case(int32_t unit_index,
                          struct camera_command const *preseed,
                          const char *label)
{
    struct camera_command reference = *preseed;
    struct camera_command actual = *preseed;
    struct log_snapshot expected;

    reset_log();
    ref_first_person_camera_fake(unit_index, &reference);
    capture_log(&expected);

    reset_log();
    first_person_camera_fake(unit_index, &actual);
    check_same_bytes(label, "fake command", &reference, &actual,
        sizeof reference);
    check_logs(label, &expected);
}

static void run_update_case(short local_player_index,
                            struct first_person_camera const *initial_camera,
                            struct first_person_camera_result const *preseed,
                            const char *label)
{
    struct first_person_camera reference_camera = *initial_camera;
    struct first_person_camera actual_camera = *initial_camera;
    struct first_person_camera_result reference_result = *preseed;
    struct first_person_camera_result actual_result = *preseed;
    struct camera_action action;
    struct log_snapshot expected;

    action.local_player_index = local_player_index;
    reset_log();
    ref_first_person_camera_update(&reference_camera, &action,
        &reference_result);
    capture_log(&expected);

    reset_log();
    first_person_camera_update(&actual_camera, &action, &actual_result);
    check_same_bytes(label, "update camera", &reference_camera,
        &actual_camera, sizeof reference_camera);
    check_same_bytes(label, "update result", &reference_result,
        &actual_result, sizeof reference_result);
    check_logs(label, &expected);
}

/* ---------- directed cases ---------- */

static void configure_basic_unit(int32_t unit_index, real_point3d position,
                                 real_vector3d velocity,
                                 real_vector3d aiming)
{
    struct test_slot *unit = add_slot(unit_index);

    unit->camera_position = position;
    unit->velocity = velocity;
    unit->datum.unit.aiming_vector = aiming;
    unit->datum.definition_index = 0;
}

static void configure_parent_vehicle(struct test_slot *unit,
                                     int32_t vehicle_index,
                                     int32_t definition_index,
                                     short seat_index)
{
    struct test_slot *vehicle = add_slot(vehicle_index);

    unit->datum.object.parent_object_index = vehicle_index;
    unit->datum.unit.parent_seat_index = seat_index;
    vehicle->datum.definition_index = definition_index;
    vehicle->datum.object.position.x = 10.0f;
    vehicle->datum.object.position.y = 20.0f;
    vehicle->datum.object.position.z = 30.0f;
    vehicle->datum.object.forward.i = 0.0f;
    vehicle->datum.object.forward.j = 1.0f;
    vehicle->datum.object.forward.k = 0.0f;
    vehicle->datum.object.up.i = 0.0f;
    vehicle->datum.object.up.j = 0.0f;
    vehicle->datum.object.up.k = 1.0f;
}

static void configure_marker(real_point3d position, real_vector3d forward,
                             real_vector3d up, int found)
{
    memset(&test_marker, 0, sizeof test_marker);
    test_marker.matrix.position = position;
    test_marker.matrix.forward = forward;
    test_marker.matrix.up = up;
    test_marker_found = found;
}

static void test_new_cases(void)
{
    static const real initial_fov[] = {
        0.0f, -0.0f, 0.9f, 1.5707963f, -1.0f,
    };
    size_t index;

    for (index = 0; index < sizeof initial_fov / sizeof initial_fov[0];
         ++index)
    {
        const char *label = "new boundary";
        reset_host_defaults();
        run_new_case(initial_fov[index], (uint8_t)(0x30 + index), label);
    }
}

static void test_deterministic_cases(void)
{
    const char *label;
    struct test_slot *unit;

    label = "deterministic basic";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_deterministic_case(10, label);

    label = "deterministic vehicle missing";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 2.0f, 3.0f, 4.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } });
    unit = find_slot(10);
    unit->datum.object.parent_object_index = 99;
    unit->datum.unit.parent_seat_index = 0;
    run_deterministic_case(10, label);

    label = "deterministic marker seat";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 2.0f, 3.0f, 4.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 1);
    run_deterministic_case(10, label);

    label = "deterministic marker seat flag clear";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 2.0f, 3.0f, 4.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_GUNNER_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 1);
    run_deterministic_case(10, label);

    label = "deterministic marker not found";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 2.0f, 3.0f, 4.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 0);
    run_deterministic_case(10, label);

    label = "deterministic second seat";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 2.0f, 3.0f, 4.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 1);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    test_seats[1][1].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { -4.0f, 5.0f, 6.0f } },
        (real_vector3d){ { 0.5f, 0.5f, 0.70710678f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 1);
    run_deterministic_case(10, label);

    label = "deterministic invalid sentinel unit";
    reset_host_defaults();
    unit = find_slot(NONE);
    unit->camera_position = (real_point3d){ { -3.0f, -4.0f, -5.0f } };
    unit->datum.unit.aiming_vector =
        (real_vector3d){ { 0.0f, -1.0f, 0.0f } };
    run_deterministic_case(NONE, label);

    label = "deterministic invalid sentinel marker";
    reset_host_defaults();
    unit = find_slot(NONE);
    unit->camera_position = (real_point3d){ { -3.0f, -4.0f, -5.0f } };
    unit->datum.unit.aiming_vector =
        (real_vector3d){ { 0.0f, -1.0f, 0.0f } };
    configure_parent_vehicle(unit, 100, 2, 0);
    test_seats[2][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 5000.0f, -5000.0f, 0.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 1);
    run_deterministic_case(NONE, label);
}

static void test_fake_cases(void)
{
    const char *label;
    struct test_slot *unit;
    struct camera_command preseed;

    make_preseed_command(&preseed, 0x33);
    preseed.flags = 7;
    preseed.position.x = 9.0f;
    preseed.position.y = 9.0f;
    preseed.position.z = 9.0f;
    preseed.offset.i = 1.5f;
    preseed.depth = 2.0f;
    preseed.field_of_view = 0.5f;
    preseed.timer = 4.0f;

    label = "fake basic";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake vehicle transform";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_GUNNER_BIT;
    run_fake_case(10, &preseed, label);

    label = "fake seat marker";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 1);
    run_fake_case(10, &preseed, label);

    label = "fake marker missing";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 0);
    run_fake_case(10, &preseed, label);

    label = "fake invalid sentinel unit";
    reset_host_defaults();
    unit = find_slot(NONE);
    unit->camera_position = (real_point3d){ { 100.0f, 200.0f, 300.0f } };
    unit->velocity = (real_vector3d){ { 1.0f, 2.0f, 3.0f } };
    unit->datum.unit.aiming_vector =
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } };
    run_fake_case(NONE, &preseed, label);

    label = "fake invalid zero axes";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake invalid non-unit forward";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 2.0f, 0.0f, 0.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake invalid camera position bounds";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 5001.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake invalid negative bounds";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 0.0f, -5000.5f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake invalid infinite velocity";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 1.0f / 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake boundary position 5000";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { -5000.0f, 5000.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    run_fake_case(10, &preseed, label);

    label = "fake invalid marker axes";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 3, 0);
    test_seats[3][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } }, 1);
    run_fake_case(10, &preseed, label);

    label = "fake invalid degenerate vehicle basis";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 0, 0);
    test_seats[0][0].flags = 0;
    {
        struct test_slot *vehicle = find_slot(100);

        vehicle->datum.object.forward.i = 0.0f;
        vehicle->datum.object.forward.j = 0.0f;
        vehicle->datum.object.forward.k = 0.0f;
        vehicle->datum.object.up.i = 0.0f;
        vehicle->datum.object.up.j = 0.0f;
        vehicle->datum.object.up.k = 0.0f;
    }
    run_fake_case(10, &preseed, label);
}

static void set_update_player(short local_player_index, int32_t unit_index,
                              real_vector3d facing, real fov)
{
    int slot = player_slot(local_player_index);

    test_player_unit[slot] = unit_index;
    test_facing_direction[slot] = facing;
    test_field_of_view[slot] = fov;
}

static struct first_person_camera_result make_preseed_result(
    real transition_time, boolean field_4f, uint8_t reserved_pattern)
{
    struct first_person_camera_result result;

    memset(&result, reserved_pattern, sizeof result);
    result.transition_time = transition_time;
    result.field_4F = field_4f;
    return result;
}

static void test_update_cases(void)
{
    const char *label;
    struct first_person_camera camera;
    struct first_person_camera_result preseed;
    struct test_slot *unit;

    memset(&camera, 0, sizeof camera);
    preseed = make_preseed_result(7.5f, FALSE, 0x5A);

    label = "update transition first";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.0f;
    set_update_player(2, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 0.9f);
    run_update_case(2, &camera, &preseed, label);

    label = "update transition unchanged";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.9f;
    set_update_player(2, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 0.9f);
    run_update_case(2, &camera, &preseed, label);

    label = "update transition changed";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.9f;
    set_update_player(2, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 1.1f);
    run_update_case(2, &camera, &preseed, label);

    label = "update invalid host fov zero";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.9f;
    set_update_player(1, 10, (real_vector3d){ { 1.0f, 0.0f, 0.0f } }, 0.0f);
    run_update_case(1, &camera, &preseed, label);

    label = "update invalid host fov large";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.9f;
    set_update_player(1, 10, (real_vector3d){ { 1.0f, 0.0f, 0.0f } }, 10.0f);
    run_update_case(1, &camera, &preseed, label);

    label = "update unit none preserves position velocity";
    reset_host_defaults();
    camera.field_of_view = 0.9f;
    preseed = make_preseed_result(3.0f, TRUE, 0x6B);
    preseed.command.position.x = 8.0f;
    preseed.command.position.y = 7.0f;
    preseed.command.position.z = 6.0f;
    preseed.command.velocity.i = 5.0f;
    preseed.command.velocity.j = 4.0f;
    preseed.command.velocity.k = 3.0f;
    preseed.command.depth = 2.0f;
    set_update_player(0, NONE, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 0.5f);
    run_update_case(0, &camera, &preseed, label);

    label = "update vehicle transform";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = 0;
    camera.field_of_view = 0.9f;
    set_update_player(2, 10, (real_vector3d){ { 0.6f, 0.8f, 0.0f } }, 0.9f);
    preseed = make_preseed_result(7.5f, FALSE, 0x5A);
    run_update_case(2, &camera, &preseed, label);

    label = "update seat marker";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.25f, -0.5f, 0.75f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 1, 0);
    test_seats[1][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 0.0f, 1.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } }, 1);
    camera.field_of_view = 0.9f;
    set_update_player(2, 10, (real_vector3d){ { 0.6f, 0.8f, 0.0f } }, 0.9f);
    run_update_case(2, &camera, &preseed, label);

    label = "update invalid axes with fov change";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.5f, -2.5f, 3.25f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.0f;
    set_update_player(3, 10, (real_vector3d){ { 0.0f, 0.0f, 0.0f } }, 0.9f);
    run_update_case(3, &camera, &preseed, label);

    label = "update invalid position with fov change";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 5001.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.0f;
    set_update_player(3, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 1.3f);
    run_update_case(3, &camera, &preseed, label);

    label = "update invalid velocity with fov change";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 1.0f / 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.0f;
    set_update_player(3, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 1.3f);
    run_update_case(3, &camera, &preseed, label);

    label = "update boundary position";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { -5000.0f, 5000.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    camera.field_of_view = 0.5f;
    set_update_player(0, 10, (real_vector3d){ { 1.0f, 0.0f, 0.0f } }, 0.5f);
    run_update_case(0, &camera, &preseed, label);

    label = "update invalid marker axes";
    reset_host_defaults();
    configure_basic_unit(10, (real_point3d){ { 1.0f, 2.0f, 3.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 0.0f, 0.0f, 1.0f } });
    unit = find_slot(10);
    configure_parent_vehicle(unit, 100, 2, 0);
    test_seats[2][0].flags = TEST_SEAT_FIRST_PERSON_BIT;
    configure_marker((real_point3d){ { 7.0f, 8.0f, 9.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } },
        (real_vector3d){ { 1.0f, 0.0f, 0.0f } }, 1);
    camera.field_of_view = 0.0f;
    set_update_player(1, 10, (real_vector3d){ { 0.0f, 1.0f, 0.0f } }, 0.7f);
    run_update_case(1, &camera, &preseed, label);
}

/* ---------- randomized differential ---------- */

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

static real random_angle(uint32_t *state)
{
    int32_t value = (int32_t)(next_random(state) % 62833) - 31416;

    return (real)value / 10000.0f;
}

static real random_boundary_real(uint32_t *state)
{
    switch (next_random(state) % 23u)
    {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return 5000.0f;
    case 3: return -5000.0f;
    case 4: return 5000.5f;
    case 5: return -5000.5f;
    case 6: return 5000.0005f;
    case 7: return -5000.0005f;
    case 8: return 1.0f;
    case 9: return -1.0f;
    case 10: return 0.001f;
    case 11: return 1.5707963f;
    default: return random_float(state, 8.0f);
    }
}

static real random_fov(uint32_t *state)
{
    switch (next_random(state) % 8u)
    {
    case 0: return 0.0f;
    case 1: return 0.001f;
    case 2: return 1.5707963f;
    case 3: return 1.5707964f;
    case 4: return 10.0f;
    default: return random_float(state, 2.0f);
    }
}

static void randomize_point(real_point3d *point, uint32_t *state)
{
    point->x = random_boundary_real(state);
    point->y = random_boundary_real(state);
    point->z = random_boundary_real(state);
}

static void randomize_vector(real_vector3d *vector, uint32_t *state)
{
    vector->i = random_boundary_real(state);
    vector->j = random_boundary_real(state);
    vector->k = random_boundary_real(state);
}

static void randomize_command(struct camera_command *command, uint32_t *state)
{
    command->flags = (int32_t)next_random(state);
    randomize_point(&command->position, state);
    randomize_vector(&command->offset, state);
    command->depth = random_boundary_real(state);
    command->field_of_view = random_fov(state);
    randomize_vector(&command->forward, state);
    randomize_vector(&command->up, state);
    randomize_vector(&command->velocity, state);
    command->timer = random_boundary_real(state);
}

static void randomize_result_preseed(struct first_person_camera_result *result,
                                     uint32_t *state)
{
    unsigned int index;

    randomize_command(&result->command, state);
    for (index = 0; index < sizeof result->reserved4C; ++index)
        result->reserved4C[index] = (byte)next_random(state);
    result->field_4F = (boolean)(next_random(state) & 1u);
    for (index = 0; index < sizeof result->reserved50; ++index)
        result->reserved50[index] = (byte)next_random(state);
    result->transition_time = random_boundary_real(state);
}

static void configure_random_host(uint32_t *state, int want_marker,
                                  int32_t *unit_index_out, short *player_out)
{
    struct test_slot *unit;
    struct test_slot *sentinel;
    int32_t unit_index;
    int add_vehicle;
    int parent;
    int seat_index;
    int32_t vehicle_index;

    reset_host_defaults();
    unit_index = (next_random(state) % 5u) == 0u ? NONE : 10;
    *unit_index_out = unit_index;
    *player_out = (short)(next_random(state) & 0x7fffu);
    if ((next_random(state) & 1u) != 0u)
        *player_out = (short)(-(int16_t)(*player_out));

    sentinel = find_slot(NONE);
    randomize_point(&sentinel->camera_position, state);
    randomize_vector(&sentinel->velocity, state);
    randomize_vector(&sentinel->datum.unit.aiming_vector, state);
    sentinel->datum.definition_index = 0;

    unit = add_slot(10);
    randomize_point(&unit->camera_position, state);
    randomize_vector(&unit->velocity, state);
    randomize_vector(&unit->datum.unit.aiming_vector, state);
    unit->datum.definition_index = 1;

    add_vehicle = (int)(next_random(state) & 1u);
    parent = (next_random(state) % 4u) == 0u ? 0 : 1;
    vehicle_index = 100;
    if (parent != 0)
    {
        if (unit_index == NONE)
            sentinel->datum.object.parent_object_index = vehicle_index;
        else
            unit->datum.object.parent_object_index = vehicle_index;
    }
    seat_index = (int)(next_random(state) & 1u);
    if (unit_index == NONE)
        sentinel->datum.unit.parent_seat_index = (short)seat_index;
    else
        unit->datum.unit.parent_seat_index = (short)seat_index;

    if (add_vehicle != 0)
    {
        struct test_slot *vehicle =
            add_slot(vehicle_index);

        vehicle->datum.definition_index = (int32_t)(next_random(state) % 4u);
        randomize_point(&vehicle->datum.object.position, state);
        randomize_vector(&vehicle->datum.object.forward, state);
        randomize_vector(&vehicle->datum.object.up, state);
        if ((next_random(state) & 7u) == 0u)
        {
            vehicle->datum.object.forward.i = 0.0f;
            vehicle->datum.object.forward.j = 0.0f;
            vehicle->datum.object.forward.k = 0.0f;
            vehicle->datum.object.up.i = 0.0f;
            vehicle->datum.object.up.j = 0.0f;
            vehicle->datum.object.up.k = 0.0f;
        }
    }

    {
        int definition;
        int seat;

        for (definition = 0; definition < TEST_DEFINITION_COUNT; ++definition)
        {
            for (seat = 0; seat < TEST_SEAT_COUNT; ++seat)
            {
                uint32_t flags = 0;

                if ((next_random(state) & 1u) != 0u)
                    flags |= TEST_SEAT_FIRST_PERSON_BIT;
                if ((next_random(state) & 1u) != 0u)
                    flags |= TEST_SEAT_GUNNER_BIT;
                test_seats[definition][seat].flags = flags;
            }
        }
    }

    if ((next_random(state) & 3u) != 0u)
    {
        randomize_point(&test_marker.matrix.position, state);
        randomize_vector(&test_marker.matrix.forward, state);
        randomize_vector(&test_marker.matrix.up, state);
        if ((next_random(state) & 7u) == 0u)
        {
            test_marker.matrix.forward.i = 0.0f;
            test_marker.matrix.forward.j = 0.0f;
            test_marker.matrix.forward.k = 0.0f;
            test_marker.matrix.up.i = 0.0f;
            test_marker.matrix.up.j = 0.0f;
            test_marker.matrix.up.k = 0.0f;
        }
        test_marker_found = want_marker;
    }
    else
        test_marker_found = 0;

    {
        int player;
        int32_t selected = unit_index;

        for (player = 0; player < 4; ++player)
        {
            test_player_unit[player] = selected;
            randomize_vector(&test_facing_direction[player], state);
            if ((next_random(state) & 3u) == 0u)
            {
                test_facing_direction[player].i = 0.0f;
                test_facing_direction[player].j = 0.0f;
                test_facing_direction[player].k = 0.0f;
            }
            test_field_of_view[player] = random_fov(state);
        }
    }
}

static void test_random_differential(void)
{
    uint32_t generator = UINT32_C(0x5eedf00d);
    uint32_t iteration;

    for (iteration = 0; iteration < 1024u; ++iteration)
    {
        int32_t unit_index;
        short player;
        struct camera_command fake_preseed;
        struct first_person_camera_result preseed;
        struct first_person_camera camera;
        const char *label;

        configure_random_host(&generator, (int)(next_random(&generator) & 1u),
            &unit_index, &player);

        label = "random deterministic";
        run_deterministic_case(unit_index, label);

        label = "random fake";
        randomize_command(&fake_preseed, &generator);
        run_fake_case(unit_index, &fake_preseed, label);

        label = "random update";
        camera.field_of_view = random_fov(&generator);
        randomize_result_preseed(&preseed, &generator);
        run_update_case(player, &camera, &preseed, label);

        label = "random update repeat";
        randomize_result_preseed(&preseed, &generator);
        run_update_case(player, &camera, &preseed, label);
    }
}

static void test_abi_edges(void)
{
    struct chupa_halo_first_person_camera camera;
    struct chupa_halo_first_person_camera before;
    struct chupa_halo_first_person_camera_update_input input;
    struct chupa_halo_first_person_unit_data data;
    struct chupa_halo_first_person_camera_result result;
    struct chupa_halo_camera_command command;
    uint32_t status;
    const char *label = "abi empty slices";

    memset(&camera, 0xA5, sizeof camera);
    before = camera;
    memset(&input, 0, sizeof input);
    memset(&data, 0, sizeof data);
    memset(&result, 0x5A, sizeof result);
    memset(&command, 0x5A, sizeof command);

    chupa_blood_halo_first_person_camera_new(NULL, 0);
    chupa_blood_halo_first_person_camera_new(&camera, 0);
    check(memcmp(&camera, &before, sizeof camera) == 0);

    status = chupa_blood_halo_first_person_camera_fake_checked(
        0, NULL, 0, &command, 1);
    check(status == (CHUPA_HALO_FIRST_PERSON_CAMERA_AXES_VALID |
        CHUPA_HALO_FIRST_PERSON_CAMERA_COMMAND_VALID));
    status = chupa_blood_halo_first_person_camera_fake_checked(
        0, &data, 1, NULL, 0);
    check(status == (CHUPA_HALO_FIRST_PERSON_CAMERA_AXES_VALID |
        CHUPA_HALO_FIRST_PERSON_CAMERA_COMMAND_VALID));
    status = chupa_blood_halo_first_person_camera_update_checked(
        NULL, 0, &input, 1, &data, 1, &result, 1);
    check(status == (CHUPA_HALO_FIRST_PERSON_CAMERA_AXES_VALID |
        CHUPA_HALO_FIRST_PERSON_CAMERA_COMMAND_VALID));
    chupa_blood_halo_first_person_camera_update_checked(
        &camera, 1, &input, 0, &data, 1, &result, 1);
    chupa_blood_halo_first_person_camera_update_checked(
        &camera, 1, &input, 1, &data, 1, NULL, 0);
    check(memcmp(&camera, &before, sizeof camera) == 0);
    chupa_blood_halo_first_person_camera_deterministic(
        0, NULL, 0, NULL, 0, NULL, 0);
    chupa_blood_halo_first_person_camera_fake(0, NULL, 0, NULL, 0);
    chupa_blood_halo_first_person_camera_update(
        NULL, 0, NULL, 0, NULL, 0, NULL, 0);
}

int main(void)
{
    reset_log();
    test_abi_edges();
    test_new_cases();
    test_deterministic_cases();
    test_fake_cases();
    test_update_cases();
    test_random_differential();
    puts("first_person_camera differential ok");
    return 0;
}
