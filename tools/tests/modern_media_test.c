#include "../../games/halo/assets/media/bitmap_catalog.h"
#include "../../games/halo/assets/media/sample_catalog.h"
#include "../../engine/render/static_scene.h"
#include <assert.h>
#include <stdlib.h>

static void texture(void)
{
    /* 2x2 RGBA8, two levels. The file stores mip 1 before mip 0. */
    unsigned char data[240] = {
        0xab,'K','T','X',' ','2','0',0xbb,13,10,26,10,
        [12]=37, [16]=1, [20]=2, [24]=2, [36]=1, [40]=2, [48]=128, [52]=92,
        [80]=224, [88]=16, [96]=16, [104]=220, [112]=4, [120]=4,
        [128]=92, [136]=2, [138]=88, [140]=1,1,1,0, [148]=4,
        [156]=0,0,7,0, [168]=255, [172]=8,0,7,1, [184]=255,
        [188]=16,0,7,2, [200]=255, [204]=24,0,7,15, [216]=255,
        [220]=8,9,10,11, [224]=12, [239]=42
    };
    struct chupa_asset_source src = chupa_asset_memory(data, sizeof(data));
    struct bitmap_catalog catalog = {0};
    assert(bitmap_catalog_ktx2(&catalog, 7, src));
    assert(catalog.count == 2 && !bitmap_catalog_find(&catalog, 8, 0));
    const struct chupa_bitmap *b = bitmap_catalog_find(&catalog, 7, 0);
    assert(b && b->width == 2 && b->height == 2 && b->format == CHUPA_RGBA8_LINEAR);
    unsigned char pixels[16];
    assert(bitmap_catalog_read(&catalog, b->offset, b->bytes, pixels));
    assert(pixels[0] == 12 && pixels[15] == 42);
    b = bitmap_catalog_find(&catalog, 7, 1);
    assert(b && b->width == 1 && b->height == 1);
    assert(bitmap_catalog_read(&catalog, b->offset, 4, pixels) && pixels[0] == 8);
    assert(!bitmap_catalog_read(&catalog, b->offset, 5, pixels));
    assert(!bitmap_catalog_read(&catalog, 219, 1, pixels));
    bitmap_catalog_close(&catalog);
    /* Reuse the fixture header for a cube with individually marked texels. */
    unsigned char cube[340] = {0};
    memcpy(cube, data, 220);
    cube[36] = 6;
    cube[80] = 244;
    cube[88] = cube[96] = 96;
    cube[112] = cube[120] = 24;
    for (unsigned i = 0; i < 6; i++) {
        cube[220+4*i] = 100+i;
        for (unsigned j = 0; j < 4; j++) {
            cube[244+16*i+4*j] = 10*i+j;
            cube[244+16*i+4*j+3] = 200+i;
        }
    }
    struct chupa_texture3 texture = {0};
    size_t remaining = 29;
    assert(!halo_texture_ktx2(7, cube, sizeof(cube), &remaining, &texture));
    assert(!texture.rgba && remaining == 29);
    remaining = 30;
    assert(halo_texture_ktx2(7, cube, sizeof(cube), &remaining, &texture));
    assert(!remaining && texture.width == 6 && texture.height == 4 && texture.levels == 2);
    const unsigned char expected[] = {
        13,11,33,31,3,1, 12,10,32,30,2,0,
        23,21,43,41,50,52, 22,20,42,40,51,53,
        101,103,100,102,104,105
    };
    for (unsigned i = 0; i < sizeof(expected); i++) assert(texture.rgba[4*i] == expected[i]);
    assert(texture.rgba[3] == 201 && texture.rgba[95] == 205);
    free((void *)texture.rgba);
    struct chupa_asset_source faces = chupa_asset_memory(cube, sizeof(cube));
    cube[24] = 1;
    assert(!bitmap_catalog_ktx2(&catalog, 7, faces));
    cube[24] = 2;
    faces.bytes--;
    assert(!bitmap_catalog_ktx2(&catalog, 7, faces));

    data[12] = 43;
    data[142] = 2;
    data[207] |= 16;
    assert(bitmap_catalog_ktx2(&catalog, 7, src));
    assert(catalog.entries[0].format == CHUPA_RGBA8_SRGB);
    bitmap_catalog_close(&catalog);
    const unsigned invalid[] = {0, 16, 28, 32, 36, 40, 44, 48, 60, 64, 84, 88, 112, 142};
    for (unsigned i = 0; i < sizeof(invalid)/sizeof(invalid[0]); ++i) {
        data[invalid[i]] ^= 1;
        assert(!bitmap_catalog_ktx2(&catalog, 7, src) && !catalog.entries);
        data[invalid[i]] ^= 1;
    }
    data[104] = 224;
    assert(!bitmap_catalog_ktx2(&catalog, 7, src));
    data[104] = 220;
    for (src.bytes = 0; src.bytes < sizeof(data); ++src.bytes)
        assert(!bitmap_catalog_ktx2(&catalog, 7, src));
}

static void audio(void)
{
    unsigned char data[] = {
        'R','I','F','F',50,0,0,0,'W','A','V','E','J','U','N','K',1,0,0,0,99,0,
        'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,
        'd','a','t','a',4,0,0,0,1,2,3,4
    };
    struct chupa_asset_source src = chupa_asset_memory(data, sizeof(data));
    struct sample_catalog catalog = {0};
    assert(sample_catalog_wave(&catalog, 12, src));
    const struct chupa_sample *s = sample_catalog_find(&catalog, 12, 0, 0);
    assert(s && s->channels == 2 && s->rate_hz == 44100 && s->next == -1 && s->bytes == 4);
    unsigned char pcm[4];
    assert(sample_catalog_read(&catalog, s->offset, 4, pcm) && !memcmp(pcm, data + 54, 4));
    assert(!sample_catalog_read(&catalog, s->offset + 1, 4, pcm));
    sample_catalog_close(&catalog);
    const unsigned invalid[] = {0, 4, 19, 26, 30, 32, 38, 42, 44, 50};
    for (unsigned i = 0; i < sizeof(invalid)/sizeof(invalid[0]); ++i) {
        data[invalid[i]] ^= 1;
        assert(!sample_catalog_wave(&catalog, 12, src) && !catalog.entries);
        data[invalid[i]] ^= 1;
    }
}

int main(void)
{
    texture();
    audio();
    return 0;
}
