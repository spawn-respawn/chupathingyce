#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../games/halo_blood/sound/sound_classes_abi.h"

#undef fprintf
#undef printf
#undef snprintf
#include <stdio.h>

#define assert(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "assertion failed: %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        abort(); \
    } \
} while (0)

/* Mirrors the plain-data declarations from sound/sound_classes.h and .c so
 * this differential does not depend on the Xbox-layout game headers. */
typedef unsigned char boolean;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

typedef struct sound_class_definition {
    int16_t maximum_number_per_definition;
    int16_t maximum_number_per_object;
    int32_t preemption_time;
    uint8_t speech;
    uint8_t pad_9;
    int16_t priority;
    int16_t cache_miss_mode;
    int16_t pad_E;
    float wet_gain;
    float pad_14;
    float minimum_distance;
    float maximum_distance;
    float unknown_gain;
    float unknown_scale;
    uint8_t disabled;
    uint8_t pad_29[3];
} sound_class_definition;

struct sound_class_datum {
    float desired_gain;
    float gain;
    int16_t ticks;
};

typedef char chupa_definition_size_check[
    sizeof(struct chupa_halo_sound_class_definition) ==
    sizeof(struct sound_class_definition) ? 1 : -1];
typedef char chupa_definition_disabled_check[
    offsetof(struct chupa_halo_sound_class_definition, disabled) ==
    offsetof(struct sound_class_definition, disabled) ? 1 : -1];
typedef char chupa_definition_wet_gain_check[
    offsetof(struct chupa_halo_sound_class_definition, wet_gain) ==
    offsetof(struct sound_class_definition, wet_gain) ? 1 : -1];
typedef char chupa_datum_size_check[
    sizeof(struct chupa_halo_sound_class_datum) ==
    sizeof(struct sound_class_datum) ? 1 : -1];
typedef char chupa_datum_ticks_check[
    offsetof(struct chupa_halo_sound_class_datum, ticks) ==
    offsetof(struct sound_class_datum, ticks) ? 1 : -1];
typedef char chupa_classes_count_check[
    CHUPA_HALO_SOUND_CLASSES_NUMBER_OF_CLASSES == 51 ? 1 : -1];
typedef char chupa_classes_bytes_check[
    CHUPA_HALO_SOUND_CLASSES_DATA_BYTES == 0x264 ? 1 : -1];

struct sound_class_definition *ref_sound_class_get(short class_index);
void ref_sound_classes_initialize(void);
void ref_sound_classes_initialize_for_new_map(void);
void ref_sound_classes_dispose_from_old_map(void);
void ref_sound_classes_dispose(void);
void ref_sound_classes_update(int32_t ticks);
float ref_sound_class_get_gain(short class_index);
void ref_debug_sound_classes_enable(char const *name, boolean enable);
void ref_debug_sound_classes_set_distances(char const *name,
                                           float minimum_distance,
                                           float maximum_distance);
void ref_sound_class_set_gain(char const *name, float gain,
                              short interpolation_ticks);
void ref_debug_sound_classes_set_wet(char const *name, float wet);
extern struct sound_class_datum *ref_sound_class_data;
extern struct sound_class_definition ref_sound_classes[51];
extern char const *ref_sound_class_names[51];

extern struct sound_class_datum *sound_class_data;
extern char const *sound_class_names[51];

struct sound_class_definition *sound_class_get(short class_index);
void sound_classes_initialize(void);
void sound_classes_initialize_for_new_map(void);
void sound_classes_dispose_from_old_map(void);
void sound_classes_dispose(void);
void sound_classes_update(int32_t ticks);
float sound_class_get_gain(short class_index);
void debug_sound_classes_enable(char const *name, boolean enable);
void debug_sound_classes_set_distances(char const *name,
                                       float minimum_distance,
                                       float maximum_distance);
void sound_class_set_gain(char const *name, float gain,
                          short interpolation_ticks);
void debug_sound_classes_set_wet(char const *name, float wet);

void display_assert(char *information, char *file, int32_t line,
                    boolean fatal)
{
    (void)information;
    (void)file;
    (void)line;
    (void)fatal;
}

void release_assert_failed(char const *information, char const *file,
                           int32_t line, boolean fatal)
{
    (void)information;
    (void)file;
    (void)line;
    (void)fatal;
}

void system_exit(int32_t code)
{
    (void)code;
    abort();
}

enum { REF_SIDE = 0, ADAPTER_SIDE = 1 };

