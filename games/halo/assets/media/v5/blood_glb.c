#ifdef CHUPA_BLOOD_GLB
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

extern uint64_t chupa_blood_halo_bsp_glb_pipeline(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_glb_pipeline(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint64_t chupa_blood_halo_world_live_glb_pipeline(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);

static bool run_pipeline(uint64_t (*pipeline)(
        const unsigned char *, size_t, const unsigned char *, size_t,
        const unsigned char *, size_t, uint32_t, unsigned char *, size_t),
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *pixels, size_t pixels_bytes,
    const unsigned char *structures, size_t structures_bytes,
    uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || !tags || !pixels || !structures) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t required = pipeline(tags, tags_bytes, pixels, pixels_bytes,
        structures, structures_bytes, bank_start, NULL, 0);
    if (!required || required > SIZE_MAX) return false;
    unsigned char *data = malloc((size_t)required);
    if (!data) return false;
    if (pipeline(tags, tags_bytes, pixels, pixels_bytes, structures, structures_bytes,
                 bank_start, data, (size_t)required) != required) {
        free(data);
        return false;
    }
    *out = data;
    *out_bytes = required;
    return true;
}

bool halo_bsp_glb(const unsigned char *tags, size_t tags_bytes,
                  const unsigned char *pixels, size_t pixels_bytes,
                  const unsigned char *structures, size_t structures_bytes,
                  uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    return run_pipeline(chupa_blood_halo_bsp_glb_pipeline, tags, tags_bytes,
        pixels, pixels_bytes, structures, structures_bytes, bank_start, out, out_bytes);
}

bool halo_world_glb(const unsigned char *tags, size_t tags_bytes,
                    const unsigned char *pixels, size_t pixels_bytes,
                    const unsigned char *structures, size_t structures_bytes,
                    uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    return run_pipeline(chupa_blood_halo_world_glb_pipeline, tags, tags_bytes,
        pixels, pixels_bytes, structures, structures_bytes, bank_start, out, out_bytes);
}

bool halo_world_live_glb(const unsigned char *tags, size_t tags_bytes,
                         const unsigned char *pixels, size_t pixels_bytes,
                         const unsigned char *structures, size_t structures_bytes,
                         uint32_t bank_start, void **out, uint64_t *out_bytes)
{
    return run_pipeline(chupa_blood_halo_world_live_glb_pipeline, tags, tags_bytes,
        pixels, pixels_bytes, structures, structures_bytes, bank_start, out, out_bytes);
}
#else
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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
