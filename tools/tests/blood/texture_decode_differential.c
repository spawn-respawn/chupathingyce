#include "../../../source/render/bc_decode.h"
#include "../../../source/render/texel_decode.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

bool reference_bc_decode(enum chupa_bc_format, uint32_t, uint32_t, uint32_t,
    const void *, size_t, void *, size_t);
bool reference_texel_decode(const struct chupa_texel_layout *,
    const void *, size_t, const void *, size_t, void *, size_t);

static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static void fill_random(unsigned char *bytes, size_t count, uint32_t *state)
{
    for (size_t i = 0; i < count; ++i)
        bytes[i] = (unsigned char)(next_random(state) >> 24);
}

static void compare_bc(enum chupa_bc_format format, uint32_t width, uint32_t height,
    uint32_t depth, const void *source, size_t source_bytes,
    const void *other_source, size_t other_source_bytes,
    void *destination, size_t destination_bytes, uint32_t *state)
{
    unsigned char a[37000], b[37000];
    size_t cap = destination_bytes + 8;
    if (cap > sizeof(a)) cap = sizeof(a);
    fill_random(a, cap, state);
    memcpy(b, a, cap);
    bool expected = reference_bc_decode(format, width, height, depth, source, source_bytes,
        a + 1, destination_bytes);
    bool actual = chupa_bc_decode(format, width, height, depth, other_source, other_source_bytes,
        b + 1, destination_bytes);
    assert(expected == actual);
    assert(memcmp(a, b, cap) == 0);
    (void)destination;
}

static void test_bc(void)
{
    static const enum chupa_bc_format formats[] = {
        CHUPA_BC1, CHUPA_BC2, CHUPA_BC3, CHUPA_BC7,
        (enum chupa_bc_format)0, (enum chupa_bc_format)4,
        (enum chupa_bc_format)-1, (enum chupa_bc_format)255,
    };
    unsigned char source[4096], destination[37000];
    uint32_t state = 17;
    fill_random(source, sizeof(source), &state);
    memset(destination, 0x5a, sizeof(destination));
    assert(!reference_bc_decode(CHUPA_BC1, 5, 3, 2, source, 31, destination, 120));
    assert(!chupa_bc_decode(CHUPA_BC1, 5, 3, 2, source, 31, destination, 120));
    assert(!reference_bc_decode(CHUPA_BC1, 5, 3, 2, source, 32, destination, 119));
    assert(!chupa_bc_decode(CHUPA_BC1, 5, 3, 2, source, 32, destination, 119));
    assert(!chupa_bc_decode(CHUPA_BC1, UINT32_MAX, UINT32_MAX, 2, source, sizeof(source),
        destination, sizeof(destination)));
    assert(!chupa_bc_decode(CHUPA_BC1, 0, 3, 2, source, sizeof(source), destination, sizeof(destination)));
    assert(!chupa_bc_decode(CHUPA_BC1, 5, 3, 0, source, sizeof(source), destination, sizeof(destination)));
    for (unsigned i = 0; i < 800; ++i) {
        enum chupa_bc_format format = formats[next_random(&state) % 8];
        uint32_t width = next_random(&state) % 18;
        uint32_t height = next_random(&state) % 14;
        uint32_t depth = next_random(&state) % 3;
        size_t block = format == CHUPA_BC1 ? 8 : 16;
        uint32_t bx = width ? (width - 1) / 4 + 1 : 0;
        uint32_t by = height ? (height - 1) / 4 + 1 : 0;
        size_t required = (size_t)bx * by * depth * block;
        if (required > sizeof(source) / 2) required = sizeof(source) / 2;
        size_t source_bytes = required;
        if (next_random(&state) % 5 == 0 && source_bytes) source_bytes--;
        if (next_random(&state) % 7 == 0 && source_bytes + 3 < sizeof(source)) source_bytes += 3;
        size_t destination_bytes = (size_t)width * height * depth * 4;
        if (destination_bytes > sizeof(destination) / 2) destination_bytes = sizeof(destination) / 2;
        if (next_random(&state) % 5 == 0 && destination_bytes) destination_bytes--;
        if (next_random(&state) % 7 == 0 && destination_bytes + 3 < sizeof(destination)) destination_bytes += 3;
        compare_bc(format, width, height, depth, source, source_bytes,
            source, source_bytes, destination, destination_bytes, &state);
    }
    /* Every block format with authored nonuniform payloads. */
    for (size_t f = 0; f < 4; ++f)
        for (unsigned d = 0; d < 3; ++d)
            compare_bc(formats[f], 9, 7, d + 1, source, sizeof(source),
                source, sizeof(source), destination, sizeof(destination), &state);
}

static void compare_texel(struct chupa_texel_layout layout,
    const void *source, size_t source_bytes,
    const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes, uint32_t *state)
{
    unsigned char a[37000], b[37000];
    size_t cap = destination_bytes + 8;
    if (cap > sizeof(a)) cap = sizeof(a);
    fill_random(a, cap, state);
    memcpy(b, a, cap);
    bool expected = reference_texel_decode(&layout, source, source_bytes,
        palette, palette_bytes, a + 1, destination_bytes);
    bool actual = chupa_texel_decode(&layout, source, source_bytes,
        palette, palette_bytes, b + 1, destination_bytes);
    assert(expected == actual);
    assert(memcmp(a, b, cap) == 0);
    (void)destination;
}

