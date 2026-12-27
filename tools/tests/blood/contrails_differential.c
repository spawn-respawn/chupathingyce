#include <assert.h>
#include <math.h>
#include <stdbool.h>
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
#include "effects/contrails.h"
#include "effects/contrail_definitions.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "../../../games/halo_blood/effects/contrails_abi.h"

#define MAXIMUM_CONTRAIL_INSTANCES 4
#define TEST_CONTRAIL_POINT_FLAG_NEW 1
#define TEST_CONTRAIL_POINT_FLAG_TRANSITIONING 2
#define TEST_CONTRAIL_POINT_FLAG_EXPIRED 4
#define TEST_CONTRAIL_POINT_FLAG_PROVISIONAL 8

#undef memset
#undef memcpy
#undef memcmp
#undef strcmp
#undef strcpy
#undef strncpy
#undef strcat
#undef strncat
#undef strncmp
#undef strtok
#undef strlen
#undef memmove
#undef malloc
#undef free
#undef realloc
#undef fprintf
#undef printf
#include <string.h>

/* ---------- reference and adapter entry points ---------- */

extern struct data_array *contrail_data;
extern struct data_array *contrail_point_data;
extern struct data_array *ref_contrail_data;
extern struct data_array *ref_contrail_point_data;

real ref_contrail_scale_value(real value, real scale, uint32_t flags, short flag_bit);
real ref_contrail_scale_random_value(real value, real lower_bound, real upper_bound, uint32_t flags, short flag_bit);
void ref_contrails_initialize(void);
void ref_contrails_initialize_for_new_map(void);
void ref_contrails_dispose_from_old_map(void);
void ref_contrails_dispose(void);
void ref_contrails_disconnect_from_structure_bsp(void);
void ref_contrails_reconnect_to_structure_bsp(void);
void ref_contrail_delete(int32_t contrail_index);
int32_t ref_contrail_new(int32_t definition_index, int32_t object_index, short attachment_index);
void ref_contrail_owner_collision(int32_t contrail_index, unsigned char object_dying, real dt);
void ref_contrails_update(real dt);

struct data_array *contrail_data;
struct data_array *contrail_point_data;
struct data_array *ref_contrail_data;
struct data_array *ref_contrail_point_data;

struct contrail_api {
    struct data_array **contrail_data;
    struct data_array **contrail_point_data;
    real (*scale_value)(real, real, uint32_t, short);
    real (*scale_random_value)(real, real, real, uint32_t, short);
    void (*contrails_initialize)(void);
    void (*contrails_initialize_for_new_map)(void);
    void (*contrails_dispose_from_old_map)(void);
    void (*contrails_dispose)(void);
    void (*contrails_disconnect_from_structure_bsp)(void);
    void (*contrails_reconnect_to_structure_bsp)(void);
    void (*contrail_delete)(int32_t);
    int32_t (*contrail_new)(int32_t, int32_t, short);
    void (*contrail_owner_collision)(int32_t, unsigned char, real);
    void (*contrails_update)(real);
};

static struct contrail_api ref_api = {
    &ref_contrail_data, &ref_contrail_point_data,
    ref_contrail_scale_value, ref_contrail_scale_random_value,
    ref_contrails_initialize, ref_contrails_initialize_for_new_map,
    ref_contrails_dispose_from_old_map, ref_contrails_dispose,
    ref_contrails_disconnect_from_structure_bsp,
    ref_contrails_reconnect_to_structure_bsp,
    ref_contrail_delete, ref_contrail_new,
    ref_contrail_owner_collision, ref_contrails_update,
};

static struct contrail_api adapter_api = {
    &contrail_data, &contrail_point_data,
    contrail_scale_value, contrail_scale_random_value,
    contrails_initialize, contrails_initialize_for_new_map,
    contrails_dispose_from_old_map, contrails_dispose,
    contrails_disconnect_from_structure_bsp,
    contrails_reconnect_to_structure_bsp,
    contrail_delete, contrail_new,
    contrail_owner_collision, contrails_update,
};

/* ---------- trace ---------- */

enum trace_type {
    EV_DATA_NEW,
    EV_DATA_VALID,
    EV_DATA_INVALID,
    EV_DATUM_NEW,
    EV_DATUM_DELETE,
    EV_ERROR,
    EV_OBJECT_GET,
    EV_MARKER_QUERY,
    EV_FUNCTION_VALUE,
    EV_OBJECT_VELOCITIES,
    EV_LOCATION_POINT,
    EV_LOCATION_LINE,
    EV_PHYSICS_UPDATE,
    EV_GAME_TIME,
    EV_DOUBLE_SPEED,
    EV_INTERPOLATION,
};

#define MAX_TRACE_EVENTS 8192
struct trace_event {
    int type;
    int i[6];
    float f[10];
};
static struct trace_event trace_events[MAX_TRACE_EVENTS];
static int trace_count;

static struct trace_event *trace_push(int type)
{
    if (trace_count >= MAX_TRACE_EVENTS) abort();
    struct trace_event *event = &trace_events[trace_count++];
    memset(event, 0, sizeof(*event));
    event->type = type;
    return event;
}

/* ---------- host state ---------- */

#define MAX_FAKE_POOLS 8
#define MAX_FAKE_OBJECTS 4
#define MAX_FAKE_DEFINITIONS 4
#define MAX_FAKE_SEQUENCES 8

struct fake_pool {
    struct data_array array;
    unsigned char *records;
    int capacity;
    int stride;
};
static struct fake_pool *fake_pools[MAX_FAKE_POOLS];
static int fake_pool_count;

static struct object_datum fake_objects[MAX_FAKE_OBJECTS];
static struct object_definition fake_object_definitions[MAX_FAKE_DEFINITIONS];
static struct object_attachment_definition fake_attachments[4];
static struct contrail_definition fake_contrail_definitions[MAX_FAKE_DEFINITIONS];
static struct contrail_point_state fake_contrail_states[MAX_FAKE_DEFINITIONS][4];
static struct bitmap_group fake_bitmap_groups[2];
static struct bitmap_group_sequence fake_bitmap_sequences[MAX_FAKE_SEQUENCES];
static struct point_physics_definition fake_physics_definitions[4];
static struct point_physics_definition fake_physics_zero;

static uint32_t global_local_random_seed;
static int32_t test_game_time;
static boolean test_double_speed;
static boolean test_interpolation;
static boolean g_fail_trails;
static boolean g_fail_points;

static struct object_marker test_markers[MAXIMUM_CONTRAIL_INSTANCES];
static short test_marker_count;
static real_vector3d test_object_velocity;
static boolean test_function_value_return;
static real test_function_value_written;

static int g_rng_seed = 0x12345678;
static int out_i[8];
static float out_f[8];

static int pool_kind(const struct data_array *data)
{
    if (!data) return 2;
    if (strcmp(data->name, "contrail") == 0) return 0;
    if (strcmp(data->name, "contrail point") == 0) return 1;
    return 2;
}

static struct fake_pool *find_pool(struct data_array *data)
{
    int index;
    for (index = 0; index < fake_pool_count; index++)
        if (&fake_pools[index]->array == data) return fake_pools[index];
    return NULL;
}

static void free_fake_pools(void)
{
    int index;
    for (index = 0; index < fake_pool_count; index++)
    {
        free(fake_pools[index]->records);
        free(fake_pools[index]);
    }
    fake_pool_count = 0;
    contrail_data = NULL;
    contrail_point_data = NULL;
    ref_contrail_data = NULL;
    ref_contrail_point_data = NULL;
}