static int current_side;
static struct sound_class_datum ref_data_storage[51];
static struct sound_class_datum adapter_data_storage[51];
static int alloc_calls[2];
static char alloc_name[2][64];
static int alloc_null_type[2];
static int32_t alloc_size[2];
static int error_calls[2];
static int error_priority[2];
static char error_message[2][256];
static char const *ref_names_backup[51];
static char const *adapter_names_backup[51];

void *game_state_malloc(const char *name, const char *type, int32_t size)
{
    int side = current_side;
    int index = 0;

    alloc_calls[side]++;
    alloc_null_type[side] = (type == NULL);
    alloc_size[side] = size;
    alloc_name[side][0] = 0;
    if (name != NULL)
    {
        while (index < 63 && name[index] != 0)
        {
            alloc_name[side][index] = name[index];
            index++;
        }
        alloc_name[side][index] = 0;
    }
    return side == REF_SIDE ? (void *)ref_data_storage
                            : (void *)adapter_data_storage;
}

void error(short priority, const char *format, ...)
{
    int side = current_side;

    error_calls[side]++;
    error_priority[side] = (int)priority;
    error_message[side][0] = 0;
    if (format != NULL)
    {
        strncpy(error_message[side], format,
                sizeof(error_message[side]) - 1);
        error_message[side][sizeof(error_message[side]) - 1] = 0;
    }
}

static void reset_trace(void)
{
    int side;
    for (side = 0; side < 2; side++)
    {
        alloc_calls[side] = 0;
        alloc_name[side][0] = 0;
        alloc_null_type[side] = 0;
        alloc_size[side] = 0;
        error_calls[side] = 0;
        error_priority[side] = 0;
        error_message[side][0] = 0;
    }
}

static void fill_data(struct sound_class_datum *data, unsigned char pattern)
{
    unsigned char *bytes = (unsigned char *)data;
    size_t index;
    for (index = 0; index < sizeof(ref_data_storage); index++)
        bytes[index] = pattern;
}

static void reset_data(void)
{
    fill_data(ref_data_storage, 0xa5);
    fill_data(adapter_data_storage, 0xa5);
    memset(ref_sound_class_data, 0xa5, sizeof(ref_data_storage));
    memset(sound_class_data, 0xa5, sizeof(adapter_data_storage));
}

