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
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "game/game.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "memory/data.h"
#include "math/real_math.h"
#include "game/game_globals.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "saved games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "../../../games/halo_blood/effects/effects_abi.h"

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
#undef sin
#undef cos
#include <string.h>

#define MAX_FAKE_DEFINITIONS 4
#define MAX_FAKE_OBJECTS 4
#define MAX_FAKE_EVENTS 4
#define MAX_FAKE_PARTS 4
#define MAX_FAKE_PARTICLES 4
#define MAX_FAKE_LOCATIONS 4
#define MAX_FAKE_PLAYERS 4
#define MAX_FAKE_ATTACHMENTS 8

/* ---------- API tables ---------- */

extern struct data_array *effect_data;
extern struct data_array *effect_location_data;
extern struct data_array *ref_effect_data;
extern struct data_array *ref_effect_location_data;
extern boolean effects_corpse_nonviolent;
extern boolean debug_effects_nonviolent;
extern boolean effects_port_harmless;
extern boolean ref_effects_corpse_nonviolent;
extern boolean ref_debug_effects_nonviolent;
extern boolean ref_effects_port_harmless;

extern void ref_effects_initialize(void);
extern void ref_effects_initialize_for_new_map(void);
extern void ref_effects_dispose_from_old_map(void);
extern void ref_effects_dispose(void);
extern void ref_effect_delete(int32_t effect_index);
extern int32_t ref_effect_new_looping(int32_t definition_index, int32_t object_index,
    short scale_a_function_index, short scale_b_function_index, short change_color_index);
extern int32_t ref_effect_new_from_object(int32_t definition_index, int32_t owner_object_index,
    int32_t object_index, short force_local_player_index, real scale_a, real scale_b,
    real_rgb_color const *color, struct effect_vector_field const *impulse_field);
extern int32_t ref_effect_new_attached_from_markers(int32_t definition_index,
    int32_t owner_object_index, int32_t object_index, short node_index, short marker_count,
    char const **marker_names, real_point3d const *marker_points,
    real_vector3d const *marker_forwards, real scale_a, real scale_b,
    real_rgb_color const *color, struct effect_vector_field const *impulse_field);
extern int32_t ref_effect_new_unattached_from_markers(int32_t definition_index,
    int32_t owner_object_index, real_vector3d const *translational_velocity,
    short marker_count, char const **marker_names, real_point3d const *marker_points,
    real_vector3d const *marker_forwards, real scale_a, real scale_b,
    real_rgb_color const *color, struct effect_vector_field const *impulse_field,
    boolean can_be_deterministic);
extern void ref_effects_update(real dt);
extern void ref_effects_start_on_first_person_weapon(short local_player_index, int32_t object_index);
extern void ref_effects_stop_on_first_person_weapon(short local_player_index);
extern void ref_effects_information_get(struct effects_information *information);
extern void ref_effects_disconnect_from_structure_bsp(void);
extern void ref_effects_reconnect_to_structure_bsp(void);
extern void ref_effect_stop(int32_t effect_index, boolean and_delete);
extern boolean ref_dangerous_effects_near_player(void);
extern boolean ref_dangerous_effects_near_unit(int32_t unit_index);
extern real ref_real_local_random(void);

struct effects_api {
    struct data_array **effect_data;
    struct data_array **location_data;
    boolean *corpse_nonviolent;
    boolean *debug_nonviolent;
    boolean *port_harmless;
    void (*initialize)(void);
    void (*initialize_for_new_map)(void);
    void (*dispose_from_old_map)(void);
    void (*dispose)(void);
    void (*effect_delete)(int32_t);
    int32_t (*effect_new_looping)(int32_t, int32_t, short, short, short);
    int32_t (*effect_new_from_object)(int32_t, int32_t, int32_t, short, real, real,
        real_rgb_color const *, struct effect_vector_field const *);
    int32_t (*effect_new_attached_from_markers)(int32_t, int32_t, int32_t, short, short,
        char const **, real_point3d const *, real_vector3d const *, real, real,
        real_rgb_color const *, struct effect_vector_field const *);
    int32_t (*effect_new_unattached_from_markers)(int32_t, int32_t,
        real_vector3d const *, short, char const **, real_point3d const *,
        real_vector3d const *, real, real, real_rgb_color const *,
        struct effect_vector_field const *, boolean);
    void (*effects_update)(real);
    void (*start_on_first_person_weapon)(short, int32_t);
    void (*stop_on_first_person_weapon)(short);
    void (*information_get)(struct effects_information *);
    void (*disconnect_from_structure_bsp)(void);
    void (*reconnect_to_structure_bsp)(void);
    void (*effect_stop)(int32_t, boolean);
    boolean (*dangerous_near_player)(void);
    boolean (*dangerous_near_unit)(int32_t);
    real (*real_local_random)(void);
};

static struct effects_api ref_api = {
    &ref_effect_data, &ref_effect_location_data,
    &ref_effects_corpse_nonviolent, &ref_debug_effects_nonviolent,
    &ref_effects_port_harmless,
    ref_effects_initialize, ref_effects_initialize_for_new_map,
    ref_effects_dispose_from_old_map, ref_effects_dispose,
    ref_effect_delete, ref_effect_new_looping, ref_effect_new_from_object,
    ref_effect_new_attached_from_markers,
    ref_effect_new_unattached_from_markers, ref_effects_update,
    ref_effects_start_on_first_person_weapon,
    ref_effects_stop_on_first_person_weapon, ref_effects_information_get,
    ref_effects_disconnect_from_structure_bsp,
    ref_effects_reconnect_to_structure_bsp, ref_effect_stop,
    ref_dangerous_effects_near_player, ref_dangerous_effects_near_unit,
    ref_real_local_random,
};

static struct effects_api adapter_api = {
    &effect_data, &effect_location_data,
    &effects_corpse_nonviolent, &debug_effects_nonviolent,
    &effects_port_harmless,
    effects_initialize, effects_initialize_for_new_map,
    effects_dispose_from_old_map, effects_dispose,
    effect_delete, effect_new_looping, effect_new_from_object,
    effect_new_attached_from_markers,
    effect_new_unattached_from_markers, effects_update,
    effects_start_on_first_person_weapon,
    effects_stop_on_first_person_weapon, effects_information_get,
    effects_disconnect_from_structure_bsp,
    effects_reconnect_to_structure_bsp, effect_stop,
    dangerous_effects_near_player, dangerous_effects_near_unit,
    real_local_random,
};

/* ---------- host storage ---------- */

struct fake_definition {
    struct effect_definition definition;
    struct effect_event_definition events[MAX_FAKE_EVENTS];
    struct effect_part_definition parts[MAX_FAKE_EVENTS][MAX_FAKE_PARTS];
    struct chupa_halo_effect_particles_tag_definition particles[MAX_FAKE_EVENTS][MAX_FAKE_PARTICLES];
    struct chupa_halo_effect_location_definition locations[MAX_FAKE_LOCATIONS];
};

static struct fake_definition fake_definitions[MAX_FAKE_DEFINITIONS];
static struct object_definition fake_object_definitions[MAX_FAKE_DEFINITIONS];
static struct biped_datum fake_bipeds[MAX_FAKE_OBJECTS];
static struct object_marker test_object_markers[MAX_FAKE_OBJECTS][4];
static struct object_marker test_fp_markers[MAX_FAKE_OBJECTS][4];
static real_matrix4x3 test_node_matrices[MAX_FAKE_OBJECTS][4];
static real_matrix4x3 test_fp_node_matrices[MAX_FAKE_OBJECTS][4];
static struct player_datum fake_players[MAX_FAKE_PLAYERS];
static struct data_array fake_player_data;

struct data_array *effect_data;
struct data_array *ref_effect_data;
struct data_array *player_data = &fake_player_data;

static uint32_t global_random_seed;
static uint32_t global_local_random_seed;

static int32_t test_game_time;
static boolean test_game_in_editor;
static short test_local_count;
static int32_t test_first_person_local_index;
static int32_t test_parent_indices[MAX_FAKE_OBJECTS];
static boolean test_object_present[MAX_FAKE_OBJECTS];
static boolean test_function_value_return;
static real test_function_value_written;
static boolean test_underwater;
static boolean test_visible_global;
static boolean test_visible_local;
static boolean test_interp_later;
static int32_t test_object_marker_count;
static int32_t test_fp_marker_count;
static int32_t test_player_count;
static boolean test_fail_effects;
static boolean test_fail_locations;
static boolean test_biped_dead[MAX_FAKE_OBJECTS];
static int32_t test_biped_time_of_death[MAX_FAKE_OBJECTS];
static real test_biped_radius[MAX_FAKE_OBJECTS];

void *impulse_test_user_data = (void *)0x1234;

static void impulse_translational(real_vector3d *velocity,
                                  real_point3d const *position, void *user_data)
{
    (void)user_data;
    velocity->i = position->x + 1.0f;
    velocity->j = position->y + 2.0f;
    velocity->k = position->z + 3.0f;
}

static void impulse_angular(real_vector3d *velocity,
                            real_point3d const *position, void *user_data)
{
    (void)user_data;
    velocity->i = position->z;
    velocity->j = position->x;
    velocity->k = position->y;
}

/* ---------- trace ---------- */

enum trace_type {
    EV_DATA_NEW,
    EV_DATA_VALID,
    EV_DATA_INVALID,
    EV_DATUM_NEW,
    EV_DATUM_DELETE,
    EV_ERROR,
    EV_OBJECT_TRY_GET,
    EV_OBJECT_GET,
    EV_PARENT,
    EV_FUNCTION_VALUE,
    EV_MARKER_QUERY,
    EV_NODE_MATRIX,
    EV_UNDERWATER,
    EV_LOCATION_POINT,
    EV_VISIBLE,
    EV_PARTICLE_SYSTEM_NEW,
    EV_OBJECT_IMPULSE_SOUND,
    EV_UNATTACHED_SOUND,
    EV_OBJECT_PLACEMENT_NEW,
    EV_OBJECT_NEW,
    EV_DECAL_NEW,
    EV_DAMAGE_DATA_NEW,
    EV_AREA_DAMAGE,
    EV_LIGHT_NEW,
    EV_PARTICLE_NEW,
    EV_INTERP_LATER,
    EV_FP_LOCAL_INDEX,
};

#define MAX_TRACE_EVENTS 8192
struct trace_event {
    int type;
    int i[10];
    float f[20];
};
static struct trace_event trace_events[MAX_TRACE_EVENTS];
static int trace_count;

static struct trace_event *trace_push(int type)
{
    struct trace_event *event;
    if (trace_count >= MAX_TRACE_EVENTS)
        abort();
    event = &trace_events[trace_count++];
    memset(event, 0, sizeof(*event));
    event->type = type;
    return event;
}

static uint32_t test_string_hash(const char *text)
{
    uint32_t hash = 2166136261u;
    if (text == NULL)
        return 0;
    while (*text)
    {
        hash ^= (unsigned char)*text++;
        hash *= 16777619u;
    }
    return hash;
}

/* ---------- fake data arrays ---------- */

struct fake_pool {
    struct data_array array;
    unsigned char *records;
    int capacity;
    int stride;
};
static struct fake_pool *fake_pools[8];
static int fake_pool_count;

static int pool_kind(const struct data_array *data)
{
    if (!data) return 2;
    if (strcmp(data->name, "effect") == 0) return 0;
    if (strcmp(data->name, "effect location") == 0) return 1;
    return 2;
}

