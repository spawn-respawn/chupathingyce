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
#include "effects/particle_systems.h"
#include "effects/particle_system_definitions.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "physics/point_physics.h"
#include "render/render.h"
#include "render/render_sprite.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "state/map_arrays.h"
#include "../../../games/halo_blood/effects/particle_systems_abi.h"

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

extern struct data_array *particle_systems;
extern struct data_array *system_particles;
extern struct data_array *ref_particle_systems;
extern struct data_array *ref_system_particles;

extern real const ref_ground_error;

void ref_particle_systems_initialize(void);
void ref_particle_systems_initialize_for_new_map(void);
void ref_particle_systems_dispose_from_old_map(void);
void ref_particle_systems_dispose(void);
void ref_particle_systems_disconnect_from_structure_bsp(void);
void ref_particle_systems_reconnect_to_structure_bsp(void);
void ref_particle_systems_update(real delta_time);
void ref_particle_systems_render(void);
int32_t ref_particle_system_new_attached(int32_t definition_index,
                                         int32_t object_index,
                                         short attachment_index);
int32_t ref_particle_system_new_unattached(int32_t definition_index,
                                           real_point3d const *position,
                                           real_vector3d const *velocity,
                                           real_argb_color const *color,
                                           real scale);
void ref_particle_system_orphan(int32_t system_index);
int ref_halo_systems_valid(const struct chupa_datum_pool *systems,
                           const struct chupa_datum_pool *particles);

struct particle_system_api {
    struct data_array **systems;
    struct data_array **particles;
    void (*initialize)(void);
    void (*initialize_for_new_map)(void);
    void (*dispose_from_old_map)(void);
    void (*dispose)(void);
    void (*disconnect_from_structure_bsp)(void);
    void (*reconnect_to_structure_bsp)(void);
    void (*update)(real);
    void (*render)(void);
    int32_t (*new_attached)(int32_t, int32_t, short);
    int32_t (*new_unattached)(int32_t, real_point3d const *,
                              real_vector3d const *,
                              real_argb_color const *, real);
    void (*orphan)(int32_t);
    int (*systems_valid)(const struct chupa_datum_pool *,
                         const struct chupa_datum_pool *);
};

static struct particle_system_api ref_api = {
    &ref_particle_systems, &ref_system_particles,
    ref_particle_systems_initialize,
    ref_particle_systems_initialize_for_new_map,
    ref_particle_systems_dispose_from_old_map,
    ref_particle_systems_dispose,
    ref_particle_systems_disconnect_from_structure_bsp,
    ref_particle_systems_reconnect_to_structure_bsp,
    ref_particle_systems_update,
    ref_particle_systems_render,
    ref_particle_system_new_attached,
    ref_particle_system_new_unattached,
    ref_particle_system_orphan,
    ref_halo_systems_valid,
};

static struct particle_system_api adapter_api = {
    &particle_systems, &system_particles,
    particle_systems_initialize,
    particle_systems_initialize_for_new_map,
    particle_systems_dispose_from_old_map,
    particle_systems_dispose,
    particle_systems_disconnect_from_structure_bsp,
    particle_systems_reconnect_to_structure_bsp,
    particle_systems_update,
    particle_systems_render,
    particle_system_new_attached,
    particle_system_new_unattached,
    particle_system_orphan,
    halo_systems_valid,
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
    EV_OBJECT_ORIGIN,
    EV_OBJECT_LOCATION,
    EV_OBJECT_VELOCITIES,
    EV_FUNCTION_VALUE,
    EV_MARKER_QUERY,
    EV_MCC_MARKERS,
    EV_MCC_VISIBLE,
    EV_LIGHT_PARTICLE,
    EV_LOCATION_POINT,
    EV_LOCATION_VISIBLE,
    EV_LOCATION_POTENTIAL,
    EV_PHYSICS_GET,
    EV_PHYSICS_INTERPOLATE,
    EV_PHYSICS_UPDATE,
    EV_TRANSFORM_POINT,
    EV_TRANSFORM_NORMAL,
    EV_RENDER_THINNING,
    EV_RENDER_KEPT,
    EV_RENDER_COUNT,
    EV_BUILD_BEGIN,
    EV_BUILD_SPRITE,
    EV_BUILD_ROTATIONAL,
    EV_BUILD_END,
    EV_TAG_VALID,
};

#define MAX_TRACE_EVENTS 16384
struct trace_event {
    int type;
    int64_t i[8];
    float f[16];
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
#define MAX_FAKE_TYPES 8
#define MAX_FAKE_STATES 4
#define MAX_FAKE_SEQUENCES 8
#define MAX_FAKE_BITMAPS 2
#define MAX_FAKE_ATTACHMENTS 4
#define MAX_FAKE_PHYSICS_CONSTANTS 4
#define MAX_FAKE_PHYSICS_DEFINITIONS 4

struct fake_pool {
    struct data_array array;
    unsigned char *records;
    int capacity;
    int stride;
    int kind;
};
static struct fake_pool *fake_pools[MAX_FAKE_POOLS];
static int fake_pool_count;

static struct object_datum fake_objects[MAX_FAKE_OBJECTS];
static struct object_definition fake_object_definitions[MAX_FAKE_DEFINITIONS];
static struct object_attachment_definition
    fake_attachments[MAX_FAKE_DEFINITIONS][MAX_FAKE_ATTACHMENTS];
static struct particle_system_definition fake_definitions[MAX_FAKE_DEFINITIONS];
static struct particle_system_type fake_types[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES];
static struct particle_system_type_state
    fake_type_states[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES][MAX_FAKE_STATES];
static struct particle_system_type_particle_state
    fake_particle_states[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES][MAX_FAKE_STATES];
static struct particle_system_physics_constant
    fake_constants[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES][MAX_FAKE_PHYSICS_CONSTANTS];
static struct bitmap_group fake_bitmap_groups[MAX_FAKE_BITMAPS];
static struct bitmap_group_sequence fake_bitmap_sequences[MAX_FAKE_BITMAPS][MAX_FAKE_SEQUENCES];
static struct point_physics_definition fake_physics_definitions[MAX_FAKE_PHYSICS_DEFINITIONS];
static struct point_physics_definition fake_physics_zero;
static unsigned char fake_empty_element[0x200];

static uint32_t global_local_random_seed;
static boolean test_fail_systems;
static boolean test_fail_particles;
static boolean test_tag_validation_fails;

static struct object_marker test_markers[MAX_FAKE_OBJECTS];
static short test_marker_count;
static real_vector3d test_object_velocity;
static boolean test_function_value_return;
static real test_function_value_written;
static short test_mcc_marker_override;
static boolean test_mcc_visible;
static boolean test_light_uses_custom;
static real_rgb_color test_light_rgb;
static real_rgb_color test_diffuse_rgb;
static uint32_t test_physics_result_flags;
static boolean test_physics_move;
static int32_t test_physics_cluster_override;
static boolean test_potentially_visible;
static int test_render_visible_mode;
static short test_system_thinning;
static int test_kept_mode;
static boolean test_location_from_point_always_visible;
static boolean test_fail_tools;

static real_vector3d test_zero_vector;
static real_vector3d test_up_vector;
static real_argb_color test_argb_white;
static real_rgb_color test_rgb_white;
static real_rgb_color test_rgb_grey;
const real_vector3d *global_zero_vector3d;
const real_vector3d *global_up3d;
const real_argb_color *global_real_argb_white;
const real_rgb_color *global_real_rgb_white;
const real_rgb_color *global_real_rgb_grey;
struct render_globals render;
boolean render_particle_systems_enabled = TRUE;

static int g_rng_seed = 0x12345678;
static int out_i[16];
static float out_f[16];

static int pool_kind(const struct data_array *data)
{
    int index;
    if (!data) return 2;
    for (index = 0; index < fake_pool_count; index++)
        if (&fake_pools[index]->array == data) return fake_pools[index]->kind;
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
    particle_systems = NULL;
    system_particles = NULL;
    ref_particle_systems = NULL;
    ref_system_particles = NULL;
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
    (void)file; (void)line; (void)clear;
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
    return "particle system";
}

/* ---------- host stubs: data arrays ---------- */

struct data_array *game_state_owned_data_new(enum halo_map_id id, const char *name,
                                             short maximum_count, short size)
{
    struct fake_pool *pool;
    struct trace_event *event;
    int kind = (id == HALO_PARTICLE_SYSTEMS) ? 0 : 1;

    event = trace_push(EV_DATA_NEW);
    event->i[0] = kind;
    event->i[1] = id;
    event->i[2] = maximum_count;
    event->i[3] = size;

    if (kind == 0 && test_fail_systems) return NULL;
    if (kind == 1 && test_fail_particles) return NULL;

    if (fake_pool_count >= MAX_FAKE_POOLS) abort();
    pool = (struct fake_pool *)calloc(1, sizeof(*pool));
    if (!pool) abort();
    pool->capacity = maximum_count;
    pool->stride = size;
    pool->kind = kind;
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
    event->i[0] = pool->kind;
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
            event->i[0] = pool->kind;
            event->i[1] = slot;
            event->i[2] = identifier;
            return (int32_t)(((uint32_t)(uint16_t)identifier << 16) | (uint32_t)slot);
        }
    }
    data->first_free_absolute_index = (short)pool->capacity;
    event = trace_push(EV_DATUM_NEW);
    event->i[0] = pool->kind;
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
    event->i[0] = pool->kind;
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

/* Engine datum helper used by shell validation. */
void *chupa_datum_get(const struct chupa_datum_pool *pool, uint32_t handle)
{
    uint16_t slot = (uint16_t)handle;
    uint16_t generation = (uint16_t)(handle >> 16);
    uint16_t record_generation;
    if (!pool || !pool->records || !generation || slot >= pool->end) return NULL;
    memcpy(&record_generation, pool->records + (size_t)slot * pool->stride, 2);
    if (record_generation != generation) return NULL;
    return pool->records + (size_t)slot * pool->stride;
}

int halo_checkpoint_tag_valid(int32_t index, uint32_t group_tag)
{
    struct trace_event *event = trace_push(EV_TAG_VALID);
    event->i[0] = index;
    event->i[1] = (int64_t)group_tag;
    if (test_tag_validation_fails) return 0;
    return group_tag == PARTICLE_SYSTEM_DEFINITION_TAG && index >= 0 &&
        index < MAX_FAKE_DEFINITIONS;
}

