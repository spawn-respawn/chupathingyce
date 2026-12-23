#include "blood_glb.h"
#include <stdlib.h>

#ifdef CHUPA_BLOOD_GLB
extern uint64_t chupa_blood_halo_bsp_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_environment(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *bsp_geometry, size_t bsp_geometry_bytes,
    const unsigned char *environment, size_t environment_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_bindings(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_glb(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    const unsigned char *environment, size_t environment_bytes,
    const unsigned char *bindings, size_t bindings_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_bsp_glb(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_live_geometry(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *bsp_geometry, size_t bsp_geometry_bytes,
    const unsigned char *environment, size_t environment_bytes,
    unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_live_glb(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *geometry, size_t geometry_bytes,
    const unsigned char *environment, size_t environment_bytes,
    unsigned char *out, size_t out_bytes);

bool halo_bsp_glb(const unsigned char *tags, size_t tags_bytes,
                  const unsigned char *pixels, size_t pixels_bytes,
                  const unsigned char *structures, size_t structures_bytes,
                  uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || !tags || !pixels || !structures) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t geometry_bytes = chupa_blood_halo_bsp_geometry(
        tags, tags_bytes, structures, structures_bytes, bank_start, NULL, 0);
    if (!geometry_bytes || geometry_bytes > SIZE_MAX) return false;
    unsigned char *geometry = malloc((size_t)geometry_bytes);
    if (!geometry) return false;
    bool ok = chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
        structures_bytes, bank_start, geometry, (size_t)geometry_bytes) == geometry_bytes;
    if (ok) {
        uint64_t glb_bytes = chupa_blood_halo_bsp_glb(tags, tags_bytes,
            pixels, pixels_bytes, geometry, (size_t)geometry_bytes, NULL, 0);
        if (!glb_bytes || glb_bytes > SIZE_MAX) {
            ok = false;
        } else {
            unsigned char *data = malloc((size_t)glb_bytes);
            ok = data && chupa_blood_halo_bsp_glb(tags, tags_bytes, pixels, pixels_bytes,
                geometry, (size_t)geometry_bytes, data, (size_t)glb_bytes) == glb_bytes;
            if (ok) {
                *out = data;
                *out_bytes = glb_bytes;
            } else {
                free(data);
            }
        }
    }
    free(geometry);
    return ok;
}
bool halo_world_glb(const unsigned char *tags, size_t tags_bytes,
                    const unsigned char *pixels, size_t pixels_bytes,
                    const unsigned char *structures, size_t structures_bytes,
                    uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || !tags || !pixels || !structures) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t bsp_bytes = chupa_blood_halo_bsp_geometry(
        tags, tags_bytes, structures, structures_bytes, bank_start, NULL, 0);
    if (!bsp_bytes || bsp_bytes > SIZE_MAX) return false;
    unsigned char *bsp = malloc((size_t)bsp_bytes);
    if (!bsp) return false;
    bool ok = chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
        structures_bytes, bank_start, bsp, (size_t)bsp_bytes) == bsp_bytes;
    unsigned char *environment = NULL;
    uint64_t environment_bytes = 0;
    if (ok) {
        environment_bytes = chupa_blood_halo_world_environment(tags, tags_bytes,
            structures, structures_bytes, bank_start, NULL, 0);
        ok = environment_bytes && environment_bytes <= SIZE_MAX &&
             (environment = malloc((size_t)environment_bytes)) != NULL &&
             chupa_blood_halo_world_environment(tags, tags_bytes, structures,
                 structures_bytes, bank_start, environment,
                 (size_t)environment_bytes) == environment_bytes;
    }
    unsigned char *world = NULL;
    uint64_t world_bytes = 0;
    if (ok) {
        world_bytes = chupa_blood_halo_world_geometry(tags, tags_bytes, bsp,
            (size_t)bsp_bytes, environment, (size_t)environment_bytes, NULL, 0);
        ok = world_bytes && world_bytes <= SIZE_MAX &&
             (world = malloc((size_t)world_bytes)) != NULL &&
             chupa_blood_halo_world_geometry(tags, tags_bytes, bsp, (size_t)bsp_bytes,
                 environment, (size_t)environment_bytes, world,
                 (size_t)world_bytes) == world_bytes;
    }
    unsigned char *bindings = NULL;
    uint64_t bindings_bytes = 0;
    if (ok) {
        bindings_bytes = chupa_blood_halo_world_bindings(tags, tags_bytes,
            world, (size_t)world_bytes, NULL, 0);
        if (bindings_bytes == UINT64_MAX || bindings_bytes > SIZE_MAX) {
            ok = false;
        } else if (bindings_bytes) {
            bindings = malloc((size_t)bindings_bytes);
            ok = bindings && chupa_blood_halo_world_bindings(tags, tags_bytes,
                world, (size_t)world_bytes, bindings, (size_t)bindings_bytes) == bindings_bytes;
        }
    }
    if (ok) {
        uint64_t glb_bytes = chupa_blood_halo_world_glb(tags, tags_bytes, pixels,
            pixels_bytes, world, (size_t)world_bytes, environment,
            (size_t)environment_bytes, bindings, (size_t)bindings_bytes, NULL, 0);
        if (!glb_bytes || glb_bytes > SIZE_MAX) {
            ok = false;
        } else {
            unsigned char *data = malloc((size_t)glb_bytes);
            ok = data && chupa_blood_halo_world_glb(tags, tags_bytes, pixels,
                pixels_bytes, world, (size_t)world_bytes, environment,
                (size_t)environment_bytes, bindings, (size_t)bindings_bytes,
                data, (size_t)glb_bytes) == glb_bytes;
            if (ok) {
                *out = data;
                *out_bytes = glb_bytes;
            } else {
                free(data);
            }
        }
    }
    free(bindings);
    free(world);
    free(environment);
    free(bsp);
    return ok;
}
bool halo_world_live_glb(const unsigned char *tags, size_t tags_bytes,
                         const unsigned char *pixels, size_t pixels_bytes,
                         const unsigned char *structures, size_t structures_bytes,
                         uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || !tags || !pixels || !structures) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t bsp_bytes = chupa_blood_halo_bsp_geometry(
        tags, tags_bytes, structures, structures_bytes, bank_start, NULL, 0);
    if (!bsp_bytes || bsp_bytes > SIZE_MAX) return false;
    unsigned char *bsp = malloc((size_t)bsp_bytes);
    if (!bsp) return false;
    bool ok = chupa_blood_halo_bsp_geometry(tags, tags_bytes, structures,
        structures_bytes, bank_start, bsp, (size_t)bsp_bytes) == bsp_bytes;
    unsigned char *environment = NULL;
    uint64_t environment_bytes = 0;
    if (ok) {
        environment_bytes = chupa_blood_halo_world_environment(tags, tags_bytes,
            structures, structures_bytes, bank_start, NULL, 0);
        ok = environment_bytes && environment_bytes <= SIZE_MAX &&
             (environment = malloc((size_t)environment_bytes)) != NULL &&
             chupa_blood_halo_world_environment(tags, tags_bytes, structures,
                 structures_bytes, bank_start, environment,
                 (size_t)environment_bytes) == environment_bytes;
    }
    unsigned char *geometry = NULL;
    uint64_t geometry_bytes = 0;
    if (ok) {
        geometry_bytes = chupa_blood_halo_world_live_geometry(tags, tags_bytes,
            bsp, (size_t)bsp_bytes, environment, (size_t)environment_bytes, NULL, 0);
        ok = geometry_bytes && geometry_bytes <= SIZE_MAX &&
             (geometry = malloc((size_t)geometry_bytes)) != NULL &&
             chupa_blood_halo_world_live_geometry(tags, tags_bytes, bsp,
                 (size_t)bsp_bytes, environment, (size_t)environment_bytes,
                 geometry, (size_t)geometry_bytes) == geometry_bytes;
    }
    if (ok) {
        uint64_t glb_bytes = chupa_blood_halo_world_live_glb(tags, tags_bytes,
            pixels, pixels_bytes, geometry, (size_t)geometry_bytes,
            environment, (size_t)environment_bytes, NULL, 0);
        if (!glb_bytes || glb_bytes > SIZE_MAX) {
            ok = false;
        } else {
            unsigned char *data = malloc((size_t)glb_bytes);
            ok = data && chupa_blood_halo_world_live_glb(tags, tags_bytes,
                pixels, pixels_bytes, geometry, (size_t)geometry_bytes,
                environment, (size_t)environment_bytes, data,
                (size_t)glb_bytes) == glb_bytes;
            if (ok) {
                *out = data;
                *out_bytes = glb_bytes;
            } else {
                free(data);
            }
        }
    }
    free(geometry);
    free(environment);
    free(bsp);
    return ok;
}

#else
bool halo_world_live_glb(const unsigned char *tags, size_t tags_bytes,
                         const unsigned char *pixels, size_t pixels_bytes,
                         const unsigned char *structures, size_t structures_bytes,
                         uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)pixels; (void)pixels_bytes;
    (void)structures; (void)structures_bytes; (void)bank_start;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}

bool halo_world_glb(const unsigned char *tags, size_t tags_bytes,
                    const unsigned char *pixels, size_t pixels_bytes,
                    const unsigned char *structures, size_t structures_bytes,
                    uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)pixels; (void)pixels_bytes;
    (void)structures; (void)structures_bytes; (void)bank_start;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}

bool halo_bsp_glb(const unsigned char *tags, size_t tags_bytes,
                  const unsigned char *pixels, size_t pixels_bytes,
                  const unsigned char *structures, size_t structures_bytes,
                  uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)pixels; (void)pixels_bytes;
    (void)structures; (void)structures_bytes; (void)bank_start;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}
#endif
