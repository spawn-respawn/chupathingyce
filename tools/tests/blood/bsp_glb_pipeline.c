/* Blood geometry -> Blood GLB probe; checks the blob and optional C loader. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern uint64_t chupa_blood_halo_bsp_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_bsp_glb(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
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

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: bsp_glb TAGS PIXELS STRUCTURES BANK_START OUT\n");
        return 2;
    }
    size_t tags_bytes = 0, pixels_bytes = 0, structures_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *pixels = read_all(argv[2], &pixels_bytes);
    unsigned char *structures = read_all(argv[3], &structures_bytes);
    uint32_t bank_start = (uint32_t)strtoul(argv[4], NULL, 0);
    if (!tags || !pixels || !structures) { free(tags); free(pixels); free(structures); return 2; }
    int status = 1;
    uint64_t gbytes = chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
                                                     structures_bytes, bank_start, NULL, 0);
    unsigned char *geometry = gbytes ? malloc((size_t)gbytes) : NULL;
    if (geometry && chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
        structures_bytes, bank_start, geometry, (size_t)gbytes) == gbytes) {
        uint64_t required = chupa_blood_halo_bsp_glb(tags, tags_bytes, pixels, pixels_bytes,
                                                     geometry, (size_t)gbytes, NULL, 0);
        unsigned char *out = required ? malloc((size_t)required) : NULL;
        if (out && chupa_blood_halo_bsp_glb(tags, tags_bytes, pixels, pixels_bytes,
            geometry, (size_t)gbytes, out, (size_t)required) == required) {
            FILE *file = fopen(argv[5], "wb");
            if (file && fwrite(out, 1, (size_t)required, file) == (size_t)required &&
                fclose(file) == 0) status = 0;
        }
        free(out);
    }
    free(geometry);
    free(tags); free(pixels); free(structures);
    return status;
}