static struct fake_pool *find_pool(struct data_array *data)
{
    int index;
    for (index = 0; index < fake_pool_count; index++)
        if (&fake_pools[index]->array == data)
            return fake_pools[index];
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
    effect_data = NULL;
    ref_effect_data = NULL;
    effect_location_data = NULL;
    ref_effect_location_data = NULL;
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
uint32_t csstrlen(const char *s) { return (uint32_t)strlen(s); }
void *debug_malloc(unsigned int size, boolean clear, const char *file, int32_t line)
{
    (void)file; (void)line;
    return clear ? calloc(1, (size_t)size) : malloc((size_t)size);
}
void debug_free(void *pointer, const char *file, int32_t line)
{
    (void)file; (void)line;
    free(pointer);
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
void error(short priority, const char *format, ...)
{
    struct trace_event *event = trace_push(EV_ERROR);
    event->i[0] = (int)priority;
    event->i[1] = (int)test_string_hash(format);
}
char *tag_get_name(int32_t tag_index)
{
    static char names[MAX_FAKE_DEFINITIONS][24];
    int index = tag_index;
    if (index < 0 || index >= MAX_FAKE_DEFINITIONS) index = 0;
    snprintf(names[index], sizeof(names[index]), "effect%d", index);
    return names[index];
}
const char *tag_name_strip_path(const char *name)
{
    return name;
}
void profile_enter_private(struct profile_section *section) { (void)section; }
void profile_exit_private(struct profile_section *section) { (void)section; }
boolean profile_global_enable = FALSE;

/* ---------- host stubs: data arrays ---------- */

struct data_array *game_state_data_new(const char *name, short maximum_count, short size)
{
    struct fake_pool *pool;
    struct trace_event *event;
    int kind = (strcmp(name, "effect") == 0) ? 0 : 1;

    event = trace_push(EV_DATA_NEW);
    event->i[0] = kind;
    event->i[1] = maximum_count;
    event->i[2] = size;

    if (kind == 0 && test_fail_effects) return NULL;
    if (kind == 1 && test_fail_locations) return NULL;

    if (fake_pool_count >= 8) abort();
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
    event->i[2] = 0;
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

void *datum_try_and_get(struct data_array *data, int32_t index)
{
    return datum_get(data, index);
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
    if (iterator->data == &fake_player_data)
    {
        while (iterator->absolute_index < fake_player_data.count)
        {
            int index = iterator->absolute_index++;
            if (fake_players[index].identifier != 0)
                return &fake_players[index];
        }
        return NULL;
    }
    if (!iterator->data)
        return NULL;
    {
        int32_t index = data_next_index(iterator->data,
            iterator->absolute_index == 0 ? NONE : iterator->absolute_index - 1);
        if (index == NONE)
            return NULL;
        iterator->absolute_index = (short)((short)index + 1);
        return datum_get(iterator->data, index);
    }
}

/* ---------- host stubs: tags and objects ---------- */

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    if (group_tag == EFFECT_DEFINITION_TAG)
    {
        if (tag_index >= 0 && tag_index < MAX_FAKE_DEFINITIONS)
            return &fake_definitions[tag_index].definition;
        return NULL;
    }
    if (group_tag == OBJECT_DEFINITION_TAG)
    {
        if (tag_index >= 0 && tag_index < MAX_FAKE_DEFINITIONS)
            return &fake_object_definitions[tag_index];
        return NULL;
    }
    return NULL;
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    int definition_index, event_index;
    (void)element_size;
    for (definition_index = 0; definition_index < MAX_FAKE_DEFINITIONS; definition_index++)
    {
        struct fake_definition *fake = &fake_definitions[definition_index];
        if (block == &fake->definition.events)
            return (index >= 0 && index < MAX_FAKE_EVENTS) ? &fake->events[index] : NULL;
        if (block == &fake->definition.locations)
            return (index >= 0 && index < MAX_FAKE_LOCATIONS) ? &fake->locations[index] : NULL;
        for (event_index = 0; event_index < MAX_FAKE_EVENTS; event_index++)
        {
            if (block == &fake->events[event_index].parts)
                return (index >= 0 && index < MAX_FAKE_PARTS)
                    ? &fake->parts[event_index][index] : NULL;
            if (block == &fake->events[event_index].particles)
                return (index >= 0 && index < MAX_FAKE_PARTICLES)
                    ? &fake->particles[event_index][index] : NULL;
        }
    }
    return NULL;
}

void *object_try_and_get_and_verify_type(int32_t object_index, uint32_t valid_type_flags)
{
    struct trace_event *event = trace_push(EV_OBJECT_TRY_GET);
    int present = object_index >= 0 && object_index < MAX_FAKE_OBJECTS &&
        test_object_present[object_index];
    (void)valid_type_flags;
    event->i[0] = object_index;
    event->i[1] = present;
    return present ? (void *)&fake_bipeds[object_index] : NULL;
}

void *object_get_and_verify_type(int32_t object_index, uint32_t valid_type_flags)
{
    struct trace_event *event = trace_push(EV_OBJECT_GET);
    (void)valid_type_flags;
    event->i[0] = object_index;
    if (object_index < 0 || object_index >= MAX_FAKE_OBJECTS)
        return NULL;
    return (void *)&fake_bipeds[object_index];
}

int32_t object_get_ultimate_parent(int32_t object_index)
{
    int32_t result = (object_index >= 0 && object_index < MAX_FAKE_OBJECTS)
        ? test_parent_indices[object_index] : object_index;
    struct trace_event *event = trace_push(EV_PARENT);
    event->i[0] = object_index;
    event->i[1] = result;
    return result;
}

boolean object_get_function_value(int32_t object_index, short function_index, real *value_reference)
{
    struct trace_event *event;
    if (value_reference != NULL)
        *value_reference = test_function_value_written;
    event = trace_push(EV_FUNCTION_VALUE);
    event->i[0] = object_index;
    event->i[1] = function_index;
    event->i[2] = test_function_value_return ? 1 : 0;
    event->f[0] = test_function_value_written;
    return test_function_value_return;
}

real_matrix4x3 *object_get_node_matrix(int32_t object_index, short node_index)
{
    struct trace_event *event = trace_push(EV_NODE_MATRIX);
    int slot = (int)(node_index & 3);
    event->i[0] = 0;
    event->i[1] = object_index;
    event->i[2] = node_index;
    if (object_index < 0 || object_index >= MAX_FAKE_OBJECTS) object_index = 0;
    return &test_node_matrices[object_index][slot];
}

real_matrix4x3 *first_person_weapon_get_node_matrix(short local_player_index, short node_index)
{
    struct trace_event *event = trace_push(EV_NODE_MATRIX);
    int slot = (int)(node_index & 3);
    int player = local_player_index & 3;
    event->i[0] = 1;
    event->i[1] = local_player_index;
    event->i[2] = node_index;
    return &test_fp_node_matrices[player][slot];
}

short object_get_marker_by_name(int32_t object_index, char const *name,
                                struct object_marker *markers, short maximum_marker_count)
{
    struct trace_event *event;
    short count = (short)test_object_marker_count;
    int index;
    if (count > maximum_marker_count) count = maximum_marker_count;
    if (count < 0) count = 0;
    for (index = 0; index < count; index++)
        markers[index] = test_object_markers[object_index & 3][index];
    event = trace_push(EV_MARKER_QUERY);
    event->i[0] = 0;
    event->i[1] = object_index;
    event->i[2] = (int)test_string_hash(name);
    event->i[3] = maximum_marker_count;
    event->i[4] = count;
    return count;
}

short first_person_weapon_get_marker_by_name(int32_t weapon_index, char const *name,
                                             struct object_marker *markers, short maximum_marker_count)
{
    struct trace_event *event;
    short count = (short)test_fp_marker_count;
    int index;
    if (count > maximum_marker_count) count = maximum_marker_count;
    if (count < 0) count = 0;
    for (index = 0; index < count; index++)
        markers[index] = test_fp_markers[weapon_index & 3][index];
    event = trace_push(EV_MARKER_QUERY);
    event->i[0] = 1;
    event->i[1] = weapon_index;
    event->i[2] = (int)test_string_hash(name);
    event->i[3] = maximum_marker_count;
    event->i[4] = count;
    return count;
}

int32_t first_person_weapon_get_local_index(int32_t weapon_index)
{
    struct trace_event *event = trace_push(EV_FP_LOCAL_INDEX);
    (void)weapon_index;
    event->i[0] = weapon_index;
    event->i[1] = test_first_person_local_index;
    return test_first_person_local_index;
}

short local_player_count(void)
{
    return test_local_count;
}

boolean game_in_editor(void)
{
    return test_game_in_editor;
}

int32_t game_time_get(void)
{
    return test_game_time;
}

/* ---------- host stubs: scenario ---------- */

void scenario_location_from_point(struct location *location, const real_point3d *point)
{
    struct trace_event *event = trace_push(EV_LOCATION_POINT);
    location->leaf_index = (int32_t)(point->x * 10.0f);
    location->cluster_index = (short)(point->y * 10.0f);
    location->bonus = (uint16_t)(point->z * 10.0f);
    event->f[0] = point->x;
    event->f[1] = point->y;
    event->f[2] = point->z;
    event->i[0] = location->leaf_index;
    event->i[1] = location->cluster_index;
    event->i[2] = location->bonus;
}

boolean scenario_location_underwater(struct location const *location,
                                     const real_point3d *position,
                                     short *optional_weather_palette_index)
{
    struct trace_event *event = trace_push(EV_UNDERWATER);
    (void)optional_weather_palette_index;
    event->i[0] = location->leaf_index;
    event->i[1] = location->cluster_index;
    event->i[2] = location->bonus;
    event->f[0] = position->x;
    event->f[1] = position->y;
    event->f[2] = position->z;
    event->i[3] = test_underwater ? 1 : 0;
    return test_underwater;
}

boolean scenario_location_potentially_visible(const struct location *location)
{
    struct trace_event *event = trace_push(EV_VISIBLE);
    event->i[0] = 0;
    event->i[1] = location->leaf_index;
    event->i[2] = location->cluster_index;
    event->i[3] = location->bonus;
    event->i[4] = test_visible_global ? 1 : 0;
    return test_visible_global;
}

boolean scenario_location_potentially_visible_local(const struct location *location)
{
    struct trace_event *event = trace_push(EV_VISIBLE);
    event->i[0] = 1;
    event->i[1] = location->leaf_index;
    event->i[2] = location->cluster_index;
    event->i[3] = location->bonus;
    event->i[4] = test_visible_local ? 1 : 0;
    return test_visible_local;
}

/* ---------- host stubs: particle/sound/object creation ---------- */

int32_t particle_system_new_unattached(int32_t definition_index,
    real_point3d const *position, real_vector3d const *velocity,
    real_argb_color const *color, real scale)
{
    struct trace_event *event = trace_push(EV_PARTICLE_SYSTEM_NEW);
    event->i[0] = definition_index;
    event->f[0] = position->x; event->f[1] = position->y; event->f[2] = position->z;
    event->f[3] = velocity->i; event->f[4] = velocity->j; event->f[5] = velocity->k;
    event->f[6] = color->alpha; event->f[7] = color->rgb.red;
    event->f[8] = color->rgb.green; event->f[9] = color->rgb.blue;
    event->f[10] = scale;
    return 1;
}

int32_t object_impulse_sound_new(int32_t object_index, int32_t definition_index,
    short node_index, real_point3d const *position, real_vector3d const *forward, real scale)
{
    struct trace_event *event = trace_push(EV_OBJECT_IMPULSE_SOUND);
    event->i[0] = object_index;
    event->i[1] = definition_index;
    event->i[2] = node_index;
    event->f[0] = position->x; event->f[1] = position->y; event->f[2] = position->z;
    event->f[3] = forward->i; event->f[4] = forward->j; event->f[5] = forward->k;
    event->f[6] = scale;
    return 1;
}

int32_t unattached_impulse_sound_new(int32_t definition_index,
    struct sound_location const *location, real scale)
{
    struct trace_event *event = trace_push(EV_UNATTACHED_SOUND);
    event->i[0] = definition_index;
    event->f[0] = location->position.x; event->f[1] = location->position.y;
    event->f[2] = location->position.z;
    event->f[3] = location->forward.i; event->f[4] = location->forward.j;
    event->f[5] = location->forward.k;
    event->f[6] = location->translational_velocity.i;
    event->f[7] = location->translational_velocity.j;
    event->f[8] = location->translational_velocity.k;
    event->i[1] = location->game_location.leaf_index;
    event->i[2] = location->game_location.cluster_index;
    event->i[3] = location->game_location.bonus;
    event->f[9] = scale;
    return 1;
}

void object_placement_data_new(struct object_placement_data *data,
                               int32_t definition_index, int32_t owner_object_index)
{
    struct trace_event *event = trace_push(EV_OBJECT_PLACEMENT_NEW);
    event->i[0] = definition_index;
    event->i[1] = owner_object_index;
    memset(data, 0, sizeof(*data));
    data->definition_index = definition_index;
    data->owner_object_index = owner_object_index;
}

int32_t object_new(struct object_placement_data *data)
{
    struct trace_event *event = trace_push(EV_OBJECT_NEW);
    event->i[0] = data->definition_index;
    event->i[1] = data->owner_object_index;
    event->i[2] = data->owner_player_index;
    event->i[3] = data->owner_team_index;
    event->f[0] = data->position.x; event->f[1] = data->position.y; event->f[2] = data->position.z;
    event->f[3] = data->forward.i; event->f[4] = data->forward.j; event->f[5] = data->forward.k;
    event->f[6] = data->up.i; event->f[7] = data->up.j; event->f[8] = data->up.k;
    event->f[9] = data->translational_velocity.i;
    event->f[10] = data->translational_velocity.j;
    event->f[11] = data->translational_velocity.k;
    event->f[12] = data->angular_velocity.i;
    event->f[13] = data->angular_velocity.j;
    event->f[14] = data->angular_velocity.k;
    return 1;
}

void decal_new(int32_t decal_definition_index, real_point3d const *origin,
    real_vector3d const *velocity, real radius_modifier, boolean permanent,
    short forced_sequence_index, struct decal_editor_geometry *editor_geometry)
{
    struct trace_event *event = trace_push(EV_DECAL_NEW);
    (void)editor_geometry;
    event->i[0] = decal_definition_index;
    event->i[1] = permanent ? 1 : 0;
    event->i[2] = forced_sequence_index;
    event->f[0] = origin->x; event->f[1] = origin->y; event->f[2] = origin->z;
    event->f[3] = velocity->i; event->f[4] = velocity->j; event->f[5] = velocity->k;
    event->f[6] = radius_modifier;
}

void damage_data_new(struct damage_data *damage_data, int32_t definition_index)
{
    struct trace_event *event = trace_push(EV_DAMAGE_DATA_NEW);
    event->i[0] = definition_index;
    memset(damage_data, 0, sizeof(*damage_data));
    damage_data->definition_index = definition_index;
}

void area_of_effect_cause_damage(struct damage_data *damage, int32_t unused_object_index)
{
    struct trace_event *event = trace_push(EV_AREA_DAMAGE);
    event->i[0] = damage->definition_index;
    event->i[1] = (int)damage->flags;
    event->i[2] = damage->owner_player_index;
    event->i[3] = damage->owner_object_index;
    event->i[4] = damage->owner_team_index;
    event->i[5] = unused_object_index;
    event->i[6] = damage->location.leaf_index;
    event->i[7] = damage->location.cluster_index;
    event->i[8] = damage->location.bonus;
    event->f[0] = damage->origin.x; event->f[1] = damage->origin.y; event->f[2] = damage->origin.z;
    event->f[3] = damage->epicenter.x; event->f[4] = damage->epicenter.y;
    event->f[5] = damage->epicenter.z;
    event->f[6] = damage->direction.i; event->f[7] = damage->direction.j;
    event->f[8] = damage->direction.k;
    event->f[9] = damage->scale;
    event->f[10] = damage->multiplier;
    event->f[11] = damage->material_effect_scale;
}

int32_t light_new_unattached(int32_t definition_index, int32_t object_index,
    short object_node_index, real_point3d const *position,
    real_vector3d const *direction, real scale)
{
    struct trace_event *event = trace_push(EV_LIGHT_NEW);
    event->i[0] = definition_index;
    event->i[1] = object_index;
    event->i[2] = object_node_index;
    event->f[0] = position->x; event->f[1] = position->y; event->f[2] = position->z;
    event->f[3] = direction->i; event->f[4] = direction->j; event->f[5] = direction->k;
    event->f[6] = scale;
    return 1;
}

void particle_new(struct new_particle_data const *data)
{
    struct trace_event *event = trace_push(EV_PARTICLE_NEW);
    event->i[0] = data->definition_index;
    event->i[1] = data->object_index;
    event->i[2] = data->node_index;
    event->i[3] = data->local_player_index;
    event->i[4] = data->attached_to_local_player ? 1 : 0;
    event->i[5] = data->dont_draw_first_person ? 1 : 0;
    event->i[6] = data->dont_draw_third_person ? 1 : 0;
    event->f[0] = data->position.x; event->f[1] = data->position.y; event->f[2] = data->position.z;
    event->f[3] = data->direction.i; event->f[4] = data->direction.j; event->f[5] = data->direction.k;
    event->f[6] = data->velocity.i; event->f[7] = data->velocity.j; event->f[8] = data->velocity.k;
    event->f[9] = data->initial_impulse.i; event->f[10] = data->initial_impulse.j;
    event->f[11] = data->initial_impulse.k;
    event->f[12] = data->rotation;
    event->f[13] = data->angular_velocity;
    event->f[14] = data->radius;
    event->f[15] = data->color.alpha;
    event->f[16] = data->color.rgb.red;
    event->f[17] = data->color.rgb.green;
    event->f[18] = data->color.rgb.blue;
}

boolean render_interpolation_particle_later(struct new_particle_data const *data,
    int32_t object_index, short node_index, real fraction)
{
    struct trace_event *event = trace_push(EV_INTERP_LATER);
    event->i[0] = data->definition_index;
    event->i[1] = object_index;
    event->i[2] = node_index;
    event->f[0] = fraction;
    return test_interp_later;
}

/* ---------- host stubs: math and random ---------- */

uint32_t *get_global_random_seed_address(void) { return &global_random_seed; }
uint32_t *get_global_local_random_seed_address(void) { return &global_local_random_seed; }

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

double halo_sin(double x) { return sin(x); }
double halo_cos(double x) { return cos(x); }

real_vector3d *perpendicular3d(real_vector3d const *a, real_vector3d *result)
{
    real i = fabsf(a->i);
    real j = fabsf(a->j);
    real k = fabsf(a->k);
    if (i <= j && i <= k)
    {
        result->i = 0.f;
        result->j = a->k;
        result->k = -a->j;
    }
    else if (j <= k)
    {
        result->i = -a->k;
        result->j = 0.f;
        result->k = a->i;
    }
    else
    {
        result->i = a->j;
        result->j = -a->i;
        result->k = 0.f;
    }
    return result;
}

real_vector3d *rotate_vector_about_axis(real_vector3d *v, real_vector3d const *n,
    real sine_value, real cosine_value)
{
    real one_minus_cosine_times_v_dot_n =
        (n->i * v->i + n->j * v->j + n->k * v->k) * (1.0f - cosine_value);
    real v_cross_n_i = n->k * v->j - v->k * n->j;
    real v_cross_n_j = n->i * v->k - v->i * n->k;
    real v_cross_n_k = n->j * v->i - v->j * n->i;
    v->i = cosine_value * v->i + one_minus_cosine_times_v_dot_n * n->i - sine_value * v_cross_n_i;
    v->j = cosine_value * v->j + one_minus_cosine_times_v_dot_n * n->j - sine_value * v_cross_n_j;
    v->k = cosine_value * v->k + one_minus_cosine_times_v_dot_n * n->k - sine_value * v_cross_n_k;
    return v;
}

static void test_basis_transform(real_matrix4x3 const *matrix,
                                 real_vector3d const *v, real_vector3d *result)
{
    result->i = v->i * matrix->forward.i + v->j * matrix->left.i + v->k * matrix->up.i;
    result->j = v->i * matrix->forward.j + v->j * matrix->left.j + v->k * matrix->up.j;
    result->k = v->i * matrix->forward.k + v->j * matrix->left.k + v->k * matrix->up.k;
}

static void test_basis_inverse_transform(real_matrix4x3 const *matrix,
                                         real_vector3d const *v, real_vector3d *result)
{
    result->i = v->i * matrix->forward.i + v->j * matrix->forward.j + v->k * matrix->forward.k;
    result->j = v->i * matrix->left.i + v->j * matrix->left.j + v->k * matrix->left.k;
    result->k = v->i * matrix->up.i + v->j * matrix->up.j + v->k * matrix->up.k;
}

void matrix4x3_from_point_and_vectors(real_matrix4x3 *matrix, real_point3d const *point,
    real_vector3d const *forward, real_vector3d const *up)
{
    matrix->scale = 1.f;
    matrix->forward = *forward;
    matrix->left.i = up->j * forward->k - up->k * forward->j;
    matrix->left.j = up->k * forward->i - up->i * forward->k;
    matrix->left.k = up->i * forward->j - up->j * forward->i;
    matrix->up = *up;
    matrix->position = *point;
}

real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix,
    real_point3d const *point, real_point3d *result)
{
    real_vector3d v = { point->x, point->y, point->z };
    real_vector3d out;
    if (matrix->scale != 1.f)
    {
        v.i *= matrix->scale;
        v.j *= matrix->scale;
        v.k *= matrix->scale;
    }
    test_basis_transform(matrix, &v, &out);
    result->x = out.i + matrix->position.x;
    result->y = out.j + matrix->position.y;
    result->z = out.k + matrix->position.z;
    return result;
}

real_vector3d *matrix4x3_transform_vector(real_matrix4x3 const *matrix,
    real_vector3d const *vector, real_vector3d *result)
{
    real_vector3d v = *vector;
    if (matrix->scale != 1.f)
    {
        v.i *= matrix->scale;
        v.j *= matrix->scale;
        v.k *= matrix->scale;
    }
    test_basis_transform(matrix, &v, result);
    return result;
}

real_vector3d *matrix4x3_transform_normal(real_matrix4x3 const *matrix,
    real_vector3d const *normal, real_vector3d *result)
{
    test_basis_transform(matrix, normal, result);
    return result;
}

real_point3d *matrix4x3_inverse_transform_point(real_matrix4x3 const *matrix,
    real_point3d const *point, real_point3d *result)
{
    real_vector3d v;
    real_vector3d out;
    if (matrix->scale == 0.f)
    {
        result->x = 0.f; result->y = 0.f; result->z = 0.f;
        return result;
    }
    v.i = point->x - matrix->position.x;
    v.j = point->y - matrix->position.y;
    v.k = point->z - matrix->position.z;
    test_basis_inverse_transform(matrix, &v, &out);
    out.i /= matrix->scale;
    out.j /= matrix->scale;
    out.k /= matrix->scale;
    result->x = out.i; result->y = out.j; result->z = out.k;
    return result;
}

real_vector3d *matrix4x3_inverse_transform_normal(real_matrix4x3 const *matrix,
    real_vector3d const *normal, real_vector3d *result)
{
    test_basis_inverse_transform(matrix, normal, result);
    return result;
}

real_vector3d *matrix4x3_inverse_transform_vector(real_matrix4x3 const *matrix,
    real_vector3d const *vector, real_vector3d *result)
{
    test_basis_inverse_transform(matrix, vector, result);
    if (matrix->scale != 0.f)
    {
        result->i /= matrix->scale;
        result->j /= matrix->scale;
        result->k /= matrix->scale;
    }
    return result;
}

real_rgb_color *rgb_colors_interpolate(real_rgb_color *rgb_result, uint32_t flags,
    real_rgb_color const *lower, real_rgb_color const *upper, real u)
{
    real inverse = 1.f - u;
    (void)flags;
    rgb_result->red = inverse * lower->red + u * upper->red;
    rgb_result->green = inverse * lower->green + u * upper->green;
    rgb_result->blue = inverse * lower->blue + u * upper->blue;
    return rgb_result;
}

/* ---------- reset and setup helpers ---------- */

static void configure_default_definition(int d)
{
    struct fake_definition *fake = &fake_definitions[d];
    memset(fake, 0, sizeof(*fake));
    fake->definition.loop_start_index = NONE;
    fake->definition.loop_stop_index = NONE;
}

static void configure_default_event(int d, int e)
{
    struct effect_event_definition *event = &fake_definitions[d].events[e];
    memset(event, 0, sizeof(*event));
    event->duration_lower_bound = 1.0f;
    event->duration_upper_bound = 1.0f;
    event->parts.count = 0;
    event->particles.count = 0;
}

static void configure_default_markers(void)
{
    int obj, marker;
    for (obj = 0; obj < MAX_FAKE_OBJECTS; obj++)
    {
        for (marker = 0; marker < 4; marker++)
        {
            struct object_marker *marker_ptr = &test_object_markers[obj][marker];
            memset(marker_ptr, 0, sizeof(*marker_ptr));
            marker_ptr->node_index = (short)marker;
            marker_ptr->node_matrix = test_node_matrices[obj][marker];
            marker_ptr = &test_fp_markers[obj][marker];
            memset(marker_ptr, 0, sizeof(*marker_ptr));
            marker_ptr->node_index = (short)marker;
            marker_ptr->node_matrix = test_fp_node_matrices[obj][marker];
        }
    }
}

static void configure_default_node_matrices(void)
{
    int obj, node;
    real_matrix4x3 identity;
    memset(&identity, 0, sizeof(identity));
    identity.scale = 1.f;
    identity.forward.i = 1.f;
    identity.left.j = 1.f;
    identity.up.k = 1.f;
    for (obj = 0; obj < MAX_FAKE_OBJECTS; obj++)
    {
        for (node = 0; node < 4; node++)
        {
            real_matrix4x3 matrix = identity;
            matrix.forward.i = 0.f; matrix.forward.k = 1.f;
            matrix.left.j = 1.f;
            matrix.up.i = -1.f; matrix.up.k = 0.f;
            matrix.position.x = (real)(obj * 10 + node + 1);
            matrix.position.y = (real)(obj + node * 2 + 1);
            matrix.position.z = (real)(obj + node + 2);
            test_node_matrices[obj][node] = matrix;
            matrix.position.x = -(real)(obj * 10 + node + 1);
            matrix.position.y = -(real)(obj + node * 2 + 1);
            matrix.position.z = -(real)(obj + node + 2);
            test_fp_node_matrices[obj][node] = matrix;
        }
    }
}

static void reset_host_defaults(struct effects_api *api)
{
    int index;

    trace_count = 0;
    memset(fake_definitions, 0, sizeof(fake_definitions));
    memset(fake_object_definitions, 0, sizeof(fake_object_definitions));
    memset(fake_bipeds, 0, sizeof(fake_bipeds));
    memset(test_object_markers, 0, sizeof(test_object_markers));
    memset(test_fp_markers, 0, sizeof(test_fp_markers));
    memset(fake_players, 0, sizeof(fake_players));
    memset(&fake_player_data, 0, sizeof(fake_player_data));

    for (index = 0; index < MAX_FAKE_DEFINITIONS; index++)
    {
        configure_default_definition(index);
        configure_default_event(index, 0);
        configure_default_event(index, 1);
        configure_default_event(index, 2);
        configure_default_event(index, 3);
    }
    configure_default_node_matrices();
    configure_default_markers();

    global_random_seed = 0x12345678u;
    global_local_random_seed = 0x9abcdef0u;
    test_game_time = 0;
    test_game_in_editor = FALSE;
    test_local_count = 1;
    test_first_person_local_index = NONE;
    test_function_value_return = TRUE;
    test_function_value_written = 1.0f;
    test_underwater = FALSE;
    test_visible_global = TRUE;
    test_visible_local = TRUE;
    test_interp_later = FALSE;
    test_object_marker_count = 1;
    test_fp_marker_count = 1;
    test_player_count = 0;
    test_fail_effects = FALSE;
    test_fail_locations = FALSE;
    for (index = 0; index < MAX_FAKE_OBJECTS; index++)
    {
        struct biped_datum *biped = &fake_bipeds[index];
        test_parent_indices[index] = index;
        test_object_present[index] = TRUE;
        test_biped_dead[index] = FALSE;
        test_biped_time_of_death[index] = NONE;
        test_biped_radius[index] = 1.0f;
        biped->definition_index = 0;
        biped->object.flags = (uint32_t)(1u << _object_connected_to_map_bit);
        biped->object.location.leaf_index = 3;
        biped->object.location.cluster_index = 4;
        biped->object.location.bonus = 5;
        biped->object.translational_velocity.i = 1.5f;
        biped->object.translational_velocity.j = 2.5f;
        biped->object.translational_velocity.k = 3.5f;
        biped->object.bounding_sphere_center.x = 0.0f;
        biped->object.bounding_sphere_center.y = 0.0f;
        biped->object.bounding_sphere_center.z = 0.0f;
        biped->object.bounding_sphere_radius = 1.0f;
        biped->object.owner_player_index = 2;
        biped->object.owner_team_index = 1;
        biped->object.damage_flags = 0;
        biped->object.outgoing_change_colors[0].red = 0.25f;
        biped->object.outgoing_change_colors[0].green = 0.5f;
        biped->object.outgoing_change_colors[0].blue = 0.75f;
        biped->object.outgoing_change_colors[1].red = 1.0f;
        biped->object.outgoing_change_colors[1].green = 0.0f;
        biped->object.outgoing_change_colors[1].blue = 0.0f;
        biped->unit.time_of_death = NONE;
        for (index = 0; index < MAX_FAKE_ATTACHMENTS; index++)
            biped->object.attachment_indices[index] = NONE;
    }

    fake_player_data.count = 0;
    fake_player_data.actual_count = 0;
    fake_player_data.valid = TRUE;
    fake_player_data.maximum_count = MAX_FAKE_PLAYERS;
    fake_player_data.size = sizeof(struct player_datum);
    strcpy(fake_player_data.name, "player");

    *api->corpse_nonviolent = TRUE;
    *api->debug_nonviolent = FALSE;
    *api->port_harmless = FALSE;
    *api->effect_data = NULL;
    *api->location_data = NULL;
}

static void setup_players(int count)
{
    int index;
    test_player_count = count;
    fake_player_data.count = (short)count;
    fake_player_data.actual_count = (short)count;
    for (index = 0; index < MAX_FAKE_PLAYERS; index++)
    {
        fake_players[index].identifier = index < count ? (short)(1 + index) : 0;
        fake_players[index].unit_index = NONE;
        fake_players[index].local_player_index = (short)index;
    }
}

static void reset_run(struct effects_api *api)
{
    free_fake_pools();
    reset_host_defaults(api);
}

/* ---------- pool installation helpers ---------- */

static void setup_pools(struct effects_api *api)
{
    api->initialize();
    api->initialize_for_new_map();
}

static void configure_simple_definition(int d, int event_count)
{
    struct fake_definition *fake = &fake_definitions[d];
    int e;
    fake->definition.events.count = event_count;
    fake->definition.locations.count = 0;
    fake->definition.loop_start_index = NONE;
    fake->definition.loop_stop_index = NONE;
    for (e = 0; e < event_count; e++)
    {
        configure_default_event(d, e);
        fake->events[e].parts.count = 0;
        fake->events[e].particles.count = 0;
    }
}

static void configure_location(int d, int l, const char *name)
{
    struct fake_definition *fake = &fake_definitions[d];
    memset(fake->locations[l].marker_name, 0, sizeof(fake->locations[l].marker_name));
    strncpy(fake->locations[l].marker_name, name, sizeof(fake->locations[l].marker_name) - 1);
    if (l + 1 > fake->definition.locations.count)
        fake->definition.locations.count = l + 1;
}

static int32_t install_effect(struct effects_api *api, int32_t definition_index,
                              int32_t object_index, uint16_t flags)
{
    int32_t index = datum_new(*api->effect_data);
    struct effect_datum *effect;
    int i;
    if (index == NONE) return NONE;
    effect = (struct effect_datum *)datum_get(*api->effect_data, index);
    memset(effect + 1 - 1, 0, sizeof(*effect));
    effect->header.identifier = (short)(index >> 16);
    effect->header.flags = flags;
    effect->definition_index = definition_index;
    effect->scale_a_function_index = NONE;
    effect->scale_b_function_index = NONE;
    effect->change_color_index = NONE;
    effect->location.leaf_index = 0;
    effect->location.cluster_index = 0;
    effect->location.bonus = 0;
    effect->color.red = 1.0f;
    effect->color.green = 1.0f;
    effect->color.blue = 1.0f;
    effect->object_index = object_index;
    effect->owner_object_index = NONE;
    effect->scale_a = 1.0f;
    effect->scale_b = 1.0f;
    effect->local_player_index = NONE;
    effect->event_index = 0;
    effect->event_time = 0.0f;
    effect->event_duration = 0.0f;
    effect->last_event_fraction = -1.0f;
    for (i = 0; i < 32; i++)
    {
        effect->location_datum_indices[i] = NONE;
        effect->particle_counts[i] = 0;
    }
    return index;
}

static int32_t install_location(struct effects_api *api, int32_t next_index,
                                short node_designator, real x, real y, real z)
{
    int32_t index = datum_new(*api->location_data);
    struct effect_location_datum *location;
    if (index == NONE) return NONE;
    location = (struct effect_location_datum *)datum_get(*api->location_data, index);
    memset(location, 0, sizeof(*location));
    location->identifier = (short)(index >> 16);
    location->node_designator = node_designator;
    location->next_instance_location_index = next_index;
    location->matrix.scale = 1.0f;
    location->matrix.forward.i = 0.0f;
    location->matrix.forward.k = 1.0f;
    location->matrix.left.j = 1.0f;
    location->matrix.up.i = -1.0f;
    location->matrix.up.k = 0.0f;
    location->matrix.position.x = x;
    location->matrix.position.y = y;
    location->matrix.position.z = z;
    return index;
}

/* ---------- result capture and comparison ---------- */

#define MAX_SNAP_EFFECTS 64
#define MAX_SNAP_LOCATIONS 128

struct effect_snapshot {
    int live_count;
    struct { int slot; struct effect_datum datum; } records[MAX_SNAP_EFFECTS];
};

struct location_snapshot {
    int live_count;
    struct { int slot; struct effect_location_datum datum; } records[MAX_SNAP_LOCATIONS];
};

struct pool_meta {
    int present;
    int valid;
    int count;
    int actual_count;
    int first_free;
    int next_identifier;
};

struct host_snapshot {
    int32_t definition_location_count[MAX_FAKE_DEFINITIONS];
    int32_t definition_event_particles[MAX_FAKE_DEFINITIONS][MAX_FAKE_EVENTS];
    int32_t object_attachments[MAX_FAKE_OBJECTS][MAX_FAKE_ATTACHMENTS];
    int32_t player_units[MAX_FAKE_PLAYERS];
};

struct result {
    int event_count;
    struct trace_event events[MAX_TRACE_EVENTS];
    uint32_t global_random_seed;
    uint32_t global_local_random_seed;
    int corpse_nonviolent;
    int debug_effects_nonviolent;
    int port_harmless;
    struct pool_meta effect_meta;
    struct pool_meta location_meta;
    struct effect_snapshot effects;
    struct location_snapshot locations;
    struct host_snapshot host;
    int out_i[16];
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

static void capture_result(struct effects_api *api, struct result *result)
{
    struct data_array *effects_data = *api->effect_data;
    struct data_array *locations_data = *api->location_data;
    struct fake_pool *effects_pool = find_pool(effects_data);
    struct fake_pool *locations_pool = find_pool(locations_data);
    int slot, d, e, o;

    memset(result, 0, sizeof(*result));
    result->event_count = trace_count;
    memcpy(result->events, trace_events, (size_t)trace_count * sizeof(trace_events[0]));
    result->global_random_seed = global_random_seed;
    result->global_local_random_seed = global_local_random_seed;
    result->corpse_nonviolent = *api->corpse_nonviolent != 0;
    result->debug_effects_nonviolent = *api->debug_nonviolent != 0;
    result->port_harmless = *api->port_harmless != 0;
    capture_pool(effects_data, &result->effect_meta);
    capture_pool(locations_data, &result->location_meta);

    if (effects_pool)
    {
        for (slot = 0; slot < effects_pool->capacity; slot++)
        {
            short *header = (short *)(effects_pool->records + (size_t)slot * (size_t)effects_pool->stride);
            if (*header && result->effects.live_count < MAX_SNAP_EFFECTS)
            {
                int at = result->effects.live_count++;
                result->effects.records[at].slot = slot;
                memcpy(&result->effects.records[at].datum, header, sizeof(struct effect_datum));
            }
        }
    }
    if (locations_pool)
    {
        for (slot = 0; slot < locations_pool->capacity; slot++)
        {
            short *header = (short *)(locations_pool->records + (size_t)slot * (size_t)locations_pool->stride);
            if (*header && result->locations.live_count < MAX_SNAP_LOCATIONS)
            {
                int at = result->locations.live_count++;
                result->locations.records[at].slot = slot;
                memcpy(&result->locations.records[at].datum, header, sizeof(struct effect_location_datum));
            }
        }
    }
    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
    {
        result->host.definition_location_count[d] = fake_definitions[d].definition.locations.count;
        for (e = 0; e < MAX_FAKE_EVENTS; e++)
            result->host.definition_event_particles[d][e] = fake_definitions[d].events[e].particles.count;
    }
    for (o = 0; o < MAX_FAKE_OBJECTS; o++)
    {
        int a;
        for (a = 0; a < MAX_FAKE_ATTACHMENTS; a++)
            result->host.object_attachments[o][a] = fake_bipeds[o].object.attachment_indices[a];
    }
    for (o = 0; o < MAX_FAKE_PLAYERS; o++)
        result->host.player_units[o] = fake_players[o].unit_index;
}

static int fequal(float a, float b)
{
    float scale = 1.0f;
    if (fabsf(a) > scale) scale = fabsf(a);
    if (fabsf(b) > scale) scale = fabsf(b);
    return fabsf(a - b) <= 0.0003f * scale;
}

static void fail(const char *name, const char *detail)
{
    fprintf(stderr, "effects differential mismatch: %s: %s\n", name, detail);
    abort();
}

static void compare_events(struct result *expected, struct result *actual, const char *name)
{
    int event_index, field;
    if (expected->event_count != actual->event_count)
    {
        fprintf(stderr, "event count expected %d actual %d\n", expected->event_count, actual->event_count);
        {
            int limit = expected->event_count < actual->event_count ? expected->event_count : actual->event_count;
            int shown = 0;
            for (event_index = 0; event_index < limit && shown < 6; event_index++)
            {
                struct trace_event *a = &expected->events[event_index];
                struct trace_event *b = &actual->events[event_index];
                if (a->type != b->type)
                {
                    fprintf(stderr, "  first diff at %d: expected type %d actual %d\n", event_index, a->type, b->type);
                    shown = 6;
                }
            }
        }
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
        for (field = 0; field < 10; field++)
            if (a->i[field] != b->i[field])
            {
                fprintf(stderr, "event %d (%d) i[%d] expected %d actual %d\n", event_index, a->type, field, a->i[field], b->i[field]);
                fail(name, "trace event integer");
            }
        for (field = 0; field < 20; field++)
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

static int compare_effect_datum(struct effect_datum *a, struct effect_datum *b)
{
    int i;
    if (a->header.identifier != b->header.identifier || a->header.flags != b->header.flags ||
        a->definition_index != b->definition_index ||
        a->scale_a_function_index != b->scale_a_function_index ||
        a->scale_b_function_index != b->scale_b_function_index ||
        a->change_color_index != b->change_color_index ||
        a->unused0e != b->unused0e)
        return 0;
    if (a->location.leaf_index != b->location.leaf_index ||
        a->location.cluster_index != b->location.cluster_index ||
        a->location.bonus != b->location.bonus)
        return 0;
    if (!fequal(a->color.red, b->color.red) || !fequal(a->color.green, b->color.green) ||
        !fequal(a->color.blue, b->color.blue))
        return 0;
    if (!fequal(a->velocity.i, b->velocity.i) || !fequal(a->velocity.j, b->velocity.j) ||
        !fequal(a->velocity.k, b->velocity.k))
        return 0;
    if (a->object_index != b->object_index || a->owner_object_index != b->owner_object_index ||
        !fequal(a->scale_a, b->scale_a) || !fequal(a->scale_b, b->scale_b) ||
        a->local_player_index != b->local_player_index ||
        a->event_index != b->event_index ||
        !fequal(a->event_time, b->event_time) ||
        !fequal(a->event_duration, b->event_duration) ||
        !fequal(a->last_event_fraction, b->last_event_fraction))
        return 0;
    if (a->impulse_field.translational_function != b->impulse_field.translational_function ||
        a->impulse_field.angular_function != b->impulse_field.angular_function ||
        a->impulse_field.user_data != b->impulse_field.user_data)
        return 0;
    for (i = 0; i < 32; i++)
        if (a->location_datum_indices[i] != b->location_datum_indices[i] ||
            a->particle_counts[i] != b->particle_counts[i])
            return 0;
    return 1;
}

static int compare_location_datum(struct effect_location_datum *a, struct effect_location_datum *b)
{
    if (a->identifier != b->identifier || a->node_designator != b->node_designator ||
        a->next_instance_location_index != b->next_instance_location_index)
        return 0;
    return fequal(a->matrix.scale, b->matrix.scale) &&
        fequal(a->matrix.forward.i, b->matrix.forward.i) &&
        fequal(a->matrix.forward.j, b->matrix.forward.j) &&
        fequal(a->matrix.forward.k, b->matrix.forward.k) &&
        fequal(a->matrix.left.i, b->matrix.left.i) &&
        fequal(a->matrix.left.j, b->matrix.left.j) &&
        fequal(a->matrix.left.k, b->matrix.left.k) &&
        fequal(a->matrix.up.i, b->matrix.up.i) &&
        fequal(a->matrix.up.j, b->matrix.up.j) &&
        fequal(a->matrix.up.k, b->matrix.up.k) &&
        fequal(a->matrix.position.x, b->matrix.position.x) &&
        fequal(a->matrix.position.y, b->matrix.position.y) &&
        fequal(a->matrix.position.z, b->matrix.position.z);
}

static void compare_host_snapshot(struct host_snapshot *a, struct host_snapshot *b, const char *name)
{
    int d, e, o, field;
    for (d = 0; d < MAX_FAKE_DEFINITIONS; d++)
    {
        if (a->definition_location_count[d] != b->definition_location_count[d])
            fail(name, "definition location count");
        for (e = 0; e < MAX_FAKE_EVENTS; e++)
            if (a->definition_event_particles[d][e] != b->definition_event_particles[d][e])
                fail(name, "definition event particle count");
    }
    for (o = 0; o < MAX_FAKE_OBJECTS; o++)
        for (field = 0; field < MAX_FAKE_ATTACHMENTS; field++)
            if (a->object_attachments[o][field] != b->object_attachments[o][field])
                fail(name, "object attachment indices");
    for (o = 0; o < MAX_FAKE_PLAYERS; o++)
        if (a->player_units[o] != b->player_units[o])
            fail(name, "player unit indices");
}

static void compare_result(struct result *expected, struct result *actual, const char *name)
{
    int index;
    compare_events(expected, actual, name);
    if (expected->global_random_seed != actual->global_random_seed)
    {
        fprintf(stderr, "global seed expected %u actual %u\n", expected->global_random_seed, actual->global_random_seed);
        fail(name, "global random seed");
    }
    if (expected->global_local_random_seed != actual->global_local_random_seed)
    {
        fprintf(stderr, "local seed expected %u actual %u\n", expected->global_local_random_seed, actual->global_local_random_seed);
        fail(name, "local random seed");
    }
    if (expected->corpse_nonviolent != actual->corpse_nonviolent ||
        expected->debug_effects_nonviolent != actual->debug_effects_nonviolent ||
        expected->port_harmless != actual->port_harmless)
        fail(name, "public effect globals");
    for (index = 0; index < 16; index++)
        if (expected->out_i[index] != actual->out_i[index])
        {
            fprintf(stderr, "out_i[%d] expected %d actual %d\n", index, expected->out_i[index], actual->out_i[index]);
            fail(name, "out_i");
        }
    for (index = 0; index < 8; index++)
        if (!fequal(expected->out_f[index], actual->out_f[index]))
        {
            fprintf(stderr, "out_f[%d] expected %.8g actual %.8g\n", index, expected->out_f[index], actual->out_f[index]);
            fail(name, "out_f");
        }
    compare_pool_meta(&expected->effect_meta, &actual->effect_meta, name, "effect pool");
    compare_pool_meta(&expected->location_meta, &actual->location_meta, name, "location pool");
    if (expected->effects.live_count != actual->effects.live_count)
    {
        fprintf(stderr, "effect live count expected %d actual %d\n",
            expected->effects.live_count, actual->effects.live_count);
        fail(name, "effect live count");
    }
    for (index = 0; index < expected->effects.live_count; index++)
    {
        if (expected->effects.records[index].slot != actual->effects.records[index].slot ||
            !compare_effect_datum(&expected->effects.records[index].datum,
                                  &actual->effects.records[index].datum))
        {
            fprintf(stderr, "effect slot %d mismatch\n", expected->effects.records[index].slot);
            fail(name, "effect datum");
        }
    }
    if (expected->locations.live_count != actual->locations.live_count)
    {
        fprintf(stderr, "location live count expected %d actual %d\n",
            expected->locations.live_count, actual->locations.live_count);
        fail(name, "location live count");
    }
    for (index = 0; index < expected->locations.live_count; index++)
    {
        if (expected->locations.records[index].slot != actual->locations.records[index].slot ||
            !compare_location_datum(&expected->locations.records[index].datum,
                                    &actual->locations.records[index].datum))
        {
            fprintf(stderr, "location slot %d mismatch\n", expected->locations.records[index].slot);
            fail(name, "location datum");
        }
    }
    compare_host_snapshot(&expected->host, &actual->host, name);
}

typedef void (*setup_fn)(struct effects_api *api);
typedef void (*action_fn)(struct effects_api *api);

static struct result expected_result;
static struct result actual_result;
static int out_i[16];
static float out_f[8];

static void compare_case(const char *name, setup_fn setup, action_fn action)
{
    reset_run(&ref_api);
    memset(out_i, 0, sizeof(out_i));
    memset(out_f, 0, sizeof(out_f));
    if (setup) setup(&ref_api);
    if (action) action(&ref_api);
    capture_result(&ref_api, &expected_result);

    reset_run(&adapter_api);
    memset(out_i, 0, sizeof(out_i));
    memset(out_f, 0, sizeof(out_f));
    if (setup) setup(&adapter_api);
    if (action) action(&adapter_api);
    capture_result(&adapter_api, &actual_result);

    memcpy(expected_result.out_i, out_i, sizeof(out_i));
    memcpy(actual_result.out_i, out_i, sizeof(out_i));
    compare_result(&expected_result, &actual_result, name);
}

/* The out_i/out_f in result are copied from the shared capture arrays after
 * each run; to compare return values stored by actions, actions write into
 * expected/actual outputs directly through globals that are captured per run.
 * We therefore store action outputs in separate globals reset per run. */

/* ---------- test data ---------- */

static real_rgb_color test_color = { { 0.25f, 0.5f, 0.75f } };
static char const *marker_names_a[2] = { "marker_a", "marker_b" };
static real_point3d marker_points_a[2] = { { { 1.0f, 2.0f, 3.0f } },
                                           { { 4.0f, 5.0f, 6.0f } } };
static real_vector3d marker_forwards_a[2] = { { 0.0f, 0.0f, 1.0f },
                                              { 1.0f, 0.0f, 0.0f } };
static real_vector3d test_velocity = { 1.0f, 2.0f, 3.0f };
static struct effect_vector_field test_impulse_field;

/* ---------- lifecycle cases ---------- */

static void setup_lifecycle_success(struct effects_api *api) { (void)api; }
static void action_lifecycle_success(struct effects_api *api)
{
    api->initialize();
    out_i[0] = *api->effect_data != NULL;
    out_i[1] = *api->location_data != NULL;
    api->initialize_for_new_map();
    out_i[2] = (*api->effect_data)->valid;
    out_i[3] = (*api->location_data)->valid;
    api->dispose_from_old_map();
    out_i[4] = (*api->effect_data)->valid;
    out_i[5] = (*api->location_data)->valid;
    api->dispose();
    out_i[6] = *api->effect_data != NULL;
    out_i[7] = *api->location_data != NULL;
}

static void setup_fail_effects(struct effects_api *api) { (void)api; test_fail_effects = TRUE; }
static void setup_fail_locations(struct effects_api *api) { (void)api; test_fail_locations = TRUE; }
static void action_initialize_only(struct effects_api *api)
{
    api->initialize();
    out_i[0] = *api->effect_data != NULL;
    out_i[1] = *api->location_data != NULL;
}

/* ---------- delete cases ---------- */

static void setup_delete_chain(struct effects_api *api)
{
    int32_t effect_index, loc0, loc1, loc2;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.locations.count = 2;
    effect_index = install_effect(api, 0, NONE, 0);
    loc0 = install_location(api, NONE, NONE, 1.0f, 2.0f, 3.0f);
    loc1 = install_location(api, loc0, NONE, 4.0f, 5.0f, 6.0f);
    loc2 = install_location(api, NONE, NONE, 7.0f, 8.0f, 9.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, effect_index);
        effect->location_datum_indices[0] = loc1;
        effect->location_datum_indices[1] = loc2;
    }
}
static void action_delete_chain(struct effects_api *api)
{
    int32_t effect_index = data_next_index(*api->effect_data, NONE);
    api->effect_delete(effect_index);
    api->effect_delete(effect_index);
    api->effect_delete(NONE);
    out_i[0] = (*api->effect_data)->actual_count;
    out_i[1] = (*api->location_data)->actual_count;
}

/* ---------- effect_stop cases ---------- */

static void setup_stop_case(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 3);
    fake_definitions[0].definition.loop_start_index = 0;
    fake_definitions[0].definition.loop_stop_index = 1;
    fake_definitions[0].events[2].delay_lower_bound = 0.5f;
    fake_definitions[0].events[2].delay_upper_bound = 0.5f;
    install_effect(api, 0, NONE, 1u << 1);
}
static void action_stop_loop(struct effects_api *api)
{
    int32_t effect_index = data_next_index(*api->effect_data, NONE);
    api->effect_stop(effect_index, TRUE);
    api->effect_stop(effect_index, FALSE);
    api->effect_stop(effect_index, TRUE);
}
static void setup_stop_nonloop(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 1);
    install_effect(api, 0, NONE, 0);
}
static void action_stop_nonloop(struct effects_api *api)
{
    int32_t effect_index = data_next_index(*api->effect_data, NONE);
    api->effect_stop(effect_index, TRUE);
    out_i[0] = (*api->effect_data)->actual_count;
}
static void setup_stop_invalid_index(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 1);
}
static void action_stop_invalid_index(struct effects_api *api)
{
    api->effect_stop(NONE, TRUE);
    api->effect_stop(12345, FALSE);
}
static void setup_stop_stopped_flag(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.loop_stop_index = 3;
    install_effect(api, 0, NONE, 1u << 1);
}
static void action_stop_stopped_flag(struct effects_api *api)
{
    int32_t effect_index = data_next_index(*api->effect_data, NONE);
    api->effect_stop(effect_index, FALSE);
}

