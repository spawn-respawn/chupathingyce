#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#include "cseries.h"
#include "../../../games/halo_blood/sound/sound_import/sound_import_abi.h"
#include "../../../games/halo/sound/sound_import/sound_import.h"
#include "tag_files/files.h"

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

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

typedef char file_reference_size_check[
    sizeof(struct file_reference) > 0 ? 1 : -1];
typedef char info_size_check[
    sizeof(struct chupa_halo_sound_file_info) ==
    sizeof(struct sound_file_info) ? 1 : -1];
typedef char info_align_check[
    _Alignof(struct chupa_halo_sound_file_info) ==
    _Alignof(struct sound_file_info) ? 1 : -1];
typedef char info_rate_check[
    offsetof(struct chupa_halo_sound_file_info, samples_per_second) ==
    offsetof(struct sound_file_info, samples_per_second) ? 1 : -1];
typedef char info_channels_check[
    offsetof(struct chupa_halo_sound_file_info, channel_count) ==
    offsetof(struct sound_file_info, channel_count) ? 1 : -1];
typedef char info_align_field_check[
    offsetof(struct chupa_halo_sound_file_info, block_alignment) ==
    offsetof(struct sound_file_info, block_alignment) ? 1 : -1];
typedef char info_bits_check[
    offsetof(struct chupa_halo_sound_file_info, significant_bits_per_sample) ==
    offsetof(struct sound_file_info, significant_bits_per_sample) ? 1 : -1];

static const unsigned char *test_file_data;
static uint32_t test_file_size;
static struct file_reference test_file;

boolean file_open(struct file_reference *file, uint32_t flags)
{
    (void)flags;
    return file != NULL && test_file_data != NULL;
}

boolean file_close(struct file_reference *file)
{
    return file != NULL;
}

boolean file_read_from_position(struct file_reference const *file,
                                uint32_t position, uint32_t count,
                                void *buffer)
{
    (void)file;
    if (position > test_file_size || count > test_file_size - position)
        return false;
    if (count != 0 && buffer == NULL)
        return false;
    memcpy(buffer, test_file_data + position, count);
    return true;
}

boolean sound_file_aiff_info_get(struct file_reference const *file,
                                struct sound_file_info *info);
boolean sound_file_aiff_raw_data_get(struct file_reference const *file,
                                     int32_t *size, void *data);
void sound_file_aiff_format(struct sound_file_info const *info,
                            int32_t *size, void *data);
boolean sound_file_wave_info_get(struct file_reference const *file,
                                struct sound_file_info *info);
boolean sound_file_wave_raw_data_get(struct file_reference const *file,
                                     int32_t *size, void *data);
void sound_file_wave_format(struct sound_file_info const *info,
                            int32_t *size, void *data);

static void put_be16(unsigned char *p, uint16_t value)
{
    p[0] = (unsigned char)(value >> 8);
    p[1] = (unsigned char)value;
}

static void put_be32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)(value >> 24);
    p[1] = (unsigned char)(value >> 16);
    p[2] = (unsigned char)(value >> 8);
    p[3] = (unsigned char)value;
}

static void assert_same_info(const struct sound_file_info *c,
                             const struct chupa_halo_sound_file_info *a)
{
    assert(c->samples_per_second == a->samples_per_second);
    assert(c->channel_count == a->channel_count);
    assert(c->block_alignment == a->block_alignment);
    assert(c->significant_bits_per_sample == a->significant_bits_per_sample);
}

static void compare_case(const unsigned char *data, uint32_t size,
                         const char *label)
{
    (void)label;
    test_file_data = data;
    test_file_size = size;
    memset(&test_file, 0, sizeof test_file);
    struct sound_file_info c_info = {0};
    struct chupa_halo_sound_file_info a_info = {0};
    bool c_ok = sound_file_info_get(&c_info, &test_file);
    bool a_ok = chupa_blood_halo_sound_file_info_get(data, size, &a_info, 1);
    assert(c_ok == a_ok);
    if (c_ok) assert_same_info(&c_info, &a_info);

    unsigned char c_out[128];
    unsigned char a_out[128];
    memset(c_out, 0x5A, sizeof c_out);
    memset(a_out, 0x5A, sizeof a_out);
    int32_t c_size = 0x12345678;
    int32_t a_size = 0x12345678;
    c_info = (struct sound_file_info){0};
    a_info = (struct chupa_halo_sound_file_info){0};
    bool c_info_ok = sound_file_info_get(&c_info, &test_file);
    bool a_info_ok = chupa_blood_halo_sound_file_info_get(data, size,
        &a_info, 1);
    assert(c_info_ok == a_info_ok);
    if (c_info_ok) assert_same_info(&c_info, &a_info);

    test_file_data = data;
    test_file_size = size;
    bool c_raw_ok = sound_raw_sample_data_get(&test_file, &c_info, &c_size,
        c_out);
    bool a_raw_ok = chupa_blood_halo_sound_raw_sample_data_get(data, size,
        &a_info, 1, &a_size, 1, a_out, sizeof a_out);
    assert(c_raw_ok == a_raw_ok);
    if (c_raw_ok) {
        assert(c_size == a_size);
        assert(memcmp(c_out, a_out, (size_t)c_size) == 0);
    } else {
        assert(c_size == a_size);
    }
}