static void test_texel(void)
{
    unsigned char source[8192], destination[37000], palette[1024];
    uint32_t state = 99;
    fill_random(source, sizeof(source), &state);
    fill_random(palette, sizeof(palette), &state);
    struct chupa_texel_layout layout = {
        CHUPA_TEXEL_L8, 4, 2, 1, CHUPA_TEXEL_MORTON, 0
    };
    compare_texel(layout, source, 8, NULL, 0, destination, 32, &state);
    layout.depth = 2;
    compare_texel(layout, source, 16, NULL, 0, destination, 64, &state);
    layout.depth = 1;
    layout.order = CHUPA_TEXEL_LINEAR;
    layout.pitch_bytes = 3;
    compare_texel(layout, source, 5, NULL, 0, destination, 32, &state);
    layout.pitch_bytes = 0;
    compare_texel(layout, source, 8, NULL, 0, destination, 32, &state);
    layout.order = CHUPA_TEXEL_MORTON;
    layout.width = 3;
    compare_texel(layout, source, 6, NULL, 0, destination, 24, &state);
    layout.width = 1;
    layout.height = 1;
    layout.depth = 1;
    layout.order = CHUPA_TEXEL_LINEAR;
    layout.pitch_bytes = 1;
    layout.format = CHUPA_TEXEL_P8;
    compare_texel(layout, source, 1, palette, sizeof(palette) - 1, destination, 4, &state);
    compare_texel(layout, source, 1, palette, sizeof(palette), destination, 4, &state);
    compare_texel(layout, source, 1, NULL, 0, destination, 4, &state);
    compare_texel(layout, source, 1, NULL, sizeof(palette), destination, 4, &state);
    layout.format = CHUPA_TEXEL_A8R8G8B8;
    compare_texel(layout, source, 4, palette, 0, destination, 4, &state);
    const struct chupa_texel_layout invalid[] = {
        { (enum chupa_texel_format)0, 1, 1, 1, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_FORMAT_COUNT, 1, 1, 1, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_L8, 0, 1, 1, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_L8, 1, 0, 1, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_L8, 1, 1, 0, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_L8, 1, 1, 1, (enum chupa_texel_order)7, 1 },
        { CHUPA_TEXEL_L8, UINT32_MAX, UINT32_MAX, UINT32_MAX, CHUPA_TEXEL_LINEAR, 1 },
        { CHUPA_TEXEL_YUY2, 2, 1, 1, CHUPA_TEXEL_MORTON, 0 },
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        compare_texel(invalid[i], source, sizeof(source), NULL, 0,
            destination, sizeof(destination), &state);
    static const enum chupa_texel_format formats[] = {
        CHUPA_TEXEL_A8R8G8B8, CHUPA_TEXEL_X8R8G8B8, CHUPA_TEXEL_R5G6B5,
        CHUPA_TEXEL_A1R5G5B5, CHUPA_TEXEL_X1R5G5B5, CHUPA_TEXEL_A4R4G4B4,
        CHUPA_TEXEL_L8, CHUPA_TEXEL_AL8, CHUPA_TEXEL_A8, CHUPA_TEXEL_A8L8,
        CHUPA_TEXEL_P8, CHUPA_TEXEL_G8B8, CHUPA_TEXEL_R8B8, CHUPA_TEXEL_R6G5B5,
        CHUPA_TEXEL_L16, CHUPA_TEXEL_V16U16, CHUPA_TEXEL_A8B8G8R8,
        CHUPA_TEXEL_B8G8R8A8, CHUPA_TEXEL_R8G8B8A8, CHUPA_TEXEL_R5G5B5A1,
        CHUPA_TEXEL_R4G4B4A4, CHUPA_TEXEL_YUY2, CHUPA_TEXEL_UYVY,
        CHUPA_TEXEL_D24S8, CHUPA_TEXEL_D16,
    };
    for (size_t f = 0; f < sizeof(formats) / sizeof(formats[0]); ++f) {
        for (unsigned order = 0; order < 2; ++order) {
            unsigned w = 1 << (next_random(&state) % 5);
            unsigned h = 1 << (next_random(&state) % 5);
            unsigned d = 1 + next_random(&state) % 2;
            layout = (struct chupa_texel_layout){
                formats[f], w, h, d, order ? CHUPA_TEXEL_MORTON : CHUPA_TEXEL_LINEAR,
                order ? 0 : (size_t)w * 4,
            };
            size_t bytes = (size_t)w * h * d * 4;
            if (bytes > sizeof(source)) bytes = sizeof(source);
            compare_texel(layout, source, bytes, palette, sizeof(palette),
                destination, sizeof(destination), &state);
        }
    }
    for (unsigned trial = 0; trial < 800; ++trial) {
        unsigned fmt_index = next_random(&state) % (sizeof(formats) / sizeof(formats[0]) + 1);
        layout.format = fmt_index == sizeof(formats) / sizeof(formats[0]) ? CHUPA_TEXEL_P8 : formats[fmt_index];
        layout.width = next_random(&state) % 9;
        layout.height = next_random(&state) % 7;
        layout.depth = next_random(&state) % 3;
        layout.order = next_random(&state) % 3 == 0 ? CHUPA_TEXEL_MORTON : CHUPA_TEXEL_LINEAR;
        layout.pitch_bytes = next_random(&state) % 4 == 0 ? 0 : 1 + next_random(&state) % 17;
        size_t source_bytes = next_random(&state) % 64;
        size_t palette_bytes = next_random(&state) % 3 == 0 ? sizeof(palette) : next_random(&state) % 1025;
        size_t destination_bytes = next_random(&state) % 256;
        const void *palette_ptr = next_random(&state) % 4 == 0 ? NULL : palette;
        if (!palette_ptr) palette_bytes = 0;
        compare_texel(layout, source, source_bytes, palette_ptr, palette_bytes,
            destination, destination_bytes, &state);
    }
}

int main(void)
{
    test_bc();
    test_texel();
    return 0;
}
