/* Produce a Blood-native live-entity world GLB from converted banks. */
#include "../../../games/halo/assets/media/v5/blood_glb.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
        fprintf(stderr, "usage: world_live_pipeline TAGS PIXELS STRUCTURES BANK_START OUT\n");
        return 2;
    }
    size_t tags_bytes = 0, pixels_bytes = 0, structures_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *pixels = read_all(argv[2], &pixels_bytes);
    unsigned char *structures = read_all(argv[3], &structures_bytes);
    uint32_t bank_start = (uint32_t)strtoul(argv[4], NULL, 0);
    void *out = NULL;
    uint64_t out_bytes = 0;
    int status = 1;
    if (tags && pixels && structures &&
        halo_world_live_glb(tags, tags_bytes, pixels, pixels_bytes, structures,
                            structures_bytes, bank_start, &out, &out_bytes)) {
        FILE *file = fopen(argv[5], "wb");
        if (file && fwrite(out, 1, (size_t)out_bytes, file) == (size_t)out_bytes &&
            fclose(file) == 0) status = 0;
    }
    free(out); free(tags); free(pixels); free(structures);
    return status;
}