static void test_wave_cases(void)
{
    unsigned char pcm16[50];
    memset(pcm16, 0, sizeof pcm16);
    memcpy(pcm16 + 0, "RIFF", 4);
    put_be32(pcm16 + 4, 0);
    memcpy(pcm16 + 8, "WAVE", 4);
    memcpy(pcm16 + 12, "fmt ", 4);
    put_be32(pcm16 + 16, 18);
    put_be16(pcm16 + 20, 1);
    put_be16(pcm16 + 22, 2);
    put_be32(pcm16 + 24, 22050);
    put_be32(pcm16 + 28, 88200);
    put_be16(pcm16 + 32, 4);
    put_be16(pcm16 + 34, 16);
    put_be16(pcm16 + 36, 0);
    memcpy(pcm16 + 38, "data", 4);
    put_be32(pcm16 + 42, 4);
    pcm16[46] = 0;
    pcm16[47] = 255;
    pcm16[48] = 128;
    pcm16[49] = 1;
    compare_case(pcm16, sizeof pcm16, "wave16");

    unsigned char pcm8[48];
    memset(pcm8, 0, sizeof pcm8);
    memcpy(pcm8 + 0, "RIFF", 4);
    memcpy(pcm8 + 8, "WAVE", 4);
    memcpy(pcm8 + 12, "fmt ", 4);
    put_be32(pcm8 + 16, 18);
    put_be16(pcm8 + 20, 1);
    put_be16(pcm8 + 22, 1);
    put_be32(pcm8 + 24, 11025);
    put_be32(pcm8 + 28, 0);
    put_be16(pcm8 + 32, 1);
    put_be16(pcm8 + 34, 8);
    put_be16(pcm8 + 36, 0);
    memcpy(pcm8 + 38, "data", 4);
    put_be32(pcm8 + 42, 2);
    pcm8[46] = 0;
    pcm8[47] = 255;
    compare_case(pcm8, sizeof pcm8, "wave8");

    unsigned char extra[60];
    memset(extra, 0, sizeof extra);
    memcpy(extra + 0, "RIFF", 4);
    memcpy(extra + 8, "WAVE", 4);
    memcpy(extra + 12, "LIST", 4);
    put_be32(extra + 16, 2);
    extra[20] = 0xAA;
    extra[21] = 0xBB;
    memcpy(extra + 22, "data", 4);
    put_be32(extra + 26, 4);
    extra[30] = 1;
    extra[31] = 2;
    extra[32] = 3;
    extra[33] = 4;
    compare_case(extra, 34, "wave-extra");
}

static void test_aiff_cases(void)
{
    unsigned char aiff[62];
    memset(aiff, 0, sizeof aiff);
    memcpy(aiff + 0, "FORM", 4);
    put_be32(aiff + 4, 0);
    memcpy(aiff + 8, "AIFF", 4);
    memcpy(aiff + 12, "COMM", 4);
    put_be32(aiff + 16, 22);
    put_be16(aiff + 20, 2);
    aiff[22] = 0; aiff[23] = 0; aiff[24] = 0; aiff[25] = 4;
    put_be16(aiff + 26, 16);
    {
        const unsigned char rate[10] =
            { 0x40, 0x0d, 0xac, 0x44, 0, 0, 0, 0, 0, 0 };
        memcpy(aiff + 28, rate, 10);
    }
    memcpy(aiff + 38, "NONE", 4);
    memcpy(aiff + 42, "SSND", 4);
    put_be32(aiff + 46, 12);
    memset(aiff + 50, 0, 8);
    aiff[58] = 1;
    aiff[59] = 2;
    aiff[60] = 3;
    aiff[61] = 4;
    compare_case(aiff, sizeof aiff, "aiff");

    unsigned char bad_rate[62];
    memcpy(bad_rate, aiff, sizeof bad_rate);
    bad_rate[28] = 0x41;
    compare_case(bad_rate, sizeof bad_rate, "aiff-bad-rate");

    unsigned char aifc[62];
    memcpy(aifc, aiff, sizeof aifc);
    memcpy(aifc + 8, "AIFC", 4);
    put_be32(aifc + 16, 18);
    compare_case(aifc, sizeof aifc, "aifc-comm18");

    unsigned char unknown[32];
    memset(unknown, 0x33, sizeof unknown);
    compare_case(unknown, sizeof unknown, "unknown");
}

int main(void)
{
    test_wave_cases();
    test_aiff_cases();
    return 0;
}
