#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cseries.h"
#include "../../../games/halo/sound/ima_adpcm.h"
#include "../../../games/halo_blood/sound/ima_adpcm_abi.h"

#undef assert
#define assert(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "assert failed: %s:%d: %s\n", \
            __FILE__, __LINE__, #expr); \
        abort(); \
    } \
} while (0)
#undef fprintf
#undef printf
#undef memset
#undef memcpy
#undef memcmp
#undef malloc
#undef free
#undef realloc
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

int32_t ref_compress_ima_adpcm_audio_data(
    short *input_samples, int32_t input_sample_count,
    byte *output_data, int32_t output_data_size);
int32_t ref_decompress_ima_adpcm_audio_data(
    struct bungie_ima_adpcm_header const *input_header,
    int32_t input_data_size, short *output_samples,
    int32_t output_sample_count, struct bungie_ima_adpcm_state *state);
void ref_byte_swap_bungie_ima_adpcm_header(
    struct bungie_ima_adpcm_header *header);

typedef char short_is_16bit_check[sizeof(short) == 2 ? 1 : -1];
typedef char header_size_check[
    sizeof(struct chupa_halo_ima_adpcm_header) == 8 ? 1 : -1];
typedef char header_reference_size_check[
    sizeof(struct chupa_halo_ima_adpcm_header) ==
    sizeof(struct bungie_ima_adpcm_header) ? 1 : -1];
typedef char header_align_check[
    _Alignof(struct chupa_halo_ima_adpcm_header) ==
    _Alignof(struct bungie_ima_adpcm_header) ? 1 : -1];
typedef char header_sample_count_check[
    offsetof(struct chupa_halo_ima_adpcm_header, sample_count) ==
    offsetof(struct bungie_ima_adpcm_header, sample_count) ? 1 : -1];
typedef char header_initial_sample_check[
    offsetof(struct chupa_halo_ima_adpcm_header, initial_sample) ==
    offsetof(struct bungie_ima_adpcm_header, initial_sample) ? 1 : -1];
typedef char header_unused_check[
    offsetof(struct chupa_halo_ima_adpcm_header, unused) ==
    offsetof(struct bungie_ima_adpcm_header, unused) ? 1 : -1];
typedef char state_size_check[
    sizeof(struct chupa_halo_ima_adpcm_state) == 12 ? 1 : -1];
typedef char state_reference_size_check[
    sizeof(struct chupa_halo_ima_adpcm_state) ==
    sizeof(struct bungie_ima_adpcm_state) ? 1 : -1];
typedef char state_align_check[
    _Alignof(struct chupa_halo_ima_adpcm_state) ==
    _Alignof(struct bungie_ima_adpcm_state) ? 1 : -1];
typedef char state_sample_count_check[
    offsetof(struct chupa_halo_ima_adpcm_state, sample_count) ==
    offsetof(struct bungie_ima_adpcm_state, sample_count) ? 1 : -1];
typedef char state_sample_index_check[
    offsetof(struct chupa_halo_ima_adpcm_state, sample_index) ==
    offsetof(struct bungie_ima_adpcm_state, sample_index) ? 1 : -1];
typedef char state_sample_check[
    offsetof(struct chupa_halo_ima_adpcm_state, sample) ==
    offsetof(struct bungie_ima_adpcm_state, sample) ? 1 : -1];
typedef char state_step_size_index_check[
    offsetof(struct chupa_halo_ima_adpcm_state, step_size_index) ==
    offsetof(struct bungie_ima_adpcm_state, step_size_index) ? 1 : -1];

enum
{
    MAX_SAMPLES = 2048,
    STORAGE_BYTES = 8192,
    HEADER_SIZE = 8,
};

union aligned_storage
{
    struct chupa_halo_ima_adpcm_header header;
    struct bungie_ima_adpcm_header ref_header;
    struct chupa_halo_ima_adpcm_state state;
    struct bungie_ima_adpcm_state ref_state;
    short samples[STORAGE_BYTES / sizeof(short)];
    unsigned char bytes[STORAGE_BYTES];
};