/* ---------- information cases ---------- */

static void setup_information(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 1);
    install_effect(api, 0, NONE, 0);
    install_effect(api, 0, NONE, 1u << 3);
    install_effect(api, 0, NONE, 1u << 4);
    install_effect(api, 0, NONE, 1u << 3 | 1u << 4);
    {
        int32_t idx = install_effect(api, 0, NONE, 0);
        api->effect_delete(idx);
    }
    install_location(api, NONE, NONE, 1.0f, 2.0f, 3.0f);
}
static void action_information(struct effects_api *api)
{
    struct effects_information info;
    memset(&info, 0, sizeof(info));
    api->information_get(&info);
    out_i[0] = info.effect_count;
    out_i[1] = info.location_count;
    out_i[2] = info.active_effect_count;
}

/* ---------- reconnect cases ---------- */

static void setup_reconnect(struct effects_api *api)
{
    int32_t loc, first_loc, fp_loc, detached, fp_only, no_loc;
    setup_pools(api);
    configure_simple_definition(0, 1);

    loc = install_location(api, NONE, NONE, 1.0f, 2.0f, 3.0f);
    detached = install_effect(api, 0, NONE, 0);
    ((struct effect_datum *)datum_get(*api->effect_data, detached))->location_datum_indices[0] = loc;

    first_loc = install_location(api, NONE, NONE, 4.0f, 5.0f, 6.0f);
    fp_loc = install_location(api, first_loc, (short)((1 << 15) | 2), 7.0f, 8.0f, 9.0f);
    {
        int32_t effect_index = install_effect(api, 0, NONE, 0);
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, effect_index);
        effect->location_datum_indices[0] = fp_loc;
    }

    {
        int32_t fp_only_loc = install_location(api, NONE, (short)((1 << 15) | 4), 10.0f, 11.0f, 12.0f);
        fp_only = install_effect(api, 0, NONE, 0);
        ((struct effect_datum *)datum_get(*api->effect_data, fp_only))->location_datum_indices[0] = fp_only_loc;
    }

    no_loc = install_effect(api, 0, NONE, 0);
    (void)no_loc;
    install_effect(api, 0, 0, 0);
}
static void action_reconnect(struct effects_api *api)
{
    api->disconnect_from_structure_bsp();
    api->reconnect_to_structure_bsp();
    out_i[0] = (*api->effect_data)->actual_count;
    out_i[1] = (*api->location_data)->actual_count;
}

