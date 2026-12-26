/* Produce a Blood-native world package: GLB, collision, hulls, manifest. */
#include "../../../games/halo/assets/media/v5/blood_glb.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t chupa_blood_halo_bsp_catalog(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_spawns(
    const unsigned char *tags, size_t tags_bytes,
    uint32_t section_index, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_object_hulls(
    const unsigned char *tags, size_t tags_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_encounter(
    const unsigned char *tags, size_t tags_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_manifest(
    const unsigned char *world, size_t world_bytes,
    const unsigned char *section, size_t section_bytes,
    const unsigned char *geometry_name, size_t geometry_name_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    const unsigned char *collision_name, size_t collision_name_bytes,
    const unsigned char *collision, size_t collision_bytes,
    const unsigned char *spawns_name, size_t spawns_name_bytes,
    const unsigned char *spawns, size_t spawns_bytes,
    const unsigned char *objects_name, size_t objects_name_bytes,
    const unsigned char *objects, size_t objects_bytes,
    const unsigned char *hulls_name, size_t hulls_name_bytes,
    const unsigned char *hulls, size_t hulls_bytes,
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

static int write_file(const char *directory, const char *name,
                      const unsigned char *data, size_t bytes)
{
    char path[2048];
    int n = snprintf(path, sizeof(path), "%s/%s", directory, name);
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
    if (argc != 7) {
        fprintf(stderr, "usage: world_package TAGS PIXELS STRUCTURES BANK_START MAPNAME OUTDIR\n");
        return 2;
    }
    size_t tags_bytes = 0, pixels_bytes = 0, structures_bytes = 0;
    unsigned char *tags = read_all(argv[1], &tags_bytes);
    unsigned char *pixels = read_all(argv[2], &pixels_bytes);
    unsigned char *structures = read_all(argv[3], &structures_bytes);
    uint32_t bank_start = (uint32_t)strtoul(argv[4], NULL, 0);
    const char *map_name = argv[5];
    const char *directory = argv[6];
    if (!tags || !pixels || !structures) goto fail;

    void *glb = NULL;
    uint64_t glb_bytes = 0;
    if (!halo_world_glb(tags, tags_bytes, pixels, pixels_bytes, structures,
                        structures_bytes, bank_start, &glb, &glb_bytes)) goto fail;
    if (!write_file(directory, "geometry.glb", glb, (size_t)glb_bytes)) goto fail;

    uint64_t catalog_bytes = chupa_blood_halo_bsp_catalog(tags, tags_bytes,
        structures, structures_bytes, bank_start, NULL, 0);
    unsigned char *catalog = NULL;
    const unsigned char *collision = NULL;
    size_t collision_bytes = 0;
    if (catalog_bytes && catalog_bytes < (1u << 24)) {
        catalog = malloc((size_t)catalog_bytes);
        if (!catalog || chupa_blood_halo_bsp_catalog(tags, tags_bytes, structures,
            structures_bytes, bank_start, catalog, (size_t)catalog_bytes) != catalog_bytes)
            goto fail;
        uint32_t count = word(catalog, 0);
        uint64_t payload = 8 + (uint64_t)count * 48;
        for (uint32_t i = 0; i < count; i++) {
            uint32_t bytes = word(catalog, 8 + (size_t)i * 48 + 4);
            if (bytes && payload + bytes <= catalog_bytes) {
                collision = catalog + payload;
                collision_bytes = bytes;
                break;
            }
            payload += bytes;
        }
    }
    if (collision_bytes && !write_file(directory, "collision.cbsp", collision, collision_bytes))
        goto fail;

    uint64_t hulls_bytes = chupa_blood_halo_object_hulls(tags, tags_bytes, NULL, 0);
    unsigned char *hulls = NULL;
    if (hulls_bytes) {
        hulls = malloc((size_t)hulls_bytes);
        if (!hulls || chupa_blood_halo_object_hulls(tags, tags_bytes, hulls,
            (size_t)hulls_bytes) != hulls_bytes) { free(hulls); goto fail; }
        if (!write_file(directory, "hulls.bin", hulls, (size_t)hulls_bytes)) {
            free(hulls); goto fail;
        }
    }

    uint64_t spawns_bytes = chupa_blood_halo_world_spawns(tags, tags_bytes, 0, NULL, 0);
    if (spawns_bytes == UINT64_MAX) goto fail;
    unsigned char *spawns = NULL;
    if (spawns_bytes) {
        spawns = malloc((size_t)spawns_bytes);
        if (!spawns || chupa_blood_halo_world_spawns(tags, tags_bytes, 0, spawns,
            (size_t)spawns_bytes) != spawns_bytes) { free(spawns); goto fail; }
        if (!write_file(directory, "world.spawn", spawns, (size_t)spawns_bytes)) {
            free(spawns); goto fail;
        }
    }

    uint64_t objects_bytes = chupa_blood_halo_world_encounter(tags, tags_bytes, NULL, 0);
    if (objects_bytes == UINT64_MAX) goto fail;
    unsigned char *objects = NULL;
    if (objects_bytes) {
        objects = malloc((size_t)objects_bytes);
        if (!objects || chupa_blood_halo_world_encounter(tags, tags_bytes, objects,
            (size_t)objects_bytes) != objects_bytes) { free(objects); goto fail; }
        if (!write_file(directory, "objects.json", objects, (size_t)objects_bytes)) {
            free(objects); goto fail;
        }
    }

    char world[256];
    int wn = snprintf(world, sizeof(world), "world/%s", map_name);
    if (wn < 0 || (size_t)wn >= sizeof(world)) goto fail;
    const char *section = "s0";
    const char *geometry_name = "geometry.glb";
    const char *collision_name = collision_bytes ? "collision.cbsp" : "";
    uint64_t manifest_bytes = chupa_blood_halo_world_manifest(
        (const unsigned char *)world, (size_t)wn,
        (const unsigned char *)section, strlen(section),
        (const unsigned char *)geometry_name, strlen(geometry_name),
        glb, (size_t)glb_bytes,
        (const unsigned char *)collision_name, strlen(collision_name),
        collision, collision_bytes,
        (const unsigned char *)"world.spawn", spawns ? strlen("world.spawn") : 0,
        spawns, (size_t)spawns_bytes,
        (const unsigned char *)"objects.json", objects ? strlen("objects.json") : 0,
        objects, (size_t)objects_bytes,
        (const unsigned char *)"hulls.bin", hulls ? strlen("hulls.bin") : 0,
        hulls, (size_t)hulls_bytes, NULL, 0);
    unsigned char *manifest = manifest_bytes ? malloc((size_t)manifest_bytes) : NULL;
    if (!manifest || chupa_blood_halo_world_manifest(
        (const unsigned char *)world, (size_t)wn,
        (const unsigned char *)section, strlen(section),
        (const unsigned char *)geometry_name, strlen(geometry_name),
        glb, (size_t)glb_bytes,
        (const unsigned char *)collision_name, strlen(collision_name),
        collision, collision_bytes,
        (const unsigned char *)"world.spawn", spawns ? strlen("world.spawn") : 0,
        spawns, (size_t)spawns_bytes,
        (const unsigned char *)"objects.json", objects ? strlen("objects.json") : 0,
        objects, (size_t)objects_bytes,
        (const unsigned char *)"hulls.bin", hulls ? strlen("hulls.bin") : 0,
        hulls, (size_t)hulls_bytes, manifest, (size_t)manifest_bytes) != manifest_bytes) {
        free(manifest); free(objects); free(hulls); free(spawns); goto fail;
    }
    int ok = write_file(directory, "catalog.json", manifest, (size_t)manifest_bytes);
    free(manifest);
    free(objects);
    free(hulls);
    free(spawns);
    free(catalog);
    free(glb);
    free(tags); free(pixels); free(structures);
    return ok ? 0 : 1;
fail:
    free(tags); free(pixels); free(structures);
    return 1;
}