static void put_i16_le(unsigned char *bytes, size_t at, int16_t value)
{
    uint16_t raw = (uint16_t)value;
    bytes[at] = (unsigned char)(raw & 0xff);
    bytes[at + 1] = (unsigned char)(raw >> 8);
}

static void put_i32_le(unsigned char *bytes, size_t at, int32_t value)
{
    uint32_t raw = (uint32_t)value;
    bytes[at] = (unsigned char)(raw & 0xff);
    bytes[at + 1] = (unsigned char)((raw >> 8) & 0xff);
    bytes[at + 2] = (unsigned char)((raw >> 16) & 0xff);
    bytes[at + 3] = (unsigned char)((raw >> 24) & 0xff);
}

static void fill_samples(short *samples, int32_t count, int pattern)
{
    uint32_t state = 0x12345678u + (uint32_t)pattern * 0x9e3779b9u;
    for (int32_t i = 0; i < count; ++i)
    {
        uint32_t value;
        switch (pattern)
        {
        case 0:
            value = 0;
            break;
        case 1:
            value = 32767;
            break;
        case 2:
            value = 0x8000u;
            break;
        case 3:
            value = ((uint32_t)i * 997u) & 0xffffu;
            break;
        case 4:
            value = (i & 1) ? 0x7fffu : 0x8000u;
            break;
        case 5:
            state = state * 1664525u + 1013904223u;
            value = (state >> 16) & 0xffffu;
            break;
        case 6:
            value = (i % 23 == 0) ? 0x8000u :
                (i % 17 == 0) ? 0x7fffu : 0u;
            break;
        case 7:
            value = (((uint32_t)i * 1234u) % 65536u);
            break;
        default:
            state = state * 1103515245u + 12345u;
            value = (state >> 13) ^ ((uint32_t)i * 31u);
            break;
        }
        samples[i] = (short)(int16_t)(uint16_t)(value & 0xffffu);
    }
}

static void fail(const char *kind, const char *label, int32_t a,
                 int32_t b, int32_t c, int32_t d)
{
    fprintf(stderr, "%s mismatch: %s (%d, %d, %d, %d)\n",
        kind, label, a, b, c, d);
    abort();
}

static void compare_compress_case(const short *samples, int32_t count,
                                  bool present, int32_t output_size,
                                  const char *label)
{
    union aligned_storage ref_storage;
    union aligned_storage abi_storage;
    size_t capacity = (output_size > 0 ? (size_t)output_size : 0u) + 32u;

    assert(capacity <= STORAGE_BYTES);
    memset(ref_storage.bytes, 0xa5, capacity);
    memset(abi_storage.bytes, 0xa5, capacity);

    byte *ref_output = present ? ref_storage.bytes : NULL;
    byte *abi_output = present ? abi_storage.bytes : NULL;
    int32_t ref_result = ref_compress_ima_adpcm_audio_data(
        (short *)samples, count, ref_output, output_size);
    int32_t abi_result = compress_ima_adpcm_audio_data(
        (short *)samples, count, abi_output, output_size);

    if (ref_result != abi_result)
        fail("compress result", label, count, (int32_t)present,
            output_size, ref_result * 1000 + abi_result);
    if (memcmp(ref_storage.bytes, abi_storage.bytes, capacity) != 0)
        fail("compress bytes", label, count, (int32_t)present,
            output_size, 0);
}

