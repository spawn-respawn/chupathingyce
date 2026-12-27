#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "cseries/cseries.h"
#include "errors.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "../../../games/halo_blood/sound/sound_definitions_abi.h"

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)
#undef vsnprintf
#undef fprintf
#undef malloc
#undef free

#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

typedef char chupa_pitch_policy_size_check[
    sizeof(struct chupa_halo_sound_pitch_range_policy) == 24 ? 1 : -1];
typedef char chupa_pitch_policy_mask_offset_check[
    offsetof(struct chupa_halo_sound_pitch_range_policy,
             played_permutation_mask) == 20 ? 1 : -1];
typedef char chupa_permutation_policy_size_check[
    sizeof(struct chupa_halo_sound_permutation_policy) == 8 ? 1 : -1];
typedef char chupa_next_result_size_check[
    sizeof(struct chupa_halo_sound_next_permutation_result) == 20 ? 1 : -1];

enum {
    TEST_MAX_RANGES = 16,
    TEST_MAX_PERMUTATIONS = 260,
    TEST_MAX_ERRORS = 8,
    TEST_ERROR_TEXT = 256,
    TEST_ARENA_BASE = 0x02000000,
    TEST_ARENA_SIZE = 0x00100000,
};

real ref_sound_definition_get_maximum_distance(int32_t sound_index);
real ref_sound_definition_get_minimum_distance(int32_t sound_index);
byte *ref_sound_permutation_get_mouth_aperture(
    struct sound_permutation *permutation, short tick_index);
short ref_sound_definition_find_pitch_range_by_pitch(
    struct sound_definition *definition, real pitch, short old_range_index);
void ref_try_to_reset_permutations(struct sound_pitch_range *range);
real ref_sound_permutation_get_real_mouth_aperture(
    struct sound_permutation *permutation, int32_t tick_index);
short ref_sound_definition_next_permutation(
    struct sound_definition *definition, short pitch_range_index,
    short permutation_index);
extern uint32_t const ref_sound_sample_rate_samples_per_second[2];
extern real const ref_oo_unsigned_char_max;

byte *sound_permutation_get_mouth_aperture(
    struct sound_permutation *permutation, short tick_index);
void try_to_reset_permutations(struct sound_pitch_range *range);

struct sound_definition fake_definition;
struct sound_pitch_range fake_ranges[TEST_MAX_RANGES];
struct sound_permutation
    fake_permutations[TEST_MAX_RANGES][TEST_MAX_PERMUTATIONS];
static struct sound_pitch_range empty_range;
static struct sound_permutation empty_permutation;
static struct sound_class_definition fake_classes[4];
static byte *arena;
static uint32_t test_seed;

static void set_mouth_address(struct sound_permutation *permutation,
                              unsigned int offset)
{
#ifdef HALO_ADDRESS_TRANSLATED
    permutation->mouth_data.address = TEST_ARENA_BASE + offset;
#else
    permutation->mouth_data.address = arena + offset;
#endif
}
static uintptr_t returned_pointer;

static int32_t tag_get_calls;
static int32_t class_get_calls;
static short last_class_index;
static int32_t error_count_total;
static char error_texts[TEST_MAX_ERRORS][TEST_ERROR_TEXT];
static short error_priorities[TEST_MAX_ERRORS];

static char temporary[256];
char *csprintf(char *buffer, char *format, ...)
{
    (void)format;
    if (buffer != NULL) buffer[0] = 0;
    return buffer;
}
void *debug_malloc(unsigned int size, boolean clear, const char *file,
                   int32_t line)
{
    (void)file;
    (void)line;
    if (clear)
        return calloc(1, size);
    return malloc(size);
}
void debug_free(void *pointer, const char *file, int32_t line)
{
    (void)file;
    (void)line;
    free(pointer);
}
void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
    (void)information; (void)file; (void)line; (void)fatal;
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

struct test_range_case {
    int32_t permutation_count;
    int16_t actual_permutation_count;
    int16_t previous_permutation_index;
    int16_t forced_permutation_index;
    uint32_t played_permutation_mask;
    float bend_lower;
    float bend_upper;
    float skip_fraction[TEST_MAX_PERMUTATIONS];
    int16_t next_permutation_index[TEST_MAX_PERMUTATIONS];
};

struct test_case {
    uint32_t definition_flags;
    short sound_class;
    float minimum_distance;
    float maximum_distance;
    int32_t range_count;
    struct test_range_case ranges[TEST_MAX_RANGES];
};

struct range_snapshot {
    int16_t actual_permutation_count;
    int16_t previous_permutation_index;
    int16_t forced_permutation_index;
    int32_t permutation_count;
    uint32_t played_permutation_mask;
    int16_t next_permutation_index[TEST_MAX_PERMUTATIONS];
};