/* ---------- host stubs: tags and objects ---------- */

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    if (group_tag == PARTICLE_SYSTEM_DEFINITION_TAG)
    {
        if (tag_index >= 0 && tag_index < MAX_FAKE_DEFINITIONS)
            return &fake_definitions[tag_index];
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
        if (tag_index >= 0 && tag_index < MAX_FAKE_BITMAPS)
            return &fake_bitmap_groups[tag_index];
        return NULL;
    }
    return NULL;
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    int d, t, b;
    if (!block) return NULL;
    if (index < 0 || index >= block->count || block->count <= 0)
    {
        if (element_size <= (int32_t)sizeof(fake_empty_element))
        {
            memset(fake_empty_element, 0, (size_t)element_size);
            return fake_empty_element;
        }
        return NULL;
    }
    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
    {
        if (block == &fake_object_definitions[d].object.attachments)
            return (index < MAX_FAKE_ATTACHMENTS)
                ? (void *)&fake_attachments[d][index]
                : (void *)fake_empty_element;
        if (block == &fake_definitions[d].types)
            return (index < MAX_FAKE_TYPES)
                ? (void *)&fake_types[d][index]
                : (void *)fake_empty_element;
    }
    for (b = 0; b < MAX_FAKE_BITMAPS; b++)
    {
        if (block == &fake_bitmap_groups[b].sequences)
            return (index < MAX_FAKE_SEQUENCES)
                ? (void *)&fake_bitmap_sequences[b][index]
                : (void *)fake_empty_element;
    }
    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
        for (t = 0; t < MAX_FAKE_TYPES; t++)
        {
            if (block == &fake_types[d][t].physics_constants)
                return (index < MAX_FAKE_PHYSICS_CONSTANTS)
                    ? (void *)&fake_constants[d][t][index]
                    : (void *)fake_empty_element;
            if (block == &fake_types[d][t].type_states)
                return (index < MAX_FAKE_STATES)
                    ? (void *)&fake_type_states[d][t][index]
                    : (void *)fake_empty_element;
            if (block == &fake_types[d][t].particle_states)
                return (index < MAX_FAKE_STATES)
                    ? (void *)&fake_particle_states[d][t][index]
                    : (void *)fake_empty_element;
        }
    memset(fake_empty_element, 0, (size_t)element_size);
    return fake_empty_element;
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

struct location *object_get_location(int32_t object_index, struct location *location)
{
    struct trace_event *event = trace_push(EV_OBJECT_LOCATION);
    event->i[0] = object_index;
    if (object_index >= 0 && object_index < MAX_FAKE_OBJECTS)
    {
        if (location) *location = fake_objects[object_index].object.location;
    }
    else if (location)
    {
        memset(location, 0, sizeof(*location));
        location->cluster_index = NONE;
    }
    if (location)
    {
        event->i[1] = location->leaf_index;
        event->i[2] = location->cluster_index;
        event->i[3] = location->bonus;
    }
    return location;
}

real_point3d *object_get_origin(int32_t object_index, real_point3d *origin)
{
    struct trace_event *event = trace_push(EV_OBJECT_ORIGIN);
    event->i[0] = object_index;
    if (object_index >= 0 && object_index < MAX_FAKE_OBJECTS)
    {
        if (origin) *origin = fake_objects[object_index].object.position;
    }
    else if (origin)
    {
        origin->x = origin->y = origin->z = 0.0f;
    }
    if (origin)
    {
        event->f[0] = origin->x;
        event->f[1] = origin->y;
        event->f[2] = origin->z;
    }
    return origin;
}

short object_get_marker_by_name(int32_t object_index, char const *name,
                                struct object_marker *markers, short maximum_marker_count)
{
    struct trace_event *event = trace_push(EV_MARKER_QUERY);
    short count = test_marker_count;
    short index;
    event->i[0] = object_index;
    event->i[1] = name ? (unsigned char)name[0] : 0;
    event->i[2] = name ? (unsigned char)name[1] : 0;
    event->i[3] = count;
    event->i[4] = maximum_marker_count;
    if (count > maximum_marker_count) count = maximum_marker_count;
    for (index = 0; index < count; index++) markers[index] = test_markers[index];
    return count;
}

short mcc_particle_system_markers(int32_t object_index, short attachment_index,
    uint32_t flags, struct object_marker *markers, short maximum, short world_count)
{
    struct trace_event *event = trace_push(EV_MCC_MARKERS);
    short result = test_mcc_marker_override >= 0 ? test_mcc_marker_override : world_count;
    (void)markers;
    if (result > maximum) result = maximum;
    event->i[0] = object_index;
    event->i[1] = attachment_index;
    event->i[2] = (int64_t)flags;
    event->i[3] = maximum;
    event->i[4] = world_count;
    event->i[5] = result;
    return result;
}

boolean mcc_particle_system_visible(int32_t object_index, uint32_t flags, short viewer)
{
    struct trace_event *event = trace_push(EV_MCC_VISIBLE);
    event->i[0] = object_index;
    event->i[1] = (int64_t)flags;
    event->i[2] = viewer;
    event->i[3] = test_mcc_visible ? 1 : 0;
    return test_mcc_visible;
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

boolean scenario_location_potentially_visible_local(const struct location *location)
{
    struct trace_event *event = trace_push(EV_LOCATION_POTENTIAL);
    event->i[0] = location->leaf_index;
    event->i[1] = location->cluster_index;
    event->i[2] = location->bonus;
    event->i[3] = test_potentially_visible ? 1 : 0;
    return test_potentially_visible;
}

boolean render_location_visible(struct location *location)
{
    struct trace_event *event = trace_push(EV_LOCATION_VISIBLE);
    int visible = 0;
    if (test_location_from_point_always_visible) visible = 1;
    else if (test_render_visible_mode == 1) visible = 1;
    else if (test_render_visible_mode == 2) visible = ((location->bonus & 1) == 0);
    event->i[0] = location->leaf_index;
    event->i[1] = location->cluster_index;
    event->i[2] = location->bonus;
    event->i[3] = visible;
    return visible ? TRUE : FALSE;
}

struct point_physics_definition *point_physics_definition_get_or_zero(int32_t index)
{
    struct trace_event *event = trace_push(EV_PHYSICS_GET);
    event->i[0] = index;
    if (index >= 0 && index < MAX_FAKE_PHYSICS_DEFINITIONS)
    {
        event->i[1] = index;
        return &fake_physics_definitions[index];
    }
    event->i[1] = -1;
    return &fake_physics_zero;
}

static int physics_definition_index(const struct point_physics_definition *definition)
{
    int index;
    for (index = 0; index < MAX_FAKE_PHYSICS_DEFINITIONS; index++)
        if (definition == &fake_physics_definitions[index]) return index;
    if (definition == &fake_physics_zero) return -1;
    return -2;
}

struct point_physics_definition *point_physics_definition_interpolate(
    struct point_physics_definition const *physics1,
    struct point_physics_definition const *physics2,
    real t, struct point_physics_definition *result)
{
    struct trace_event *event = trace_push(EV_PHYSICS_INTERPOLATE);
    real t0 = 1.0f - t;
    event->i[0] = physics_definition_index(physics1);
    event->i[1] = physics_definition_index(physics2);
    event->f[0] = t;
    result->flags = physics1->flags;
    result->density = t0*physics1->density + t*physics2->density;
    result->runtime_water_buoyancy_scale =
        t0*physics1->runtime_water_buoyancy_scale + t*physics2->runtime_water_buoyancy_scale;
    result->runtime_air_buoyancy_scale =
        t0*physics1->runtime_air_buoyancy_scale + t*physics2->runtime_air_buoyancy_scale;
    result->runtime_mass_over_radius_cubed =
        t0*physics1->runtime_mass_over_radius_cubed + t*physics2->runtime_mass_over_radius_cubed;
    result->air_friction = t0*physics1->air_friction + t*physics2->air_friction;
    result->water_friction = t0*physics1->water_friction + t*physics2->water_friction;
    result->contact_friction = t0*physics1->contact_friction + t*physics2->contact_friction;
    result->elasticity = t0*physics1->elasticity + t*physics2->elasticity;
    event->f[1] = result->density;
    event->f[2] = result->air_friction;
    return result;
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
    (void)force_weather_palette_index; (void)translational_force;
    (void)collision_normal; (void)collision_material_type;
    event->i[0] = (int)flags;
    event->i[1] = physics_definition_index(definition);
    event->i[2] = location ? location->leaf_index : 0;
    event->i[3] = location ? location->cluster_index : 0;
    event->i[4] = location ? location->bonus : 0;
    event->f[0] = position ? position->x : 0.0f;
    event->f[1] = position ? position->y : 0.0f;
    event->f[2] = position ? position->z : 0.0f;
    event->f[3] = translational_velocity ? translational_velocity->i : 0.0f;
    event->f[4] = translational_velocity ? translational_velocity->j : 0.0f;
    event->f[5] = translational_velocity ? translational_velocity->k : 0.0f;
    event->f[6] = radius;
    event->f[7] = dt;
    if (test_physics_move && position && translational_velocity)
    {
        position->x += translational_velocity->i * dt;
        position->y += translational_velocity->j * dt;
        position->z += translational_velocity->k * dt;
        translational_velocity->k -= 0.5f * dt;
    }
    if (test_physics_cluster_override != -2 && location)
        location->cluster_index = (short)test_physics_cluster_override;
    return test_physics_result_flags;
}

void light_particle(real_point3d const *position, real_rgb_color *light,
                    real_rgb_color *diffuse, boolean block)
{
    struct trace_event *event = trace_push(EV_LIGHT_PARTICLE);
    (void)block;
    event->f[0] = position->x;
    event->f[1] = position->y;
    event->f[2] = position->z;
    if (light)
    {
        if (test_light_uses_custom) *light = test_light_rgb;
        else *light = test_rgb_grey;
    }
    if (diffuse) *diffuse = test_diffuse_rgb;
}

real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix,
                                        real_point3d const *point,
                                        real_point3d *result)
{
    struct trace_event *event = trace_push(EV_TRANSFORM_POINT);
    (void)matrix;
    event->f[0] = point->x;
    event->f[1] = point->y;
    event->f[2] = point->z;
    *result = *point;
    return result;
}

real_vector3d *matrix4x3_transform_normal(real_matrix4x3 const *matrix,
                                          real_vector3d const *normal,
                                          real_vector3d *result)
{
    struct trace_event *event = trace_push(EV_TRANSFORM_NORMAL);
    (void)matrix;
    event->f[0] = normal->i;
    event->f[1] = normal->j;
    event->f[2] = normal->k;
    *result = *normal;
    return result;
}

short render_tuning_particle_system_thinning(void)
{
    struct trace_event *event = trace_push(EV_RENDER_THINNING);
    event->i[0] = test_system_thinning;
    return test_system_thinning;
}

boolean render_tuning_particle_kept(int32_t particle_index, short thinning)
{
    struct trace_event *event = trace_push(EV_RENDER_KEPT);
    int kept = 1;
    if (test_kept_mode == 1) kept = 0;
    else if (test_kept_mode == 2) kept = ((particle_index & 1) == 0);
    event->i[0] = particle_index;
    event->i[1] = thinning;
    event->i[2] = kept;
    return kept ? TRUE : FALSE;
}

void render_tuning_count(short what, int32_t count)
{
    struct trace_event *event = trace_push(EV_RENDER_COUNT);
    event->i[0] = what;
    event->i[1] = count;
}