/* ---------- new looping / from object ---------- */

static void setup_definition_with_locations(int d, int location_count)
{
    int i;
    configure_simple_definition(d, 1);
    for (i = 0; i < location_count; i++)
        configure_location(d, i, "marker");
}

static void setup_new_looping(struct effects_api *api)
{
    setup_pools(api);
    setup_definition_with_locations(0, 2);
    fake_definitions[0].events[0].duration_lower_bound = 0.5f;
    fake_definitions[0].events[0].duration_upper_bound = 0.5f;
    test_object_marker_count = 2;
    test_fp_marker_count = 1;
    test_first_person_local_index = 1;
}
static void action_new_looping(struct effects_api *api)
{
    out_i[0] = api->effect_new_looping(0, 0, 1, 2, NONE);
    out_i[1] = api->effect_new_looping(0, 0, 0, 0, 2);
    out_i[2] = api->effect_new_looping(0, 0, 0, 0, 99);
    out_i[3] = api->effect_new_looping(0, 0, 0, 0, 99);
    out_i[4] = api->effect_new_looping(99, 0, 0, 0, NONE);
    out_i[5] = api->effect_new_looping(0, 0, 0, 0, NONE);
}

static void setup_new_from_object(struct effects_api *api)
{
    setup_pools(api);
    setup_definition_with_locations(0, 2);
    fake_definitions[0].events[0].duration_lower_bound = 0.25f;
    fake_definitions[0].events[0].duration_upper_bound = 0.25f;
    test_object_marker_count = 2;
    test_fp_marker_count = 1;
    test_first_person_local_index = 1;
    test_biped_dead[0] = TRUE;
    test_biped_time_of_death[0] = 100;
    test_biped_dead[1] = TRUE;
    test_biped_time_of_death[1] = 100;
    test_game_time = 131;
    fake_bipeds[0].object.damage_flags = (uint16_t)(1u << _object_dead_bit);
    fake_bipeds[1].object.damage_flags = (uint16_t)(1u << _object_dead_bit);
}
static void action_new_from_object(struct effects_api *api)
{
    struct effect_vector_field field;
    memset(&field, 0, sizeof(field));
    field.user_data = impulse_test_user_data;
    field.translational_function = impulse_translational;
    field.angular_function = impulse_angular;
    out_i[0] = api->effect_new_from_object(0, 1, 0, NONE, 0.5f, 0.75f,
        &test_color, &field);
    out_i[1] = api->effect_new_from_object(0, NONE, 1, 0, 1.0f, 0.0f,
        NULL, NULL);
    out_i[2] = api->effect_new_from_object(99, NONE, 0, NONE, 1.0f, 1.0f,
        NULL, NULL);
}