static int32_t compare_decompress_call(
    const unsigned char *input, int32_t input_size, bool present,
    int32_t output_count, size_t output_capacity, bool has_state,
    struct bungie_ima_adpcm_state *ref_state,
    struct chupa_halo_ima_adpcm_state *abi_state,
    short *ref_output, short *abi_output, const char *label)
{
    for (size_t i = 0; i < output_capacity; ++i)
    {
        ref_output[i] = (short)0x5a5a;
        abi_output[i] = (short)0x5a5a;
    }
    int32_t ref_result = ref_decompress_ima_adpcm_audio_data(
        (struct bungie_ima_adpcm_header const *)input,
        input_size,
        present ? ref_output : NULL,
        output_count,
        has_state ? ref_state : NULL);
    int32_t abi_result = decompress_ima_adpcm_audio_data(
        (struct bungie_ima_adpcm_header const *)input,
        input_size,
        present ? abi_output : NULL,
        output_count,
        has_state ? (struct bungie_ima_adpcm_state *)abi_state : NULL);

    if (ref_result != abi_result)
        fail("decompress result", label, input_size, output_count,
            (int32_t)present * 1000 + ref_result, abi_result);
    if (memcmp(ref_output, abi_output,
            output_capacity * sizeof(short)) != 0)
        fail("decompress samples", label, input_size, output_count,
            (int32_t)present, 0);
    if (memcmp(ref_state, abi_state, sizeof(*ref_state)) != 0)
        fail("decompress state", label, input_size, output_count,
            (int32_t)has_state, 0);
    return ref_result;
}

static void init_state_pair(struct bungie_ima_adpcm_state *ref_state,
                            struct chupa_halo_ima_adpcm_state *abi_state,
                            bool zero)
{
    if (zero)
    {
        memset(ref_state, 0, sizeof(*ref_state));
        memset(abi_state, 0, sizeof(*abi_state));
    }
    else
    {
        int32_t sample_count = ref_state->sample_count;
        int32_t sample_index = ref_state->sample_index;
        int16_t sample = ref_state->sample;
        int16_t step_size_index = ref_state->step_size_index;
        memset(abi_state, 0, sizeof(*abi_state));
        abi_state->sample_count = sample_count;
        abi_state->sample_index = sample_index;
        abi_state->sample = sample;
        abi_state->step_size_index = step_size_index;
    }
}

static void set_state_pair(struct bungie_ima_adpcm_state *ref_state,
                           struct chupa_halo_ima_adpcm_state *abi_state,
                           int32_t sample_count, int32_t sample_index,
                           int16_t sample, int16_t step_size_index)
{
    ref_state->sample_count = sample_count;
    ref_state->sample_index = sample_index;
    ref_state->sample = sample;
    ref_state->step_size_index = step_size_index;
    abi_state->sample_count = sample_count;
    abi_state->sample_index = sample_index;
    abi_state->sample = sample;
    abi_state->step_size_index = step_size_index;
}