void build_sprites_begin(struct build_sprite_data *data,
                         short maximum_sprite_count,
                         int32_t bitmap_group_index,
                         struct shader_effect_definition const *shader,
                         uint32_t flags)
{
    struct trace_event *event = trace_push(EV_BUILD_BEGIN);
    memset(data, 0, sizeof(*data));
    data->bitmap_group_index = bitmap_group_index;
    data->maximum_sprite_count = maximum_sprite_count;
    data->shader = shader;
    data->flags = flags;
    event->i[0] = maximum_sprite_count;
    event->i[1] = bitmap_group_index;
    event->i[2] = (int64_t)(uintptr_t)shader;
    event->i[3] = (int64_t)flags;
}

void build_sprites_end(struct build_sprite_data *data)
{
    struct trace_event *event = trace_push(EV_BUILD_END);
    event->i[0] = data->bitmap_group_index;
    event->i[1] = (int64_t)(uintptr_t)data->shader;
    event->i[2] = data->shader ? (int64_t)(uintptr_t)data->shader->secondary_map_radius : 0;
    event->f[0] = data->shader ? data->shader->secondary_map_radius : 0.0f;
}

void build_sprite(struct build_sprite_data *data, short mode,
                  short sequence_index, short sprite_index,
                  real_point3d const *origin, real_vector3d const *direction,
                  real rotation, real scale, real_argb_color const *color,
                  real fade, uint32_t flags)
{
    struct trace_event *event = trace_push(EV_BUILD_SPRITE);
    event->i[0] = mode;
    event->i[1] = sequence_index;
    event->i[2] = sprite_index;
    event->i[3] = (int64_t)flags;
    event->i[4] = data->bitmap_group_index;
    event->i[5] = (int64_t)(uintptr_t)data->shader;
    event->f[0] = origin->x;
    event->f[1] = origin->y;
    event->f[2] = origin->z;
    event->f[3] = direction->i;
    event->f[4] = direction->j;
    event->f[5] = direction->k;
    event->f[6] = rotation;
    event->f[7] = scale;
    event->f[8] = color->alpha;
    event->f[9] = color->red;
    event->f[10] = color->green;
    event->f[11] = color->blue;
    event->f[12] = fade;
}

void build_sprite_rotational(struct build_sprite_data *data, uint32_t flags,
                             short first_sequence_index, short sprite_index,
                             real_point3d const *origin,
                             real_vector3d const *direction,
                             real rotation, real scale,
                             real_argb_color const *color, real fade)
{
    struct trace_event *event = trace_push(EV_BUILD_ROTATIONAL);
    event->i[0] = (int64_t)flags;
    event->i[1] = first_sequence_index;
    event->i[2] = sprite_index;
    event->i[3] = data->bitmap_group_index;
    event->i[4] = (int64_t)(uintptr_t)data->shader;
    event->f[0] = origin->x;
    event->f[1] = origin->y;
    event->f[2] = origin->z;
    event->f[3] = direction->i;
    event->f[4] = direction->j;
    event->f[5] = direction->k;
    event->f[6] = rotation;
    event->f[7] = scale;
    event->f[8] = color->alpha;
    event->f[9] = color->red;
    event->f[10] = color->green;
    event->f[11] = color->blue;
    event->f[12] = fade;
}

/* ---------- host stubs: deterministic random ---------- */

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

real_vector3d *rotate_vector_about_axis(real_vector3d *v,
                                        real_vector3d const *n,
                                        real sine, real cosine)
{
    real one_minus_cosine_times_v_dot_n =
        (n->i * v->i + n->j * v->j + n->k * v->k) * (1.0f - cosine);
    real v_cross_n_i = n->k * v->j - v->k * n->j;
    real v_cross_n_j = n->i * v->k - v->i * n->k;
    real v_cross_n_k = n->j * v->i - v->j * n->i;
    v->i = cosine * v->i + one_minus_cosine_times_v_dot_n * n->i - sine * v_cross_n_i;
    v->j = cosine * v->j + one_minus_cosine_times_v_dot_n * n->j - sine * v_cross_n_j;
    v->k = cosine * v->k + one_minus_cosine_times_v_dot_n * n->k - sine * v_cross_n_k;
    return v;
}

/* ---------- fixture setup ---------- */

static void reset_object_attachment(int d, int a)
{
    struct object_attachment_definition *attachment = &fake_attachments[d][a];
    memset(attachment, 0, sizeof(*attachment));
    snprintf(attachment->marker_name, sizeof(attachment->marker_name),
             a == 0 ? "marker" : "marker%d", a + 1);
    attachment->primary_scale_function_reference = 1;
    attachment->secondary_scale_function_reference = 1;
    attachment->change_color_reference = 0;
}

static void reset_type_state(int d, int t, int s)
{
    struct particle_system_type_state *state = &fake_type_states[d][t][s];
    memset(state, 0, sizeof(*state));
    state->duration_lower_bound = 1.0f;
    state->duration_upper_bound = 1.0f;
    state->transition_time_lower_bound = 0.5f;
    state->transition_time_upper_bound = 0.5f;
    state->variables.particle_state_randomized_multipliers.scale = 1.0f;
    state->variables.particle_state_randomized_multipliers.animation_rate = 1.0f;
    state->variables.particle_state_randomized_multipliers.rotation_rate = 1.0f;
    state->variables.particle_state_randomized_multipliers.color.alpha = 1.0f;
    state->variables.particle_state_randomized_multipliers.color.red = 1.0f;
    state->variables.particle_state_randomized_multipliers.color.green = 1.0f;
    state->variables.particle_state_randomized_multipliers.color.blue = 1.0f;
    state->variables.particle_state_multipliers.radius = 1.0f;
    state->variables.minimum_particle_count = 0.0f;
    state->variables.particle_creation_rate = 10.0f;
    state->particle_creation_physics = 0;
    state->particle_update_physics = 0;
}

static void reset_particle_state(int d, int t, int s)
{
    struct particle_system_type_particle_state *state = &fake_particle_states[d][t][s];
    memset(state, 0, sizeof(*state));
    state->duration_lower_bound = 1.0f;
    state->duration_upper_bound = 1.0f;
    state->transition_time_lower_bound = 0.5f;
    state->transition_time_upper_bound = 0.5f;
    state->bitmaps.index = 0;
    state->sequence_index = 0;
    state->scale_lower_bound = 1.0f;
    state->scale_upper_bound = 1.0f;
    state->animation_rate_lower_bound = 1.0f;
    state->animation_rate_upper_bound = 1.0f;
    state->rotation_rate_lower_bound = 1.0f;
    state->rotation_rate_upper_bound = 1.0f;
    state->color_lower_bound.alpha = 1.0f;
    state->color_lower_bound.red = 1.0f;
    state->color_lower_bound.green = 1.0f;
    state->color_lower_bound.blue = 1.0f;
    state->color_upper_bound = state->color_lower_bound;
    state->variables.radius = 1.0f;
    state->point_physics.index = NONE;
}