/* ---------- host stubs: strings and errors ---------- */

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream; (void)format;
    return 0;
}
int32_t csstrcmp(const char *s1, const char *s2) { return strcmp(s1, s2); }
char *csstrcpy(char *destination, const char *source) { return strcpy(destination, source); }
char *csstrncpy(char *s1, const char *s2, uint32_t size) { return strncpy(s1, s2, (size_t)size); }
void *debug_malloc(unsigned int size, boolean clear, const char *file, int32_t line)
{
    (void)file; (void)line;
    return calloc(1, (size_t)size);
}
void debug_free(void *pointer, const char *file, int32_t line)
{
    (void)file; (void)line;
    free(pointer);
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
void release_assert_failed(char const *information, char const *file,
                           int32_t line, boolean fatal)
{
    (void)information; (void)file; (void)line; (void)fatal;
}
void system_exit(int32_t code) { (void)code; abort(); }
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
void error(short priority, const char *format, ...)
{
    (void)format;
    struct trace_event *event = trace_push(EV_ERROR);
    event->i[0] = (int)priority;
}
char *tag_get_name(int32_t tag_index)
{
    (void)tag_index;
    return "contrail";
}

/* ---------- host stubs: data arrays ---------- */

struct data_array *game_state_data_new(const char *name, short maximum_count, short size)
{
    struct fake_pool *pool;
    struct trace_event *event;

    event = trace_push(EV_DATA_NEW);
    event->i[0] = (strcmp(name, "contrail") == 0) ? 0 : 1;
    event->i[1] = maximum_count;
    event->i[2] = size;

    if (strcmp(name, "contrail") == 0 && g_fail_trails) return NULL;
    if (strcmp(name, "contrail point") == 0 && g_fail_points) return NULL;

    if (fake_pool_count >= MAX_FAKE_POOLS) abort();
    pool = (struct fake_pool *)calloc(1, sizeof(*pool));
    if (!pool) abort();
    pool->capacity = maximum_count;
    pool->stride = size;
    pool->records = (unsigned char *)calloc((size_t)maximum_count, (size_t)size);
    if (!pool->records) abort();
    strncpy(pool->array.name, name, TAG_STRING_LENGTH);
    pool->array.maximum_count = maximum_count;
    pool->array.size = size;
    pool->array.valid = FALSE;
    pool->array.signature = 'd@t@';
    fake_pools[fake_pool_count++] = pool;
    return &pool->array;
}

void data_make_valid(struct data_array *data)
{
    struct fake_pool *pool = find_pool(data);
    struct trace_event *event;
    if (!pool) return;
    event = trace_push(EV_DATA_VALID);
    event->i[0] = pool_kind(data);
    memset(pool->records, 0, (size_t)pool->capacity * (size_t)pool->stride);
    data->valid = TRUE;
    data->count = 0;
    data->actual_count = 0;
    data->first_free_absolute_index = 0;
    data->next_identifier = (short)(((unsigned char)data->name[0]) |
        (((unsigned char)data->name[1]) << 8) | 0x8000);
}

void data_make_invalid(struct data_array *data)
{
    struct trace_event *event;
    if (!data) return;
    event = trace_push(EV_DATA_INVALID);
    event->i[0] = pool_kind(data);
    data->valid = FALSE;
}

int32_t datum_new(struct data_array *data)
{
    struct fake_pool *pool = find_pool(data);
    struct trace_event *event;
    int slot;
    if (!pool || !data->valid) return NONE;
    for (slot = data->first_free_absolute_index; slot < pool->capacity; slot++)
    {
        short *header = (short *)(pool->records + (size_t)slot * (size_t)pool->stride);
        if (*header == 0)
        {
            short identifier = data->next_identifier;
            data->next_identifier = (short)(data->next_identifier + 1);
            if (!data->next_identifier) data->next_identifier = (short)0x8000;
            memset(header, 0, (size_t)pool->stride);
            *header = identifier;
            data->actual_count++;
            data->first_free_absolute_index = (short)(slot + 1);
            if (data->count <= slot) data->count = (short)(slot + 1);
            event = trace_push(EV_DATUM_NEW);
            event->i[0] = pool_kind(data);
            event->i[1] = slot;
            event->i[2] = identifier;
            return (int32_t)(((uint32_t)(uint16_t)identifier << 16) | (uint32_t)slot);
        }
    }
    data->first_free_absolute_index = (short)pool->capacity;
    event = trace_push(EV_DATUM_NEW);
    event->i[0] = pool_kind(data);
    event->i[1] = NONE;
    return NONE;
}

void *datum_get(struct data_array *data, int32_t index)
{
    struct fake_pool *pool = find_pool(data);
    short absolute_index = (short)index;
    short identifier = (short)(index >> 16);
    short *header;
    if (!pool || !data->valid || index == NONE) return NULL;
    if (absolute_index < 0 || absolute_index >= data->count) return NULL;
    header = (short *)(pool->records + (size_t)absolute_index * (size_t)pool->stride);
    if (*header && (!identifier || *header == identifier))
        return (void *)header;
    return NULL;
}

void datum_delete(struct data_array *data, int32_t index)
{
    struct fake_pool *pool = find_pool(data);
    short absolute_index = (short)index;
    struct trace_event *event;
    short *header;
    if (!pool || !data->valid || index == NONE) return;
    header = (short *)datum_get(data, index);
    if (!header) return;
    event = trace_push(EV_DATUM_DELETE);
    event->i[0] = pool_kind(data);
    event->i[1] = absolute_index;
    event->i[2] = *header;
    *header = 0;
    if (absolute_index < data->first_free_absolute_index)
        data->first_free_absolute_index = absolute_index;
    if ((short)(absolute_index + 1) == data->count)
    {
        int new_count = data->count;
        while (new_count > 0)
        {
            new_count--;
            if (new_count == 0) break;
            if (*(short *)(pool->records + (size_t)(new_count - 1) * (size_t)pool->stride) != 0)
                break;
        }
        data->count = (short)new_count;
    }
    data->actual_count--;
}

int32_t data_next_index(struct data_array *data, int32_t index)
{
    struct fake_pool *pool = find_pool(data);
    int absolute_index;
    if (!pool) return NONE;
    absolute_index = (index == NONE) ? 0 : (int)(short)(index + 1);
    while (absolute_index < data->count && absolute_index < pool->capacity)
    {
        short *header = (short *)(pool->records + (size_t)absolute_index * (size_t)pool->stride);
        if (*header)
            return (int32_t)(((uint32_t)(uint16_t)(*header) << 16) | (uint32_t)absolute_index);
        absolute_index++;
    }
    return NONE;
}

/* ---------- host stubs: tags and objects ---------- */

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    if (group_tag == CONTRAIL_DEFINITION_TAG)
    {
        if (tag_index >= 0 && tag_index < MAX_FAKE_DEFINITIONS)
            return &fake_contrail_definitions[tag_index];
        return NULL;
    }
    if (group_tag == OBJECT_DEFINITION_TAG)
    {
        if (tag_index >= 0 && tag_index < MAX_FAKE_DEFINITIONS)
            return &fake_object_definitions[tag_index];
        return NULL;
    }
    if (group_tag == BITMAP_GROUP_TAG)
    {
        if (tag_index >= 0 && tag_index < 2)
            return &fake_bitmap_groups[tag_index];
        return NULL;
    }
    return NULL;
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    int definition_index;
    int sequence_index;
    (void)element_size;
    for (definition_index = 0; definition_index < MAX_FAKE_DEFINITIONS; definition_index++)
    {
        if (block == &fake_object_definitions[definition_index].object.attachments)
            return (index >= 0 && index < 4) ? &fake_attachments[index] : NULL;
        if (block == &fake_contrail_definitions[definition_index].states)
            return (index >= 0 && index < 4) ? &fake_contrail_states[definition_index][index] : NULL;
    }
    for (sequence_index = 0; sequence_index < 2; sequence_index++)
    {
        if (block == &fake_bitmap_groups[sequence_index].sequences)
            return (index >= 0 && index < MAX_FAKE_SEQUENCES)
                ? &fake_bitmap_sequences[index] : NULL;
    }
    return NULL;
}

