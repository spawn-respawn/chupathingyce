/* Produce a Blood-native full offline object catalog and node-local CBSPs. */
#include "../../../games/halo/assets/media/v5/blood_objects.h"
#include "../../../engine/serialization/content_sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern uint64_t chupa_blood_halo_object_hulls(
    const unsigned char *tags, size_t tags_bytes,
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

static int write_file(const char *dir, const char *name,
                      const unsigned char *data, size_t bytes)
{
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/%s", dir, name);
    if (n < 0 || (size_t)n >= sizeof(path)) return 0;
    FILE *file = fopen(path, "wb");
    if (!file) return 0;
    int ok = fwrite(data, 1, bytes, file) == bytes && fclose(file) == 0;
    return ok;
}

static uint32_t word(const unsigned char *data, size_t at)
{
    return (uint32_t)data[at] | (uint32_t)data[at+1] << 8 |
           (uint32_t)data[at+2] << 16 | (uint32_t)data[at+3] << 24;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: objects_pipeline TAGS SOURCE_MAP OUTDIR\n");
        return 2;
    }
    size_t tags_bytes = 0, map_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *map = read_all(argv[2], &map_bytes);
    unsigned char *json = NULL, *hulls = NULL;
    uint64_t json_bytes = 0;
    int status = 1;
    if (!tags || !map) goto done;
    unsigned char digest[CONTENT_SHA256_SIZE];
    content_sha256(map, map_bytes, digest);
    void *out = NULL;
    if (!halo_objects_catalog(tags, tags_bytes, digest, sizeof(digest), &out, &json_bytes)) goto done;
    json = out;
    if (!write_file(argv[3], "objects.json", json, (size_t)json_bytes)) goto done;

    uint64_t hull_bytes = chupa_blood_halo_object_hulls(tags, tags_bytes, NULL, 0);
    if (hull_bytes) {
        hulls = malloc((size_t)hull_bytes);
        if (!hulls || chupa_blood_halo_object_hulls(tags, tags_bytes, hulls,
            (size_t)hull_bytes) != hull_bytes) goto done;
        uint32_t count = word(hulls, 8);
        for (uint32_t i = 0; i < count; i++) {
            const unsigned char *entry = hulls + 16 + (size_t)i * 32;
            uint32_t bytes = word(entry, 12);
            uint64_t offset = (uint64_t)word(entry, 16) |
                              (uint64_t)word(entry, 20) << 32;
            if (offset + bytes > hull_bytes || bytes < 44) goto done;
            unsigned char payload_digest[CONTENT_SHA256_SIZE];
            content_sha256(hulls + offset, bytes, payload_digest);
            static const char hex[] = "0123456789abcdef";
            char name[80];
            for (int k = 0; k < 32; k++) {
                name[2*k] = hex[payload_digest[k] >> 4];
                name[2*k+1] = hex[payload_digest[k] & 15];
            }
            name[64] = '.'; name[65] = 'c'; name[66] = 'b';
            name[67] = 's'; name[68] = 'p'; name[69] = 0;
            if (!write_file(argv[3], name, hulls + offset, bytes)) goto done;
        }
    }
    status = 0;
done:
    free(hulls); free(json); free(tags); free(map);
    return status;
}