static void reset_host_defaults(void)
{
    int d, t, s, a, b;

    trace_count = 0;
    memset(fake_objects, 0, sizeof(fake_objects));
    memset(fake_object_definitions, 0, sizeof(fake_object_definitions));
    memset(fake_attachments, 0, sizeof(fake_attachments));
    memset(fake_definitions, 0, sizeof(fake_definitions));
    memset(fake_types, 0, sizeof(fake_types));
    memset(fake_type_states, 0, sizeof(fake_type_states));
    memset(fake_particle_states, 0, sizeof(fake_particle_states));
    memset(fake_constants, 0, sizeof(fake_constants));
    memset(fake_bitmap_groups, 0, sizeof(fake_bitmap_groups));
    memset(fake_bitmap_sequences, 0, sizeof(fake_bitmap_sequences));
    memset(fake_physics_definitions, 0, sizeof(fake_physics_definitions));
    memset(&fake_physics_zero, 0, sizeof(fake_physics_zero));
    memset(fake_empty_element, 0, sizeof(fake_empty_element));
    memset(test_markers, 0, sizeof(test_markers));
    memset(&render, 0, sizeof(render));

    global_local_random_seed = (uint32_t)g_rng_seed;
    test_fail_systems = FALSE;
    test_fail_particles = FALSE;
    test_tag_validation_fails = FALSE;
    test_marker_count = 1;
    test_mcc_marker_override = -1;
    test_mcc_visible = TRUE;
    test_object_velocity.i = 0.1f;
    test_object_velocity.j = 0.2f;
    test_object_velocity.k = 0.3f;
    test_function_value_return = TRUE;
    test_function_value_written = 1.0f;
    test_light_uses_custom = FALSE;
    test_light_rgb.red = 0.25f;
    test_light_rgb.green = 0.5f;
    test_light_rgb.blue = 0.75f;
    test_diffuse_rgb.red = 0.5f;
    test_diffuse_rgb.green = 0.6f;
    test_diffuse_rgb.blue = 0.7f;
    test_physics_result_flags = 0;
    test_physics_move = FALSE;
    test_physics_cluster_override = -2;
    test_potentially_visible = TRUE;
    test_render_visible_mode = 1;
    test_system_thinning = 1;
    test_kept_mode = 0;
    test_location_from_point_always_visible = FALSE;
    test_fail_tools = FALSE;
    render_particle_systems_enabled = TRUE;
    render.local_player_index = 0;
    memset(out_i, 0, sizeof(out_i));
    memset(out_f, 0, sizeof(out_f));

    test_zero_vector.i = 0.0f; test_zero_vector.j = 0.0f; test_zero_vector.k = 0.0f;
    test_up_vector.i = 0.0f; test_up_vector.j = 0.0f; test_up_vector.k = 1.0f;
    test_argb_white.alpha = 1.0f; test_argb_white.red = 1.0f;
    test_argb_white.green = 1.0f; test_argb_white.blue = 1.0f;
    test_rgb_white.red = 1.0f; test_rgb_white.green = 1.0f; test_rgb_white.blue = 1.0f;
    test_rgb_grey.red = 0.5f; test_rgb_grey.green = 0.5f; test_rgb_grey.blue = 0.5f;
    global_zero_vector3d = &test_zero_vector;
    global_up3d = &test_up_vector;
    global_real_argb_white = &test_argb_white;
    global_real_rgb_white = &test_rgb_white;
    global_real_rgb_grey = &test_rgb_grey;

    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
    {
        fake_definitions[d].system_update_point_physics.index = NONE;
        fake_definitions[d].system_update_physics = 0;
        fake_definitions[d].types.count = 1;
        for (t = 0; t < MAX_FAKE_TYPES; t++)
        {
            struct particle_system_type *type = &fake_types[d][t];
            type->flags = 0;
            type->initial_particle_count = 2;
            type->complex_sprite_render_mode = 0;
            type->sprite_render_mode = 0;
            type->variables.radius = 1.0f;
            type->initial_particle_creation_physics = 0;
            type->physics_constants.count = 3;
            type->type_states.count = 1;
            type->particle_states.count = 1;
            for (a = 0; a < MAX_FAKE_PHYSICS_CONSTANTS; a++)
                fake_constants[d][t][a].k = (a == 0) ? 1.0f : (a == 1 ? 2.0f : 3.0f);
            for (s = 0; s < MAX_FAKE_STATES; s++)
            {
                reset_type_state(d, t, s);
                reset_particle_state(d, t, s);
            }
        }
        fake_object_definitions[d].object.attachments.count = 2;
        for (a = 0; a < MAX_FAKE_ATTACHMENTS; a++)
            reset_object_attachment(d, a);
        fake_objects[d].definition_index = d;
        fake_objects[d].object.flags = 0;
        for (a = 0; a < MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT; a++)
            fake_objects[d].object.attachment_indices[a] = NONE;
        fake_objects[d].object.position.x = (real)(d + 1);
        fake_objects[d].object.position.y = (real)(d * 2);
        fake_objects[d].object.position.z = (real)(d * 3);
        fake_objects[d].object.location.leaf_index = 0;
        fake_objects[d].object.location.cluster_index = 0;
        fake_objects[d].object.location.bonus = 0;
        for (a = 0; a < NUMBER_OF_OBJECT_CHANGE_COLORS; a++)
        {
            fake_objects[d].object.outgoing_change_colors[a].red = 0.1f * (real)(a + 1);
            fake_objects[d].object.outgoing_change_colors[a].green = 0.2f * (real)(a + 1);
            fake_objects[d].object.outgoing_change_colors[a].blue = 0.3f * (real)(a + 1);
        }
    }
    for (b = 0; b < MAX_FAKE_BITMAPS; b++)
    {
        fake_bitmap_groups[b].sequences.count = 4;
        for (s = 0; s < MAX_FAKE_SEQUENCES; s++)
        {
            int count = (s == 0) ? 3 : (s == 1 ? 4 : (s == 2 ? 2 : (s == 3 ? 1 : 0)));
            fake_bitmap_sequences[b][s].sprites.count = count;
        }
    }
    for (d = 0; d < MAX_FAKE_PHYSICS_DEFINITIONS; d++)
    {
        fake_physics_definitions[d].flags = 0;
        fake_physics_definitions[d].density = 1.0f + 0.25f * (real)d;
        fake_physics_definitions[d].air_friction = 0.1f + 0.05f * (real)d;
        fake_physics_definitions[d].water_friction = 0.2f;
        fake_physics_definitions[d].contact_friction = 0.3f;
        fake_physics_definitions[d].elasticity = 0.4f;
        fake_physics_definitions[d].runtime_mass_over_radius_cubed = 1.0f;
        fake_physics_definitions[d].runtime_water_buoyancy_scale = 0.5f;
        fake_physics_definitions[d].runtime_air_buoyancy_scale = 0.25f;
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

static void reset_run(struct particle_system_api *api)
{
    (void)api;
    free_fake_pools();
    reset_host_defaults();
}

/* ---------- snapshot and comparison ---------- */

#define MAX_SNAP_SYSTEMS 32
#define MAX_SNAP_PARTICLES 512

struct system_snapshot {
    int live_count;
    struct { int slot; struct particle_system_datum datum; } records[MAX_SNAP_SYSTEMS];
};
struct particle_snapshot {
    int live_count;
    struct { int slot; struct ps_particle_datum datum; } records[MAX_SNAP_PARTICLES];
};
struct pool_meta {
    int present;
    int valid;
    int count;
    int actual_count;
    int first_free;
    int next_identifier;
};
struct definition_snapshot {
    int32_t types_count[MAX_FAKE_DEFINITIONS];
    int16_t system_update_physics[MAX_FAKE_DEFINITIONS];
    int16_t type_initial_creation[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES];
    int16_t type_state_creation[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES][MAX_FAKE_STATES];
    int16_t type_state_update[MAX_FAKE_DEFINITIONS][MAX_FAKE_TYPES][MAX_FAKE_STATES];
};

struct result {
    int event_count;
    struct trace_event events[MAX_TRACE_EVENTS];
    uint32_t rng_seed;
    struct pool_meta system_meta;
    struct pool_meta particle_meta;
    struct system_snapshot systems;
    struct particle_snapshot particles;
    struct definition_snapshot definitions;
    int out_i[16];
    float out_f[16];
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

static void capture_result(struct particle_system_api *api, struct result *result)
{
    struct data_array *systems = *api->systems;
    struct data_array *particles = *api->particles;
    struct fake_pool *system_pool = find_pool(systems);
    struct fake_pool *particle_pool = find_pool(particles);
    int slot, d, t, s;

    memset(result, 0, sizeof(*result));
    result->event_count = trace_count;
    memcpy(result->events, trace_events,
           (size_t)trace_count * sizeof(trace_events[0]));
    result->rng_seed = global_local_random_seed;
    capture_pool(systems, &result->system_meta);
    capture_pool(particles, &result->particle_meta);
    memcpy(result->out_i, out_i, sizeof(out_i));
    memcpy(result->out_f, out_f, sizeof(out_f));
    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
    {
        result->definitions.types_count[d] = fake_definitions[d].types.count;
        result->definitions.system_update_physics[d] =
            fake_definitions[d].system_update_physics;
        for (t = 0; t < MAX_FAKE_TYPES; t++)
        {
            result->definitions.type_initial_creation[d][t] =
                fake_types[d][t].initial_particle_creation_physics;
            for (s = 0; s < MAX_FAKE_STATES; s++)
            {
                result->definitions.type_state_creation[d][t][s] =
                    fake_type_states[d][t][s].particle_creation_physics;
                result->definitions.type_state_update[d][t][s] =
                    fake_type_states[d][t][s].particle_update_physics;
            }
        }
    }
    if (system_pool)
    {
        for (slot = 0; slot < system_pool->capacity; slot++)
        {
            short *header = (short *)(system_pool->records +
                (size_t)slot * (size_t)system_pool->stride);
            if (*header && result->systems.live_count < MAX_SNAP_SYSTEMS)
            {
                int at = result->systems.live_count++;
                result->systems.records[at].slot = slot;
                memcpy(&result->systems.records[at].datum, header,
                       sizeof(struct particle_system_datum));
            }
        }
    }
    if (particle_pool)
    {
        for (slot = 0; slot < particle_pool->capacity; slot++)
        {
            short *header = (short *)(particle_pool->records +
                (size_t)slot * (size_t)particle_pool->stride);
            if (*header && result->particles.live_count < MAX_SNAP_PARTICLES)
            {
                int at = result->particles.live_count++;
                result->particles.records[at].slot = slot;
                memcpy(&result->particles.records[at].datum, header,
                       sizeof(struct ps_particle_datum));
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
    fprintf(stderr, "particle_systems differential mismatch: %s: %s\n", name, detail);
    abort();
}

static void compare_events(struct result *expected, struct result *actual,
                           const char *name)
{
    int event_index, field;
    if (expected->event_count != actual->event_count)
    {
        fprintf(stderr, "event count expected %d actual %d\n",
                expected->event_count, actual->event_count);
        fail(name, "trace event count");
    }
    for (event_index = 0; event_index < expected->event_count; event_index++)
    {
        struct trace_event *a = &expected->events[event_index];
        struct trace_event *b = &actual->events[event_index];
        if (a->type != b->type)
        {
            fprintf(stderr, "event %d type expected %d actual %d\n",
                    event_index, a->type, b->type);
            fail(name, "trace event type");
        }
        for (field = 0; field < 8; field++)
            if (a->i[field] != b->i[field])
            {
                fprintf(stderr,
                        "event %d (%d) i[%d] expected %lld actual %lld\n",
                        event_index, a->type, field,
                        (long long)a->i[field], (long long)b->i[field]);
                fail(name, "trace event integer");
            }
        for (field = 0; field < 16; field++)
            if (!fequal(a->f[field], b->f[field]))
            {
                fprintf(stderr,
                        "event %d (%d) f[%d] expected %.8g actual %.8g\n",
                        event_index, a->type, field,
                        a->f[field], b->f[field]);
                fail(name, "trace event float");
            }
    }
}

static void compare_pool_meta(struct pool_meta *a, struct pool_meta *b,
                              const char *name, const char *which)
{
    if (a->present != b->present || a->valid != b->valid ||
        a->count != b->count || a->actual_count != b->actual_count ||
        a->first_free != b->first_free ||
        a->next_identifier != b->next_identifier)
    {
        fprintf(stderr,
                "%s meta expected present=%d valid=%d count=%d actual=%d free=%d next=%d actual present=%d valid=%d count=%d actual=%d free=%d next=%d\n",
                which, a->present, a->valid, a->count, a->actual_count,
                a->first_free, a->next_identifier,
                b->present, b->valid, b->count, b->actual_count,
                b->first_free, b->next_identifier);
        fail(name, which);
    }
}

static int compare_randomized_variables(
    struct particle_system_type_particle_state_interpolated_randomized_variables *a,
    struct particle_system_type_particle_state_interpolated_randomized_variables *b)
{
    return fequal(a->scale, b->scale) &&
        fequal(a->animation_rate, b->animation_rate) &&
        fequal(a->rotation_rate, b->rotation_rate) &&
        fequal(a->color.alpha, b->color.alpha) &&
        fequal(a->color.red, b->color.red) &&
        fequal(a->color.green, b->color.green) &&
        fequal(a->color.blue, b->color.blue);
}

static int compare_type_state_variables(
    struct particle_system_type_state_interpolated_variables *a,
    struct particle_system_type_state_interpolated_variables *b)
{
    return compare_randomized_variables(
            &a->particle_state_randomized_multipliers,
            &b->particle_state_randomized_multipliers) &&
        fequal(a->particle_state_multipliers.radius,
               b->particle_state_multipliers.radius) &&
        fequal(a->minimum_particle_count, b->minimum_particle_count) &&
        fequal(a->particle_creation_rate, b->particle_creation_rate);
}

static int compare_particle_datum(struct ps_particle_datum *a,
                                  struct ps_particle_datum *b)
{
    int i;
    if (a->header.identifier != b->header.identifier ||
        a->states_moving_forward != b->states_moving_forward ||
        a->valid != b->valid ||
        a->next_particle_index != b->next_particle_index ||
        a->state_index != b->state_index ||
        a->transition_state_index != b->transition_state_index)
        return 0;
    if (a->location.leaf_index != b->location.leaf_index ||
        a->location.cluster_index != b->location.cluster_index ||
        a->location.bonus != b->location.bonus)
        return 0;
    if (!fequal(a->time_left_in_state, b->time_left_in_state) ||
        !fequal(a->state_length, b->state_length) ||
        !fequal(a->position.x, b->position.x) ||
        !fequal(a->position.y, b->position.y) ||
        !fequal(a->position.z, b->position.z) ||
        !fequal(a->velocity.i, b->velocity.i) ||
        !fequal(a->velocity.j, b->velocity.j) ||
        !fequal(a->velocity.k, b->velocity.k) ||
        !fequal(a->axis.i, b->axis.i) ||
        !fequal(a->axis.j, b->axis.j) ||
        !fequal(a->axis.k, b->axis.k) ||
        !fequal(a->rotation, b->rotation) ||
        !fequal(a->sprite_index, b->sprite_index))
        return 0;
    if (!compare_randomized_variables(&a->randomized_variables,
                                      &b->randomized_variables) ||
        !compare_randomized_variables(&a->transition_randomized_variables,
                                      &b->transition_randomized_variables))
        return 0;
    (void)i;
    return 1;
}

static int compare_system_datum(struct particle_system_datum *a,
                                struct particle_system_datum *b)
{
    int i;
    if (a->header.identifier != b->header.identifier ||
        a->flags != b->flags ||
        a->definition_index != b->definition_index ||
        a->object_index != b->object_index ||
        a->attachment_index != b->attachment_index ||
        a->function_index != b->function_index ||
        a->location.leaf_index != b->location.leaf_index ||
        a->location.cluster_index != b->location.cluster_index ||
        a->location.bonus != b->location.bonus ||
        a->physics_state.explosion.grounded !=
            b->physics_state.explosion.grounded)
        return 0;
    if (!fequal(a->scale, b->scale) ||
        !fequal(a->position.x, b->position.x) ||
        !fequal(a->position.y, b->position.y) ||
        !fequal(a->position.z, b->position.z) ||
        !fequal(a->velocity.i, b->velocity.i) ||
        !fequal(a->velocity.j, b->velocity.j) ||
        !fequal(a->velocity.k, b->velocity.k) ||
        !fequal(a->color.alpha, b->color.alpha) ||
        !fequal(a->color.red, b->color.red) ||
        !fequal(a->color.green, b->color.green) ||
        !fequal(a->color.blue, b->color.blue) ||
        !fequal(a->lighting.red, b->lighting.red) ||
        !fequal(a->lighting.green, b->lighting.green) ||
        !fequal(a->lighting.blue, b->lighting.blue))
        return 0;
    for (i = 0; i < MAXIMUM_PARTICLE_SYSTEM_TYPES_PER_SYSTEM; i++)
    {
        struct particle_type *ta = &a->types[i];
        struct particle_type *tb = &b->types[i];
        if (ta->state_index != tb->state_index ||
            ta->transition_state_index != tb->transition_state_index ||
            ta->states_moving_forward != tb->states_moving_forward ||
            ta->particle_count != tb->particle_count ||
            ta->first_particle_index != tb->first_particle_index)
            return 0;
        if (!fequal(ta->time_left_in_state, tb->time_left_in_state) ||
            !fequal(ta->state_length, tb->state_length) ||
            !fequal(ta->fractional_particle_count,
                    tb->fractional_particle_count) ||
            !compare_type_state_variables(&ta->variables, &tb->variables))
            return 0;
    }
    return 1;
}

static void compare_result(struct result *expected, struct result *actual,
                           const char *name)
{
    int index;
    compare_events(expected, actual, name);
    if (expected->rng_seed != actual->rng_seed)
    {
        fprintf(stderr, "rng seed expected %u actual %u\n",
                expected->rng_seed, actual->rng_seed);
        fail(name, "rng seed");
    }
    for (index = 0; index < 16; index++)
    {
        if (expected->out_i[index] != actual->out_i[index])
        {
            fprintf(stderr, "out_i[%d] expected %d actual %d\n",
                    index, expected->out_i[index], actual->out_i[index]);
            fail(name, "out_i");
        }
        if (!fequal(expected->out_f[index], actual->out_f[index]))
        {
            fprintf(stderr, "out_f[%d] expected %.8g actual %.8g\n",
                    index, expected->out_f[index], actual->out_f[index]);
            fail(name, "out_f");
        }
    }
    compare_pool_meta(&expected->system_meta, &actual->system_meta,
                      name, "particle systems pool");
    compare_pool_meta(&expected->particle_meta, &actual->particle_meta,
                      name, "system particles pool");
    if (memcmp(&expected->definitions, &actual->definitions,
               sizeof(expected->definitions)) != 0)
    {
        fprintf(stderr, "definition mutation snapshot differs\n");
        fail(name, "definition snapshot");
    }
    if (expected->systems.live_count != actual->systems.live_count)
        fail(name, "system live count");
    for (index = 0; index < expected->systems.live_count; index++)
    {
        if (expected->systems.records[index].slot !=
                actual->systems.records[index].slot ||
            !compare_system_datum(
                &expected->systems.records[index].datum,
                &actual->systems.records[index].datum))
        {
            fprintf(stderr, "system slot %d mismatch\n",
                    expected->systems.records[index].slot);
            fail(name, "system datum");
        }
    }
    if (expected->particles.live_count != actual->particles.live_count)
        fail(name, "particle live count");
    for (index = 0; index < expected->particles.live_count; index++)
    {
        if (expected->particles.records[index].slot !=
                actual->particles.records[index].slot ||
            !compare_particle_datum(
                &expected->particles.records[index].datum,
                &actual->particles.records[index].datum))
        {
            fprintf(stderr, "particle slot %d mismatch\n",
                    expected->particles.records[index].slot);
            fail(name, "particle datum");
        }
    }
}

typedef void (*setup_fn)(struct particle_system_api *api);
typedef void (*action_fn)(struct particle_system_api *api);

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

static void setup_pools(struct particle_system_api *api)
{
    api->initialize();
    api->initialize_for_new_map();
}

static int install_system(struct particle_system_api *api, int32_t definition_index,
                          int32_t object_index)
{
    int32_t index = datum_new(*api->systems);
    struct particle_system_datum *system;
    int i;
    if (index == NONE) return NONE;
    system = (struct particle_system_datum *)datum_get(*api->systems, index);
    system->flags = 0;
    system->definition_index = definition_index;
    system->object_index = object_index;
    system->attachment_index = 0;
    system->function_index = 0;
    system->scale = 1.0f;
    system->location.leaf_index = 0;
    system->location.cluster_index = 0;
    system->location.bonus = 0;
    system->position.x = 0.0f;
    system->position.y = 0.0f;
    system->position.z = 0.0f;
    system->velocity.i = 0.0f;
    system->velocity.j = 0.0f;
    system->velocity.k = 0.0f;
    system->color.alpha = 1.0f;
    system->color.red = 1.0f;
    system->color.green = 1.0f;
    system->color.blue = 1.0f;
    system->lighting.red = 1.0f;
    system->lighting.green = 1.0f;
    system->lighting.blue = 1.0f;
    system->physics_state.explosion.grounded = FALSE;
    for (i = 0; i < MAXIMUM_PARTICLE_SYSTEM_TYPES_PER_SYSTEM; i++)
    {
        struct particle_type *type = &system->types[i];
        type->state_index = 0;
        type->transition_state_index = NONE;
        type->time_left_in_state = 1.0f;
        type->state_length = 1.0f;
        type->variables.particle_state_randomized_multipliers.scale = 1.0f;
        type->variables.particle_state_randomized_multipliers.animation_rate = 1.0f;
        type->variables.particle_state_randomized_multipliers.rotation_rate = 1.0f;
        type->variables.particle_state_randomized_multipliers.color.alpha = 1.0f;
        type->variables.particle_state_randomized_multipliers.color.red = 1.0f;
        type->variables.particle_state_randomized_multipliers.color.green = 1.0f;
        type->variables.particle_state_randomized_multipliers.color.blue = 1.0f;
        type->variables.particle_state_multipliers.radius = 1.0f;
        type->variables.minimum_particle_count = 0.0f;
        type->variables.particle_creation_rate = 0.0f;
        type->fractional_particle_count = 0.0f;
        type->states_moving_forward = 1;
        type->particle_count = 0;
        type->first_particle_index = NONE;
    }
    return index;
}

static void set_system_type_count(struct particle_system_datum *system, int type_index,
                                  int count)
{
    system->types[type_index].particle_count = count;
}

static int install_particle(struct particle_system_api *api, int32_t system_index,
                            int type_index, int32_t next_particle_index,
                            float x, float y, float z)
{
    int32_t index = datum_new(*api->particles);
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    if (index == NONE) return NONE;
    system = (struct particle_system_datum *)datum_get(*api->systems, system_index);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, index);
    particle->states_moving_forward = 1;
    particle->valid = 1;
    particle->next_particle_index = next_particle_index;
    particle->state_index = 0;
    particle->transition_state_index = NONE;
    particle->time_left_in_state = 1.0f;
    particle->state_length = 1.0f;
    particle->location.leaf_index = 0;
    particle->location.cluster_index = 0;
    particle->location.bonus = 0;
    particle->position.x = x;
    particle->position.y = y;
    particle->position.z = z;
    particle->velocity.i = 0.0f;
    particle->velocity.j = 0.0f;
    particle->velocity.k = 0.0f;
    particle->axis.i = 0.0f;
    particle->axis.j = 0.0f;
    particle->axis.k = 1.0f;
    particle->rotation = 0.0f;
    particle->sprite_index = 0.0f;
    particle->randomized_variables.scale = 1.0f;
    particle->randomized_variables.animation_rate = 1.0f;
    particle->randomized_variables.rotation_rate = 1.0f;
    particle->randomized_variables.color.alpha = 1.0f;
    particle->randomized_variables.color.red = 1.0f;
    particle->randomized_variables.color.green = 1.0f;
    particle->randomized_variables.color.blue = 1.0f;
    particle->transition_randomized_variables =
        particle->randomized_variables;
    (void)system_index;
    (void)type_index;
    return index;
}

static void append_particle(struct particle_system_api *api, int32_t system_index,
                            int type_index, int32_t particle_index)
{
    struct particle_system_datum *system =
        (struct particle_system_datum *)datum_get(*api->systems, system_index);
    struct ps_particle_datum *particle =
        (struct ps_particle_datum *)datum_get(*api->particles, particle_index);
    particle->next_particle_index = system->types[type_index].first_particle_index;
    system->types[type_index].first_particle_index = particle_index;
    system->types[type_index].particle_count++;
}

static void append_existing_particle(struct particle_system_api *api,
                                     int32_t system_index, int type_index,
                                     int32_t particle_index)
{
    append_particle(api, system_index, type_index, particle_index);
}

/* ---------- lifecycle cases ---------- */

static void action_lifecycle_success(struct particle_system_api *api)
{
    int sys, p;
    api->initialize();
    out_i[0] = *api->systems != NULL;
    out_i[1] = *api->particles != NULL;
    api->initialize_for_new_map();
    out_i[2] = (*api->systems)->valid;
    out_i[3] = (*api->particles)->valid;
    sys = install_system(api, 0, NONE);
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    api->dispose_from_old_map();
    out_i[4] = (*api->systems)->valid;
    out_i[5] = (*api->particles)->valid;
    api->dispose();
    out_i[6] = *api->systems != NULL;
    out_i[7] = *api->particles != NULL;
    api->disconnect_from_structure_bsp();
}

static void setup_lifecycle_fail_systems(struct particle_system_api *api)
{
    (void)api;
    test_fail_systems = TRUE;
}

static void setup_lifecycle_fail_particles(struct particle_system_api *api)
{
    (void)api;
    test_fail_particles = TRUE;
}

static void action_lifecycle_initialize_only(struct particle_system_api *api)
{
    api->initialize();
    out_i[0] = *api->systems != NULL;
    out_i[1] = *api->particles != NULL;
    api->dispose_from_old_map();
    api->dispose();
    out_i[2] = *api->systems != NULL;
    out_i[3] = *api->particles != NULL;
}

static void setup_dispose_invalid(struct particle_system_api *api)
{
    api->initialize();
}

static void action_dispose_invalid(struct particle_system_api *api)
{
    out_i[0] = (*api->systems)->valid;
    api->dispose_from_old_map();
    out_i[1] = (*api->systems)->valid;
    out_i[2] = (*api->particles)->valid;
}

static void setup_orphan(struct particle_system_api *api)
{
    int sys;
    setup_pools(api);
    sys = install_system(api, 0, 0);
    ((struct particle_system_datum *)datum_get(*api->systems, sys))->flags =
        PARTICLE_SYSTEMS_LIFECYCLE_MAKE_SYSTEMS_VALID |
        PARTICLE_SYSTEMS_LIFECYCLE_MAKE_PARTICLES_VALID;
    out_i[0] = sys;
}

static void action_orphan(struct particle_system_api *api)
{
    struct particle_system_datum *system =
        (struct particle_system_datum *)datum_get(*api->systems, out_i[0]);
    out_i[1] = system->flags;
    out_i[2] = system->object_index;
    api->orphan(out_i[0]);
    out_i[3] = system->flags;
    out_i[4] = system->object_index;
}

static void setup_reconnect(struct particle_system_api *api)
{
    int sys1, sys2, sys3;
    int pd, pc, pb, pa, q1, q2;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;

    setup_pools(api);
    sys1 = install_system(api, 0, NONE);
    sys2 = install_system(api, 0, 0);
    sys3 = install_system(api, 0, NONE);
    out_i[0] = sys1; out_i[1] = sys2; out_i[2] = sys3;
    pd = install_particle(api, sys1, 0, NONE, 4.0f, 0.0f, 0.0f);
    pc = install_particle(api, sys1, 0, pd, 3.0f, 1.2f, 0.0f);
    pb = install_particle(api, sys1, 0, pc, 2.0f, 0.0f, 0.0f);
    pa = install_particle(api, sys1, 0, pb, 1.0f, 1.2f, 0.0f);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys1);
    system->types[0].first_particle_index = pa;
    system->types[0].particle_count = 4;
    q1 = install_particle(api, sys2, 0, NONE, 1.0f, 1.2f, 0.0f);
    q2 = install_particle(api, sys2, 0, q1, 2.0f, 0.0f, 0.0f);
    append_particle(api, sys2, 0, q2);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, q2);
    particle->next_particle_index = q1;
    fake_objects[0].object.location.cluster_index = 1;
    sys3 = out_i[2];
    append_particle(api, sys3, 0, install_particle(api, sys3, 0, NONE, 5.0f, 0.0f, 0.0f));
    system = (struct particle_system_datum *)datum_get(*api->systems, sys3);
    system->position.x = 0.0f;
    system->position.y = 1.2f;
    system->position.z = 0.0f;
}

static void action_reconnect(struct particle_system_api *api)
{
    api->disconnect_from_structure_bsp();
    api->reconnect_to_structure_bsp();
}

/* ---------- new unattached / attached cases ---------- */

static void setup_new_unattached_default(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].initial_particle_count = 2;
    fake_types[0][0].variables.radius = 2.0f;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

static void action_new_unattached_default(struct particle_system_api *api)
{
    real_point3d position = { 1.0f, 0.0f, 0.0f };
    real_vector3d velocity = { 0.5f, 0.0f, 0.0f };
    real_argb_color color = { 1.0f, 0.25f, 0.5f, 0.75f };
    out_i[0] = api->new_unattached(0, &position, &velocity, &color, 1.5f);
}

static void setup_new_unattached_scaled(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].flags =
        FX_PARTICLE_SYSTEM_DEFINITIONS_INITIAL_COUNT_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_TINT_BY_EFFECT_COLOR |
        FX_PARTICLE_SYSTEM_DEFINITIONS_MINIMUM_COUNT_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_CREATION_RATE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_SCALE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_ANIMATION_RATE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_ROTATION_RATE_SCALES;
    fake_types[0][0].initial_particle_count = 4;
    fake_types[0][0].variables.radius = 2.0f;
    fake_type_states[0][0][0].variables.minimum_particle_count = 3.0f;
    fake_type_states[0][0][0].variables.particle_creation_rate = 5.0f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.scale = 2.0f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.animation_rate = 3.0f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.rotation_rate = 4.0f;
    fake_type_states[0][0][0].variables.particle_state_multipliers.radius = 1.5f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.color.alpha = 0.8f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.color.red = 0.5f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.color.green = 0.25f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.color.blue = 0.75f;
    reset_particle_state(0, 0, 0);
    fake_particle_states[0][0][0].scale_lower_bound = 0.5f;
    fake_particle_states[0][0][0].scale_upper_bound = 1.5f;
    fake_particle_states[0][0][0].animation_rate_lower_bound = 2.0f;
    fake_particle_states[0][0][0].animation_rate_upper_bound = 4.0f;
    fake_particle_states[0][0][0].rotation_rate_lower_bound = 3.0f;
    fake_particle_states[0][0][0].rotation_rate_upper_bound = 5.0f;
    fake_particle_states[0][0][0].color_lower_bound.alpha = 0.2f;
    fake_particle_states[0][0][0].color_lower_bound.red = 0.1f;
    fake_particle_states[0][0][0].color_lower_bound.green = 0.2f;
    fake_particle_states[0][0][0].color_lower_bound.blue = 0.3f;
    fake_particle_states[0][0][0].color_upper_bound.alpha = 0.9f;
    fake_particle_states[0][0][0].color_upper_bound.red = 0.8f;
    fake_particle_states[0][0][0].color_upper_bound.green = 0.7f;
    fake_particle_states[0][0][0].color_upper_bound.blue = 0.6f;
    fake_particle_states[0][0][0].variables.radius = 1.25f;
}

static void action_new_unattached_scaled(struct particle_system_api *api)
{
    real_point3d position = { 2.0f, 0.0f, 1.0f };
    real_vector3d velocity = { -0.5f, 0.25f, 0.0f };
    real_argb_color color = { 0.5f, 0.25f, 0.75f, 1.0f };
    out_i[0] = api->new_unattached(0, &position, &velocity, &color, 1.5f);
}

static void setup_new_unattached_fail_states(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].type_states.count = 0;
}

static void setup_new_unattached_no_types(struct particle_system_api *api)
{
    setup_pools(api);
    fake_definitions[0].types.count = 0;
}

static void setup_new_unattached_type_clamp(struct particle_system_api *api)
{
    int t;
    setup_pools(api);
    fake_definitions[0].types.count = 6;
    for (t = 0; t < 6; t++)
    {
        fake_types[0][t].initial_particle_count = 1;
        fake_type_states[0][t][0].variables.particle_creation_rate = 0.0f;
    }
}

static void action_new_unattached_position(struct particle_system_api *api)
{
    real_point3d position = { 1.0f, 0.0f, 0.0f };
    real_vector3d velocity = { 0.5f, 0.0f, 0.0f };
    real_argb_color color = { 1.0f, 0.25f, 0.5f, 0.75f };
    out_i[0] = api->new_unattached(0, &position, &velocity, &color, 1.5f);
}

static void setup_new_unattached_invalid_initial(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].initial_particle_count = 2;
    fake_types[0][0].initial_particle_creation_physics = 9;
    fake_types[0][0].variables.radius = 2.0f;
}

