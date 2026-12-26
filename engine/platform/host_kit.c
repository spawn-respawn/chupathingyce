/* Default callback-thunk host services for a Blood-only host build.
 * See host_kit.h for the companion source list and link rules. */
#include "host_kit.h"

#include "../ai/behavior.h"
#include "../ai/intent.h"
#include "../ai/traversal.h"
#include "../assets/asset_source.h"
#include "../assets/content_bytes.h"
#include "../core/sort.h"
#include "../memory/hash_probe.h"
#include "../navigation/surface_navigation.h"
#include "../navigation/surface_navigation_jobs.h"
#include "../physics/bsp2d_query.h"

#include <stdlib.h>

struct chupa_blood_ai_intent_result { uint32_t outcome, reason; };

uint32_t chupa_host_ai_behavior_tick(uint64_t callback, uint64_t context, uint32_t node,
                                     uint32_t leaf_id)
{
    if (!callback) return ENGINE_AI_BEHAVIOR_ERROR;
    engine_ai_behavior_tick_leaf tick = (engine_ai_behavior_tick_leaf)(uintptr_t)callback;
    return (uint32_t)tick((void *)(uintptr_t)context, node, leaf_id);
}

void chupa_host_ai_behavior_cancel(uint64_t callback, uint64_t context, uint32_t node,
                                   uint32_t leaf_id)
{
    if (!callback) return;
    engine_ai_behavior_cancel_leaf cancel = (engine_ai_behavior_cancel_leaf)(uintptr_t)callback;
    cancel((void *)(uintptr_t)context, node, leaf_id);
}

bool chupa_host_ai_behavior_relevant(uint64_t callback, uint64_t context, uint32_t node)
{
    if (!callback) return false;
    engine_ai_behavior_relevant relevant = (engine_ai_behavior_relevant)(uintptr_t)callback;
    return relevant((void *)(uintptr_t)context, node);
}

void chupa_host_ai_intent_execute(uint64_t callback, uint64_t context, uint64_t intent,
                                  void *out, size_t out_len)
{
    if (out_len == 0 || !out) return;
    struct chupa_blood_ai_intent_result *results =
        (struct chupa_blood_ai_intent_result *)out;
    results[0].outcome = ENGINE_AI_INTENT_REJECTED;
    results[0].reason = 0;
    if (!callback) return;
    engine_ai_intent_execute_fn execute = (engine_ai_intent_execute_fn)(uintptr_t)callback;
    struct engine_ai_intent_result result =
        execute((void *)(uintptr_t)context, (const struct engine_ai_intent *)(uintptr_t)intent);
    results[0].outcome = (uint32_t)result.outcome;
    results[0].reason = result.reason;
}

uint32_t chupa_host_ai_traversal_availability(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination)
{
    if (!callback) return ENGINE_AI_TRAVERSAL_AVAILABILITY_ERROR;
    enum engine_ai_traversal_availability (*fn)(void *, uint32_t, uint32_t, uint32_t) =
        (enum engine_ai_traversal_availability (*)(void *, uint32_t, uint32_t, uint32_t))
        (uintptr_t)callback;
    return (uint32_t)fn((void *)(uintptr_t)context, traversal_id, source, destination);
}

uint32_t chupa_host_ai_traversal_reserve(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination,
    uint64_t *reservation, size_t reservation_len)
{
    if (reservation_len) reservation[0] = 0;
    if (!callback) return ENGINE_AI_TRAVERSAL_RESERVATION_ERROR;
    enum engine_ai_traversal_reservation_result (*fn)(void *, uint32_t, uint32_t, uint32_t,
        uint64_t *) =
        (enum engine_ai_traversal_reservation_result (*)(void *, uint32_t, uint32_t,
        uint32_t, uint64_t *))(uintptr_t)callback;
    return (uint32_t)fn((void *)(uintptr_t)context, traversal_id, source, destination,
                        reservation);
}

uint32_t chupa_host_ai_traversal_execute(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination, uint64_t reservation)
{
    if (!callback) return ENGINE_AI_TRAVERSAL_EXECUTION_ERROR;
    enum engine_ai_traversal_execution_result (*fn)(void *, uint32_t, uint32_t, uint32_t,
        uint64_t) =
        (enum engine_ai_traversal_execution_result (*)(void *, uint32_t, uint32_t,
        uint32_t, uint64_t))(uintptr_t)callback;
    return (uint32_t)fn((void *)(uintptr_t)context, traversal_id, source, destination,
                        reservation);
}

void chupa_host_ai_traversal_release(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint64_t reservation, uint32_t reason)
{
    if (!callback) return;
    void (*fn)(void *, uint32_t, uint64_t, enum engine_ai_traversal_release_reason) =
        (void (*)(void *, uint32_t, uint64_t, enum engine_ai_traversal_release_reason))
        (uintptr_t)callback;
    fn((void *)(uintptr_t)context, traversal_id, reservation,
       (enum engine_ai_traversal_release_reason)reason);
}

bool chupa_host_assets_read_at_raw(uint64_t callback, uint64_t context, uint64_t offset,
                                   uint64_t destination, uint64_t bytes)
{
    if (!callback) return false;
    int (*read_at)(void *, uint64_t, void *, size_t) =
        (int (*)(void *, uint64_t, void *, size_t))(uintptr_t)callback;
    return read_at((void *)(uintptr_t)context, offset, (void *)(uintptr_t)destination,
                   (size_t)bytes) != 0;
}

bool chupa_host_assets_decode_raw(uint64_t callback, uint64_t encoded, uint64_t encoded_bytes,
                                  uint64_t decoded, uint64_t decoded_bytes)
{
    if (!callback) return false;
    int (*decode)(const void *, size_t, void *, size_t) =
        (int (*)(const void *, size_t, void *, size_t))(uintptr_t)callback;
    return decode((const void *)(uintptr_t)encoded, (size_t)encoded_bytes,
                  (void *)(uintptr_t)decoded, (size_t)decoded_bytes) != 0;
}

