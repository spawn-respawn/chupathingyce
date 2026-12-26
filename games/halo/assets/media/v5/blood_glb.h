#ifndef HALO_V5_BLOOD_GLB_H
#define HALO_V5_BLOOD_GLB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Blood-only renderable BSP GLB: consumes the verified v5 tag, pixel and
 * structure banks and returns one caller-owned self-contained GLB. */
bool halo_bsp_glb(const unsigned char *tags, size_t tags_bytes,
                  const unsigned char *pixels, size_t pixels_bytes,
                  const unsigned char *structures, size_t structures_bytes,
                  uint32_t bank_start, void **out, uint64_t *out_bytes);

/* Includes static placed scenery/device model meshes baked into world space. */
bool halo_world_glb(const unsigned char *tags, size_t tags_bytes,
                    const unsigned char *pixels, size_t pixels_bytes,
                    const unsigned char *structures, size_t structures_bytes,
                    uint32_t bank_start, void **out, uint64_t *out_bytes);

/* Live shell export: local-space bound entities, rigid power-up slots and a
 * skinned vehicle suffix with inverse bind matrices and binding/rig streams. */
bool halo_world_live_glb(const unsigned char *tags, size_t tags_bytes,
                         const unsigned char *pixels, size_t pixels_bytes,
                         const unsigned char *structures, size_t structures_bytes,
                         uint32_t bank_start, void **out, uint64_t *out_bytes);

#endif