static void run_decompress_bounds(const unsigned char *encoded,
                                  int32_t encoded_size, int32_t sample_count,
                                  const char *label)
{
    union aligned_storage ref_storage;
    union aligned_storage abi_storage;
    short *ref_output = ref_storage.samples;
    short *abi_output = abi_storage.samples;
    struct bungie_ima_adpcm_state ref_state;
    struct chupa_halo_ima_adpcm_state abi_state;
    size_t capacity = (size_t)sample_count + 8u;

    assert(capacity <= STORAGE_BYTES / sizeof(short));

    memset(&ref_state, 0xa5, sizeof(ref_state));
    memset(&abi_state, 0xa5, sizeof(abi_state));
    compare_decompress_call(encoded, encoded_size, false, 0, capacity,
        false, &ref_state, &abi_state, ref_output, abi_output, label);

    set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
    init_state_pair(&ref_state, &abi_state, true);
    compare_decompress_call(encoded, encoded_size, false, sample_count + 2,
        capacity, true, &ref_state, &abi_state, ref_output, abi_output,
        label);

    int32_t valid_index = sample_count > 0 ? 1 : 0;
    set_state_pair(&ref_state, &abi_state, sample_count, valid_index, 123, 4);
    compare_decompress_call(encoded, encoded_size, false, sample_count + 2,
        capacity, true, &ref_state, &abi_state, ref_output, abi_output,
        label);

    memset(&ref_state, 0xa5, sizeof(ref_state));
    memset(&abi_state, 0xa5, sizeof(abi_state));
    int32_t result = compare_decompress_call(encoded, encoded_size, true,
        sample_count + 2, capacity, false, &ref_state, &abi_state,
        ref_output, abi_output, label);
    assert(result == 0);

    int32_t capacity_sizes[3] = { sample_count + 4, 0, -3 };
    for (int size_index = 0; size_index < 3; ++size_index)
    {
        init_state_pair(&ref_state, &abi_state, true);
        set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
        compare_decompress_call(encoded, encoded_size, true,
            capacity_sizes[size_index], capacity, true,
            &ref_state, &abi_state, ref_output, abi_output, label);
    }

    set_state_pair(&ref_state, &abi_state, 0, -5, -7, 100);
    compare_decompress_call(encoded, encoded_size, true, sample_count + 4,
        capacity, true, &ref_state, &abi_state, ref_output, abi_output,
        label);

    struct
    {
        int32_t count;
        int32_t index;
        int16_t sample;
        int16_t step;
    } invalid_states[6] = {
        { sample_count + 1, 0, 0, 0 },
        { sample_count, -1, 0, 0 },
        { sample_count, sample_count + 1, 0, 0 },
        { sample_count, 0, 0, -1 },
        { sample_count, 0, 0, 89 },
        { -1, 0, 0, 0 },
    };
    for (int state_index = 0; state_index < 6; ++state_index)
    {
        set_state_pair(&ref_state, &abi_state,
            invalid_states[state_index].count,
            invalid_states[state_index].index,
            invalid_states[state_index].sample,
            invalid_states[state_index].step);
        int32_t invalid_result = compare_decompress_call(encoded,
            encoded_size, true, sample_count + 4, capacity, true,
            &ref_state, &abi_state, ref_output, abi_output, label);
        assert(invalid_result == sample_count);
    }

    int32_t input_sizes[8] = {
        -1, 0, 1, HEADER_SIZE - 1, HEADER_SIZE,
        HEADER_SIZE + 1, HEADER_SIZE + 2, encoded_size,
    };
    for (int input_index = 0; input_index < 8; ++input_index)
    {
        set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
        init_state_pair(&ref_state, &abi_state, true);
        compare_decompress_call(encoded, input_sizes[input_index], true,
            sample_count + 2, capacity, true, &ref_state, &abi_state,
            ref_output, abi_output, label);
    }
}

static void run_decompress_resume(const unsigned char *encoded,
                                  int32_t encoded_size, int32_t sample_count,
                                  const char *label)
{
    union aligned_storage ref_storage;
    union aligned_storage abi_storage;
    short *ref_output = ref_storage.samples;
    short *abi_output = abi_storage.samples;
    struct bungie_ima_adpcm_state ref_state;
    struct chupa_halo_ima_adpcm_state abi_state;
    short accumulated_ref[MAX_SAMPLES];
    short accumulated_abi[MAX_SAMPLES];
    int32_t steps[5] = { 1, 2, 3, 5, 7 };
    int32_t offset = 0;
    int32_t step_index = 0;

    init_state_pair(&ref_state, &abi_state, true);
    set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
    while (offset < sample_count)
    {
        int32_t chunk = steps[step_index % 5];
        if (chunk > sample_count - offset) chunk = sample_count - offset;
        int32_t before = ref_state.sample_index;
        compare_decompress_call(encoded, encoded_size, true, chunk,
            (size_t)chunk + 4u, true, &ref_state, &abi_state,
            ref_output, abi_output, label);
        int32_t after = ref_state.sample_index;
        assert(after >= before);
        assert(after - before <= chunk);
        for (int32_t i = before; i < after; ++i)
        {
            accumulated_ref[i] = ref_output[i - before];
            accumulated_abi[i] = abi_output[i - before];
        }
        offset = after;
        step_index++;
    }
    assert(ref_state.sample_index == sample_count);
    assert(abi_state.sample_index == sample_count);
    assert(memcmp(accumulated_ref, accumulated_abi,
        (size_t)sample_count * sizeof(short)) == 0);
}

