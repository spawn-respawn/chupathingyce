/* Exercise particle stream image remapping through the Blood GLB writer. */
#include "../../../games/halo/assets/media/v5/blood_glb.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t chupa_blood_halo_bsp_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_glb(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    const unsigned char *environment, size_t environment_bytes,
    const unsigned char *bindings, size_t bindings_bytes,
    unsigned char *out, size_t out_bytes);

static unsigned char *read_all(const char *path, size_t *bytes)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    int32_t length = ftell(file);
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return NULL; }
    unsigned char *data = malloc((size_t)length ? (size_t)length : 1);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data); fclose(file); return NULL;
    }
    fclose(file);
    *bytes = (size_t)length;
    return data;
}

static void put32(unsigned char *out, size_t at, uint32_t value)
{
    out[at] = (unsigned char)value;
    out[at+1] = (unsigned char)(value >> 8);
    out[at+2] = (unsigned char)(value >> 16);
    out[at+3] = (unsigned char)(value >> 24);
}

static void putf(unsigned char *out, size_t at, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    put32(out, at, bits);
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: particle_glb_probe TAGS PIXELS STRUCTURES BANK_START OUT\n");
        return 2;
    }
    size_t tags_bytes = 0, pixels_bytes = 0, structures_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *pixels = read_all(argv[2], &pixels_bytes);
    unsigned char *structures = read_all(argv[3], &structures_bytes);
    uint32_t bank_start = (uint32_t)strtoul(argv[4], NULL, 0);
    unsigned char *geometry = NULL, *glb = NULL;
    if (!tags || !pixels || !structures) goto fail;

    uint64_t geometry_bytes = chupa_blood_halo_bsp_geometry(tags, tags_bytes,
        structures, structures_bytes, bank_start, NULL, 0);
    if (!geometry_bytes) goto fail;
    geometry = malloc((size_t)geometry_bytes);
    if (!geometry || chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
        structures_bytes, bank_start, geometry, (size_t)geometry_bytes) != geometry_bytes) goto fail;

    unsigned char env[96] = {0};
    env[0] = 67; env[1] = 69; env[2] = 78; env[3] = 86; /* CENV */
    put32(env, 4, 2);
    put32(env, 32, 1); /* one particle */
    putf(env, 48, 0.0f); putf(env, 52, 0.0f); putf(env, 56, 0.0f);
    putf(env, 60, 0.5f); putf(env, 64, 1.0f);
    putf(env, 68, 1.0f); putf(env, 72, 1.0f); putf(env, 76, 1.0f); putf(env, 80, 0.5f);
    putf(env, 84, 1.0f); putf(env, 88, 1.0f); putf(env, 92, 0.0f); /* image tag slot 1 */

    uint64_t glb_bytes = chupa_blood_halo_world_glb(tags, tags_bytes, pixels,
        pixels_bytes, geometry, (size_t)geometry_bytes, env, sizeof(env), NULL, 0, NULL, 0);
    if (!glb_bytes) goto fail;
    glb = malloc((size_t)glb_bytes);
    if (!glb || chupa_blood_halo_world_glb(tags, tags_bytes, pixels, pixels_bytes,
        geometry, (size_t)geometry_bytes, env, sizeof(env), NULL, 0,
        glb, (size_t)glb_bytes) != glb_bytes) goto fail;

    FILE *file = fopen(argv[5], "wb");
    if (!file || fwrite(glb, 1, (size_t)glb_bytes, file) != (size_t)glb_bytes ||
        fclose(file) != 0) goto fail;
    free(glb); free(geometry);
    free(tags); free(pixels); free(structures);
    return 0;
fail:
    free(glb); free(geometry);
    free(tags); free(pixels); free(structures);
    return 1;
}