static void setup_debug_corpse(struct effects_api *api)
{
    setup_pools(api);
    setup_definition_with_locations(0, 1);
    fake_definitions[0].events[0].duration_lower_bound = 0.0f;
    fake_definitions[0].events[0].duration_upper_bound = 0.0f;
    test_object_marker_count = 1;
    test_fp_marker_count = 1;
    test_first_person_local_index = NONE;
    *api->debug_nonviolent = TRUE;
    test_biped_dead[0] = TRUE;
    test_biped_time_of_death[0] = 10;
    test_game_time = 40;
    fake_bipeds[0].object.damage_flags = (uint16_t)(1u << _object_dead_bit);
}
static void action_debug_corpse(struct effects_api *api)
{
    out_i[0] = api->effect_new_from_object(0, NONE, 0, NONE, 1.0f, 1.0f,
        NULL, NULL);
    api->effects_update(0.0f);
}

static void setup_object_missing(struct effects_api *api)
{
    setup_pools(api);
    setup_definition_with_locations(0, 1);
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    test_object_marker_count = 1;
    test_fp_marker_count = 0;
    test_first_person_local_index = NONE;
    test_object_present[0] = FALSE;
}
static void action_object_missing(struct effects_api *api)
{
    out_i[0] = api->effect_new_from_object(0, NONE, 0, NONE, 1.0f, 1.0f,
        NULL, NULL);
    out_i[1] = (*api->effect_data)->actual_count;
    out_i[2] = (*api->location_data)->actual_count;
}

