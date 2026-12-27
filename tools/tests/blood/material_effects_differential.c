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
#include "camera/observer.h"
#include "effects/material_effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/effects.h"
#include "game/players.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "../../../games/halo_blood/effects/material_effects_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream; (void)format;
    return 0;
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

boolean ref_material_effect_visible(real_point3d const *position);
void ref_material_effect_new(
    int32_t definition_index, short effect_index, short material_index,
    real_point3d const *position, real_vector3d const *normal,
    struct location const *location, real scale);
void ref_material_effect_new_from_point(
    int32_t definition_index, short effect_index,
    real_point3d const *position, real scale);
extern boolean ref_debug_material_effects;

static real_vector3d zero_vector;
static real_vector3d down_vector;
static real_rgb_color zero_color;
static real_rgb_color red_color;
static real_rgb_color cyan_color;
const real_vector3d *global_zero_vector3d = &zero_vector;
const real_vector3d *global_down3d = &down_vector;
const real_argb_color *global_real_argb_red = (real_argb_color const *)&red_color;
const real_argb_color *global_real_argb_cyan = (real_argb_color const *)&cyan_color;

static struct material_effect_material fake_materials[2];
static struct material_effect fake_effects[2];
static struct material_effects_definition fake_definitions[2];

static short test_local_count;
static int32_t test_player_indices[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
static struct observer_result test_observers[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];

static boolean test_collision_hit;
static struct collision_result test_collision;
static boolean test_underwater;

struct trace {
    int effect_calls;
    int32_t effect_index;
    int32_t effect_owner;
    real_point3d effect_position;
    real_vector3d effect_normal;
    real_vector3d effect_velocity;
    short effect_marker_count;
    real effect_scale_a;
    real effect_scale_b;
    boolean effect_deterministic;

    int sound_calls;
    int32_t sound_index;
    struct sound_location sound_location;
    real sound_scale;

    int debug_calls;
    real_point3d debug_center;
    real debug_radius;
    boolean debug_immediate;
    const real_argb_color *debug_color;

    int collision_calls;
    uint32_t collision_flags;
    real_point3d collision_point;
    real_vector3d collision_vector;
    int32_t collision_ignore;

    int underwater_calls;
    struct location underwater_location;
    real_point3d underwater_point;
};

static struct trace trace;

short local_player_count(void)
{
    return test_local_count;
}

int32_t local_player_get_player_index(short local_player_index)
{
    return test_player_indices[local_player_index & 3];
}

struct observer_result const *observer_get_camera(short local_player_index)
{
    return &test_observers[local_player_index & 3];
}

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    (void)group_tag;
    if (tag_index < 0 || tag_index > 1) return NULL;
    return &fake_definitions[tag_index];
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    (void)element_size;
    if (block == &fake_definitions[0].effects) return &fake_effects[index];
    if (block == &fake_effects[0].materials) return &fake_materials[index];
    return NULL;
}

int32_t effect_new_unattached_from_markers(
    int32_t definition_index, int32_t owner_object_index,
    real_vector3d const *translational_velocity, short marker_count,
    char const **marker_names, real_point3d const *marker_points,
    real_vector3d const *marker_forwards, real scale_a, real scale_b,
    real_rgb_color const *color, struct effect_vector_field const *impulse_field,
    boolean can_be_deterministic)
{
    (void)marker_names; (void)color; (void)impulse_field;
    trace.effect_calls++;
    trace.effect_index = definition_index;
    trace.effect_owner = owner_object_index;
    trace.effect_marker_count = marker_count;
    if (translational_velocity != NULL) trace.effect_velocity = *translational_velocity;
    if (marker_points != NULL) trace.effect_position = *marker_points;
    if (marker_forwards != NULL) trace.effect_normal = *marker_forwards;
    trace.effect_scale_a = scale_a;
    trace.effect_scale_b = scale_b;
    trace.effect_deterministic = can_be_deterministic;
    return 1;
}

int32_t unattached_impulse_sound_new(
    int32_t definition_index, struct sound_location const *location,
    real scale)
{
    trace.sound_calls++;
    trace.sound_index = definition_index;
    trace.sound_location = *location;
    trace.sound_scale = scale;
    return 1;
}

void render_debug_sphere(
    boolean immediate, real_point3d const *center, real radius,
    real_argb_color const *color)
{
    trace.debug_calls++;
    trace.debug_immediate = immediate;
    trace.debug_center = *center;
    trace.debug_radius = radius;
    trace.debug_color = color;
}

boolean collision_test_vector(
    uint32_t flags, real_point3d const *point, real_vector3d const *vector,
    int32_t ignore_object_index, struct collision_result *collision)
{
    trace.collision_calls++;
    trace.collision_flags = flags;
    trace.collision_point = *point;
    trace.collision_vector = *vector;
    trace.collision_ignore = ignore_object_index;
    if (collision != NULL) *collision = test_collision;
    return test_collision_hit;
}

boolean scenario_location_underwater(
    struct location const *location, real_point3d const *position,
    short *optional_weather_palette_index)
{
    (void)optional_weather_palette_index;
    trace.underwater_calls++;
    trace.underwater_location = *location;
    trace.underwater_point = *position;
    return test_underwater;
}