static bool host_source_read(const struct chupa_asset_source *source, uint64_t offset,
                             unsigned char *out, size_t bytes)
{
    if (!source || !source->read_at ||
        !chupa_asset_range_valid(source->bytes, offset, bytes)) return false;
    if (bytes == 0) return true;
    if (!out) return false;
    return source->read_at(source->context, offset, out, bytes) != 0;
}

bool chupa_host_assets_media_read(uint64_t token, uint64_t offset,
                                  unsigned char *out, size_t bytes)
{
    return host_source_read((const struct chupa_asset_source *)(uintptr_t)token,
                            offset, out, bytes);
}

bool chupa_host_media_asset_read(uint64_t source, uint64_t offset,
                                 uint64_t out, uint64_t bytes)
{
    return host_source_read((const struct chupa_asset_source *)(uintptr_t)source,
                            offset, (unsigned char *)(uintptr_t)out, (size_t)bytes);
}

bool chupa_host_core_sort_after(uint64_t callback, uint64_t context,
                                uint64_t left, uint64_t right)
{
    if (!callback) return false;
    chupa_sort_after_fn after = (chupa_sort_after_fn)(uintptr_t)callback;
    return after((const void *)(uintptr_t)left, (const void *)(uintptr_t)right,
                 (void *)(uintptr_t)context);
}

bool chupa_host_entities_codec_encode(uint64_t callback, uint64_t wire, uint64_t payload)
{
    if (!callback) return false;
    int (*encode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return encode((unsigned char *)(uintptr_t)wire,
                  (const unsigned char *)(uintptr_t)payload) != 0;
}

bool chupa_host_entities_codec_decode(uint64_t callback, uint64_t payload, uint64_t wire)
{
    if (!callback) return false;
    int (*decode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return decode((unsigned char *)(uintptr_t)payload,
                  (const unsigned char *)(uintptr_t)wire) != 0;
}

uint32_t chupa_host_memory_hash_inspect(uint64_t callback, uint64_t context, uint64_t index,
                                        uint64_t *state, size_t state_len)
{
    (void)state; (void)state_len;
    if (!callback) return 1;
    chupa_hash_inspect inspect = (chupa_hash_inspect)(uintptr_t)callback;
    return (uint32_t)inspect((void *)(uintptr_t)context, (size_t)index);
}

int32_t chupa_host_surface_read_polygon(uint64_t callback, uint64_t context,
    uint32_t index, void *out, size_t out_len)
{
    if (!callback || !out || out_len < 1) return -1;
    sn_read_polygon read = (sn_read_polygon)(uintptr_t)callback;
    return (int32_t)read((void *)(uintptr_t)context, index,
                         (struct sn_polygon *)out);
}

bool chupa_host_surface_segment_clear(uint64_t callback, uint64_t context,
    float ax, float ay, float az, uint32_t ap, float bx, float by, float bz, uint32_t bp)
{
    if (!callback) return false;
    sn_segment_clear clear = (sn_segment_clear)(uintptr_t)callback;
    return clear((void *)(uintptr_t)context,
        (struct sn_point){ax, ay, az}, ap, (struct sn_point){bx, by, bz}, bp);
}

bool chupa_host_surface_jobs_clear(uint64_t callback, uint64_t context,
    uint32_t client, uint64_t token, float ax, float ay, float az, uint32_t ap,
    float bx, float by, float bz, uint32_t bp)
{
    if (!callback) return false;
    sn_jobs_segment_clear clear = (sn_jobs_segment_clear)(uintptr_t)callback;
    return clear((void *)(uintptr_t)context, client, token,
        (struct sn_point){ax, ay, az}, ap, (struct sn_point){bx, by, bz}, bp);
}

bool chupa_host_physics_bsp2d_read(uint64_t callback, uint64_t context, uint64_t index,
                                   void *out, size_t out_len)
{
    (void)out_len;
    if (!callback || !out) return false;
    chupa_bsp2d_read read = (chupa_bsp2d_read)(uintptr_t)callback;
    return read((const void *)(uintptr_t)context, (size_t)index,
                (struct chupa_bsp2d_node *)out);
}

uint64_t chupa_host_state_save(uint64_t callback, uint64_t context, uint64_t out, uint64_t capacity)
{
    if (!callback) return 0;
    size_t (*save)(void *, unsigned char *, size_t) =
        (size_t (*)(void *, unsigned char *, size_t))(uintptr_t)callback;
    return (uint64_t)save((void *)(uintptr_t)context, (unsigned char *)(uintptr_t)out,
                          (size_t)capacity);
}

bool chupa_host_state_stage(uint64_t callback, uint64_t context, uint64_t data, uint64_t bytes)
{
    if (!callback) return false;
    int (*stage)(void *, const unsigned char *, size_t) =
        (int (*)(void *, const unsigned char *, size_t))(uintptr_t)callback;
    return stage((void *)(uintptr_t)context, (const unsigned char *)(uintptr_t)data,
                 (size_t)bytes) != 0;
}

void chupa_host_state_publish(uint64_t callback, uint64_t context)
{
    if (!callback) return;
    void (*publish)(void *) = (void (*)(void *))(uintptr_t)callback;
    publish((void *)(uintptr_t)context);
}

bool chupa_host_state_validate(uint64_t callback, uint64_t context)
{
    if (!callback) return false;
    int (*validate)(const void *) = (int (*)(const void *))(uintptr_t)callback;
    return validate((const void *)(uintptr_t)context) != 0;
}
