/* Differential and renderer-admission probe for Halo v5 Blood media. */
#include "../../../games/halo/assets/media/v5/v5_media.h"
#include "../../../games/halo/assets/media/v5/blood_texture.h"
#include "../../../engine/render/static_scene.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool chupa_host_stage_bank(uint64_t token, uint32_t slot, uint32_t start,
                           uint32_t size, unsigned char *digest, size_t bytes)
{
    (void)token; (void)slot; (void)start; (void)size; (void)digest; (void)bytes;
    return false;
}

bool chupa_host_assets_media_read(uint64_t token, uint64_t offset,
                                  unsigned char *out, size_t bytes)
{
    (void)token; (void)offset; (void)out; (void)bytes;
    return false;
}

bool chupa_host_world_visit(uint64_t t, uint64_t h, uint32_t k, const unsigned char *id, size_t n, uint64_t m)
{(void)t;(void)h;(void)k;(void)id;(void)n;(void)m;return false;}
uint64_t chupa_host_catalog_open(uint64_t t, const unsigned char *n, size_t l, uint64_t m)
{(void)t;(void)n;(void)l;(void)m;return 0;}
uint64_t chupa_host_catalog_size(uint64_t t, uint64_t h){(void)t;(void)h;return 0;}
uint64_t chupa_host_catalog_read(uint64_t t, uint64_t h, uint64_t o, unsigned char *d, size_t n)
{(void)t;(void)h;(void)o;(void)d;(void)n;return 0;}
void chupa_host_catalog_close(uint64_t t, uint64_t h){(void)t;(void)h;}
uint32_t chupa_host_ai_intent_execute(uint64_t a, uint64_t b, uint64_t c, void *d, size_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
uint32_t chupa_host_ai_behavior_tick(uint64_t a, uint64_t b, uint32_t c, uint32_t d)
{(void)a;(void)b;(void)c;(void)d;return 0;}
void chupa_host_ai_behavior_cancel(uint64_t a, uint64_t b, uint32_t c, uint32_t d)
{(void)a;(void)b;(void)c;(void)d;}
bool chupa_host_ai_behavior_relevant(uint64_t a, uint64_t b, uint32_t c)
{(void)a;(void)b;(void)c;return false;}
uint32_t chupa_host_ai_traversal_availability(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;return 0;}
uint32_t chupa_host_ai_traversal_reserve(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e, uint64_t *f, size_t g)
{(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;return 0;}
uint32_t chupa_host_ai_traversal_execute(uint64_t a, uint64_t b, uint32_t c, uint32_t d, uint32_t e, uint64_t f)
{(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 0;}
void chupa_host_ai_traversal_release(uint64_t a, uint64_t b, uint32_t c, uint64_t d, uint32_t e)
{(void)a;(void)b;(void)c;(void)d;(void)e;}
int32_t chupa_host_surface_read_polygon(uint64_t cb, uint64_t ctx, uint32_t i, void *o, size_t n)
{(void)cb;(void)ctx;(void)i;(void)o;(void)n;return -1;}
bool chupa_host_surface_segment_clear(uint64_t cb, uint64_t ctx, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
bool chupa_host_surface_jobs_clear(uint64_t cb, uint64_t ctx, uint32_t c, uint64_t t, float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{(void)cb;(void)ctx;(void)c;(void)t;(void)ax;(void)ay;(void)az;(void)ap;(void)bx;(void)by;(void)bz;(void)bp;return false;}
bool chupa_host_media_asset_read(uint64_t s, uint64_t o, uint64_t d, uint64_t b)
{(void)s;(void)o;(void)d;(void)b;return false;}
uint64_t chupa_host_glb_alloc(uint64_t n){(void)n;return 0;}
uint64_t chupa_host_glb_realloc(uint64_t p, uint64_t n){(void)p;(void)n;return 0;}
void chupa_host_glb_free(uint64_t p){(void)p;}
uint64_t chupa_host_glb_stb_decode(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return 0;}
bool chupa_host_core_sort_after(uint64_t cb, uint64_t ctx, uint64_t l, uint64_t r)
{(void)cb;(void)ctx;(void)l;(void)r;return false;}
bool chupa_host_memory_hash_inspect(uint64_t cb, uint64_t ctx, uint64_t i, uint64_t *s, size_t n)
{(void)cb;(void)ctx;(void)i;(void)s;(void)n;return false;}
bool chupa_host_physics_bsp2d_read(uint64_t cb, uint64_t ctx, uint64_t i, void *o, size_t n)
{(void)cb;(void)ctx;(void)i;(void)o;(void)n;return false;}
bool chupa_host_assets_read_at_raw(uint64_t cb, uint64_t ctx, uint64_t o, uint64_t d, uint64_t b)
{(void)cb;(void)ctx;(void)o;(void)d;(void)b;return false;}
bool chupa_host_assets_decode_raw(uint64_t cb, uint64_t e, uint64_t eb, uint64_t d, uint64_t db)
{(void)cb;(void)e;(void)eb;(void)d;(void)db;return false;}
bool chupa_host_entities_codec_encode(uint64_t cb, uint64_t w, uint64_t p)
{(void)cb;(void)w;(void)p;return false;}
bool chupa_host_entities_codec_decode(uint64_t cb, uint64_t p, uint64_t w)
{(void)cb;(void)p;(void)w;return false;}
uint64_t chupa_host_state_save(uint64_t cb, uint64_t ctx, uint64_t o, uint64_t c)
{(void)cb;(void)ctx;(void)o;(void)c;return 0;}
bool chupa_host_state_stage(uint64_t cb, uint64_t ctx, uint64_t d, uint64_t b)
{(void)cb;(void)ctx;(void)d;(void)b;return false;}
void chupa_host_state_publish(uint64_t cb, uint64_t ctx){(void)cb;(void)ctx;}
bool chupa_host_state_validate(uint64_t cb, uint64_t ctx){(void)cb;(void)ctx;return false;}
bool chupa_host_glb_stb_measure(const unsigned char *b, size_t n, uint64_t l, uint64_t *m, size_t ml)
{(void)b;(void)n;(void)l;(void)m;(void)ml;return false;}
bool chupa_host_glb_stb_decode_into(const unsigned char *b, size_t n, uint64_t w, uint64_t h, uint64_t d)
{(void)b;(void)n;(void)w;(void)h;(void)d;return false;}
void chupa_host_glb_ktx2_release(uint64_t p){(void)p;}
bool chupa_host_glb_ktx2_decode(uint64_t t, uint32_t i, const unsigned char *b, size_t n, uint64_t *m, size_t ml)
{(void)t;(void)i;(void)b;(void)n;(void)m;(void)ml;return false;}

int reference_bitmap_catalog_open(struct bitmap_catalog *out, const unsigned char *tags,
                                  uint32_t bytes, struct chupa_asset_source pixels);

static unsigned char *read_all(const char *path, size_t *bytes)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    int32_t length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return NULL; }
    unsigned char *data = malloc((size_t)length ? (size_t)length : 1);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *bytes = (size_t)length;
    return data;
}

static int catalog(const char *tags_path, const char *pixels_path)
{
    size_t tags_bytes = 0, pixels_bytes = 0;
    unsigned char *tags = read_all(tags_path, &tags_bytes);
    unsigned char *pixels = read_all(pixels_path, &pixels_bytes);
    if (!tags || !pixels) { free(tags); free(pixels); return 2; }
    struct chupa_asset_source source = chupa_asset_memory(pixels, pixels_bytes);
    struct bitmap_catalog blood = {0}, reference = {0};
    int ok_blood = bitmap_catalog_open(&blood, tags, (uint32_t)tags_bytes, source);
    int ok_reference = reference_bitmap_catalog_open(&reference, tags, (uint32_t)tags_bytes, source);
    int status = 0;
    if (!!ok_blood != !!ok_reference) {
        fprintf(stderr, "catalog validity blood=%d reference=%d\n", ok_blood, ok_reference);
        status = 1;
    } else if (ok_blood) {
        if (blood.count != reference.count) {
            fprintf(stderr, "catalog count blood=%u reference=%u\n", blood.count, reference.count);
            status = 1;
        }
        for (uint32_t i = 0; status == 0 && i < blood.count; ++i) {
            struct chupa_bitmap a = blood.entries[i], b = reference.entries[i];
            if (memcmp(&a, &b, sizeof(a)) != 0) {
                fprintf(stderr, "catalog record %u differs\n", i);
                status = 1;
            }
            unsigned char x[8], y[8];
            uint32_t probe = a.bytes < sizeof(x) ? a.bytes : sizeof(x);
            if (probe && (!bitmap_catalog_read(&blood, a.offset, probe, x) ||
                          !bitmap_catalog_read(&reference, a.offset, probe, y) ||
                          memcmp(x, y, probe) != 0)) {
                fprintf(stderr, "catalog read differs at %u\n", i);
                status = 1;
            }
        }
    } else {
        fprintf(stderr, "catalog invalid\n");
    }
    if (ok_blood) bitmap_catalog_close(&blood);
    if (ok_reference) bitmap_catalog_close(&reference);
    free(tags);
    free(pixels);
    return status;
}

static int ktx2(const char *tags_path, const char *pixels_path,
                uint32_t tag, uint32_t image, const char *output_path)
{
    size_t tags_bytes = 0, pixels_bytes = 0;
    unsigned char *tags = read_all(tags_path, &tags_bytes);
    unsigned char *pixels = read_all(pixels_path, &pixels_bytes);
    if (!tags || !pixels) { free(tags); free(pixels); return 2; }
    void *ktx = NULL;
    uint64_t ktx_bytes = 0;
    int status = 1;
    if (halo_bitmap_ktx2(tags, tags_bytes, pixels, pixels_bytes, tag, image,
                         &ktx, &ktx_bytes)) {
        FILE *file = fopen(output_path, "wb");
        if (file && fwrite(ktx, 1, (size_t)ktx_bytes, file) == (size_t)ktx_bytes &&
            fclose(file) == 0) {
            /* The existing renderer image callback must accept the Blood output. */
            struct chupa_texture3 texture = {0};
            size_t remaining = (size_t)ktx_bytes;
            const unsigned char *ktx_data = ktx;
            if (halo_texture_ktx2(0, ktx, (size_t)ktx_bytes, &remaining, &texture)) {
                uint32_t width = (uint32_t)ktx_data[20] | (uint32_t)ktx_data[21] << 8 |
                    (uint32_t)ktx_data[22] << 16 | (uint32_t)ktx_data[23] << 24;
                uint32_t height = (uint32_t)ktx_data[24] | (uint32_t)ktx_data[25] << 8 |
                    (uint32_t)ktx_data[26] << 16 | (uint32_t)ktx_data[27] << 24;
                uint32_t faces = (uint32_t)ktx_data[36] | (uint32_t)ktx_data[37] << 8 |
                    (uint32_t)ktx_data[38] << 16 | (uint32_t)ktx_data[39] << 24;
                uint32_t levels = (uint32_t)ktx_data[40] | (uint32_t)ktx_data[41] << 8 |
                    (uint32_t)ktx_data[42] << 16 | (uint32_t)ktx_data[43] << 24;
                uint32_t expected_width = width * (faces == 6 ? 3 : 1);
                uint32_t expected_height = height * (faces == 6 ? 2 : 1);
                if (texture.width == expected_width && texture.height == expected_height &&
                    texture.levels == levels && texture.rgba != NULL) {
                    printf("renderer texture %ux%u levels=%u\n", texture.width, texture.height,
                           texture.levels);
                    status = 0;
                } else {
                    fprintf(stderr, "texture mismatch %ux%u levels=%u\n",
                            texture.width, texture.height, texture.levels);
                }
                free((void *)texture.rgba);
            } else {
                fprintf(stderr, "existing renderer rejected Blood KTX2\n");
            }
        }
    }
    free(ktx);
    free(tags);
    free(pixels);
    return status;
}

static int bc1(const char *tags_path, const char *pixels_path,
               uint32_t tag, uint32_t image, const char *output_path)
{
    size_t tags_bytes = 0, pixels_bytes = 0;
    unsigned char *tags = read_all(tags_path, &tags_bytes);
    unsigned char *pixels = read_all(pixels_path, &pixels_bytes);
    if (!tags || !pixels) { free(tags); free(pixels); return 2; }
    void *ktx = NULL;
    uint64_t ktx_bytes = 0;
    int status = 1;
    if (halo_bitmap_ktx2_bc1(tags, tags_bytes, pixels, pixels_bytes, tag, image,
                             &ktx, &ktx_bytes)) {
        FILE *file = fopen(output_path, "wb");
        if (file && fwrite(ktx, 1, (size_t)ktx_bytes, file) == (size_t)ktx_bytes &&
            fclose(file) == 0)
            status = 0;
    }
    free(ktx);
    free(tags);
    free(pixels);
    return status;
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "catalog") == 0)
        return catalog(argv[2], argv[3]);
    if (argc == 7 && strcmp(argv[1], "ktx2") == 0)
        return ktx2(argv[2], argv[3], (uint32_t)strtoul(argv[4], NULL, 0),
                    (uint32_t)strtoul(argv[5], NULL, 0), argv[6]);
    if (argc == 7 && strcmp(argv[1], "bc1") == 0)
        return bc1(argv[2], argv[3], (uint32_t)strtoul(argv[4], NULL, 0),
                   (uint32_t)strtoul(argv[5], NULL, 0), argv[6]);
    fprintf(stderr, "usage: catalog TAGS PIXELS | ktx2 TAGS PIXELS TAG IMAGE OUT | "
                    "bc1 TAGS PIXELS TAG IMAGE OUT\n");
    return 2;
}
