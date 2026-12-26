#ifndef CHUPA_PLATFORM_HOST_KIT_H
#define CHUPA_PLATFORM_HOST_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Default C implementations of the engine's synchronous host services for
 * hosts that link the Blood engine archive directly (no engine C adapter
 * units, no CHUPA_BLOOD_* routes).
 *
 * Link these reusable sources (each defines a disjoint symbol group):
 *
 *   engine/platform/host_kit.c     24 callback thunk services (this header)
 *   engine/platform/host_glb.c     4 GLB image/ktx2 services (stb)
 *   engine/platform/world_catalog.c 5 catalog/world visit services;
 *                                  compile with -DCHUPA_BLOOD_WORLD_CATALOG
 *   engine/assets/asset_source.c   memory/file asset sources used by catalog
 *                                  (compile WITHOUT CHUPA_BLOOD_ASSETS)
 *
 * A host still owns window/input/renderer/audio backends (see BACKENDS.md).
 * Do not link this kit together with the C adapter build that defines the
 * same chupa_host_* symbols through CHUPA_BLOOD_* route macros. */

/* Callback thunks (host_kit.c). Each forwards to the function pointer packed
 * in the callback integer; context is passed through unchanged. */
uint32_t chupa_host_ai_behavior_tick(uint64_t callback, uint64_t context, uint32_t node, uint32_t leaf_id);
void chupa_host_ai_behavior_cancel(uint64_t callback, uint64_t context, uint32_t node, uint32_t leaf_id);
bool chupa_host_ai_behavior_relevant(uint64_t callback, uint64_t context, uint32_t node);
void chupa_host_ai_intent_execute(uint64_t callback, uint64_t context, uint64_t intent,
                                  void *out, size_t out_len);
uint32_t chupa_host_ai_traversal_availability(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination);
uint32_t chupa_host_ai_traversal_reserve(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination,
    uint64_t *reservation, size_t reservation_len);
uint32_t chupa_host_ai_traversal_execute(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination, uint64_t reservation);
void chupa_host_ai_traversal_release(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint64_t reservation, uint32_t reason);
bool chupa_host_assets_read_at_raw(uint64_t callback, uint64_t context, uint64_t offset,
                                   uint64_t destination, uint64_t bytes);
bool chupa_host_assets_decode_raw(uint64_t callback, uint64_t encoded, uint64_t encoded_bytes,
                                  uint64_t decoded, uint64_t decoded_bytes);
bool chupa_host_assets_media_read(uint64_t token, uint64_t offset, unsigned char *out, size_t bytes);
bool chupa_host_media_asset_read(uint64_t source, uint64_t offset, uint64_t out, uint64_t bytes);
bool chupa_host_core_sort_after(uint64_t callback, uint64_t context, uint64_t left, uint64_t right);
bool chupa_host_entities_codec_encode(uint64_t callback, uint64_t wire, uint64_t payload);
bool chupa_host_entities_codec_decode(uint64_t callback, uint64_t payload, uint64_t wire);
uint32_t chupa_host_memory_hash_inspect(uint64_t callback, uint64_t context, uint64_t index,
                                        uint64_t *state, size_t state_len);
int32_t chupa_host_surface_read_polygon(uint64_t callback, uint64_t context, uint32_t index,
                                        void *out, size_t out_len);
bool chupa_host_surface_segment_clear(uint64_t callback, uint64_t context,
    float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp);
bool chupa_host_surface_jobs_clear(uint64_t callback, uint64_t context, uint32_t client,
    uint64_t token, float ax, float ay, float az, uint32_t ap,
    float bx, float by, float bz, uint32_t bp);
bool chupa_host_physics_bsp2d_read(uint64_t callback, uint64_t context, uint64_t index,
                                   void *out, size_t out_len);
uint64_t chupa_host_state_save(uint64_t callback, uint64_t context, uint64_t out, uint64_t capacity);
bool chupa_host_state_stage(uint64_t callback, uint64_t context, uint64_t data, uint64_t bytes);
void chupa_host_state_publish(uint64_t callback, uint64_t context);
bool chupa_host_state_validate(uint64_t callback, uint64_t context);

/* GLB image host bridge (host_glb.c). */
bool chupa_host_glb_stb_measure(const unsigned char *bytes, size_t bytes_len,
                                uint64_t limit_pixels, uint64_t *meta, size_t meta_len);
bool chupa_host_glb_stb_decode_into(const unsigned char *bytes, size_t bytes_len,
                                    uint64_t width, uint64_t height, uint64_t dest);
bool chupa_host_glb_ktx2_decode(uint64_t token, uint32_t image, const unsigned char *bytes,
                                size_t bytes_len, uint64_t *meta, size_t meta_len);
void chupa_host_glb_ktx2_release(uint64_t pixels);

/* File-backed catalog (world_catalog.c). */
uint64_t chupa_host_catalog_open(uint64_t token, const unsigned char *name,
                                 size_t name_len, uint64_t limit);
uint64_t chupa_host_catalog_size(uint64_t token, uint64_t handle);
uint64_t chupa_host_catalog_read(uint64_t token, uint64_t handle, uint64_t offset,
                                 unsigned char *out, size_t out_len);
void chupa_host_catalog_close(uint64_t token, uint64_t handle);
bool chupa_host_world_visit(uint64_t token, uint64_t handle, uint32_t kind,
                            const unsigned char *id, size_t id_len, uint64_t materials);

#endif