static void init_globals(void)
{
    zero_vector.i = 0.0f; zero_vector.j = 0.0f; zero_vector.k = 0.0f;
    down_vector.i = 0.0f; down_vector.j = 0.0f; down_vector.k = -1.0f;
    memset(&zero_color, 0, sizeof(zero_color));
    memset(&red_color, 0, sizeof(red_color));
    memset(&cyan_color, 0, sizeof(cyan_color));
    memset(fake_materials, 0, sizeof(fake_materials));
    memset(fake_effects, 0, sizeof(fake_effects));
    memset(fake_definitions, 0, sizeof(fake_definitions));
    fake_definitions[0].effects.count = 2;
    fake_effects[0].materials.count = 2;
    fake_materials[0].effect.index = 11;
    fake_materials[0].sound.index = 22;
    fake_materials[1].effect.index = NONE;
    fake_materials[1].sound.index = 33;
    memset(test_observers, 0, sizeof(test_observers));
    memset(test_player_indices, 0, sizeof(test_player_indices));
}

static void reset_trace(void)
{
    memset(&trace, 0, sizeof(trace));
}

static void reset_case(void)
{
    memset(&test_collision, 0, sizeof(test_collision));
    test_collision.location.leaf_index = 5;
    test_collision.location.cluster_index = 3;
    test_collision.location.bonus = 7;
    test_collision.point.x = 1.5f;
    test_collision.point.y = 2.5f;
    test_collision.point.z = 3.5f;
    test_collision.plane.n.i = 0.0f;
    test_collision.plane.n.j = 0.0f;
    test_collision.plane.n.k = 1.0f;
    test_collision.material_type = 5;
    test_collision.material_type_pad = 2;
    test_collision_hit = TRUE;
    test_underwater = FALSE;
    debug_material_effects = FALSE;
    ref_debug_material_effects = FALSE;
    reset_trace();
}

static void assert_same_trace(struct trace const *expected, const char *name)
{
    if (memcmp(expected, &trace, sizeof(trace)) != 0)
    {
        fprintf(stderr, "trace mismatch: %s\n", name);
        abort();
    }
}

static void test_visible(void)
{
    real_point3d origin = { 0.0f, 0.0f, 0.0f };
    int count;
    int slot;

    for (count = 0; count <= 3; count++)
    {
        for (slot = 0; slot < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; slot++)
        {
            int mask;
            for (mask = 0; mask < 16; mask++)
            {
                test_local_count = (short)count;
                for (int i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
                {
                    test_player_indices[i] = ((mask >> i) & 1) ? i : NONE;
                    test_observers[i].position.x = (i == 0) ? 5.0f : 20.0f;
                    test_observers[i].position.y = 0.0f;
                    test_observers[i].position.z = 0.0f;
                }
                boolean expected = ref_material_effect_visible(&origin);
                boolean actual = material_effect_visible(&origin);
                assert(expected == actual);
                (void)slot;
            }
        }
    }
}

static void test_new_case(short effect_index, short material_index,
                          boolean debug, const char *name)
{
    real_point3d position = { 1.0f, 2.0f, 3.0f };
    real_vector3d normal = { 0.0f, 1.0f, 0.0f };
    struct location location = { 5, 3, 7 };
    struct trace expected;

    reset_case();
    if (debug) { debug_material_effects = TRUE; ref_debug_material_effects = TRUE; }
    ref_material_effect_new(0, effect_index, material_index, &position, &normal,
                            &location, 0.5f);
    expected = trace;

    reset_trace();
    if (debug) { debug_material_effects = TRUE; ref_debug_material_effects = TRUE; }
    material_effect_new(0, effect_index, material_index, &position, &normal,
                        &location, 0.5f);
    assert_same_trace(&expected, name);
}

static void test_from_point_case(boolean hit, boolean underwater,
                                 boolean debug, const char *name)
{
    real_point3d position = { 1.0f, 2.0f, 3.0f };
    struct trace expected;

    reset_case();
    test_collision_hit = hit ? TRUE : FALSE;
    test_underwater = underwater ? TRUE : FALSE;
    if (debug) { debug_material_effects = TRUE; ref_debug_material_effects = TRUE; }
    ref_material_effect_new_from_point(0, 0, &position, 0.5f);
    expected = trace;

    reset_trace();
    test_collision_hit = hit ? TRUE : FALSE;
    test_underwater = underwater ? TRUE : FALSE;
    if (debug) { debug_material_effects = TRUE; ref_debug_material_effects = TRUE; }
    material_effect_new_from_point(0, 0, &position, 0.5f);
    assert_same_trace(&expected, name);
}

int main(void)
{
    init_globals();
    test_visible();
    test_new_case(0, 0, FALSE, "valid effect and sound");
    test_new_case(0, 1, FALSE, "sound only material");
    test_new_case(0, 0, TRUE, "valid debug sphere");
    test_new_case(5, 0, FALSE, "effect out of range");
    test_new_case(0, 5, FALSE, "material out of range");
    test_from_point_case(TRUE, FALSE, FALSE, "hit land");
    test_from_point_case(TRUE, TRUE, FALSE, "hit underwater");
    test_from_point_case(FALSE, FALSE, TRUE, "miss debug");
    test_from_point_case(FALSE, FALSE, FALSE, "miss silent");
    puts("material_effects differential ok");
    return 0;
}