static void run_decode_cases(const unsigned char *encoded,
                             int32_t encoded_size, int32_t sample_count,
                             const char *label)
{
    run_decompress_bounds(encoded, encoded_size, sample_count, label);
    run_decompress_resume(encoded, encoded_size, sample_count, label);
}

static void compare_byte_swap_case(int32_t sample_count,
                                   int16_t initial_sample,
                                   int16_t unused, const char *label)
{
    struct bungie_ima_adpcm_header ref_header;
    struct bungie_ima_adpcm_header abi_header;
    ref_header.sample_count = sample_count;
    ref_header.initial_sample = initial_sample;
    ref_header.unused = unused;
    abi_header = ref_header;

    ref_byte_swap_bungie_ima_adpcm_header(&ref_header);
    byte_swap_bungie_ima_adpcm_header(&abi_header);
    if (memcmp(&ref_header, &abi_header, sizeof(ref_header)) != 0)
        fail("byte swap", label, sample_count, initial_sample, unused, 0);

    struct bungie_ima_adpcm_header original;
    original.sample_count = sample_count;
    original.initial_sample = initial_sample;
    original.unused = unused;
    ref_byte_swap_bungie_ima_adpcm_header(&abi_header);
    if (memcmp(&original, &abi_header, sizeof(original)) != 0)
        fail("byte swap round trip", label, sample_count,
            initial_sample, unused, 0);
}

static void test_byte_swap(void)
{
    compare_byte_swap_case(0, 0, 0, "zero");
    compare_byte_swap_case(0x01020304, 0x0506, 0x0708, "pattern");
    compare_byte_swap_case(-2, -3, -4, "negative");
    compare_byte_swap_case(INT32_MIN, INT16_MIN, INT16_MAX, "extreme");
    compare_byte_swap_case(17432576, 0x7f7e, 0x0001, "sample pressure");
    compare_byte_swap_case(-1, -1, -1, "all ones");

    ref_byte_swap_bungie_ima_adpcm_header(NULL);
    byte_swap_bungie_ima_adpcm_header(NULL);
    chupa_blood_halo_ima_adpcm_byte_swap_header(NULL, 0);

    struct chupa_halo_ima_adpcm_header abi_header;
    abi_header.sample_count = 0x11223344;
    abi_header.initial_sample = 0x5566;
    abi_header.unused = 0x7788;
    chupa_blood_halo_ima_adpcm_byte_swap_header(&abi_header, 1);
    assert(abi_header.sample_count == 0x44332211);
    assert(abi_header.initial_sample == 0x6655);
    assert(abi_header.unused == (int16_t)0x8877);
}

static void test_compress_edges(void)
{
    short samples[5] = { 1000, -1000, 2000, -2000, 3000 };
    compare_compress_case(samples, -1, false, 0, "negative count query");
    compare_compress_case(samples, -1, true, 32, "negative count output");
    compare_compress_case(samples, -100, false, 0, "negative count query2");
    compare_compress_case(samples, -100, true, -5, "negative count output2");
    compare_compress_case(NULL, 5, false, 0, "null input query");
    compare_compress_case(NULL, 5, true, HEADER_SIZE, "null input header size");
    compare_compress_case(NULL, 5, true, HEADER_SIZE - 1, "null input short");
    compare_compress_case(NULL, 0, true, HEADER_SIZE, "null empty samples");
    compare_compress_case(NULL, 0, false, HEADER_SIZE, "null empty query");
    compare_compress_case(NULL, -4, true, HEADER_SIZE, "null negative count");
}