static void setup_new_unattached_cap128(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].initial_particle_count = 200;
    fake_types[0][0].variables.radius = 1.0f;
    fake_types[0][0].flags =
        FX_PARTICLE_SYSTEM_DEFINITIONS_INITIAL_COUNT_SCALES;
}

static void setup_new_attached_valid(struct particle_system_api *api)
{
    setup_pools(api);
    fake_attachments[0][0].primary_scale_function_reference = 3;
    fake_attachments[0][0].change_color_reference = 2;
    fake_objects[0].object.flags = _object_connected_to_map_bit;
    fake_objects[0].object.position.x = 4.0f;
    fake_objects[0].object.position.y = 5.0f;
    fake_objects[0].object.position.z = 6.0f;
    test_function_value_return = TRUE;
    test_function_value_written = 2.25f;
    test_marker_count = 1;
    test_object_velocity.i = 0.5f;
    test_object_velocity.j = 0.25f;
    test_object_velocity.k = 0.125f;
    fake_types[0][0].initial_particle_count = 1;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

static void action_new_attached(struct particle_system_api *api)
{
    out_i[0] = api->new_attached(0, 0, 0);
}

static void setup_new_attached_invalid_color_once(struct particle_system_api *api)
{
    setup_pools(api);
    fake_attachments[0][0].change_color_reference = 5;
    fake_attachments[0][0].primary_scale_function_reference = 2;
    test_function_value_return = TRUE;
    test_function_value_written = 1.0f;
    fake_types[0][0].initial_particle_count = 0;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

static void action_new_attached_twice(struct particle_system_api *api)
{
    out_i[0] = api->new_attached(0, 0, 0);
    out_i[1] = api->new_attached(0, 1, 0);
}

static void setup_new_attached_inactive(struct particle_system_api *api)
{
    setup_pools(api);
    fake_objects[0].object.flags = _object_connected_to_map_bit;
    test_function_value_return = FALSE;
    test_function_value_written = 0.5f;
    fake_types[0][0].initial_particle_count = 2;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

static void setup_new_attached_fail(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].type_states.count = 0;
}

static void setup_new_unattached_explosion(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].initial_particle_count = 2;
    fake_types[0][0].initial_particle_creation_physics = 1;
    fake_constants[0][0][0].k = 2.0f;
    fake_constants[0][0][1].k = 3.0f;
    fake_constants[0][0][2].k = 4.0f;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

static void action_new_unattached_grounded(struct particle_system_api *api)
{
    real_point3d position = { 1.0f, 0.0f, 2.0f };
    real_vector3d velocity = { 0.5f, 0.25f, -0.5f };
    real_argb_color color = { 1.0f, 1.0f, 1.0f, 1.0f };
    out_i[0] = api->new_unattached(0, &position, &velocity, &color, 1.0f);
}

static void setup_new_unattached_grounded_state(struct particle_system_api *api)
{
    setup_new_unattached_explosion(api);
}

static void action_new_unattached_grounded_state(struct particle_system_api *api)
{
    real_point3d position = { 1.0f, 0.0f, 2.0f };
    real_vector3d velocity = { 0.5f, 0.25f, -0.5f };
    real_argb_color color = { 1.0f, 1.0f, 1.0f, 1.0f };
    int32_t index;
    struct particle_system_datum *system;
    index = api->new_unattached(0, &position, &velocity, &color, 1.0f);
    out_i[0] = index;
    system = (struct particle_system_datum *)datum_get(*api->systems, index);
    if (system)
    {
        system->physics_state.explosion.grounded = TRUE;
        system->types[0].variables.particle_creation_rate = 20.0f;
        api->update(0.1f);
    }
}

static void setup_new_unattached_jet(struct particle_system_api *api)
{
    setup_pools(api);
    fake_types[0][0].initial_particle_count = 2;
    fake_types[0][0].initial_particle_creation_physics = 2;
    fake_constants[0][0][0].k = 30.0f;
    fake_constants[0][0][1].k = 0.5f;
    fake_constants[0][0][2].k = 1.0f;
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
}

/* ---------- update cases ---------- */

static void setup_update_attached_transition(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;

    setup_pools(api);
    fake_objects[0].object.flags = _object_connected_to_map_bit;
    fake_objects[0].object.position.x = 10.0f;
    fake_objects[0].object.position.y = 1.0f;
    fake_objects[0].object.position.z = 2.0f;
    fake_objects[0].object.location.cluster_index = 1;
    test_object_velocity.i = 0.5f;
    test_object_velocity.j = 0.25f;
    test_object_velocity.k = 0.1f;
    test_function_value_return = TRUE;
    test_function_value_written = 1.5f;
    fake_definitions[0].system_update_physics = 1;
    fake_types[0][0].flags =
        FX_PARTICLE_SYSTEM_DEFINITIONS_TINT_BY_EFFECT_COLOR |
        FX_PARTICLE_SYSTEM_DEFINITIONS_MINIMUM_COUNT_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_CREATION_RATE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_SCALE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_ANIMATION_RATE_SCALES |
        FX_PARTICLE_SYSTEM_DEFINITIONS_ROTATION_RATE_SCALES;
    fake_types[0][0].variables.radius = 2.0f;
    fake_types[0][0].type_states.count = 2;
    fake_type_states[0][0][0].variables.particle_creation_rate = 5.0f;
    fake_type_states[0][0][0].variables.minimum_particle_count = 3.0f;
    fake_type_states[0][0][0].variables.particle_state_randomized_multipliers.scale = 1.0f;
    fake_type_states[0][0][1].duration_lower_bound = 0.5f;
    fake_type_states[0][0][1].duration_upper_bound = 0.5f;
    fake_type_states[0][0][1].transition_time_lower_bound = 0.25f;
    fake_type_states[0][0][1].transition_time_upper_bound = 0.25f;
    fake_type_states[0][0][1].variables.particle_state_randomized_multipliers.scale = 2.0f;
    fake_type_states[0][0][1].variables.particle_state_randomized_multipliers.animation_rate = 2.0f;
    fake_type_states[0][0][1].variables.particle_state_randomized_multipliers.rotation_rate = 2.0f;
    fake_type_states[0][0][1].variables.particle_state_randomized_multipliers.color.red = 0.5f;
    fake_type_states[0][0][1].variables.particle_state_multipliers.radius = 1.5f;
    fake_type_states[0][0][1].variables.minimum_particle_count = 2.0f;
    fake_type_states[0][0][1].variables.particle_creation_rate = 3.0f;
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].point_physics.index = 0;
    fake_particle_states[0][0][0].variables.radius = 0.75f;
    fake_particle_states[0][0][0].scale_lower_bound = 0.5f;
    fake_particle_states[0][0][0].scale_upper_bound = 1.5f;
    fake_particle_states[0][0][0].animation_rate_lower_bound = 2.0f;
    fake_particle_states[0][0][0].animation_rate_upper_bound = 4.0f;
    fake_particle_states[0][0][0].rotation_rate_lower_bound = 3.0f;
    fake_particle_states[0][0][0].rotation_rate_upper_bound = 5.0f;
    fake_particle_states[0][0][0].color_lower_bound.alpha = 0.2f;
    fake_particle_states[0][0][0].color_upper_bound.alpha = 0.8f;
    fake_particle_states[0][0][1].duration_lower_bound = 0.5f;
    fake_particle_states[0][0][1].duration_upper_bound = 0.5f;
    fake_particle_states[0][0][1].point_physics.index = 1;
    fake_particle_states[0][0][1].variables.radius = 1.25f;
    fake_particle_states[0][0][1].sequence_index = 1;
    fake_particle_states[0][0][1].color_lower_bound.red = 0.5f;
    fake_particle_states[0][0][1].color_upper_bound.red = 1.0f;

    sys = install_system(api, 0, 0);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->scale = 1.0f;
    system->color.alpha = 0.8f;
    system->color.red = 0.5f;
    system->color.green = 0.25f;
    system->color.blue = 1.0f;
    system->types[0].state_index = 0;
    system->types[0].transition_state_index = NONE;
    system->types[0].time_left_in_state = 0.1f;
    system->types[0].state_length = 1.0f;
    system->types[0].variables.particle_creation_rate = 5.0f;
    system->types[0].variables.minimum_particle_count = 3.0f;
    p = install_particle(api, sys, 0, NONE, 1.0f, 2.0f, 3.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->time_left_in_state = 0.2f;
    particle->state_length = 1.0f;
    particle->randomized_variables.scale = 1.2f;
    particle->randomized_variables.animation_rate = 2.0f;
    particle->randomized_variables.rotation_rate = 3.0f;
    particle->transition_randomized_variables.scale = 0.4f;
    particle->transition_randomized_variables.animation_rate = 1.0f;
    particle->transition_randomized_variables.rotation_rate = 0.5f;
    test_physics_move = TRUE;
    test_physics_cluster_override = 1;
}

static void action_update(struct particle_system_api *api)
{
    api->update(0.25f);
}

static void setup_update_unattached_point_physics(struct particle_system_api *api)
{
    int sys;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_definitions[0].system_update_point_physics.index = 0;
    fake_definitions[0].system_update_physics = 0;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->position.x = 1.0f;
    system->position.y = 0.0f;
    system->position.z = 0.0f;
    system->velocity.i = 2.0f;
    system->velocity.j = 3.0f;
    system->velocity.k = 4.0f;
    system->types[0].variables.particle_creation_rate = 0.0f;
    test_physics_move = TRUE;
}

static void action_update_half(struct particle_system_api *api)
{
    api->update(0.5f);
}

static void setup_update_invalid_indices(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_definitions[0].system_update_physics = 9;
    fake_types[0][0].initial_particle_creation_physics = 7;
    fake_type_states[0][0][0].particle_creation_physics = 5;
    fake_type_states[0][0][0].particle_update_physics = 4;
    fake_type_states[0][0][0].variables.particle_creation_rate = 10.0f;
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 10.0f;
    system->types[0].state_length = 10.0f;
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
}

static void action_update_tenth(struct particle_system_api *api)
{
    api->update(0.1f);
}

static void setup_update_markers(struct particle_system_api *api)
{
    int sys;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_objects[0].object.flags = _object_connected_to_map_bit;
    fake_objects[0].object.location.cluster_index = 1;
    test_function_value_return = TRUE;
    test_function_value_written = 1.0f;
    test_marker_count = 2;
    test_mcc_marker_override = 2;
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    fake_type_states[0][0][0].variables.particle_creation_rate = 20.0f;
    sys = install_system(api, 0, 0);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 10.0f;
    system->types[0].state_length = 10.0f;
}

static void setup_update_markers_suppressed(struct particle_system_api *api)
{
    setup_update_markers(api);
    test_mcc_marker_override = 0;
}

static void setup_update_rate_fraction(struct particle_system_api *api)
{
    int sys;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_type_states[0][0][0].variables.particle_creation_rate = 10.0f;
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 10.0f;
    system->types[0].state_length = 10.0f;
    system->types[0].fractional_particle_count = 0.9f;
}

static void action_update_twice_rate(struct particle_system_api *api)
{
    api->update(0.2f);
    api->update(0.02f);
}

static void setup_update_min_count(struct particle_system_api *api)
{
    int sys;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_type_states[0][0][0].variables.particle_creation_rate = 0.0f;
    fake_type_states[0][0][0].variables.minimum_particle_count = 5.0f;
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 5.0f;
    system->types[0].state_length = 10.0f;
    system->types[0].variables.minimum_particle_count = 5.0f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 5.0f;
    system->types[0].state_length = 10.0f;
    system->types[0].variables.minimum_particle_count = 0.0f;
}

static void setup_update_particle_death(struct particle_system_api *api)
{
    int sys, pa, pb, pc;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_types[0][0].flags = FX_PARTICLE_SYSTEM_DEFINITIONS_DIES_ON_GROUND;
    fake_types[0][0].type_states.count = 1;
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].duration_lower_bound = 1.0f;
    fake_particle_states[0][0][0].duration_upper_bound = 1.0f;
    fake_particle_states[0][0][0].transition_time_lower_bound = 0.2f;
    fake_particle_states[0][0][0].transition_time_upper_bound = 0.2f;
    fake_particle_states[0][0][1].duration_lower_bound = 0.5f;
    fake_particle_states[0][0][1].duration_upper_bound = 0.5f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 10.0f;
    system->types[0].state_length = 10.0f;
    pa = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, pa);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, pa);
    particle->valid = 0;
    pb = install_particle(api, sys, 0, NONE, 2.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, pb);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, pb);
    particle->state_index = 0;
    particle->time_left_in_state = 0.1f;
    particle->state_length = 1.0f;
    pc = install_particle(api, sys, 0, NONE, 3.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, pc);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, pc);
    particle->state_index = 0;
    particle->time_left_in_state = 0.1f;
    particle->state_length = 1.0f;
    test_physics_result_flags = 1u << 2;
}