static void setup_editor_and_no_events(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 0);
    configure_simple_definition(1, 1);
    fake_definitions[1].definition.flags = EFFECT_DEF_FLAG_MUST_BE_DETERMINISTIC;
    test_game_in_editor = FALSE;
}
static void action_editor_and_no_events(struct effects_api *api)
{
    out_i[0] = api->effect_new_looping(0, 0, 0, 0, NONE);
    out_i[1] = api->effect_new_looping(1, 0, 0, 0, NONE);
    out_i[2] = api->effect_new_looping(NONE, 0, 0, 0, NONE);
    test_game_in_editor = TRUE;
    out_i[3] = api->effect_new_looping(1, 0, 0, 0, NONE);
}

/* ---------- marker entry points ---------- */

static void setup_new_markers(struct effects_api *api)
{
    setup_pools(api);
    setup_definition_with_locations(0, 2);
    fake_definitions[0].definition.locations.count = 2;
    configure_location(0, 0, "marker_a");
    configure_location(0, 1, "missing_name");
    fake_definitions[0].events[0].duration_lower_bound = 0.5f;
    fake_definitions[0].events[0].duration_upper_bound = 0.5f;
    test_object_present[0] = TRUE;
}
static void action_new_attached_markers(struct effects_api *api)
{
    struct effect_vector_field field;
    memset(&field, 0, sizeof(field));
    field.user_data = impulse_test_user_data;
    field.translational_function = impulse_translational;
    field.angular_function = impulse_angular;
    out_i[0] = api->effect_new_attached_from_markers(0, 1, 0, NONE, 2,
        marker_names_a, marker_points_a, marker_forwards_a,
        0.5f, 0.25f, &test_color, &field);
    out_i[1] = api->effect_new_attached_from_markers(0, NONE, 0, 2, 1,
        marker_names_a, marker_points_a, marker_forwards_a,
        1.0f, 1.0f, NULL, NULL);
    out_i[2] = api->effect_new_attached_from_markers(0, NONE, 0, NONE, 1,
        marker_names_a, marker_points_a, marker_forwards_a,
        0.0f, 0.0f, NULL, NULL);
}
static void action_new_unattached_markers(struct effects_api *api)
{
    out_i[0] = api->effect_new_unattached_from_markers(0, NONE,
        &test_velocity, 2, marker_names_a, marker_points_a,
        marker_forwards_a, 0.5f, 0.5f, &test_color, NULL, TRUE);
    out_i[1] = api->effect_new_unattached_from_markers(0, NONE,
        NULL, 1, marker_names_a, marker_points_a,
        marker_forwards_a, 1.0f, 1.0f, NULL, NULL, FALSE);
}