static void test_manual_headers(void)
{
    union aligned_storage storage;
    union aligned_storage ref_storage;
    union aligned_storage abi_storage;
    short *ref_output = ref_storage.samples;
    short *abi_output = abi_storage.samples;
    struct bungie_ima_adpcm_state ref_state;
    struct chupa_halo_ima_adpcm_state abi_state;
    int32_t input_sizes[7] = { -5, 0, 1, 7, 8, 9, 16 };

    set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
    init_state_pair(&ref_state, &abi_state, true);
    compare_decompress_call(NULL, HEADER_SIZE, true, 4, 8, true,
        &ref_state, &abi_state, ref_output, abi_output, "null header");
    set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
    init_state_pair(&ref_state, &abi_state, true);
    compare_decompress_call(NULL, HEADER_SIZE, false, 4, 8, true,
        &ref_state, &abi_state, ref_output, abi_output, "null query");

    memset(storage.bytes, 0xa5, sizeof(storage.bytes));
    put_i32_le(storage.bytes, 0, -1);
    put_i16_le(storage.bytes, 4, 1234);
    put_i16_le(storage.bytes, 6, 5678);
    for (int input_index = 0; input_index < 7; ++input_index)
    {
        for (int present = 0; present <= 1; ++present)
        {
            set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
            init_state_pair(&ref_state, &abi_state, true);
            compare_decompress_call(storage.bytes, input_sizes[input_index],
                present != 0, 4, 8, true, &ref_state, &abi_state,
                ref_output, abi_output, "negative header");
        }
    }

    int32_t query_counts[5] = {
        0, 1, 1073741823, 1073741824, INT32_MAX,
    };
    for (int query_index = 0; query_index < 5; ++query_index)
    {
        memset(storage.bytes, 0, sizeof(storage.bytes));
        put_i32_le(storage.bytes, 0, query_counts[query_index]);
        put_i16_le(storage.bytes, 4, 0x1234);
        for (int present = 0; present <= 1; ++present)
        {
            set_state_pair(&ref_state, &abi_state, 0, 0, 0, 0);
            init_state_pair(&ref_state, &abi_state, true);
            compare_decompress_call(storage.bytes, HEADER_SIZE,
                present != 0, 3, 8, true, &ref_state, &abi_state,
                ref_output, abi_output, "query boundary");
        }
    }
}

static void test_pattern_cases(void)
{
    static const int32_t counts[] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 31, 32, 33,
        63, 64, 65, 127, 128, 129, 255, 256, 257, 511, 512, 513,
        1023, 1024,
    };
    short samples[MAX_SAMPLES];

    for (int pattern = 0; pattern < 9; ++pattern)
    {
        for (size_t count_index = 0;
             count_index < sizeof(counts) / sizeof(counts[0]);
             ++count_index)
        {
            int32_t count = counts[count_index];
            fill_samples(samples, count, pattern);
            int32_t full_size = HEADER_SIZE +
                (count >> 1) + (count & 1);

            compare_compress_case(samples, count, false, 0, "query");
            compare_compress_case(samples, count, false, -7, "query neg size");

            int32_t sizes[11] = {
                -5, 0, 1, 7, HEADER_SIZE, HEADER_SIZE + 1,
                HEADER_SIZE + 2, full_size - 1, full_size,
                full_size + 5, full_size + 16,
            };
            for (int size_index = 0; size_index < 11; ++size_index)
            {
                compare_compress_case(samples, count, true,
                    sizes[size_index], "compress size");
            }

            union aligned_storage encoded;
            memset(encoded.bytes, 0xa5, sizeof(encoded.bytes));
            assert(ref_compress_ima_adpcm_audio_data(samples, count,
                encoded.bytes, full_size) == 0);
            run_decode_cases(encoded.bytes, full_size, count,
                "pattern decode");
        }
    }
}

int main(void)
{
    test_byte_swap();
    test_compress_edges();
    test_manual_headers();
    test_pattern_cases();
    puts("ima_adpcm differential ok");
    return 0;
}