static void action_update_particle_death(struct particle_system_api *api)
{
    api->update(0.15f);
    api->update(0.15f);
}

static void setup_update_particle_initialize(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_type_states[0][0][0].duration_lower_bound = 10.0f;
    fake_type_states[0][0][0].duration_upper_bound = 10.0f;
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].duration_lower_bound = 1.0f;
    fake_particle_states[0][0][0].duration_upper_bound = 1.0f;
    fake_particle_states[0][0][0].scale_lower_bound = 0.5f;
    fake_particle_states[0][0][0].scale_upper_bound = 1.5f;
    fake_particle_states[0][0][0].animation_rate_lower_bound = 2.0f;
    fake_particle_states[0][0][0].animation_rate_upper_bound = 4.0f;
    fake_particle_states[0][0][0].rotation_rate_lower_bound = 3.0f;
    fake_particle_states[0][0][0].rotation_rate_upper_bound = 5.0f;
    fake_particle_states[0][0][0].color_lower_bound.alpha = 0.2f;
    fake_particle_states[0][0][0].color_upper_bound.alpha = 0.8f;
    fake_particle_states[0][0][1].sequence_index = 1;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    system->types[0].state_index = 0;
    system->types[0].time_left_in_state = 10.0f;
    system->types[0].state_length = 10.0f;
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->state_index = NONE;
    particle->time_left_in_state = 0.0f;
    particle->state_length = 0.0f;
}