struct result_state {
    int32_t result_i32;
    uint32_t result_bits;
    uintptr_t result_ptr;
    uint32_t seed;
    int32_t tag_calls;
    int32_t class_calls;
    int32_t last_class;
    int32_t error_count;
    short error_priority[TEST_MAX_ERRORS];
    char error_text[TEST_MAX_ERRORS][TEST_ERROR_TEXT];
    int32_t snapshot_range_count;
    struct range_snapshot ranges[TEST_MAX_RANGES];
};

static uint32_t float_bits(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static void make_name(char *name, const char *prefix, int32_t index)
{
    int32_t at = 0;
    while (prefix[at] != 0 && at < 28)
    {
        name[at] = prefix[at];
        at++;
    }
    if (index >= 100)
    {
        name[at++] = (char)('0' + (index / 100) % 10);
    }
    if (index >= 10)
    {
        name[at++] = (char)('0' + (index / 10) % 10);
    }
    name[at++] = (char)('0' + (index < 0 ? 0 : index % 10));
    name[at] = 0;
}

void *tag_get(int32_t group_tag, int32_t tag_index)
{
    (void)group_tag;
    (void)tag_index;
    tag_get_calls++;
    return &fake_definition;
}

struct sound_class_definition *sound_class_get(short class_index)
{
    class_get_calls++;
    last_class_index = class_index;
    if (class_index < 0 || class_index >= 4)
        return &fake_classes[0];
    return &fake_classes[class_index];
}

void *tag_block_get_element_with_size(struct tag_block const *block,
                                      int32_t index, int32_t element_size)
{
    int32_t range_index;
    (void)element_size;
    if (block == &fake_definition.pitch_ranges)
    {
        if (index < 0 || index >= TEST_MAX_RANGES)
            return &empty_range;
        return &fake_ranges[index];
    }
    for (range_index = 0; range_index < TEST_MAX_RANGES; range_index++)
    {
        if (block == &fake_ranges[range_index].permutations)
        {
            if (index < 0 || index >= TEST_MAX_PERMUTATIONS)
                return &empty_permutation;
            return &fake_permutations[range_index][index];
        }
    }
    return &empty_permutation;
}

uint32_t *get_global_local_random_seed_address(void)
{
    return &test_seed;
}

static uint16_t test_lcg_next_u16(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return (uint16_t)(*state >> 16);
}

short seed_random_range(uint32_t *seed, short lower_bound,
                        short upper_bound)
{
    return lower_bound +
        ((uint32_t)(upper_bound - lower_bound) * test_lcg_next_u16(seed) >> 16);
}

real real_seed_random(uint32_t *seed)
{
    return (real)test_lcg_next_u16(seed) / 65535.0f;
}

void error(short priority, const char *format, ...)
{
    int32_t slot = error_count_total;
    if (slot < TEST_MAX_ERRORS)
    {
        va_list args;
        error_priorities[slot] = priority;
        va_start(args, format);
        vsnprintf(error_texts[slot], TEST_ERROR_TEXT, format, args);
        va_end(args);
    }
    error_count_total++;
}

static void init_globals(void)
{
    void *wanted = xbox_pointer(TEST_ARENA_BASE);
    int32_t index;

    if (mmap(wanted, TEST_ARENA_SIZE, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != wanted)
    {
        abort();
    }
    arena = (byte *)wanted;
    for (index = 0; index < TEST_ARENA_SIZE; index++)
    {
        arena[index] = (byte)((index * 37 + 11) & 0xff);
    }
    memset(fake_classes, 0, sizeof(fake_classes));
    fake_classes[0].minimum_distance = 1.25f;
    fake_classes[0].maximum_distance = 42.5f;
    fake_classes[1].minimum_distance = 2.5f;
    fake_classes[1].maximum_distance = 99.0f;
    fake_classes[2].minimum_distance = 0.5f;
    fake_classes[2].maximum_distance = 3.0f;
    fake_classes[3].minimum_distance = 3.0f;
    fake_classes[3].maximum_distance = 20.0f;
}

static void trace_reset(void)
{
    tag_get_calls = 0;
    class_get_calls = 0;
    last_class_index = -1;
    error_count_total = 0;
    memset(error_texts, 0, sizeof(error_texts));
    memset(error_priorities, 0, sizeof(error_priorities));
    returned_pointer = 0;
}

static void apply_case(struct test_case const *test_case)
{
    int32_t range_index;
    int32_t range_limit;

    memset(&fake_definition, 0, sizeof(fake_definition));
    memset(fake_ranges, 0, sizeof(fake_ranges));
    memset(fake_permutations, 0, sizeof(fake_permutations));
    fake_definition.flags = test_case->definition_flags;
    fake_definition.sound_class = test_case->sound_class;
    fake_definition.minimum_distance = test_case->minimum_distance;
    fake_definition.maximum_distance = test_case->maximum_distance;
    fake_definition.pitch_ranges.count = test_case->range_count;

    range_limit = test_case->range_count;
    if (range_limit < 0) range_limit = 0;
    if (range_limit > TEST_MAX_RANGES) range_limit = TEST_MAX_RANGES;
    for (range_index = 0; range_index < range_limit; range_index++)
    {
        struct test_range_case const *range_case =
            &test_case->ranges[range_index];
        struct sound_pitch_range *range = &fake_ranges[range_index];
        int32_t permutation_limit = range_case->permutation_count;
        int32_t permutation_index;

        range->bend_bounds.lower = range_case->bend_lower;
        range->bend_bounds.upper = range_case->bend_upper;
        range->actual_permutation_count =
            range_case->actual_permutation_count;
        range->previous_permutation_index =
            range_case->previous_permutation_index;
        range->forced_permutation_index =
            range_case->forced_permutation_index;
        range->played_permutation_mask =
            range_case->played_permutation_mask;
        range->permutations.count = range_case->permutation_count;
        make_name(range->name, "range", range_index);

        if (permutation_limit < 0) permutation_limit = 0;
        if (permutation_limit > TEST_MAX_PERMUTATIONS)
            permutation_limit = TEST_MAX_PERMUTATIONS;
        for (permutation_index = 0;
             permutation_index < permutation_limit;
             permutation_index++)
        {
            struct sound_permutation *permutation =
                &fake_permutations[range_index][permutation_index];
            permutation->skip_fraction =
                range_case->skip_fraction[permutation_index];
            permutation->next_permutation_index =
                range_case->next_permutation_index[permutation_index];
            make_name(permutation->name, "perm", permutation_index);
        }
    }
}

static void capture_common(struct result_state *state,
                           struct test_case const *test_case)
{
    int32_t range_index;
    int32_t limit;
    int32_t error_index;

    memset(state, 0, sizeof(*state));
    state->seed = test_seed;
    state->tag_calls = tag_get_calls;
    state->class_calls = class_get_calls;
    state->last_class = last_class_index;
    state->error_count = error_count_total;
    limit = error_count_total < TEST_MAX_ERRORS ?
        error_count_total : TEST_MAX_ERRORS;
    for (error_index = 0; error_index < limit; error_index++)
    {
        state->error_priority[error_index] =
            error_priorities[error_index];
        memcpy(state->error_text[error_index],
               error_texts[error_index], TEST_ERROR_TEXT);
    }
    state->snapshot_range_count = test_case->range_count;
    limit = test_case->range_count;
    if (limit < 0) limit = 0;
    if (limit > TEST_MAX_RANGES) limit = TEST_MAX_RANGES;
    for (range_index = 0; range_index < limit; range_index++)
    {
        struct range_snapshot *snapshot = &state->ranges[range_index];
        struct sound_pitch_range const *range =
            &fake_ranges[range_index];
        int32_t permutation_limit = range->permutations.count;
        int32_t permutation_index;

        snapshot->actual_permutation_count =
            range->actual_permutation_count;
        snapshot->previous_permutation_index =
            range->previous_permutation_index;
        snapshot->forced_permutation_index =
            range->forced_permutation_index;
        snapshot->permutation_count = range->permutations.count;
        snapshot->played_permutation_mask =
            range->played_permutation_mask;
        if (permutation_limit < 0) permutation_limit = 0;
        if (permutation_limit > TEST_MAX_PERMUTATIONS)
            permutation_limit = TEST_MAX_PERMUTATIONS;
        for (permutation_index = 0;
             permutation_index < permutation_limit;
             permutation_index++)
        {
            snapshot->next_permutation_index[permutation_index] =
                fake_permutations[range_index][permutation_index].
                    next_permutation_index;
        }
    }
}

static void assert_same_state(struct result_state const *expected,
                              struct result_state const *actual,
                              const char *name)
{
    if (memcmp(expected, actual, sizeof(*expected)) != 0)
    {
        fprintf(stderr,
                "sound_definitions mismatch: %s\n"
                "  ref  result=%d bits=%08x ptr=%lx seed=%08x "
                "tag=%d class=%d errors=%d\n"
                "  ada  result=%d bits=%08x ptr=%lx seed=%08x "
                "tag=%d class=%d errors=%d\n",
                name, expected->result_i32, expected->result_bits,
                (unsigned long)expected->result_ptr, expected->seed,
                expected->tag_calls, expected->class_calls,
                expected->error_count, actual->result_i32,
                actual->result_bits, (unsigned long)actual->result_ptr,
                actual->seed, actual->tag_calls, actual->class_calls,
                actual->error_count);
        if (expected->error_count > 0 && actual->error_count > 0)
        {
            fprintf(stderr, "  ref error: %s\n  ada error: %s\n",
                    expected->error_text[0], actual->error_text[0]);
        }
        abort();
    }
}

static void test_distance_case(float minimum, float maximum,
                               short sound_class, const char *name)
{
    struct test_case test_case;
    struct result_state expected;
    struct result_state actual;
    real value;

    memset(&test_case, 0, sizeof(test_case));
    test_case.sound_class = sound_class;
    test_case.minimum_distance = minimum;
    test_case.maximum_distance = maximum;
    test_case.range_count = 0;

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    value = ref_sound_definition_get_maximum_distance(0);
    capture_common(&expected, &test_case);
    expected.result_bits = float_bits(value);

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    value = sound_definition_get_maximum_distance(0);
    capture_common(&actual, &test_case);
    actual.result_bits = float_bits(value);
    assert_same_state(&expected, &actual, name);

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    value = ref_sound_definition_get_minimum_distance(0);
    capture_common(&expected, &test_case);
    expected.result_bits = float_bits(value);

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    value = sound_definition_get_minimum_distance(0);
    capture_common(&actual, &test_case);
    actual.result_bits = float_bits(value);
    assert_same_state(&expected, &actual, name);
}

static void test_pitch_case(struct test_case const *test_case, float pitch,
                            short old_range_index, const char *name)
{
    struct result_state expected;
    struct result_state actual;
    short value;

    apply_case(test_case);
    trace_reset();
    test_seed = 0;
    value = ref_sound_definition_find_pitch_range_by_pitch(
        &fake_definition, pitch, old_range_index);
    capture_common(&expected, test_case);
    expected.result_i32 = value;

    apply_case(test_case);
    trace_reset();
    test_seed = 0;
    value = sound_definition_find_pitch_range_by_pitch(
        &fake_definition, pitch, old_range_index);
    capture_common(&actual, test_case);
    actual.result_i32 = value;
    assert_same_state(&expected, &actual, name);
}

static void test_mask_case(int16_t count, int16_t previous, uint32_t mask,
                           const char *name)
{
    struct test_case test_case;
    struct result_state expected;
    struct result_state actual;

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = count;
    test_case.ranges[0].actual_permutation_count = count;
    test_case.ranges[0].previous_permutation_index = previous;
    test_case.ranges[0].forced_permutation_index = -1;
    test_case.ranges[0].played_permutation_mask = mask;

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    ref_try_to_reset_permutations(&fake_ranges[0]);
    capture_common(&expected, &test_case);

    apply_case(&test_case);
    trace_reset();
    test_seed = 0;
    try_to_reset_permutations(&fake_ranges[0]);
    capture_common(&actual, &test_case);
    assert_same_state(&expected, &actual, name);
}

static void test_mouth_pointer_case(int32_t size, short tick_index,
                                    const char *name)
{
    struct test_case test_case;
    struct sound_permutation permutation;
    struct result_state expected;
    struct result_state actual;
    byte *pointer;

    memset(&test_case, 0, sizeof(test_case));
    memset(&permutation, 0, sizeof(permutation));
    set_mouth_address(&permutation, 64);
    permutation.mouth_data.size = size;
    memcpy(permutation.name, "mouth_pointer", 14);

    trace_reset();
    pointer = ref_sound_permutation_get_mouth_aperture(
        &permutation, tick_index);
    capture_common(&expected, &test_case);
    expected.result_ptr = (uintptr_t)pointer;

    trace_reset();
    pointer = sound_permutation_get_mouth_aperture(
        &permutation, tick_index);
    capture_common(&actual, &test_case);
    actual.result_ptr = (uintptr_t)pointer;
    assert_same_state(&expected, &actual, name);
}

static struct sound_permutation mouth_permutation;
static struct sound_permutation missing_mouths[80];
static int32_t missing_mouth_count;

static struct sound_permutation *new_missing_mouth(void)
{
    struct sound_permutation *permutation;
    assert(missing_mouth_count <
           (int32_t)(sizeof(missing_mouths) / sizeof(missing_mouths[0])));
    permutation = &missing_mouths[missing_mouth_count];
    memset(permutation, 0, sizeof(*permutation));
    set_mouth_address(permutation, 0);
    make_name(permutation->name, "missing_mouth", missing_mouth_count);
    missing_mouth_count++;
    return permutation;
}

static void test_real_mouth_case(
    struct sound_permutation *permutation, int32_t tick_index,
    const char *name)
{
    struct test_case test_case;
    struct result_state expected;
    struct result_state actual;
    real value;

    memset(&test_case, 0, sizeof(test_case));
    trace_reset();
    test_seed = 0;
    value = ref_sound_permutation_get_real_mouth_aperture(
        permutation, tick_index);
    capture_common(&expected, &test_case);
    expected.result_bits = float_bits(value);

    trace_reset();
    test_seed = 0;
    value = sound_permutation_get_real_mouth_aperture(
        permutation, tick_index);
    capture_common(&actual, &test_case);
    actual.result_bits = float_bits(value);
    assert_same_state(&expected, &actual, name);
}

static void test_real_mouth_sized(int32_t size, int32_t tick_index,
                                  const char *name)
{
    memset(&mouth_permutation, 0, sizeof(mouth_permutation));
    set_mouth_address(&mouth_permutation, 0);
    mouth_permutation.mouth_data.size = size;
    memcpy(mouth_permutation.name, "sized_mouth", 12);
    test_real_mouth_case(&mouth_permutation, tick_index, name);
}

static void test_real_mouth_missing_case(int32_t size, int32_t tick_index,
                                         const char *name)
{
    struct sound_permutation *permutation = new_missing_mouth();
    permutation->mouth_data.size = size;
    test_real_mouth_case(permutation, tick_index, name);
}

static void test_real_mouth_capacity(void)
{
    int32_t index;
    for (index = 0; index < 40; index++)
    {
        struct sound_permutation *permutation = new_missing_mouth();
        permutation->mouth_data.size = 0;
        test_real_mouth_case(permutation, index,
                             "mouth missing capacity");
    }
}

static void test_real_mouth_dedup(void)
{
    struct sound_permutation *permutation = new_missing_mouth();
    struct test_case test_case;
    struct result_state expected_first;
    struct result_state expected_second;
    struct result_state actual_first;
    struct result_state actual_second;
    real value;

    memset(&test_case, 0, sizeof(test_case));
    permutation->mouth_data.size = 0;

    trace_reset();
    test_seed = 0;
    value = ref_sound_permutation_get_real_mouth_aperture(permutation, 5);
    capture_common(&expected_first, &test_case);
    expected_first.result_bits = float_bits(value);
    trace_reset();
    test_seed = 0;
    value = ref_sound_permutation_get_real_mouth_aperture(permutation, 6);
    capture_common(&expected_second, &test_case);
    expected_second.result_bits = float_bits(value);

    trace_reset();
    test_seed = 0;
    value = sound_permutation_get_real_mouth_aperture(permutation, 5);
    capture_common(&actual_first, &test_case);
    actual_first.result_bits = float_bits(value);
    trace_reset();
    test_seed = 0;
    value = sound_permutation_get_real_mouth_aperture(permutation, 6);
    capture_common(&actual_second, &test_case);
    actual_second.result_bits = float_bits(value);

    assert_same_state(&expected_first, &actual_first, "mouth dedup first");
    assert_same_state(&expected_second, &actual_second, "mouth dedup second");
    assert(expected_first.error_count == 1);
    assert(expected_second.error_count == 0);
}

static void test_next_case(struct test_case const *test_case,
                           short pitch_range_index, short permutation_index,
                           uint32_t seed, const char *name)
{
    struct result_state expected;
    struct result_state actual;
    short value;

    apply_case(test_case);
    trace_reset();
    test_seed = seed;
    value = ref_sound_definition_next_permutation(
        &fake_definition, pitch_range_index, permutation_index);
    capture_common(&expected, test_case);
    expected.result_i32 = value;

    apply_case(test_case);
    trace_reset();
    test_seed = seed;
    value = sound_definition_next_permutation(
        &fake_definition, pitch_range_index, permutation_index);
    capture_common(&actual, test_case);
    actual.result_i32 = value;
    assert_same_state(&expected, &actual, name);
}

static uint32_t case_rng = 0x9e3779b9u;
static uint32_t case_next_u32(void)
{
    case_rng = case_rng * UINT32_C(1664525) + UINT32_C(1013904223);
    return case_rng;
}

static int32_t case_range_i32(int32_t lower, int32_t upper)
{
    if (upper <= lower) return lower;
    return lower + (int32_t)(case_next_u32() %
        (uint32_t)(upper - lower + 1));
}

static float case_float_choice(void)
{
    static const float values[] = {
        0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, -1.0f,
    };
    return values[case_next_u32() %
        (uint32_t)(sizeof(values) / sizeof(values[0]))];
}

static float case_bend_lower(void)
{
    return case_float_choice();
}

static float case_bend_upper(float lower)
{
    float upper = case_float_choice();
    return upper < lower ? lower : upper;
}

static void test_distances_manual(void)
{
    test_distance_case(2.0f, 12.5f, 0, "distance explicit");
    test_distance_case(0.0f, 0.0f, 0, "distance class fallback zero");
    test_distance_case(0.0f, 0.0f, 1, "distance class fallback class one");
    test_distance_case(-2.5f, -3.5f, 2, "distance negative explicit");
    test_distance_case(0.0f, 0.0f, 3, "distance class fallback class three");
    test_distance_case(-0.0f, -0.0f, 1, "distance negative zero fallback");
}

static void test_pitch_manual(void)
{
    struct test_case test_case;

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 0;
    test_pitch_case(&test_case, 1.0f, -1, "pitch no ranges");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = -1;
    test_pitch_case(&test_case, 1.0f, -1, "pitch negative range count");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 2;
    test_case.ranges[0].bend_lower = 0.5f;
    test_case.ranges[0].bend_upper = 1.0f;
    test_case.ranges[0].permutation_count = 2;
    test_case.ranges[1].bend_lower = 1.5f;
    test_case.ranges[1].bend_upper = 2.0f;
    test_case.ranges[1].permutation_count = 2;
    test_pitch_case(&test_case, 0.75f, -1, "pitch inside first");
    test_pitch_case(&test_case, 1.75f, -1, "pitch inside second");
    test_pitch_case(&test_case, 0.75f, 1, "pitch old wrong range");
    test_pitch_case(&test_case, 1.75f, 1, "pitch old matching range");
    test_pitch_case(&test_case, 1.75f, 5, "pitch old out of range");
    test_pitch_case(&test_case, 1.75f, -2, "pitch old negative two");
    test_pitch_case(&test_case, 0.2f, -1, "pitch nearest first");
    test_pitch_case(&test_case, 2.5f, -1, "pitch nearest second");
    test_pitch_case(&test_case, 1.25f, -1, "pitch equidistant");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 16;
    for (int32_t index = 0; index < 16; index++)
    {
        test_case.ranges[index].bend_lower = 0.25f * (float)index;
        test_case.ranges[index].bend_upper =
            0.25f * (float)index + 0.1f;
        test_case.ranges[index].permutation_count = index % 3;
    }
    test_pitch_case(&test_case, 1.1f, -1, "pitch many ranges heap");
    test_pitch_case(&test_case, 3.4f, 9, "pitch many ranges old");
}

static void test_masks_manual(void)
{
    test_mask_case(-1, 0, 0xffffffffu, "mask negative count");
    test_mask_case(0, 0, 0xffffffffu, "mask zero count");
    test_mask_case(1, 14, 1, "mask one count");
    test_mask_case(2, 1, 3, "mask two count reset prev one");
    test_mask_case(2, 2, 3, "mask two count prev out of range");
    test_mask_case(3, 2, 5, "mask three partial");
    test_mask_case(3, 2, 7, "mask three all reset");
    test_mask_case(32, 31, 0x7fffffffu, "mask thirtytwo partial");
    test_mask_case(32, 31, 0xffffffffu, "mask thirtytwo all reset");
    test_mask_case(32, 32, 0xffffffffu, "mask thirtytwo prev beyond");
    test_mask_case(40, 39, 0xffffffffu, "mask forty all reset");
    test_mask_case(40, 0, 0xffffffffu, "mask forty all reset prev zero");
}

static void test_mouth_manual(void)
{
    test_mouth_pointer_case(8, 0, "mouth pointer start");
    test_mouth_pointer_case(8, 5, "mouth pointer middle");
    test_mouth_pointer_case(8, 7, "mouth pointer end");
    test_mouth_pointer_case(256, 255, "mouth pointer large");
    test_mouth_pointer_case(8192, 4096, "mouth pointer max size");

    test_real_mouth_sized(4, 1, "mouth real sized");
    test_real_mouth_sized(4, -5, "mouth real negative tick");
    test_real_mouth_sized(4, 99, "mouth real large tick");
    test_real_mouth_sized(4, 65536 + 2, "mouth real short wrap positive");
    test_real_mouth_sized(4, 32768, "mouth real short wrap negative");
    test_real_mouth_sized(4, 40000, "mouth real short wrap pin zero");
    test_real_mouth_sized(1, 0, "mouth real single byte");
    test_real_mouth_sized(256, 254, "mouth real byte pattern");
    test_real_mouth_sized(256, 255, "mouth real byte pattern last");
    test_real_mouth_sized(8192, 8191, "mouth real max size");
    test_real_mouth_sized(8192, 12345, "mouth real pin max");

    test_real_mouth_missing_case(0, 5, "mouth missing zero");
    test_real_mouth_missing_case(-1, 5, "mouth missing negative");
    test_real_mouth_missing_case(-100, -7, "mouth missing negative size tick");
    test_real_mouth_dedup();
    test_real_mouth_capacity();
}

static void test_next_manual(void)
{
    struct test_case test_case;
    int32_t seed;

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 3;
    test_case.ranges[0].actual_permutation_count = 3;
    test_case.ranges[0].previous_permutation_index = -1;
    test_case.ranges[0].forced_permutation_index = -1;
    for (int32_t index = 0; index < 3; index++)
    {
        test_case.ranges[0].skip_fraction[index] = 0.0f;
        test_case.ranges[0].next_permutation_index[index] =
            index == 2 ? -1 : index + 1;
    }
    test_case.ranges[0].bend_lower = 0.5f;
    test_case.ranges[0].bend_upper = 1.0f;

    test_next_case(&test_case, -1, -1, 1, "next invalid negative range");
    test_next_case(&test_case, 1, -1, 1, "next invalid high range");
    test_next_case(&test_case, 0, -1, 0, "next random seed zero");
    for (seed = 1; seed <= 20; seed++)
    {
        test_next_case(&test_case, 0, -1, (uint32_t)seed,
                       "next random seeds");
    }

    test_case.range_count = 0;
    test_next_case(&test_case, 0, -1, 1, "next zero ranges");
    test_case.range_count = -1;
    test_next_case(&test_case, 0, -1, 1, "next negative ranges");

    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 0;
    test_next_case(&test_case, 0, -1, 1, "next zero permutations");
    test_case.ranges[0].permutation_count = -1;
    test_next_case(&test_case, 0, -1, 1, "next negative permutations");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 3;
    test_case.ranges[0].actual_permutation_count = 3;
    test_case.ranges[0].previous_permutation_index = 1;
    test_case.ranges[0].played_permutation_mask = 0x55;
    for (int32_t index = 0; index < 3; index++)
    {
        test_case.ranges[0].skip_fraction[index] = 0.0f;
        test_case.ranges[0].next_permutation_index[index] = -1;
    }
    test_case.ranges[0].forced_permutation_index = 2;
    test_next_case(&test_case, 0, -1, 12345, "next forced valid");
    test_case.ranges[0].forced_permutation_index = -2;
    test_next_case(&test_case, 0, -1, 12345, "next forced negative two");
    test_case.ranges[0].forced_permutation_index = 3;
    test_next_case(&test_case, 0, -1, 12345, "next forced too high");
    test_case.ranges[0].forced_permutation_index = -1;
    test_case.ranges[0].actual_permutation_count = 0;
    test_next_case(&test_case, 0, -1, 12345, "next actual zero");
    test_case.ranges[0].actual_permutation_count = -3;
    test_next_case(&test_case, 0, -1, 12345, "next actual negative");
    test_case.ranges[0].actual_permutation_count = 4;
    test_next_case(&test_case, 0, -1, 12345, "next actual too high");
    test_case.ranges[0].actual_permutation_count = 3;
    test_case.ranges[0].forced_permutation_index = 5;
    test_case.ranges[0].actual_permutation_count = 0;
    test_next_case(&test_case, 0, -1, 12345,
                   "next forced and actual invalid");

    memset(&test_case, 0, sizeof(test_case));
    test_case.definition_flags = SOUND_DEFINITION_SPLIT_BY_LOADER_FLAG;
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 3;
    test_case.ranges[0].actual_permutation_count = 3;
    test_case.ranges[0].previous_permutation_index = -1;
    test_case.ranges[0].forced_permutation_index = -1;
    for (int32_t index = 0; index < 3; index++)
    {
        test_case.ranges[0].skip_fraction[index] = 0.0f;
        test_case.ranges[0].next_permutation_index[index] =
            index == 2 ? -1 : index + 1;
    }
    test_next_case(&test_case, 0, 0, 1, "next linked flag bit31 ignored");
    test_case.definition_flags = 2;
    test_next_case(&test_case, 0, 0, 1, "next linked first");
    test_next_case(&test_case, 0, 1, 1, "next linked second");
    test_next_case(&test_case, 0, 2, 1, "next linked end");
    test_next_case(&test_case, 0, -1, 1, "next linked invalid index");
    test_next_case(&test_case, 0, 3, 1, "next linked high index");
    test_next_case(&test_case, 0, -2, 1, "next linked negative two index");
    test_case.ranges[0].next_permutation_index[0] = 5;
    test_next_case(&test_case, 0, 0, 1, "next linked invalid next high");
    test_case.ranges[0].next_permutation_index[0] = -2;
    test_next_case(&test_case, 0, 0, 1, "next linked invalid next negative");
    test_case.ranges[0].next_permutation_index[0] = 3;
    test_next_case(&test_case, 0, 0, 1, "next linked invalid next count");
    test_case.ranges[0].next_permutation_index[0] = 1;
    test_case.definition_flags = 0;
    test_next_case(&test_case, 0, 0, 1, "next unlinked permutation index");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 33;
    test_case.ranges[0].actual_permutation_count = 33;
    test_case.ranges[0].previous_permutation_index = 32;
    test_case.ranges[0].forced_permutation_index = -1;
    for (int32_t index = 0; index < 33; index++)
    {
        test_case.ranges[0].skip_fraction[index] = 0.0f;
        test_case.ranges[0].next_permutation_index[index] = -1;
    }
    for (seed = 0; seed < 40; seed++)
    {
        test_next_case(&test_case, 0, -1, (uint32_t)seed,
                       "next thirtythree permutations");
    }
    test_case.ranges[0].played_permutation_mask = 0xffffffffu;
    test_next_case(&test_case, 0, -1, 7,
                   "next thirtythree full mask reset");

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 4;
    test_case.ranges[0].actual_permutation_count = 4;
    test_case.ranges[0].previous_permutation_index = 1;
    test_case.ranges[0].forced_permutation_index = -1;
    for (int32_t index = 0; index < 4; index++)
    {
        test_case.ranges[0].skip_fraction[index] = 2.0f;
        test_case.ranges[0].next_permutation_index[index] = -1;
    }
    for (seed = 0; seed < 8; seed++)
    {
        test_next_case(&test_case, 0, -1, (uint32_t)seed,
                       "next skip retry cap");
    }

    memset(&test_case, 0, sizeof(test_case));
    test_case.range_count = 1;
    test_case.ranges[0].permutation_count = 260;
    test_case.ranges[0].actual_permutation_count = 260;
    test_case.ranges[0].previous_permutation_index = 10;
    test_case.ranges[0].forced_permutation_index = -1;
    for (int32_t index = 0; index < 260; index++)
    {
        test_case.ranges[0].skip_fraction[index] =
            (index % 7 == 0) ? 1.5f : 0.0f;
        test_case.ranges[0].next_permutation_index[index] = -1;
    }
    test_next_case(&test_case, 0, -1, 42,
                   "next heap permutations over max");
    test_next_case(&test_case, 0, -1, 0xffffffffu,
                   "next heap permutations high seed");
}

static void test_masks_random(void)
{
    int32_t iteration;
    for (iteration = 0; iteration < 500; iteration++)
    {
        int16_t count = (int16_t)case_range_i32(-3, 50);
        int16_t previous = (int16_t)case_range_i32(-3, 50);
        uint32_t mask = case_next_u32();
        if ((iteration % 5) == 0)
            mask = (1u << (case_range_i32(0, 24))) - 1;
        if ((iteration % 7) == 0)
            mask = 0xffffffffu;
        test_mask_case(count, previous, mask, "mask random");
    }
}

static void test_pitch_random(void)
{
    int32_t iteration;
    for (iteration = 0; iteration < 600; iteration++)
    {
        struct test_case test_case;
        int32_t range_count = case_range_i32(-2, TEST_MAX_RANGES);
        int32_t range_index;
        float pitch = case_bend_lower();
        int16_t old_range_index;

        memset(&test_case, 0, sizeof(test_case));
        test_case.range_count = range_count;
        for (range_index = 0; range_index < range_count; range_index++)
        {
            float lower = case_bend_lower();
            test_case.ranges[range_index].bend_lower = lower;
            test_case.ranges[range_index].bend_upper =
                case_bend_upper(lower);
            test_case.ranges[range_index].permutation_count =
                case_range_i32(-2, 4);
        }
        if ((iteration % 13) == 0)
        {
            uint32_t nan_bits = 0x7fc00000u;
            memcpy(&pitch, &nan_bits, sizeof(pitch));
        }
        old_range_index = (int16_t)case_range_i32(-3, range_count + 2);
        test_pitch_case(&test_case, pitch, old_range_index,
                        "pitch random");
    }
}

static void test_next_random(void)
{
    int32_t iteration;
    for (iteration = 0; iteration < 600; iteration++)
    {
        struct test_case test_case;
        int32_t range_count = (iteration % 9 == 0) ?
            case_range_i32(0, 2) : 1;
        int32_t range_index;
        int32_t pitch_range_index;
        int16_t permutation_index;
        uint32_t seed = case_next_u32();

        memset(&test_case, 0, sizeof(test_case));
        test_case.range_count = range_count;
        test_case.definition_flags =
            (case_next_u32() & 1) ? 0u : 2u;
        if ((iteration % 11) == 0)
            test_case.definition_flags |= SOUND_DEFINITION_SPLIT_BY_LOADER_FLAG;
        for (range_index = 0; range_index < range_count; range_index++)
        {
            struct test_range_case *range_case =
                &test_case.ranges[range_index];
            float lower = case_bend_lower();
            int32_t permutation_count;
            int32_t permutation_index;
            int32_t limit;

            range_case->bend_lower = lower;
            range_case->bend_upper = case_bend_upper(lower);
            permutation_count = case_range_i32(-2, 40);
            if ((iteration % 17) == 0)
                permutation_count = case_range_i32(0, 260);
            range_case->permutation_count = permutation_count;
            range_case->actual_permutation_count =
                (int16_t)case_range_i32(-2, permutation_count + 2);
            range_case->previous_permutation_index =
                (int16_t)case_range_i32(-2, permutation_count + 2);
            range_case->forced_permutation_index =
                (int16_t)case_range_i32(-2, permutation_count + 2);
            range_case->played_permutation_mask = case_next_u32();
            if ((iteration % 5) == 0)
                range_case->played_permutation_mask = 0xffffffffu;
            if ((iteration % 7) == 0)
                range_case->played_permutation_mask = 0;
            limit = permutation_count;
            if (limit < 0) limit = 0;
            if (limit > TEST_MAX_PERMUTATIONS)
                limit = TEST_MAX_PERMUTATIONS;
            for (permutation_index = 0;
                 permutation_index < limit;
                 permutation_index++)
            {
                float skip = case_float_choice();
                if ((iteration % 3) == 0)
                    skip = 0.0f;
                if ((iteration % 19) == 0)
                    skip = 2.0f;
                range_case->skip_fraction[permutation_index] = skip;
                range_case->next_permutation_index[permutation_index] =
                    (int16_t)case_range_i32(-2, permutation_count + 2);
            }
        }
        pitch_range_index = case_range_i32(-2, range_count + 1);
        permutation_index =
            (int16_t)case_range_i32(-2, 42);
        test_next_case(&test_case, (short)pitch_range_index,
                       permutation_index, seed, "next random");
    }
}

int main(void)
{
    init_globals();
    test_distances_manual();
    test_pitch_manual();
    test_masks_manual();
    test_mouth_manual();
    test_next_manual();
    test_masks_random();
    test_pitch_random();
    test_next_random();
    puts("sound_definitions differential ok");
    return 0;
}