void *object_get_and_verify_type(int32_t object_index, uint32_t valid_type_flags)
{
    struct trace_event *event;
    (void)valid_type_flags;
    event = trace_push(EV_OBJECT_GET);
    event->i[0] = object_index;
    if (object_index < 0 || object_index >= MAX_FAKE_OBJECTS) return NULL;
    return &fake_objects[object_index];
}

boolean object_get_function_value(int32_t object_index, short function_index, real *value_reference)
{
    struct trace_event *event = trace_push(EV_FUNCTION_VALUE);
    event->i[0] = object_index;
    event->i[1] = function_index;
    event->i[2] = test_function_value_return ? 1 : 0;
    if (value_reference) *value_reference = test_function_value_written;
    event->f[0] = test_function_value_written;
    return test_function_value_return;
}

void object_get_velocities(int32_t object_index, real_vector3d *translational_velocity,
                           real_vector3d *angular_velocity)
{
    struct trace_event *event = trace_push(EV_OBJECT_VELOCITIES);
    event->i[0] = object_index;
    event->f[0] = test_object_velocity.i;
    event->f[1] = test_object_velocity.j;
    event->f[2] = test_object_velocity.k;
    if (translational_velocity) *translational_velocity = test_object_velocity;
    if (angular_velocity) { angular_velocity->i = 0; angular_velocity->j = 0; angular_velocity->k = 0; }
}

short object_get_marker_by_name(int32_t object_index, char const *name,
                                struct object_marker *markers, short maximum_marker_count)
{
    struct trace_event *event = trace_push(EV_MARKER_QUERY);
    short count = test_marker_count;
    short index;
    event->i[0] = object_index;
    event->i[1] = name ? (unsigned char)name[0] : 0;
    event->i[2] = count;
    event->i[3] = maximum_marker_count;
    if (count > maximum_marker_count) count = maximum_marker_count;
    for (index = 0; index < count; index++) markers[index] = test_markers[index];
    return count;
}

/* ---------- host stubs: scenario and physics ---------- */

void scenario_location_from_point(struct location *location, const real_point3d *point)
{
    struct trace_event *event = trace_push(EV_LOCATION_POINT);
    event->f[0] = point->x;
    event->f[1] = point->y;
    event->f[2] = point->z;
    location->leaf_index = (int32_t)(point->x * 3.0f) + 11;
    location->cluster_index = (int16_t)((int32_t)(point->y * 5.0f) - 7);
    location->bonus = (uint16_t)((int32_t)(point->z * 2.0f) + 13);
    event->i[0] = location->leaf_index;
    event->i[1] = location->cluster_index;
    event->i[2] = location->bonus;
}

void scenario_location_from_line(struct location *location,
                                 const struct location *start_location,
                                 const real_point3d *start_point,
                                 const real_point3d *end_point)
{
    struct trace_event *event = trace_push(EV_LOCATION_LINE);
    event->i[0] = start_location->leaf_index;
    event->i[1] = start_location->cluster_index;
    event->i[2] = start_location->bonus;
    event->f[0] = start_point->x;
    event->f[1] = start_point->y;
    event->f[2] = start_point->z;
    event->f[3] = end_point->x;
    event->f[4] = end_point->y;
    event->f[5] = end_point->z;
    location->leaf_index = (int32_t)((start_point->x + end_point->x) * 2.0f) + 3;
    location->cluster_index = (int16_t)((int32_t)((start_point->y + end_point->y) * 2.0f) + 4);
    location->bonus = (uint16_t)((int32_t)((start_point->z + end_point->z) * 2.0f) + 5);
    event->i[3] = location->leaf_index;
    event->i[4] = location->cluster_index;
    event->i[5] = location->bonus;
}

struct point_physics_definition *point_physics_definition_get_or_zero(int32_t index)
{
    if (index >= 0 && index < 4) return &fake_physics_definitions[index];
    return &fake_physics_zero;
}

uint32_t point_physics_update(uint32_t flags,
                              struct point_physics_definition const *definition,
                              struct location *location,
                              short force_weather_palette_index,
                              real_point3d *position,
                              real_vector3d *translational_velocity,
                              real_vector3d const *translational_force,
                              real_vector3d *collision_normal,
                              short *collision_material_type,
                              real radius, real dt)
{
    struct trace_event *event = trace_push(EV_PHYSICS_UPDATE);
    int definition_index = -1;
    int index;
    (void)force_weather_palette_index; (void)translational_force;
    (void)collision_normal; (void)collision_material_type;
    for (index = 0; index < 4; index++)
        if (definition == &fake_physics_definitions[index]) definition_index = index;
    event->i[0] = (int)flags;
    event->i[1] = definition_index;
    event->i[2] = location->leaf_index;
    event->i[3] = location->cluster_index;
    event->i[4] = location->bonus;
    event->f[0] = position->x;
    event->f[1] = position->y;
    event->f[2] = position->z;
    event->f[3] = translational_velocity->i;
    event->f[4] = translational_velocity->j;
    event->f[5] = translational_velocity->k;
    event->f[6] = radius;
    event->f[7] = dt;
    position->x += translational_velocity->i * dt;
    position->y += translational_velocity->j * dt;
    position->z += translational_velocity->k * dt;
    translational_velocity->k -= 0.5f * dt;
    return 0;
}

int32_t game_time_get(void)
{
    struct trace_event *event = trace_push(EV_GAME_TIME);
    event->i[0] = test_game_time;
    return test_game_time;
}

boolean game_players_are_double_speed(void)
{
    struct trace_event *event = trace_push(EV_DOUBLE_SPEED);
    event->i[0] = test_double_speed ? 1 : 0;
    return test_double_speed;
}

int halo_interpolation_enabled(void)
{
    struct trace_event *event = trace_push(EV_INTERPOLATION);
    event->i[0] = test_interpolation ? 1 : 0;
    return test_interpolation ? 1 : 0;
}

/* ---------- host stubs: deterministic random_mapping ---------- */

uint32_t *get_global_local_random_seed_address(void)
{
    return &global_local_random_seed;
}

unsigned short seed_random(uint32_t *seed)
{
    *seed = *seed * UINT32_C(1664525) + UINT32_C(1013904223);
    return (unsigned short)(*seed >> 16);
}

short seed_random_range(uint32_t *seed, short lower_bound, short upper_bound)
{
    return (short)(lower_bound + ((uint32_t)(upper_bound - lower_bound) * seed_random(seed) >> 16));
}

real real_seed_random(uint32_t *seed)
{
    return (real)seed_random(seed) / 65535.0f;
}

