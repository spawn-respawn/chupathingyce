/* Differential probe for the Blood renderable-BSP geometry export. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern uint64_t chupa_blood_halo_bsp_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);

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
    if (argc != 5) {
        fprintf(stderr, "usage: bsp_geometry TAGS STRUCTURES BANK_START OUT\n");
        return 2;
    }
    size_t tags_bytes = 0, structures_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *structures = read_all(argv[2], &structures_bytes);
    uint32_t bank_start = (uint32_t)strtoul(argv[3], NULL, 0);
    if (!tags || !structures) { free(tags); free(structures); return 2; }
    uint64_t required = chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
                                                      structures_bytes, bank_start, NULL, 0);
    int status = 1;
    if (!required) fprintf(stderr, "geometry export returned zero\n");
    if (required) {
        unsigned char *out = malloc((size_t)required);
        uint64_t written = out ? chupa_blood_halo_bsp_geometry(tags, tags_bytes,
            structures, structures_bytes, bank_start, out, (size_t)required) : 0;
        if (written != required) fprintf(stderr, "geometry fill returned %llu of %llu\n",
                                         (unsigned long long)written, (unsigned long long)required);
        if (out && written == required) {
            FILE *file = fopen(argv[4], "wb");
            if (file && fwrite(out, 1, (size_t)required, file) == (size_t)required &&
                fclose(file) == 0) status = 0;
        }
        free(out);
    }
    free(tags);
    free(structures);
    return status;
}