static void setup_update_disabled_delete(struct particle_system_api *api)
{
    int sys1, sys2, p;
    struct particle_system_datum *system;
    setup_pools(api);
    fake_objects[0].object.flags = _object_connected_to_map_bit;
    fake_types[0][0].flags = FX_PARTICLE_SYSTEM_DEFINITIONS_DISABLED;
    sys1 = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys1);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    p = install_particle(api, sys1, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys1, 0, p);
    sys2 = install_system(api, 0, 0);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys2);
    system->flags = FX_PARTICLE_SYSTEMS_ACTIVE_FLAG;
    p = install_particle(api, sys2, 0, NONE, 2.0f, 0.0f, 0.0f);
    append_particle(api, sys2, 0, p);
}


/* ---------- render cases ---------- */

static void action_render(struct particle_system_api *api)
{
    api->render();
}

static void setup_render_simple_normal(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_particle_states[0][0][0].sequence_index = 0;
    fake_particle_states[0][0][0].variables.radius = 0.75f;
    fake_particle_states[0][0][0].shader.framebuffer_blend_function = 0;
    fake_particle_states[0][0][0].shader.primary_map_flags = 3;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->lighting.red = 0.5f;
    system->lighting.green = 0.25f;
    system->lighting.blue = 1.0f;
    system->types[0].variables.particle_state_randomized_multipliers.scale = 2.0f;
    system->types[0].variables.particle_state_randomized_multipliers.color.alpha = 0.5f;
    system->types[0].variables.particle_state_randomized_multipliers.color.red = 0.8f;
    system->types[0].variables.particle_state_randomized_multipliers.color.green = 0.6f;
    system->types[0].variables.particle_state_randomized_multipliers.color.blue = 0.4f;
    p = install_particle(api, sys, 0, NONE, 1.0f, 2.0f, 3.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->sprite_index = 2.0f;
    particle->rotation = 0.5f;
    particle->axis.i = 0.0f;
    particle->axis.j = 1.0f;
    particle->axis.k = 0.0f;
    particle->randomized_variables.scale = 1.5f;
    particle->randomized_variables.color.alpha = 0.8f;
    particle->randomized_variables.color.red = 0.25f;
    particle->randomized_variables.color.green = 0.5f;
    particle->randomized_variables.color.blue = 0.75f;
    test_system_thinning = 1;
    test_render_visible_mode = 1;
}

static void setup_render_rotational_transition(struct particle_system_api *api)
{
    int sys, p1, p2;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_types[0][0].complex_sprite_render_mode =
        FX_PARTICLE_SYSTEM_DEFINITIONS_COMPLEX_SPRITE_ROTATIONAL;
    fake_types[0][0].flags = 1u << 7;
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].bitmaps.index = 0;
    fake_particle_states[0][0][0].sequence_index = 0;
    fake_particle_states[0][0][0].shader.framebuffer_blend_function = 1;
    fake_particle_states[0][0][0].shader.primary_map_flags = 1;
    fake_particle_states[0][0][0].variables.radius = 0.5f;
    fake_particle_states[0][0][1].bitmaps.index = 1;
    fake_particle_states[0][0][1].sequence_index = 1;
    fake_particle_states[0][0][1].shader.framebuffer_blend_function = 1;
    fake_particle_states[0][0][1].shader.primary_map_flags = 1;
    fake_particle_states[0][0][1].variables.radius = 0.9f;
    fake_bitmap_sequences[0][0].sprites.count = 2;
    fake_bitmap_sequences[0][1].sprites.count = 3;
    fake_bitmap_sequences[1][1].sprites.count = 4;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->types[0].variables.particle_state_randomized_multipliers.scale = 2.0f;
    system->types[0].variables.particle_state_randomized_multipliers.color.alpha = 0.5f;
    system->types[0].variables.particle_state_randomized_multipliers.color.red = 1.0f;
    system->types[0].variables.particle_state_randomized_multipliers.color.green = 0.5f;
    system->types[0].variables.particle_state_randomized_multipliers.color.blue = 0.25f;
    p1 = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p1);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p1);
    particle->state_index = 0;
    particle->transition_state_index = 1;
    particle->time_left_in_state = 0.5f;
    particle->state_length = 1.0f;
    particle->sprite_index = -1.0f;
    particle->randomized_variables.scale = 1.0f;
    particle->randomized_variables.color.alpha = 1.0f;
    particle->randomized_variables.color.red = 1.0f;
    particle->randomized_variables.color.green = 1.0f;
    particle->randomized_variables.color.blue = 1.0f;
    particle->transition_randomized_variables.scale = 2.0f;
    particle->transition_randomized_variables.color.alpha = 0.5f;
    particle->transition_randomized_variables.color.red = 0.25f;
    particle->transition_randomized_variables.color.green = 0.75f;
    particle->transition_randomized_variables.color.blue = 0.5f;
    p2 = install_particle(api, sys, 0, NONE, 2.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p2);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p2);
    particle->state_index = 0;
    particle->transition_state_index = 1;
    particle->time_left_in_state = 0.5f;
    particle->state_length = 1.0f;
    particle->sprite_index = -1.0f;
    test_system_thinning = 2;
    test_kept_mode = 2;
}