real real_seed_random_range(uint32_t *seed, real lower_bound, real upper_bound)
{
    real random = real_seed_random(seed);
    return lower_bound + (upper_bound - lower_bound) * random;
}

static const float test_direction_table[16][3] = {
    { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f },
    { -1.0f, 0.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, -1.0f },
    { 0.57735f, 0.57735f, 0.57735f }, { -0.57735f, 0.57735f, 0.57735f },
    { 0.57735f, -0.57735f, 0.57735f }, { 0.57735f, 0.57735f, -0.57735f },
    { -0.57735f, -0.57735f, 0.57735f }, { -0.57735f, 0.57735f, -0.57735f },
    { 0.57735f, -0.57735f, -0.57735f }, { -0.57735f, -0.57735f, -0.57735f },
    { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
};

real_vector3d *seed_random_direction3d(uint32_t *seed, real_vector3d *direction)
{
    short index = seed_random_range(seed, 0, 16);
    if (index < 0) index = 0;
    if (index >= 16) index = 15;
    direction->i = test_direction_table[index][0];
    direction->j = test_direction_table[index][1];
    direction->k = test_direction_table[index][2];
    return direction;
}

real_vector3d *seed_random_vector_in_cone3d(uint32_t *seed,
                                            real_vector3d const *axis,
                                            real inner_cone_angle,
                                            real outer_cone_angle,
                                            real_vector3d *result)
{
    real_vector3d random_direction;
    real_vector3d rotation_axis;
    real angle;
    real magnitude;
    *result = *axis;
    seed_random_direction3d(seed, &random_direction);
    rotation_axis.i = axis->j * random_direction.k - axis->k * random_direction.j;
    rotation_axis.j = axis->k * random_direction.i - axis->i * random_direction.k;
    rotation_axis.k = axis->i * random_direction.j - axis->j * random_direction.i;
    magnitude = sqrtf(rotation_axis.i * rotation_axis.i +
        rotation_axis.j * rotation_axis.j + rotation_axis.k * rotation_axis.k);
    if (magnitude > 0.0001f)
    {
        rotation_axis.i /= magnitude;
        rotation_axis.j /= magnitude;
        rotation_axis.k /= magnitude;
        angle = real_seed_random_range(seed, inner_cone_angle, outer_cone_angle);
        {
            real sine = sinf(angle);
            real cosine = cosf(angle);
            real one_minus_cosine = 1.0f - cosine;
            real dot = rotation_axis.i * result->i + rotation_axis.j * result->j +
                rotation_axis.k * result->k;
            real cross_i = rotation_axis.j * result->k - rotation_axis.k * result->j;
            real cross_j = rotation_axis.k * result->i - rotation_axis.i * result->k;
            real cross_k = rotation_axis.i * result->j - rotation_axis.j * result->i;
            result->i = result->i * cosine + cross_i * sine +
                rotation_axis.i * dot * one_minus_cosine;
            result->j = result->j * cosine + cross_j * sine +
                rotation_axis.j * dot * one_minus_cosine;
            result->k = result->k * cosine + cross_k * sine +
                rotation_axis.k * dot * one_minus_cosine;
        }
    }
    return result;
}

/* ---------- fixture setup ---------- */

static void add_default_state(int definition_index, int state_index,
                              float duration, float transition,
                              int32_t physics_index, float width)
{
    struct contrail_point_state *state = &fake_contrail_states[definition_index][state_index];
    state->duration_lower_bound = duration;
    state->duration_upper_bound = duration;
    state->transition_duration_lower_bound = transition;
    state->transition_duration_upper_bound = transition;
    state->physics.index = physics_index;
    state->width = width;
    state->scale_flags = 0;
}

static void reset_host_defaults(void)
{
    int index, definition_index, sequence_index;

    trace_count = 0;
    memset(fake_objects, 0, sizeof(fake_objects));
    memset(fake_object_definitions, 0, sizeof(fake_object_definitions));
    memset(fake_attachments, 0, sizeof(fake_attachments));
    memset(fake_contrail_definitions, 0, sizeof(fake_contrail_definitions));
    memset(fake_contrail_states, 0, sizeof(fake_contrail_states));
    memset(fake_bitmap_groups, 0, sizeof(fake_bitmap_groups));
    memset(fake_bitmap_sequences, 0, sizeof(fake_bitmap_sequences));
    memset(fake_physics_definitions, 0, sizeof(fake_physics_definitions));
    memset(&fake_physics_zero, 0, sizeof(fake_physics_zero));
    memset(test_markers, 0, sizeof(test_markers));

    global_local_random_seed = (uint32_t)g_rng_seed;
    test_game_time = 0;
    test_double_speed = FALSE;
    test_interpolation = FALSE;
    g_fail_trails = FALSE;
    g_fail_points = FALSE;
    test_marker_count = 1;
    test_object_velocity.i = 1.0f;
    test_object_velocity.j = 0.0f;
    test_object_velocity.k = 0.0f;
    test_function_value_return = TRUE;
    test_function_value_written = 1.0f;
    memset(out_i, 0, sizeof(out_i));
    memset(out_f, 0, sizeof(out_f));

    for (definition_index = 0; definition_index < MAX_FAKE_DEFINITIONS; definition_index++)
    {
        struct contrail_definition *definition = &fake_contrail_definitions[definition_index];
        definition->flags = 0;
        definition->scale_flags = 0;
        definition->point_generation_rate = 10.0f;
        definition->point_velocity_lower_bound = 4.0f;
        definition->point_velocity_upper_bound = 8.0f;
        definition->point_velocity_cone_angle = 0.2f;
        definition->point_inherited_velocity_fraction = 0.25f;
        definition->render_type = 0;
        definition->texture_repeats_u = 1.0f;
        definition->texture_repeats_v = 1.0f;
        definition->texture_animation_u = 0.5f;
        definition->texture_animation_v = 0.25f;
        definition->frames_per_second = 10.0f;
        definition->bitmap.index = 0;
        definition->first_sequence_index = 0;
        definition->sequence_count = 2;
        definition->states.count = 2;
        add_default_state(definition_index, 0, 1.0f, 0.5f, NONE, 1.0f);
        add_default_state(definition_index, 1, 0.5f, 0.25f, NONE, 2.0f);

        fake_object_definitions[definition_index].object.attachments.count = 2;
        fake_objects[definition_index].definition_index = definition_index;
        for (index = 0; index < MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT; index++)
            fake_objects[definition_index].object.attachment_indices[index] = NONE;
    }
    for (index = 0; index < 2; index++)
    {
        fake_bitmap_groups[index].sequences.count = 4;
    }
    for (sequence_index = 0; sequence_index < MAX_FAKE_SEQUENCES; sequence_index++)
        fake_bitmap_sequences[sequence_index].bitmap_count = 2;
    fake_bitmap_sequences[1].bitmap_count = 3;
    fake_bitmap_sequences[2].bitmap_count = 2;
    fake_bitmap_sequences[3].bitmap_count = 1;
    strcpy(fake_attachments[0].marker_name, "marker");
    fake_attachments[0].primary_scale_function_reference = 1;
    strcpy(fake_attachments[1].marker_name, "marker2");
    fake_attachments[1].primary_scale_function_reference = 1;
    strcpy(fake_attachments[2].marker_name, "marker3");
    fake_attachments[2].primary_scale_function_reference = 1;
    strcpy(fake_attachments[3].marker_name, "marker4");
    fake_attachments[3].primary_scale_function_reference = 1;

    for (definition_index = 0; definition_index < 4; definition_index++)
    {
        fake_physics_definitions[definition_index].density = 1.0f;
        fake_physics_definitions[definition_index].air_friction = 0.1f;
    }
    test_markers[0].node_index = 0;
    test_markers[0].matrix.position.x = 1.0f;
    test_markers[0].matrix.position.y = 2.0f;
    test_markers[0].matrix.position.z = 3.0f;
    test_markers[0].matrix.forward.i = 0.0f;
    test_markers[0].matrix.forward.j = 0.0f;
    test_markers[0].matrix.forward.k = 1.0f;
    test_markers[1].node_index = 1;
    test_markers[1].matrix.position.x = 4.0f;
    test_markers[1].matrix.position.y = 5.0f;
    test_markers[1].matrix.position.z = 6.0f;
    test_markers[1].matrix.forward.i = 1.0f;
    test_markers[1].matrix.forward.j = 0.0f;
    test_markers[1].matrix.forward.k = 0.0f;
    test_markers[2].node_index = 2;
    test_markers[2].matrix.position.x = 7.0f;
    test_markers[2].matrix.position.y = 8.0f;
    test_markers[2].matrix.position.z = 9.0f;
    test_markers[2].matrix.forward.i = 0.0f;
    test_markers[2].matrix.forward.j = 1.0f;
    test_markers[2].matrix.forward.k = 0.0f;
    test_markers[3].node_index = 3;
    test_markers[3].matrix.position.x = 10.0f;
    test_markers[3].matrix.position.y = 11.0f;
    test_markers[3].matrix.position.z = 12.0f;
    test_markers[3].matrix.forward.i = 0.0f;
    test_markers[3].matrix.forward.j = 0.0f;
    test_markers[3].matrix.forward.k = 1.0f;
}

static void reset_run(struct contrail_api *api)
{
    (void)api;
    free_fake_pools();
    reset_host_defaults();
}

/* ---------- snapshot and comparison ---------- */

#define MAX_SNAP_TRAILS 64
#define MAX_SNAP_POINTS 128

struct trail_snapshot {
    int live_count;
    struct { int slot; struct contrail_datum datum; } records[MAX_SNAP_TRAILS];
};
struct point_snapshot {
    int live_count;
    struct { int slot; struct contrail_point_datum point; } records[MAX_SNAP_POINTS];
};
struct pool_meta {
    int present;
    int valid;
    int count;
    int actual_count;
    int first_free;
    int next_identifier;
};

struct result {
    int event_count;
    struct trace_event events[MAX_TRACE_EVENTS];
    uint32_t rng_seed;
    struct pool_meta trail_meta;
    struct pool_meta point_meta;
    struct trail_snapshot trails;
    struct point_snapshot points;
    int out_i[8];
    float out_f[8];
};

static void capture_pool(struct data_array *data, struct pool_meta *meta)
{
    memset(meta, 0, sizeof(*meta));
    if (!data) return;
    meta->present = 1;
    meta->valid = data->valid ? 1 : 0;
    meta->count = data->count;
    meta->actual_count = data->actual_count;
    meta->first_free = data->first_free_absolute_index;
    meta->next_identifier = data->next_identifier;
}

static void capture_result(struct contrail_api *api, struct result *result)
{
    struct data_array *trail_data = *api->contrail_data;
    struct data_array *point_data = *api->contrail_point_data;
    struct fake_pool *trail_pool = find_pool(trail_data);
    struct fake_pool *point_pool = find_pool(point_data);
    int slot;

    memset(result, 0, sizeof(*result));
    result->event_count = trace_count;
    memcpy(result->events, trace_events, (size_t)trace_count * sizeof(trace_events[0]));
    result->rng_seed = global_local_random_seed;
    capture_pool(trail_data, &result->trail_meta);
    capture_pool(point_data, &result->point_meta);
    memcpy(result->out_i, out_i, sizeof(out_i));
    memcpy(result->out_f, out_f, sizeof(out_f));

    if (trail_pool)
    {
        for (slot = 0; slot < trail_pool->capacity; slot++)
        {
            short *header = (short *)(trail_pool->records + (size_t)slot * (size_t)trail_pool->stride);
            if (*header && result->trails.live_count < MAX_SNAP_TRAILS)
            {
                int at = result->trails.live_count++;
                result->trails.records[at].slot = slot;
                memcpy(&result->trails.records[at].datum, header, sizeof(struct contrail_datum));
            }
        }
    }
    if (point_pool)
    {
        for (slot = 0; slot < point_pool->capacity; slot++)
        {
            short *header = (short *)(point_pool->records + (size_t)slot * (size_t)point_pool->stride);
            if (*header && result->points.live_count < MAX_SNAP_POINTS)
            {
                int at = result->points.live_count++;
                result->points.records[at].slot = slot;
                memcpy(&result->points.records[at].point, header, sizeof(struct contrail_point_datum));
            }
        }
    }
}

static int fequal(float a, float b)
{
    float scale = 1.0f;
    if (fabsf(a) > scale) scale = fabsf(a);
    if (fabsf(b) > scale) scale = fabsf(b);
    return fabsf(a - b) <= 0.0002f * scale;
}

static void fail(const char *name, const char *detail)
{
    fprintf(stderr, "contrails differential mismatch: %s: %s\n", name, detail);
    abort();
}

static void compare_events(struct result *expected, struct result *actual, const char *name)
{
    int event_index, field;
    if (expected->event_count != actual->event_count)
    {
        fprintf(stderr, "event count expected %d actual %d\n", expected->event_count, actual->event_count);
        fail(name, "trace event count");
    }
    for (event_index = 0; event_index < expected->event_count; event_index++)
    {
        struct trace_event *a = &expected->events[event_index];
        struct trace_event *b = &actual->events[event_index];
        if (a->type != b->type)
        {
            fprintf(stderr, "event %d type expected %d actual %d\n", event_index, a->type, b->type);
            fail(name, "trace event type");
        }
        for (field = 0; field < 6; field++)
            if (a->i[field] != b->i[field])
            {
                fprintf(stderr, "event %d (%d) i[%d] expected %d actual %d\n", event_index, a->type, field, a->i[field], b->i[field]);
                fail(name, "trace event integer");
            }
        for (field = 0; field < 10; field++)
            if (!fequal(a->f[field], b->f[field]))
            {
                fprintf(stderr, "event %d (%d) f[%d] expected %.8g actual %.8g\n", event_index, a->type, field, a->f[field], b->f[field]);
                fail(name, "trace event float");
            }
    }
}

static void compare_pool_meta(struct pool_meta *a, struct pool_meta *b, const char *name, const char *which)
{
    if (a->present != b->present || a->valid != b->valid || a->count != b->count ||
        a->actual_count != b->actual_count || a->first_free != b->first_free ||
        a->next_identifier != b->next_identifier)
    {
        fprintf(stderr, "%s meta expected present=%d valid=%d count=%d actual=%d free=%d next=%d actual present=%d valid=%d count=%d actual=%d free=%d next=%d\n",
            which, a->present, a->valid, a->count, a->actual_count, a->first_free, a->next_identifier,
            b->present, b->valid, b->count, b->actual_count, b->first_free, b->next_identifier);
        fail(name, which);
    }
}

static int compare_contrail_datum(struct contrail_datum *a, struct contrail_datum *b)
{
    int index;
    if (a->identifier != b->identifier || a->flags != b->flags ||
        a->definition_index != b->definition_index || a->object_index != b->object_index ||
        a->attachment_index != b->attachment_index ||
        a->density_function_index != b->density_function_index ||
        a->sequence_index != b->sequence_index || a->frame_index != b->frame_index)
        return 0;
    if (!fequal(a->density, b->density) || !fequal(a->texture_offset_u, b->texture_offset_u) ||
        !fequal(a->texture_offset_v, b->texture_offset_v) ||
        !fequal(a->time_until_point, b->time_until_point) ||
        !fequal(a->frame_time, b->frame_time) || !fequal(a->expired_dt, b->expired_dt))
        return 0;
    for (index = 0; index < 4; index++)
        if (a->contrail_point_counts[index] != b->contrail_point_counts[index] ||
            a->first_contrail_point_indices[index] != b->first_contrail_point_indices[index])
            return 0;
    return 1;
}

static int compare_point_datum(struct contrail_point_datum *a, struct contrail_point_datum *b)
{
    if (a->identifier != b->identifier || a->flags != b->flags ||
        a->state_index != b->state_index || a->next_contrail_point_index != b->next_contrail_point_index ||
        a->location.leaf_index != b->location.leaf_index ||
        a->location.cluster_index != b->location.cluster_index ||
        a->location.bonus != b->location.bonus)
        return 0;
    return fequal(a->time, b->time) && fequal(a->delta, b->delta) &&
        fequal(a->density, b->density) && fequal(a->width, b->width) &&
        fequal(a->position.x, b->position.x) && fequal(a->position.y, b->position.y) &&
        fequal(a->position.z, b->position.z) && fequal(a->velocity.i, b->velocity.i) &&
        fequal(a->velocity.j, b->velocity.j) && fequal(a->velocity.k, b->velocity.k);
}

static void compare_result(struct result *expected, struct result *actual, const char *name)
{
    int index;
    compare_events(expected, actual, name);
    if (expected->rng_seed != actual->rng_seed)
    {
        fprintf(stderr, "rng seed expected %u actual %u\n", expected->rng_seed, actual->rng_seed);
        fail(name, "rng seed");
    }
    for (index = 0; index < 8; index++)
    {
        if (expected->out_i[index] != actual->out_i[index])
        {
            fprintf(stderr, "out_i[%d] expected %d actual %d\n", index, expected->out_i[index], actual->out_i[index]);
            fail(name, "out_i");
        }
        if (!fequal(expected->out_f[index], actual->out_f[index]))
        {
            fprintf(stderr, "out_f[%d] expected %.8g actual %.8g\n", index, expected->out_f[index], actual->out_f[index]);
            fail(name, "out_f");
        }
    }
    compare_pool_meta(&expected->trail_meta, &actual->trail_meta, name, "trail pool");
    compare_pool_meta(&expected->point_meta, &actual->point_meta, name, "point pool");
    if (expected->trails.live_count != actual->trails.live_count)
        fail(name, "trail live count");
    for (index = 0; index < expected->trails.live_count; index++)
    {
        if (expected->trails.records[index].slot != actual->trails.records[index].slot ||
            !compare_contrail_datum(&expected->trails.records[index].datum,
                                    &actual->trails.records[index].datum))
        {
            fprintf(stderr, "trail slot %d mismatch\n", expected->trails.records[index].slot);
            fail(name, "trail datum");
        }
    }
    if (expected->points.live_count != actual->points.live_count)
        fail(name, "point live count");
    for (index = 0; index < expected->points.live_count; index++)
    {
        if (expected->points.records[index].slot != actual->points.records[index].slot ||
            !compare_point_datum(&expected->points.records[index].point,
                                 &actual->points.records[index].point))
        {
            fprintf(stderr, "point slot %d mismatch\n", expected->points.records[index].slot);
            fail(name, "point datum");
        }
    }
}

typedef void (*setup_fn)(struct contrail_api *api);
typedef void (*action_fn)(struct contrail_api *api);

static struct result expected_result;
static struct result actual_result;

static void compare_case(const char *name, setup_fn setup, action_fn action)
{
    reset_run(&ref_api);
    if (setup) setup(&ref_api);
    if (action) action(&ref_api);
    capture_result(&ref_api, &expected_result);

    reset_run(&adapter_api);
    if (setup) setup(&adapter_api);
    if (action) action(&adapter_api);
    capture_result(&adapter_api, &actual_result);

    compare_result(&expected_result, &actual_result, name);
}

/* ---------- setup helpers ---------- */

static void setup_pools(struct contrail_api *api)
{
    api->contrails_initialize();
    api->contrails_initialize_for_new_map();
}

static int install_trail(struct contrail_api *api, int32_t definition_index,
                         int32_t object_index, short attachment_index)
{
    int32_t index = datum_new(*api->contrail_data);
    struct contrail_datum *trail;
    int instance;
    if (index == NONE) return NONE;
    trail = (struct contrail_datum *)datum_get(*api->contrail_data, index);
    trail->flags = 0;
    trail->definition_index = definition_index;
    trail->object_index = object_index;
    trail->attachment_index = attachment_index;
    trail->density_function_index = 0;
    trail->density = 1.0f;
    trail->sequence_index = 0;
    trail->frame_index = 0;
    trail->texture_offset_u = 0.0f;
    trail->texture_offset_v = 0.0f;
    trail->time_until_point = 0.0f;
    trail->frame_time = 0.0f;
    trail->expired_dt = 0.0f;
    for (instance = 0; instance < 4; instance++)
    {
        trail->contrail_point_counts[instance] = 0;
        trail->first_contrail_point_indices[instance] = NONE;
    }
    return index;
}

static int install_point(struct contrail_api *api, int32_t next_index,
                         float x, float y, float z, uint8_t flags)
{
    int32_t index = datum_new(*api->contrail_point_data);
    struct contrail_point_datum *point;
    if (index == NONE) return NONE;
    point = (struct contrail_point_datum *)datum_get(*api->contrail_point_data, index);
    point->flags = flags;
    point->state_index = 0;
    point->time = 0.0f;
    point->delta = 1.0f;
    point->density = 1.0f;
    point->width = 0.0f;
    point->location.leaf_index = 0;
    point->location.cluster_index = 0;
    point->location.bonus = 0;
    point->position.x = x;
    point->position.y = y;
    point->position.z = z;
    point->velocity.i = 0.0f;
    point->velocity.j = 0.0f;
    point->velocity.k = 0.0f;
    point->next_contrail_point_index = next_index;
    return index;
}

static void append_chain_point(struct contrail_api *api, int trail_index,
                               int instance, int point_index)
{
    struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
    struct contrail_point_datum *point = (struct contrail_point_datum *)datum_get(*api->contrail_point_data, point_index);
    point->next_contrail_point_index = trail->first_contrail_point_indices[instance];
    trail->first_contrail_point_indices[instance] = point_index;
    trail->contrail_point_counts[instance]++;
}

/* ---------- test cases ---------- */

static void action_scale_helpers(struct contrail_api *api)
{
    out_f[0] = api->scale_value(3.0f, 2.0f, 0, 0);
    out_f[1] = api->scale_value(3.0f, 2.0f, 1u << 0, 0);
    out_f[2] = api->scale_value(-2.5f, 4.0f, 1u << 3, 3);
    out_f[3] = api->scale_random_value(2.0f, 1.0f, 5.0f, 0, 0);
    out_f[4] = api->scale_random_value(2.0f, 1.0f, 5.0f, 3u, 0);
    out_f[5] = api->scale_random_value(2.0f, 1.0f, 5.0f, 1u << 1, 0);
}

static void setup_scale_helpers(struct contrail_api *api)
{
    (void)api;
    global_local_random_seed = 0x2468ace1u;
}

static void setup_lifecycle_success(struct contrail_api *api) { (void)api; }
static void action_lifecycle_success(struct contrail_api *api)
{
    api->contrails_initialize();
    out_i[0] = *api->contrail_data != NULL;
    out_i[1] = *api->contrail_point_data != NULL;
    api->contrails_initialize_for_new_map();
    out_i[2] = (*api->contrail_data)->valid;
    out_i[3] = (*api->contrail_point_data)->valid;
    api->contrails_dispose_from_old_map();
    out_i[4] = (*api->contrail_data)->valid;
    out_i[5] = (*api->contrail_point_data)->valid;
    api->contrails_dispose();
    out_i[6] = *api->contrail_data != NULL;
    out_i[7] = *api->contrail_point_data != NULL;
}

static void setup_lifecycle_fail_trails(struct contrail_api *api)
{
    (void)api;
    g_fail_trails = TRUE;
}
static void setup_lifecycle_fail_points(struct contrail_api *api)
{
    (void)api;
    g_fail_points = TRUE;
}
static void action_lifecycle_initialize_only(struct contrail_api *api)
{
    api->contrails_initialize();
    out_i[0] = *api->contrail_data != NULL;
    out_i[1] = *api->contrail_point_data != NULL;
}

static void setup_reconnect(struct contrail_api *api)
{
    int trail_index, point0, point1, point2;
    setup_pools(api);
    trail_index = install_trail(api, 0, 0, 0);
    point0 = install_point(api, NONE, 1.0f, 2.0f, 3.0f, 0);
    point1 = install_point(api, NONE, 4.0f, 5.0f, 6.0f, 0);
    point2 = install_point(api, NONE, 7.0f, 8.0f, 9.0f, 0);
    ((struct contrail_point_datum *)datum_get(*api->contrail_point_data, point0))->location.cluster_index = NONE;
    ((struct contrail_point_datum *)datum_get(*api->contrail_point_data, point1))->location.cluster_index = 2;
    ((struct contrail_point_datum *)datum_get(*api->contrail_point_data, point2))->location.cluster_index = 0;
    append_chain_point(api, trail_index, 0, point0);
    append_chain_point(api, trail_index, 0, point1);
    append_chain_point(api, trail_index, 1, point2);
}
static void action_reconnect(struct contrail_api *api)
{
    api->contrails_disconnect_from_structure_bsp();
    api->contrails_reconnect_to_structure_bsp();
}

static void setup_new_active_marker(struct contrail_api *api)
{
    setup_pools(api);
}
static void action_new_active_marker(struct contrail_api *api)
{
    out_i[0] = api->contrail_new(0, 0, 0);
}
static void setup_new_inactive(struct contrail_api *api)
{
    setup_pools(api);
    test_function_value_return = FALSE;
    test_function_value_written = 0.0f;
}
static void setup_new_no_markers(struct contrail_api *api)
{
    setup_pools(api);
    test_marker_count = 0;
}
static void setup_new_multi_marker(struct contrail_api *api)
{
    setup_pools(api);
    test_marker_count = 2;
    fake_contrail_definitions[0].point_velocity_cone_angle = 0.4f;
    fake_contrail_definitions[0].scale_flags = (1u << 1) | (1u << 3) | (1u << 4);
    fake_contrail_definitions[0].point_velocity_lower_bound = 2.0f;
    fake_contrail_definitions[0].point_velocity_upper_bound = 6.0f;
    test_function_value_written = 0.5f;
}
static void action_new_invalid(struct contrail_api *api)
{
    out_i[0] = api->contrail_new(NONE, 0, 0);
}

static void setup_edit_cases(struct contrail_api *api)
{
    setup_pools(api);
    fake_contrail_definitions[0].point_velocity_cone_angle = 0.3f;
    fake_contrail_definitions[0].point_generation_rate = 20.0f;
    test_function_value_written = 1.0f;
}
static void action_owner_collision_active(struct contrail_api *api)
{
    int trail_index = install_trail(api, 0, 0, 0);
    struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
    int existing = install_point(api, NONE, 0.0f, 0.0f, 0.0f, 0);
    append_chain_point(api, trail_index, 0, existing);
    trail->flags = 1;
    trail->time_until_point = 0.02f;
    test_marker_count = 1;
    test_markers[0].matrix.position.x = 5.0f;
    test_markers[0].matrix.position.y = 0.0f;
    test_markers[0].matrix.position.z = 0.0f;
    api->contrail_owner_collision(trail_index, 0, 0.2f);
    out_i[0] = trail->contrail_point_counts[0];
}
static void action_owner_collision_active_dying(struct contrail_api *api)
{
    int trail_index = install_trail(api, 0, 0, 0);
    struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
    int existing = install_point(api, NONE, 0.0f, 0.0f, 0.0f, 0);
    append_chain_point(api, trail_index, 0, existing);
    trail->flags = 1;
    trail->time_until_point = 0.02f;
    test_marker_count = 1;
    test_markers[0].matrix.position.x = 5.0f;
    test_markers[0].matrix.position.y = 0.0f;
    test_markers[0].matrix.position.z = 0.0f;
    api->contrail_owner_collision(trail_index, 1, 0.2f);
    out_i[0] = trail->contrail_point_counts[0];
    out_i[1] = trail->object_index;
}
static void action_owner_collision_inactive_dying(struct contrail_api *api)
{
    int trail_index = install_trail(api, 0, 0, 0);
    api->contrail_owner_collision(trail_index, 1, 0.25f);
    out_f[0] = ((struct contrail_datum *)datum_get(*api->contrail_data, trail_index))->expired_dt;
}
static void action_owner_collision_provisional(struct contrail_api *api)
{
    int trail_index = install_trail(api, 0, 0, 0);
    struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
    int existing = install_point(api, NONE, 1.0f, 2.0f, 3.0f,
        TEST_CONTRAIL_POINT_FLAG_PROVISIONAL);
    append_chain_point(api, trail_index, 0, existing);
    trail->flags = 0;
    ((struct contrail_point_datum *)datum_get(*api->contrail_point_data, existing))->flags =
        TEST_CONTRAIL_POINT_FLAG_PROVISIONAL;
    api->contrail_owner_collision(trail_index, 0, 0.1f);
}

static void setup_delete_chain(struct contrail_api *api)
{
    int trail_index, p0, p1, p2;
    setup_pools(api);
    trail_index = install_trail(api, 0, 0, 0);
    p0 = install_point(api, NONE, 1.0f, 0.0f, 0.0f, 0);
    p1 = install_point(api, NONE, 2.0f, 0.0f, 0.0f, 0);
    p2 = install_point(api, NONE, 3.0f, 0.0f, 0.0f, 0);
    append_chain_point(api, trail_index, 0, p0);
    append_chain_point(api, trail_index, 0, p1);
    append_chain_point(api, trail_index, 1, p2);
}
static void action_delete_chain(struct contrail_api *api)
{
    int32_t index = data_next_index(*api->contrail_data, NONE);
    out_i[0] = index;
    api->contrail_delete(index);
}

static void setup_update_active(struct contrail_api *api)
{
    int trail_index;
    setup_pools(api);
    fake_contrail_definitions[0].point_velocity_cone_angle = 0.25f;
    fake_contrail_states[0][0].physics.index = 0;
    trail_index = install_trail(api, 0, 0, 0);
    {
        struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
        trail->flags = 1;
        trail->density = 0.8f;
        trail->sequence_index = 0;
        trail->time_until_point = 0.0f;
        test_marker_count = 1;
        test_game_time = 10;
        test_double_speed = FALSE;
    }
}
static void action_update_active(struct contrail_api *api)
{
    api->contrails_update(0.05f);
    api->contrails_update(0.05f);
    test_game_time = 12;
    test_double_speed = TRUE;
    api->contrails_update(0.05f);
    test_game_time = 12;
    api->contrails_update(0.05f);
}

static void setup_update_inactive_to_active(struct contrail_api *api)
{
    int trail_index;
    setup_pools(api);
    fake_contrail_definitions[0].point_velocity_cone_angle = 0.1f;
    trail_index = install_trail(api, 0, 0, 0);
    {
        struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
        trail->flags = 0;
        trail->density = 1.0f;
        trail->sequence_index = -1;
        trail->time_until_point = 0.0f;
        test_marker_count = 1;
        test_game_time = 0;
    }
}
static void action_update_inactive_to_active(struct contrail_api *api)
{
    api->contrails_update(0.1f);
    test_game_time = 1;
    api->contrails_update(0.1f);
}

static void setup_update_provisional(struct contrail_api *api)
{
    int trail_index;
    setup_pools(api);
    test_interpolation = TRUE;
    trail_index = install_trail(api, 0, 0, 0);
    {
        struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
        trail->flags = 1;
        trail->density = 1.0f;
        trail->sequence_index = 0;
        trail->time_until_point = 0.0f;
        test_marker_count = 1;
        test_game_time = 20;
    }
    {
        int point_index = install_point(api, NONE, 1.0f, 2.0f, 3.0f,
            TEST_CONTRAIL_POINT_FLAG_EXPIRED);
        append_chain_point(api, trail_index, 0, point_index);
        {
            struct contrail_point_datum *point = (struct contrail_point_datum *)datum_get(*api->contrail_point_data, point_index);
            point->flags = 0;
            point->state_index = 0;
            point->time = 0.0f;
            point->delta = 1.0f;
        }
    }
}
static void action_update_provisional(struct contrail_api *api)
{
    test_markers[0].matrix.position.x = 10.0f;
    api->contrails_update(0.05f);
    test_markers[0].matrix.position.x = 11.0f;
    api->contrails_update(0.05f);
    api->contrails_update(0.05f);
}

static void setup_update_expire_delete(struct contrail_api *api)
{
    int trail_index;
    setup_pools(api);
    fake_contrail_definitions[0].frames_per_second = 10.0f;
    trail_index = install_trail(api, 0, NONE, 0);
    {
        struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
        trail->flags = 0;
        trail->density = 1.0f;
        trail->sequence_index = 0;
        test_game_time = 5;
    }
    {
        int point_index = install_point(api, NONE, 1.0f, 2.0f, 3.0f,
            TEST_CONTRAIL_POINT_FLAG_EXPIRED);
        append_chain_point(api, trail_index, 0, point_index);
        {
            struct contrail_point_datum *point = (struct contrail_point_datum *)datum_get(*api->contrail_point_data, point_index);
            point->flags = TEST_CONTRAIL_POINT_FLAG_EXPIRED;
            point->state_index = 1;
            point->time = 0.0f;
            point->delta = 1.0f;
        }
    }
}
static void action_update_expire_delete(struct contrail_api *api)
{
    api->contrails_update(0.5f);
    test_game_time = 6;
    api->contrails_update(0.5f);
}

static void setup_update_multi_points(struct contrail_api *api)
{
    int trail_index;
    setup_pools(api);
    fake_contrail_definitions[0].point_generation_rate = 100.0f;
    fake_contrail_definitions[0].point_velocity_cone_angle = 0.6f;
    fake_contrail_definitions[0].scale_flags = (1u << 1) | (1u << 3) | (1u << 4);
    test_marker_count = 2;
    trail_index = install_trail(api, 0, 0, 0);
    {
        struct contrail_datum *trail = (struct contrail_datum *)datum_get(*api->contrail_data, trail_index);
        trail->flags = 1;
        trail->density = 0.75f;
        trail->sequence_index = 0;
        trail->time_until_point = 0.0f;
        test_game_time = 3;
    }
    {
        int existing = install_point(api, NONE, -1.0f, -2.0f, -3.0f, 0);
        append_chain_point(api, trail_index, 0, existing);
        ((struct contrail_point_datum *)datum_get(*api->contrail_point_data, existing))->density = 0.5f;
    }
}
static void action_update_multi_points(struct contrail_api *api)
{
    api->contrails_update(0.2f);
}

static void setup_update_clock_boundary(struct contrail_api *api)
{
    setup_pools(api);
    test_game_time = 100;
    test_double_speed = FALSE;
}
static void action_update_clock_boundary(struct contrail_api *api)
{
    api->contrails_update(0.1f);
    test_game_time = 0;
    api->contrails_update(0.1f);
    test_game_time = 1000;
    test_double_speed = TRUE;
    api->contrails_update(0.1f);
    test_game_time = 1000;
    api->contrails_update(0.1f);
}

int main(void)
{
    compare_case("scale helpers", setup_scale_helpers, action_scale_helpers);
    compare_case("lifecycle success", setup_lifecycle_success, action_lifecycle_success);
    compare_case("lifecycle fail trails", setup_lifecycle_fail_trails, action_lifecycle_initialize_only);
    compare_case("lifecycle fail points", setup_lifecycle_fail_points, action_lifecycle_initialize_only);
    compare_case("reconnect locations", setup_reconnect, action_reconnect);
    compare_case("new active marker", setup_new_active_marker, action_new_active_marker);
    compare_case("new inactive", setup_new_inactive, action_new_active_marker);
    compare_case("new no markers", setup_new_no_markers, action_new_active_marker);
    compare_case("new two markers", setup_new_multi_marker, action_new_active_marker);
    compare_case("new invalid definition", setup_new_active_marker, action_new_invalid);
    compare_case("owner collision active", setup_edit_cases, action_owner_collision_active);
    compare_case("owner collision active dying", setup_edit_cases, action_owner_collision_active_dying);
    compare_case("owner collision inactive dying", setup_edit_cases, action_owner_collision_inactive_dying);
    compare_case("owner collision provisional", setup_edit_cases, action_owner_collision_provisional);
    compare_case("delete chain", setup_delete_chain, action_delete_chain);
    compare_case("update active", setup_update_active, action_update_active);
    compare_case("update inactive to active", setup_update_inactive_to_active, action_update_inactive_to_active);
    compare_case("update provisional", setup_update_provisional, action_update_provisional);
    compare_case("update expire delete", setup_update_expire_delete, action_update_expire_delete);
    compare_case("update multi points", setup_update_multi_points, action_update_multi_points);
    compare_case("update clock boundary", setup_update_clock_boundary, action_update_clock_boundary);
    puts("contrails differential ok");
    return 0;
}