/* ---------- first person cases ---------- */

static void setup_first_person(struct effects_api *api)
{
    int32_t effect_index, loc_fp, loc_normal, loc_fp2;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.locations.count = 2;
    test_object_marker_count = 1;
    test_fp_marker_count = 1;
    test_first_person_local_index = 2;

    effect_index = install_effect(api, 0, 0, 0);
    loc_normal = install_location(api, NONE, 1, 1.0f, 2.0f, 3.0f);
    loc_fp = install_location(api, loc_normal, (short)((1 << 15) | 3), 4.0f, 5.0f, 6.0f);
    loc_fp2 = install_location(api, NONE, (short)((1 << 15) | 2), 7.0f, 8.0f, 9.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, effect_index);
        effect->location_datum_indices[0] = loc_fp;
        effect->location_datum_indices[1] = loc_fp2;
        effect->local_player_index = NONE;
    }
    install_effect(api, 0, 1, 0);
}
static void action_start_first_person(struct effects_api *api)
{
    api->start_on_first_person_weapon(2, 0);
}
static void action_stop_first_person(struct effects_api *api)
{
    int32_t effect_index = data_next_index(*api->effect_data, NONE);
    struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, effect_index);
    effect->local_player_index = 2;
    api->stop_on_first_person_weapon(2);
    out_i[0] = (*api->location_data)->actual_count;
    out_i[1] = (*api->effect_data)->actual_count;
}

/* ---------- update cases ---------- */