static void setup_render_coalesce(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].bitmaps.index = 0;
    fake_particle_states[0][0][0].sequence_index = 0;
    fake_particle_states[0][0][0].shader.framebuffer_blend_function = 0;
    fake_particle_states[0][0][0].shader.primary_map_flags = 7;
    fake_particle_states[0][0][1].bitmaps.index = 0;
    fake_particle_states[0][0][1].sequence_index = 0;
    fake_particle_states[0][0][1].shader.framebuffer_blend_function = 0;
    fake_particle_states[0][0][1].shader.primary_map_flags = 7;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->lighting.red = 0.5f; system->lighting.green = 0.5f; system->lighting.blue = 0.5f;
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->state_index = 0;
    particle->transition_state_index = 1;
    particle->time_left_in_state = 0.5f;
    particle->state_length = 1.0f;
    particle->sprite_index = 1.0f;
}

static void setup_render_transition_weights(struct particle_system_api *api)
{
    int sys;
    int i;
    float times[5] = { 0.5f, 2.0f, -1.0f, 0.009f, 0.02f };
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].bitmaps.index = 0;
    fake_particle_states[0][0][0].sequence_index = 0;
    fake_particle_states[0][0][0].shader.framebuffer_blend_function = 1;
    fake_particle_states[0][0][0].shader.primary_map_flags = 1;
    fake_particle_states[0][0][0].variables.radius = 0.4f;
    fake_particle_states[0][0][1].bitmaps.index = 1;
    fake_particle_states[0][0][1].sequence_index = 1;
    fake_particle_states[0][0][1].shader.framebuffer_blend_function = 1;
    fake_particle_states[0][0][1].shader.primary_map_flags = 1;
    fake_particle_states[0][0][1].variables.radius = 1.2f;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->types[0].variables.particle_state_randomized_multipliers.scale = 1.5f;
    for (i = 0; i < 5; i++)
    {
        int p = install_particle(api, sys, 0, NONE, (float)(i + 1), 0.0f, 0.0f);
        append_particle(api, sys, 0, p);
        particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
        particle->state_index = 0;
        particle->transition_state_index = 1;
        particle->time_left_in_state = times[i];
        particle->state_length = 1.0f;
        particle->sprite_index = 1.0f;
    }
}

static void setup_render_sequence_cases(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    fake_types[0][0].complex_sprite_render_mode =
        FX_PARTICLE_SYSTEM_DEFINITIONS_COMPLEX_SPRITE_ROTATIONAL;
    fake_types[0][0].particle_states.count = 2;
    fake_particle_states[0][0][0].bitmaps.index = 0;
    fake_particle_states[0][0][0].sequence_index = 0;
    fake_particle_states[0][0][0].shader.framebuffer_blend_function = 0;
    fake_particle_states[0][0][0].shader.primary_map_flags = 1;
    fake_particle_states[0][0][1].bitmaps.index = 0;
    fake_particle_states[0][0][1].sequence_index = 2;
    fake_particle_states[0][0][1].shader.framebuffer_blend_function = 0;
    fake_particle_states[0][0][1].shader.primary_map_flags = 1;
    fake_bitmap_groups[0].sequences.count = 4;
    fake_bitmap_sequences[0][0].sprites.count = 0;
    fake_bitmap_sequences[0][1].sprites.count = 0;
    fake_bitmap_sequences[0][2].sprites.count = 2;
    fake_bitmap_sequences[0][3].sprites.count = 1;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 1.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->state_index = 0;
    particle->sprite_index = 1.0f;
    p = install_particle(api, sys, 0, NONE, 2.0f, 0.0f, 0.5f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->state_index = 1;
    particle->sprite_index = -1.0f;
    p = install_particle(api, sys, 0, NONE, 3.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->state_index = 1;
    particle->sprite_index = -2.5f;
    test_render_visible_mode = 1;
}

static void setup_render_gates(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    /* System skipped by cluster NONE. */
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->location.cluster_index = NONE;
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    /* System with potential visibility false. */
    sys = install_system(api, 0, NONE);
    test_potentially_visible = FALSE;
    out_i[0] = sys;
    /* Disabled type. */
    fake_types[0][1].flags = FX_PARTICLE_SYSTEM_DEFINITIONS_DISABLED;
    out_i[1] = sys;
}

static void setup_render_gates_full(struct particle_system_api *api)
{
    int sys, p;
    struct particle_system_datum *system;
    struct ps_particle_datum *particle;
    setup_pools(api);
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->location.cluster_index = NONE;
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);

    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    system->location.cluster_index = 0;
    out_i[0] = sys;
    test_potentially_visible = FALSE;
    p = install_particle(api, sys, 0, NONE, 2.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    test_potentially_visible = TRUE;

    /* Disabled type inside visible system. */
    fake_types[0][0].flags = FX_PARTICLE_SYSTEM_DEFINITIONS_DISABLED;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    p = install_particle(api, sys, 0, NONE, 3.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);

    /* MCC visibility false skips the type. */
    fake_types[0][0].flags = 0;
    test_mcc_visible = FALSE;
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    p = install_particle(api, sys, 0, NONE, 4.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    test_mcc_visible = TRUE;

    /* Valid system whose particles are invalid/invisible. */
    sys = install_system(api, 0, NONE);
    system = (struct particle_system_datum *)datum_get(*api->systems, sys);
    p = install_particle(api, sys, 0, NONE, 5.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    particle = (struct ps_particle_datum *)datum_get(*api->particles, p);
    particle->valid = 0;
    test_render_visible_mode = 0;
    p = install_particle(api, sys, 0, NONE, 6.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
}

static void setup_render_enabled_false(struct particle_system_api *api)
{
    int sys, p;
    setup_pools(api);
    sys = install_system(api, 0, NONE);
    p = install_particle(api, sys, 0, NONE, 1.0f, 0.0f, 0.0f);
    append_particle(api, sys, 0, p);
    render_particle_systems_enabled = FALSE;
}
