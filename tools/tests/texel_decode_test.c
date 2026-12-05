#include "../../engine/render/texel_decode.h"

#include <assert.h>
#include <string.h>

static void rectangular_morton(void)
{
    const struct chupa_texel_layout layout = { CHUPA_TEXEL_L8, 4, 2, 1, CHUPA_TEXEL_MORTON, 0 };
    const uint8_t source[] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    const uint32_t expected[] = {
        0xff000000, 0xff010101, 0xff040404, 0xff050505,
        0xff020202, 0xff030303, 0xff060606, 0xff070707,
    };
    uint32_t output[8];

    assert(chupa_texel_decode(&layout, source, sizeof(source), NULL, 0, output, sizeof(output)));
    assert(memcmp(output, expected, sizeof(output)) == 0);
}

static void morton_volume_and_short_input(void)
{
    struct chupa_texel_layout layout = { CHUPA_TEXEL_L8, 4, 2, 2, CHUPA_TEXEL_MORTON, 0 };
    const uint8_t source[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    const uint32_t expected[] = {
        0xff000000, 0xff010101, 0xff080808, 0xff090909,
        0xff020202, 0xff030303, 0xff0a0a0a, 0xff0b0b0b,
        0xff040404, 0xff050505, 0xff0c0c0c, 0xff0d0d0d,
        0xff060606, 0xff070707, 0xff0e0e0e, 0xff0f0f0f,
    };
    uint32_t output[16] = { 0 };
    const uint32_t zeros[16] = { 0 };

    assert(!chupa_texel_decode(&layout, source, 15, NULL, 0, output, sizeof(output)));
    assert(!chupa_texel_decode(&layout, source, 16, NULL, 0, output, sizeof(output) - 1));
    assert(memcmp(output, zeros, sizeof(output)) == 0);
    assert(chupa_texel_decode(&layout, source, sizeof(source), NULL, 0, output, sizeof(output)));
    assert(memcmp(output, expected, sizeof(output)) == 0);

    layout.width = 1;
    layout.height = 3;
    assert(!chupa_texel_decode(&layout, source, 16, NULL, 0, output, sizeof(output)));
    layout.height = 1;
    layout.order = (enum chupa_texel_order)9;
    assert(!chupa_texel_decode(&layout, source, 16, NULL, 0, output, sizeof(output)));
    layout.order = CHUPA_TEXEL_LINEAR;
    layout.pitch_bytes = 1;
    layout.width = layout.height = layout.depth = UINT32_MAX;
    assert(!chupa_texel_decode(&layout, source, 16, NULL, 0, output, sizeof(output)));
    assert(memcmp(output, expected, sizeof(output)) == 0);
}

static void linear_pitch_and_truncated_slices(void)
{
    struct chupa_texel_layout layout = { CHUPA_TEXEL_R5G6B5, 3, 2, 2, CHUPA_TEXEL_LINEAR, 5 };
    const uint8_t source[] = {
        0, 0xf8, 0xe0, 7, 0x5a, /* Red, green, incomplete texel. */
        0x1f, 0, 0xff, 0xff, 0x5a, /* Blue, white, incomplete texel. */
        0, 0xf8, 0x5a, /* Second slice: one texel; its second row is absent. */
    };
    const uint32_t expected[] = {
        0xffff0000, 0xff00ff00, 0, 0xff0000ff, 0xffffffff, 0,
        0xffff0000, 0, 0, 0, 0, 0,
    };
    uint8_t output[sizeof(expected) + 2];
    memset(output, 0x5a, sizeof(output));

    assert(chupa_texel_decode(&layout, source, sizeof(source), NULL, 0, output + 1, sizeof(expected)));
    assert(memcmp(output + 1, expected, sizeof(expected)) == 0);
    assert(output[0] == 0x5a && output[sizeof(output) - 1] == 0x5a);
    assert(chupa_texel_decode(&layout, NULL, 0, NULL, 0, output + 1, sizeof(expected)));
    for (size_t i = 1; i <= sizeof(expected); i++) {
        assert(output[i] == 0);
    }
}

static void packed_yuv_pairs(void)
{
    struct chupa_texel_layout layout = { CHUPA_TEXEL_YUY2, 3, 1, 1, CHUPA_TEXEL_LINEAR, 6 };
    const uint8_t yuy2[] = { 16, 128, 235, 128, 82, 90 };
    const uint8_t uyvy[] = { 128, 16, 128, 235, 90, 82, 240, 82 };
    uint32_t output[3];

    assert(chupa_texel_decode(&layout, yuy2, sizeof(yuy2), NULL, 0, output, sizeof(output)));
    assert(output[0] == 0xff000000 && output[1] == 0xffffffff && output[2] == 0);
    /* The second pair exists in the source but not within the row pitch. */
    layout.format = CHUPA_TEXEL_UYVY;
    assert(chupa_texel_decode(&layout, uyvy, sizeof(uyvy), NULL, 0, output, sizeof(output)));
    assert(output[0] == 0xff000000 && output[1] == 0xffffffff && output[2] == 0);
    /* The third visible texel can use chroma from a full pair in the padding. */
    layout.pitch_bytes = 8;
    assert(chupa_texel_decode(&layout, uyvy, sizeof(uyvy), NULL, 0, output, sizeof(output)));
    assert(output[2] == 0xffff0100);
    assert(chupa_texel_decode(&layout, uyvy, 3, NULL, 0, output, sizeof(output)));
    assert(output[0] == 0 && output[1] == 0 && output[2] == 0);
    layout.width = 2;
    layout.order = CHUPA_TEXEL_MORTON;
    assert(!chupa_texel_decode(&layout, uyvy, sizeof(uyvy), NULL, 0, output, sizeof(output)));
}

static void palette_and_fallback(void)
{
    const struct chupa_texel_layout layout = { CHUPA_TEXEL_P8, 1, 1, 1, CHUPA_TEXEL_LINEAR, 1 };
    const uint8_t source[] = { 255 };
    const uint32_t palette[256] = { [255] = 0x12345678 };
    uint32_t output = 0;

    assert(!chupa_texel_decode(&layout, source, 1, palette, sizeof(palette) - 1, &output, 4));
    assert(output == 0);
    assert(chupa_texel_decode(&layout, source, 1, palette, sizeof(palette), &output, 4));
    assert(output == 0x12345678);
    assert(chupa_texel_decode(&layout, source, 1, NULL, 0, &output, 4));
    assert(output == 0xffffffff);
}

int main(void)
{
    rectangular_morton();
    morton_volume_and_short_input();
    linear_pitch_and_truncated_slices();
    packed_yuv_pairs();
    palette_and_fallback();
    return 0;
}