static uint32_t float_bits(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static void compare_alloc_trace(const char *label)
{
    if (alloc_calls[0] != alloc_calls[1] ||
        alloc_null_type[0] != alloc_null_type[1] ||
        alloc_size[0] != alloc_size[1] ||
        strcmp(alloc_name[0], alloc_name[1]) != 0)
    {
        fprintf(stderr, "allocation trace mismatch: %s\n", label);
        abort();
    }
}

static void compare_error_trace(const char *label)
{
    if (error_calls[0] != error_calls[1])
    {
        fprintf(stderr, "error call mismatch: %s (%d vs %d)\n", label,
                error_calls[0], error_calls[1]);
        abort();
    }
    if (error_calls[0] > 0)
    {
        if (error_priority[0] != error_priority[1] ||
            strcmp(error_message[0], error_message[1]) != 0)
        {
            fprintf(stderr, "error trace mismatch: %s (%s vs %s)\n", label,
                    error_message[0], error_message[1]);
            abort();
        }
    }
}

static void compare_definitions(const char *label)
{
    int class_index;
    for (class_index = 0; class_index < 51; class_index++)
    {
        struct sound_class_definition const *reference =
            ref_sound_class_get((short)class_index);
        struct sound_class_definition const *adapter =
            sound_class_get((short)class_index);
        assert(reference != NULL && adapter != NULL);
        if (memcmp(reference, adapter, sizeof(*reference)) != 0)
        {
            fprintf(stderr, "definition mismatch: %s class %d\n", label,
                    class_index);
            abort();
        }
    }
}

static void compare_definitions_reference(const char *label)
{
    int class_index;
    for (class_index = 0; class_index < 51; class_index++)
    {
        if (memcmp(ref_sound_class_get((short)class_index),
                   &ref_sound_classes[class_index],
                   sizeof(struct sound_class_definition)) != 0)
        {
            fprintf(stderr, "reference definition mismatch: %s class %d\n",
                    label, class_index);
            abort();
        }
    }
}

static void compare_data_bytes(const char *label)
{
    assert(ref_sound_class_data != NULL && sound_class_data != NULL);
    if (memcmp(ref_sound_class_data, sound_class_data,
               sizeof(ref_data_storage)) != 0)
    {
        fprintf(stderr, "class data mismatch: %s\n", label);
        abort();
    }
}

static void compare_gains(const char *label)
{
    int class_index;
    for (class_index = 0; class_index < 51; class_index++)
    {
        float reference = ref_sound_class_get_gain((short)class_index);
        float adapter = sound_class_get_gain((short)class_index);
        if (float_bits(reference) != float_bits(adapter))
        {
            fprintf(stderr, "gain mismatch: %s class %d\n", label,
                    class_index);
            abort();
        }
    }
}

static void both_initialize(void)
{
    current_side = REF_SIDE;
    ref_sound_classes_initialize();
    current_side = ADAPTER_SIDE;
    sound_classes_initialize();
}

static void both_initialize_for_new_map(void)
{
    current_side = REF_SIDE;
    ref_sound_classes_initialize_for_new_map();
    current_side = ADAPTER_SIDE;
    sound_classes_initialize_for_new_map();
}

static void both_update(int32_t ticks)
{
    current_side = REF_SIDE;
    ref_sound_classes_update(ticks);
    current_side = ADAPTER_SIDE;
    sound_classes_update(ticks);
}

static void both_enable(const char *name, boolean enable)
{
    current_side = REF_SIDE;
    ref_debug_sound_classes_enable(name, enable);
    current_side = ADAPTER_SIDE;
    debug_sound_classes_enable(name, enable);
}

static void both_distances(const char *name, float minimum_distance,
                           float maximum_distance)
{
    current_side = REF_SIDE;
    ref_debug_sound_classes_set_distances(name, minimum_distance,
                                          maximum_distance);
    current_side = ADAPTER_SIDE;
    debug_sound_classes_set_distances(name, minimum_distance,
                                      maximum_distance);
}

static void both_wet(const char *name, float wet)
{
    current_side = REF_SIDE;
    ref_debug_sound_classes_set_wet(name, wet);
    current_side = ADAPTER_SIDE;
    debug_sound_classes_set_wet(name, wet);
}

static void both_set_gain(const char *name, float gain,
                          short interpolation_ticks)
{
    current_side = REF_SIDE;
    ref_sound_class_set_gain(name, gain, interpolation_ticks);
    current_side = ADAPTER_SIDE;
    sound_class_set_gain(name, gain, interpolation_ticks);
}

static void both_dispose_from_old_map(void)
{
    current_side = REF_SIDE;
    ref_sound_classes_dispose_from_old_map();
    current_side = ADAPTER_SIDE;
    sound_classes_dispose_from_old_map();
}

static void both_dispose(void)
{
    current_side = REF_SIDE;
    ref_sound_classes_dispose();
    current_side = ADAPTER_SIDE;
    sound_classes_dispose();
}

static void test_initialize_and_defaults(void)
{
    int class_index;

    reset_trace();
    fill_data(ref_data_storage, 0x5a);
    fill_data(adapter_data_storage, 0x5a);
    both_initialize();
    compare_alloc_trace("initialize");
    compare_error_trace("initialize");
    assert(alloc_calls[0] == 1);
    assert(strcmp(alloc_name[0], "sound classes") == 0);
    assert(alloc_null_type[0] != 0);
    assert(alloc_size[0] == CHUPA_HALO_SOUND_CLASSES_DATA_BYTES);
    assert(ref_sound_class_data != NULL && sound_class_data != NULL);
    assert(memcmp(ref_sound_class_data, sound_class_data,
                  sizeof(ref_data_storage)) == 0);
    for (class_index = 0; class_index < 51; class_index++)
    {
        assert(strcmp(ref_sound_class_names[class_index],
                      sound_class_names[class_index]) == 0);
        ref_names_backup[class_index] =
            ref_sound_class_names[class_index];
        adapter_names_backup[class_index] =
            sound_class_names[class_index];
    }
    compare_definitions("initialize defaults");
    compare_definitions_reference("initialize defaults");
}

static void test_class_get_clamping(void)
{
    struct sound_class_definition const *reference;
    struct sound_class_definition const *adapter;

    reset_trace();
    current_side = REF_SIDE;
    reference = ref_sound_class_get(-9);
    current_side = ADAPTER_SIDE;
    adapter = sound_class_get(-9);
    compare_error_trace("negative class get");
    assert(error_calls[0] == 1 && error_priority[0] == 2);
    assert(memcmp(reference, ref_sound_class_get(0),
                  sizeof(*reference)) == 0);
    assert(memcmp(adapter, sound_class_get(0), sizeof(*adapter)) == 0);
    assert(memcmp(reference, adapter, sizeof(*reference)) == 0);

    reset_trace();
    current_side = REF_SIDE;
    reference = ref_sound_class_get(51);
    current_side = ADAPTER_SIDE;
    adapter = sound_class_get(51);
    compare_error_trace("high class get");
    assert(error_calls[0] == 0);
    assert(memcmp(reference, ref_sound_class_get(50),
                  sizeof(*reference)) == 0);
    assert(memcmp(adapter, sound_class_get(50), sizeof(*adapter)) == 0);
    assert(memcmp(reference, adapter, sizeof(*reference)) == 0);

    reset_trace();
    current_side = REF_SIDE;
    reference = ref_sound_class_get(100);
    current_side = ADAPTER_SIDE;
    adapter = sound_class_get(100);
    compare_error_trace("still reported once");
    assert(error_calls[0] == 0);
    assert(memcmp(reference, adapter, sizeof(*reference)) == 0);
    assert(ref_sound_class_get(12) == ref_sound_class_get(12));
    assert(sound_class_get(12) == sound_class_get(12));
    ref_sound_class_get(12)->priority = 123;
    sound_class_get(12)->priority = 123;
    compare_definitions("mutated definition");
}

static void test_new_map_and_update(void)
{
    static const int32_t ticks_cases[] = { -5, 0, 1, 2, 5, 17, 1000 };
    int class_index;
    size_t case_index;

    reset_data();
    both_initialize_for_new_map();
    compare_data_bytes("initialize for new map");
    compare_gains("initialize for new map");
    for (class_index = 0; class_index < 51; class_index++)
    {
        assert(ref_sound_class_data[class_index].gain == 1.0f);
        assert(ref_sound_class_data[class_index].desired_gain == 1.0f);
        assert(ref_sound_class_data[class_index].ticks == 0);
    }
    assert(((unsigned char *)ref_sound_class_data)[10] == 0xa5);

    for (class_index = 0; class_index < 51; class_index++)
    {
        float gain = (float)(class_index % 7) * 0.125f;
        float desired = (float)((class_index * 13) % 11) * 0.1f;
        short ticks = (short)((class_index * 17) % 101);
        ref_sound_class_data[class_index].gain = gain;
        ref_sound_class_data[class_index].desired_gain = desired;
        ref_sound_class_data[class_index].ticks = ticks;
        sound_class_data[class_index].gain = gain;
        sound_class_data[class_index].desired_gain = desired;
        sound_class_data[class_index].ticks = ticks;
    }
    compare_data_bytes("seeded update data");
    for (case_index = 0;
         case_index < sizeof(ticks_cases) / sizeof(ticks_cases[0]);
         case_index++)
    {
        both_update(ticks_cases[case_index]);
        compare_data_bytes("update ticks");
        compare_gains("update ticks");
    }
}

static void test_default_name_scans(void)
{
    reset_data();
    both_initialize_for_new_map();
    compare_data_bytes("default scans reset");
    reset_trace();
    both_enable("weapon", FALSE);
    compare_error_trace("enable weapon");
    compare_definitions("enable weapon");
    assert(ref_sound_classes[4].disabled == 1);
    assert(ref_sound_classes[2].disabled == 0);

    both_distances("device", 2.25f, 11.5f);
    compare_definitions("set distances");
    assert(ref_sound_classes[26].minimum_distance == 2.25f);
    assert(ref_sound_classes[26].maximum_distance == 11.5f);

    both_wet("device", 0.25f);
    compare_definitions("set wet");
    assert(ref_sound_classes[26].wet_gain == 0.75f);

    both_wet("device", 2.0f);
    compare_definitions("set wet clamped low");
    assert(ref_sound_classes[26].wet_gain == 0.0f);

    both_wet("device", -1.0f);
    compare_definitions("set wet clamped high");
    assert(ref_sound_classes[26].wet_gain == 1.0f);

    both_enable("", TRUE);
    compare_definitions("empty search matches named classes");
    assert(ref_sound_classes[4].disabled == 0);
    assert(ref_sound_classes[2].disabled == 0);

    both_enable("scripted", FALSE);
    compare_definitions("enable scripted");
    assert(ref_sound_classes[44].disabled == 1);
    assert(ref_sound_classes[47].disabled == 1);

    both_set_gain("weapon", 0.25f, 10);
    compare_data_bytes("set gain scan");
    both_update(5);
    compare_data_bytes("set gain update 5");
    assert(ref_sound_class_get_gain(4) == 0.625f);
    both_update(5);
    compare_data_bytes("set gain update 10");
    assert(ref_sound_class_get_gain(4) == 0.25f);
    compare_gains("set gain result");
    both_set_gain("weapon", 2.0f, -3);
    compare_data_bytes("set gain clamp and negative ticks");
    assert(ref_sound_class_data[4].desired_gain == 1.0f);
    assert(ref_sound_class_data[4].ticks == 0);
    both_set_gain("not_a_class", 0.0f, 4);
    compare_data_bytes("set gain no match");
}

static void test_custom_name_table(void)
{
    static char const *custom[51];
    int class_index;

    for (class_index = 0; class_index < 51; class_index++)
        custom[class_index] = "";
    custom[0] = "fire";
    custom[1] = "weapon_fire";
    custom[3] = "fire_fire";
    custom[4] = "FIRE";
    custom[5] = "prefix_weapon_suffix";
    custom[6] = "scripted_dialog_force_unspatialized";
    custom[26] = "device";
    custom[32] = "music";
    custom[44] = "scripted_dialog_player";

    reset_data();
    both_initialize_for_new_map();
    compare_data_bytes("custom names reset");
    for (class_index = 0; class_index < 51; class_index++)
    {
        ref_sound_class_names[class_index] = custom[class_index];
        sound_class_names[class_index] = custom[class_index];
    }
    both_enable("fire", FALSE);
    compare_definitions("custom fire enable");
    assert(ref_sound_classes[0].disabled == 1);
    assert(ref_sound_classes[1].disabled == 1);
    assert(ref_sound_classes[3].disabled == 1);
    assert(ref_sound_classes[4].disabled == 0);
    assert(ref_sound_classes[2].disabled == 0);

    both_enable("FIRE", FALSE);
    compare_definitions("custom case sensitive");
    assert(ref_sound_classes[4].disabled == 1);
    assert(ref_sound_classes[0].disabled == 1);

    both_enable("weapon", TRUE);
    compare_definitions("custom weapon enable");
    assert(ref_sound_classes[1].disabled == 0);
    assert(ref_sound_classes[5].disabled == 0);
    assert(ref_sound_classes[0].disabled == 1);

    both_enable("", TRUE);
    compare_definitions("custom empty search");
    assert(ref_sound_classes[0].disabled == 0);
    assert(ref_sound_classes[2].disabled == 0);

    both_distances("fire", 0.5f, 4.5f);
    compare_definitions("custom fire distances");
    assert(ref_sound_classes[0].minimum_distance == 0.5f);
    assert(ref_sound_classes[3].minimum_distance == 0.5f);
    assert(ref_sound_classes[4].minimum_distance != 0.5f);

    both_wet("scripted", 0.5f);
    compare_definitions("custom scripted wet");
    assert(ref_sound_classes[6].wet_gain == 0.5f);
    assert(ref_sound_classes[44].wet_gain == 0.5f);

    both_set_gain("fire", 0.75f, 3);
    compare_data_bytes("custom set gain");
    assert(ref_sound_class_data[0].desired_gain == 0.75f);
    assert(ref_sound_class_data[1].desired_gain == 0.75f);
    assert(ref_sound_class_data[3].desired_gain == 0.75f);
    assert(ref_sound_class_data[4].desired_gain == 1.0f);
    both_update(3);
    compare_data_bytes("custom set gain update");
    compare_gains("custom set gain update");

    for (class_index = 0; class_index < 51; class_index++)
    {
        ref_sound_class_names[class_index] =
            ref_names_backup[class_index];
        sound_class_names[class_index] =
            adapter_names_backup[class_index];
    }
    both_enable("device", FALSE);
    compare_definitions("restored default name table");
    assert(ref_sound_classes[26].disabled == 1);
}

static void test_dispose(void)
{
    reset_trace();
    both_dispose_from_old_map();
    compare_alloc_trace("dispose from old map");
    compare_error_trace("dispose from old map");
    compare_definitions("dispose from old map");
    compare_data_bytes("dispose from old map");

    reset_trace();
    both_dispose();
    compare_alloc_trace("dispose");
    compare_error_trace("dispose");
    assert(ref_sound_class_data == NULL && sound_class_data == NULL);
    compare_definitions("dispose");
}

int main(void)
{
    test_initialize_and_defaults();
    test_class_get_clamping();
    test_new_map_and_update();
    test_default_name_scans();
    test_custom_name_table();
    test_dispose();
    puts("sound_classes differential ok");
    return 0;
}