static void setup_update_basic(struct effects_api *api)
{
    int32_t effect_index;
    setup_pools(api);
    configure_simple_definition(0, 2);
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[1].duration_lower_bound = 2.0f;
    fake_definitions[0].events[1].duration_upper_bound = 2.0f;
    fake_definitions[0].events[1].delay_lower_bound = 0.5f;
    fake_definitions[0].events[1].delay_upper_bound = 0.5f;
    fake_definitions[0].events[1].skip_fraction = 0.0f;
    effect_index = install_effect(api, 0, NONE, 0);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, effect_index);
        effect->event_index = 0;
        effect->event_time = 0.0f;
        effect->event_duration = 1.0f;
        effect->location.cluster_index = 0;
    }
    test_visible_local = TRUE;
}
static void action_update_basic(struct effects_api *api)
{
    api->effects_update(0.0f);
    api->effects_update(0.5f);
    api->effects_update(1.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_visibility_and_stop(struct effects_api *api)
{
    int32_t a, b, c, d;
    setup_pools(api);
    configure_simple_definition(0, 2);
    fake_definitions[0].definition.loop_stop_index = 0;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[1].duration_lower_bound = 1.0f;
    fake_definitions[0].events[1].duration_upper_bound = 1.0f;
    a = install_effect(api, 0, NONE, 1u << 1);
    ((struct effect_datum *)datum_get(*api->effect_data, a))->location.cluster_index = 0;
    b = install_effect(api, 0, NONE, 0);
    ((struct effect_datum *)datum_get(*api->effect_data, b))->location.cluster_index = 0;
    c = install_effect(api, 0, NONE, 1u << 1 | 1u << 4);
    ((struct effect_datum *)datum_get(*api->effect_data, c))->location.cluster_index = 0;
    d = install_effect(api, 0, 0, 1u << 1);
    ((struct effect_datum *)datum_get(*api->effect_data, d))->location.cluster_index = 0;
    test_visible_local = FALSE;
}
static void action_update_visibility_and_stop(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_loop_function(struct effects_api *api)
{
    int32_t a, b;
    setup_pools(api);
    configure_simple_definition(0, 2);
    configure_simple_definition(1, 1);
    fake_definitions[1].definition.flags = EFFECT_DEF_FLAG_DELETED_WHEN_INACTIVE;
    fake_definitions[0].definition.loop_start_index = 0;
    fake_definitions[0].definition.loop_stop_index = 0;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[1].duration_lower_bound = 1.0f;
    fake_definitions[0].events[1].duration_upper_bound = 1.0f;
    a = install_effect(api, 0, 0, 1u << 1);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->scale_a_function_index = 1;
        effect->scale_b_function_index = 2;
        effect->location.cluster_index = 0;
    }
    b = install_effect(api, 1, 0, 1u << 1);
    ((struct effect_datum *)datum_get(*api->effect_data, b))->location.cluster_index = 0;
    fake_bipeds[0].object.attachment_indices[0] = a;
    fake_bipeds[0].object.attachment_types[0] = _object_attachment_type_effect;
    fake_object_definitions[0].object.attachments.count = 1;
    test_function_value_return = FALSE;
    test_visible_local = TRUE;
}
static void action_update_loop_function(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
    out_i[1] = fake_bipeds[0].object.attachment_indices[0];
}

static void setup_update_stopped_restart(struct effects_api *api)
{
    int32_t a, b;
    setup_pools(api);
    configure_simple_definition(0, 2);
    fake_definitions[0].events[0].delay_lower_bound = 0.5f;
    fake_definitions[0].events[0].delay_upper_bound = 0.5f;
    fake_definitions[0].events[0].duration_lower_bound = 0.5f;
    fake_definitions[0].events[0].duration_upper_bound = 0.5f;
    a = install_effect(api, 0, 0, 1u << 1 | 1u << 3);
    ((struct effect_datum *)datum_get(*api->effect_data, a))->location.cluster_index = 0;
    ((struct effect_datum *)datum_get(*api->effect_data, a))->scale_a_function_index = 1;
    b = install_effect(api, 0, 0, 1u << 1 | 1u << 3 | 1u << 5);
    ((struct effect_datum *)datum_get(*api->effect_data, b))->location.cluster_index = 0;
    ((struct effect_datum *)datum_get(*api->effect_data, b))->scale_a_function_index = 1;
    test_function_value_return = TRUE;
    test_function_value_written = 0.5f;
    test_visible_local = TRUE;
}
static void action_update_stopped_restart(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_deterministic_visibility(struct effects_api *api)
{
    int32_t a;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.flags = EFFECT_DEF_FLAG_MUST_BE_DETERMINISTIC;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    a = install_effect(api, 0, NONE, 0);
    ((struct effect_datum *)datum_get(*api->effect_data, a))->location.cluster_index = 0;
    test_visible_global = TRUE;
    test_visible_local = FALSE;
}
static void action_update_deterministic_visibility(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

/* ---------- particle/part generation cases ---------- */

static void configure_particle_system_part(int d, int event, int part, uint32_t tag)
{
    struct effect_part_definition *p = &fake_definitions[d].parts[event][part];
    memset(p, 0, sizeof(*p));
    p->environment = _effect_environment_anywhere;
    p->disposition = _effect_disposition_agnostic;
    p->location_index = 0;
    p->flags = 0;
    p->runtime_base_class_tag = tag;
    p->reference.index = 10 + part;
    p->velocity_lower_bound = 2.0f;
    p->velocity_upper_bound = 2.0f;
    p->velocity_cone_angle = 0.0f;
    p->angular_velocity_lower_bound = 1.0f;
    p->angular_velocity_upper_bound = 1.0f;
    p->radius_modifier_lower_bound = 1.0f;
    p->radius_modifier_upper_bound = 2.0f;
    p->scale_a_flags = 0;
    p->scale_b_flags = 0;
    fake_definitions[d].events[event].parts.count = part + 1;
}

static void configure_particle_emitter(int d, int event, int index)
{
    struct chupa_halo_effect_particles_tag_definition *p =
        &fake_definitions[d].particles[event][index];
    memset(p, 0, sizeof(*p));
    p->environment = _effect_environment_anywhere;
    p->disposition = _effect_disposition_agnostic;
    p->camera_mode = _effect_camera_mode_independent_of_camera_mode;
    p->location_index = 0;
    p->direction.yaw = 0.0f;
    p->direction.pitch = 0.0f;
    p->offset.i = 1.0f; p->offset.j = 2.0f; p->offset.k = 3.0f;
    p->runtime_direction.i = 0.0f; p->runtime_direction.j = 0.0f; p->runtime_direction.k = 1.0f;
    p->particle.index = 20 + index;
    p->flags = 0;
    p->distribution_function = _effect_particle_distribution_function_start;
    p->count_lower_bound = 2;
    p->count_upper_bound = 2;
    p->distribution_radius_lower_bound = 0.5f;
    p->distribution_radius_upper_bound = 0.5f;
    p->velocity_lower_bound = 3.0f;
    p->velocity_upper_bound = 3.0f;
    p->velocity_cone_angle = 0.0f;
    p->angular_velocity_lower_bound = 1.0f;
    p->angular_velocity_upper_bound = 1.0f;
    p->radius_lower_bound = 0.25f;
    p->radius_upper_bound = 0.25f;
    p->tint_lower_bound.alpha = 0.5f;
    p->tint_lower_bound.red = 0.25f;
    p->tint_lower_bound.green = 0.5f;
    p->tint_lower_bound.blue = 0.75f;
    p->tint_upper_bound.alpha = 1.0f;
    p->tint_upper_bound.red = 1.0f;
    p->tint_upper_bound.green = 0.25f;
    p->tint_upper_bound.blue = 0.5f;
    p->scale_a_flags = 0;
    p->scale_b_flags = 0;
    fake_definitions[d].events[event].particles.count = index + 1;
}

static void setup_update_parts(struct effects_api *api)
{
    int32_t a, loc;
    setup_pools(api);
    configure_simple_definition(0, 1);
    configure_location(0, 0, "marker");
    fake_definitions[0].definition.locations.count = 1;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[0].parts.count = 6;
    fake_definitions[0].events[0].particles.count = 1;
    configure_particle_system_part(0, 0, 0, PARTICLE_SYSTEM_DEFINITION_TAG);
    configure_particle_system_part(0, 0, 1, SOUND_DEFINITION_TAG);
    configure_particle_system_part(0, 0, 2, OBJECT_DEFINITION_TAG);
    configure_particle_system_part(0, 0, 3, DECAL_GROUP_TAG);
    configure_particle_system_part(0, 0, 4, DAMAGE_EFFECT_DEFINITION_TAG);
    configure_particle_system_part(0, 0, 5, LIGHT_DEFINITION_TAG);
    configure_particle_emitter(0, 0, 0);
    a = install_effect(api, 0, 0, 0);
    loc = install_location(api, NONE, NONE, 2.0f, 3.0f, 4.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->location.cluster_index = 0;
        effect->location_datum_indices[0] = loc;
        effect->event_index = 0;
        effect->event_time = 0.0f;
        effect->event_duration = 0.0f;
        effect->particle_counts[0] = 2;
        effect->last_event_fraction = -1.0f;
    }
    test_visible_local = TRUE;
    test_underwater = FALSE;
    test_interp_later = FALSE;
    test_biped_dead[0] = FALSE;
}
static void action_update_parts(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_particles(struct effects_api *api)
{
    int32_t a, loc;
    setup_pools(api);
    configure_simple_definition(0, 1);
    configure_location(0, 0, "marker");
    fake_definitions[0].definition.locations.count = 1;
    fake_definitions[0].events[0].duration_lower_bound = 2.0f;
    fake_definitions[0].events[0].duration_upper_bound = 2.0f;
    fake_definitions[0].events[0].particles.count = 2;
    configure_particle_emitter(0, 0, 0);
    configure_particle_emitter(0, 0, 1);
    fake_definitions[0].particles[0][0].distribution_function =
        _effect_particle_distribution_function_constant;
    fake_definitions[0].particles[0][0].count_lower_bound = 8;
    fake_definitions[0].particles[0][0].count_upper_bound = 8;
    fake_definitions[0].particles[0][0].flags =
        (1u << _effect_particle_random_orientation_bit) |
        (1u << _effect_particle_tint_from_change_color_bit) |
        (1u << _effect_particle_random_orientation_bit + 3 - 1);
    fake_definitions[0].particles[0][1].flags =
        (1u << _effect_particle_attached_bit);
    fake_definitions[0].particles[0][1].count_lower_bound = 2;
    fake_definitions[0].particles[0][1].count_upper_bound = 2;
    fake_definitions[0].particles[0][1].distribution_function =
        _effect_particle_distribution_function_start;
    a = install_effect(api, 0, 0, 0);
    loc = install_location(api, NONE, NONE, 2.0f, 3.0f, 4.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->location.cluster_index = 0;
        effect->location_datum_indices[0] = loc;
        effect->event_index = 0;
        effect->event_time = 0.0f;
        effect->event_duration = 0.0f;
        effect->particle_counts[0] = 8;
        effect->particle_counts[1] = 2;
        effect->last_event_fraction = -1.0f;
        effect->object_index = 0;
    }
    test_visible_local = TRUE;
    test_underwater = FALSE;
    test_interp_later = FALSE;
    test_object_marker_count = 0;
    test_fp_marker_count = 0;
    test_local_count = 1;
    test_biped_dead[0] = FALSE;
}
static void action_update_particles(struct effects_api *api)
{
    api->effects_update(0.0f);
    api->effects_update(0.5f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_particles_split(struct effects_api *api)
{
    int32_t a, loc;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.locations.count = 1;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[0].particles.count = 1;
    configure_particle_emitter(0, 0, 0);
    fake_definitions[0].particles[0][0].count_lower_bound = 14;
    fake_definitions[0].particles[0][0].count_upper_bound = 14;
    fake_definitions[0].particles[0][0].environment = _effect_environment_air;
    a = install_effect(api, 0, NONE, 0);
    loc = install_location(api, NONE, NONE, 2.0f, 3.0f, 4.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->location.cluster_index = 0;
        effect->location_datum_indices[0] = loc;
        effect->event_index = 0;
        effect->event_time = 0.0f;
        effect->event_duration = 0.0f;
        effect->particle_counts[0] = 14;
    }
    test_visible_local = TRUE;
    test_underwater = TRUE;
    test_local_count = 2;
    test_object_marker_count = 0;
    test_fp_marker_count = 0;
}
static void action_update_particles_split(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_update_particles_variants(struct effects_api *api)
{
    int32_t a, loc;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.locations.count = 1;
    fake_definitions[0].definition.loop_start_index = 0;
    fake_definitions[0].definition.loop_stop_index = 0;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[0].particles.count = 4;
    configure_particle_emitter(0, 0, 0);
    configure_particle_emitter(0, 0, 1);
    configure_particle_emitter(0, 0, 2);
    configure_particle_emitter(0, 0, 3);
    fake_definitions[0].events[0].parts.count = 1;
    configure_particle_system_part(0, 0, 0, PARTICLE_SYSTEM_DEFINITION_TAG);
    fake_definitions[0].parts[0][0].environment = _effect_environment_water;
    fake_definitions[0].parts[0][0].flags = 1u << _effect_part_definition_world_down_bit;
    fake_definitions[0].particles[0][0].environment = _effect_environment_water;
    fake_definitions[0].particles[0][0].flags =
        1u << _effect_particle_tint_interpolate_hsv_bit;
    fake_definitions[0].particles[0][1].environment = _effect_environment_vacuum;
    fake_definitions[0].particles[0][2].environment = _effect_environment_air;
    fake_definitions[0].particles[0][2].disposition = _effect_disposition_violent;
    fake_definitions[0].particles[0][3].environment = _effect_environment_air;
    fake_definitions[0].particles[0][3].camera_mode = _effect_camera_mode_first_person_only;
    fake_definitions[0].particles[0][3].flags =
        1u << _effect_particle_random_orientation_bit;
    fake_definitions[0].particles[0][3].scale_a_flags = 1u << _effect_particle_tint_bit;
    fake_definitions[0].particles[0][3].scale_b_flags = 1u << _effect_particle_tint_bit;
    a = install_effect(api, 0, NONE, 1u << 6 | 1u << 1);
    loc = install_location(api, NONE, NONE, 2.0f, 3.0f, 4.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->location.cluster_index = 0;
        effect->location_datum_indices[0] = loc;
        effect->event_index = 0;
        effect->event_time = 0.0f;
        effect->event_duration = 0.0f;
        effect->particle_counts[0] = 2;
        effect->particle_counts[1] = 2;
        effect->particle_counts[2] = 2;
        effect->particle_counts[3] = 2;
        effect->last_event_fraction = -1.0f;
        effect->scale_a = 0.5f;
        effect->scale_b = 2.0f;
    }
    test_visible_local = TRUE;
    test_underwater = TRUE;
    test_object_marker_count = 0;
    test_fp_marker_count = 0;
}
static void action_update_particles_variants(struct effects_api *api)
{
    api->effects_update(1.0f);
    out_i[0] = (*api->effect_data)->actual_count;
}

static void setup_event_limit_and_locations(struct effects_api *api)
{
    int32_t a;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.locations.count = 40;
    fake_definitions[0].events[0].duration_lower_bound = 1.0f;
    fake_definitions[0].events[0].duration_upper_bound = 1.0f;
    fake_definitions[0].events[0].particles.count = 40;
    a = install_effect(api, 0, NONE, 0);
    ((struct effect_datum *)datum_get(*api->effect_data, a))->location.cluster_index = 0;
    test_visible_local = TRUE;
}
static void action_event_limit_and_locations(struct effects_api *api)
{
    api->effects_update(0.0f);
    out_i[0] = fake_definitions[0].definition.locations.count;
    out_i[1] = fake_definitions[0].events[0].particles.count;
}

/* ---------- dangerous effects cases ---------- */

static void setup_dangerous(struct effects_api *api)
{
    int32_t a, b, loc;
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.runtime_danger_radius = 2.0f;
    a = install_effect(api, 0, NONE, 0);
    loc = install_location(api, NONE, NONE, 1.0f, 0.0f, 0.0f);
    {
        struct effect_datum *effect = (struct effect_datum *)datum_get(*api->effect_data, a);
        effect->location.cluster_index = 0;
        effect->location_datum_indices[0] = loc;
    }
    b = install_effect(api, 0, NONE, 1u << 3);
    fake_bipeds[0].object.bounding_sphere_center.x = 0.0f;
    fake_bipeds[0].object.bounding_sphere_center.y = 0.0f;
    fake_bipeds[0].object.bounding_sphere_center.z = 0.0f;
    fake_bipeds[0].object.bounding_sphere_radius = 1.0f;
    setup_players(2);
    fake_players[0].unit_index = 0;
    fake_players[1].unit_index = NONE;
}
static void action_dangerous(struct effects_api *api)
{
    out_i[0] = api->dangerous_near_player();
    out_i[1] = api->dangerous_near_unit(0);
    out_i[2] = api->dangerous_near_unit(1);
    fake_bipeds[0].object.bounding_sphere_radius = 0.5f;
    out_i[3] = api->dangerous_near_unit(0);
}
static void setup_dangerous_near_unit_false(struct effects_api *api)
{
    setup_pools(api);
    configure_simple_definition(0, 1);
    fake_definitions[0].definition.runtime_danger_radius = 0.0f;
    install_effect(api, 0, NONE, 0);
    fake_bipeds[0].object.bounding_sphere_radius = 5.0f;
}
static void action_dangerous_near_unit_false(struct effects_api *api)
{
    out_i[0] = api->dangerous_near_unit(0);
}

/* ---------- test runner ---------- */

int main(void)
{
    configure_default_node_matrices();
    memset(&test_impulse_field, 0, sizeof(test_impulse_field));

    compare_case("lifecycle success", setup_lifecycle_success, action_lifecycle_success);
    compare_case("lifecycle fail effect pool", setup_fail_effects, action_initialize_only);
    compare_case("lifecycle fail location pool", setup_fail_locations, action_initialize_only);
    compare_case("delete chains", setup_delete_chain, action_delete_chain);
    compare_case("stop loop", setup_stop_case, action_stop_loop);
    compare_case("stop nonloop", setup_stop_nonloop, action_stop_nonloop);
    compare_case("stop invalid", setup_stop_invalid_index, action_stop_invalid_index);
    compare_case("stop stopped flag", setup_stop_stopped_flag, action_stop_stopped_flag);
    compare_case("information", setup_information, action_information);
    compare_case("reconnect", setup_reconnect, action_reconnect);
    compare_case("new looping", setup_new_looping, action_new_looping);
    compare_case("new from object", setup_new_from_object, action_new_from_object);
    compare_case("debug corpse", setup_debug_corpse, action_debug_corpse);
    compare_case("object missing", setup_object_missing, action_object_missing);
    compare_case("editor and no events", setup_editor_and_no_events, action_editor_and_no_events);
    compare_case("new attached markers", setup_new_markers, action_new_attached_markers);
    compare_case("new unattached markers", setup_new_markers, action_new_unattached_markers);
    compare_case("first person start", setup_first_person, action_start_first_person);
    compare_case("first person stop", setup_first_person, action_stop_first_person);
    compare_case("update basic", setup_update_basic, action_update_basic);
    compare_case("update visibility and stop", setup_update_visibility_and_stop, action_update_visibility_and_stop);
    compare_case("update loop function", setup_update_loop_function, action_update_loop_function);
    compare_case("update stopped restart", setup_update_stopped_restart, action_update_stopped_restart);
    compare_case("update deterministic visibility", setup_update_deterministic_visibility, action_update_deterministic_visibility);
    compare_case("update parts", setup_update_parts, action_update_parts);
    compare_case("update particles", setup_update_particles, action_update_particles);
    compare_case("update particles split", setup_update_particles_split, action_update_particles_split);
    compare_case("update particles variants", setup_update_particles_variants, action_update_particles_variants);
    compare_case("event limit and locations", setup_event_limit_and_locations, action_event_limit_and_locations);
    compare_case("dangerous", setup_dangerous, action_dangerous);
    compare_case("dangerous false", setup_dangerous_near_unit_false, action_dangerous_near_unit_false);

    puts("effects differential ok");
    return 0;
}
