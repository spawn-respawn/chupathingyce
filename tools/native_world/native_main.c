/* Headless asset/simulation admission. No shell startup or compatibility image. */
#include "../../port/linux/game/bitmap_catalog.h"
#include "../../port/linux/game/sample_catalog.h"
#include "../../source/main/preview/encounter.h"
#include "../../source/platform/glb.h"
#include "../../source/platform/world_catalog.h"
#include <stdlib.h>

struct section {
    struct chupa_scene3 scene;
    struct chupa_glb_motion motion;
    struct encounter encounter;
};

static void clear_section(struct section *s)
{
    free(s->encounter.poses);
    chupa_glb_motion_free(&s->motion);
    chupa_glb_free(&s->scene);
    *s = (struct section){0};
}

static bool inspect(void *context, const struct world_resource *r)
{
    struct section *s = context;
    switch (r->kind) {
    case WORLD_SECTION:
        clear_section(s);
        return true;
    case WORLD_GLB: {
        if (s->scene.instance_count) return false;
        const char *error = chupa_glb_memory_images(r->data, r->size, &s->scene, &s->motion, halo_texture_ktx2);
        if (error) {
            fprintf(stderr, "%s: %s\n", r->id, error);
            return false;
        }
        printf("%s: %zu instances, %u joints, %zu clips\n", r->id,
               (size_t)s->scene.instance_count, (unsigned)s->motion.joint_count, s->motion.clip_count);
        return true;
    }
    case WORLD_OBJECTS:
        if (!encounter_load(&s->encounter, r->data, r->size, &s->scene)) return false;
        printf("encounter: spawn %u, %u rounds\n", s->encounter.spawn, s->encounter.rounds);
        return true;
    case WORLD_SPAWNS:
        return r->size % 28 == 0 && s->encounter.spawn < r->size / 28;
    case WORLD_CBSP: {
        struct bsp_view bsp;
        return bsp_open(&bsp, r->data, r->size);
    }
    case WORLD_HULLS:
        return true;
    }
    return false;
}

static bool media(const char *path, bool texture)
{
    struct chupa_asset_source source;
    FILE *file;
    if (!chupa_asset_file_open(path, &file, &source)) return false;
    bool ok;
    if (texture) {
        struct bitmap_catalog catalog = {0};
        ok = bitmap_catalog_ktx2(&catalog, 0, source);
        if (ok) printf("%s: %u mip levels\n", path, catalog.count);
        bitmap_catalog_close(&catalog);
    } else {
        struct sample_catalog catalog = {0};
        ok = sample_catalog_wave(&catalog, 0, source);
        if (ok) printf("%s: %u Hz PCM\n", path, catalog.entries[0].rate_hz);
        sample_catalog_close(&catalog);
    }
    return fclose(file) == 0 && ok;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s DIRECTORY WORLD_ID | --ktx2 FILE | --wave FILE\n", argv[0]);
        return 2;
    }
    if (!strcmp(argv[1], "--ktx2")) return !media(argv[2], true);
    if (!strcmp(argv[1], "--wave")) return !media(argv[2], false);
    struct section section = {0};
    bool ok = world_load(argv[1], argv[2], inspect, &section);
    clear_section(&section);
    return !ok;
}
