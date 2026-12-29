/* Default synchronous host services for the native Blood host build.
 * Mirrors engine/platform/host_kit.c without requiring engine include paths
 * from inside the source_blood package. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uint32_t chupa_host_ai_behavior_tick(uint64_t callback, uint64_t context,
    uint32_t node, uint32_t leaf_id)
{
    if (!callback) return 4; /* ENGINE_AI_BEHAVIOR_ERROR */
    uint32_t (*tick)(void *, uint32_t, uint32_t) =
        (uint32_t (*)(void *, uint32_t, uint32_t))(uintptr_t)callback;
    return tick((void *)(uintptr_t)context, node, leaf_id);
}

void chupa_host_ai_behavior_cancel(uint64_t callback, uint64_t context,
    uint32_t node, uint32_t leaf_id)
{
    if (!callback) return;
    void (*cancel)(void *, uint32_t, uint32_t) =
        (void (*)(void *, uint32_t, uint32_t))(uintptr_t)callback;
    cancel((void *)(uintptr_t)context, node, leaf_id);
}

bool chupa_host_ai_behavior_relevant(uint64_t callback, uint64_t context,
    uint32_t node)
{
    if (!callback) return false;
    bool (*relevant)(void *, uint32_t) =
        (bool (*)(void *, uint32_t))(uintptr_t)callback;
    return relevant((void *)(uintptr_t)context, node);
}

struct legacy_intent_result { uint32_t outcome; uint32_t reason; };

void chupa_host_ai_intent_execute(uint64_t callback, uint64_t context,
    uint64_t intent, void *out, size_t out_len)
{
    if (!out || out_len < sizeof(struct legacy_intent_result)) return;
    struct legacy_intent_result *results =
        (struct legacy_intent_result *)out;
    results[0].outcome = 2; /* ENGINE_AI_INTENT_REJECTED */
    results[0].reason = 0;
    if (!callback) return;
    struct legacy_intent_result (*execute)(void *, const void *) =
        (struct legacy_intent_result (*)(void *, const void *))(uintptr_t)callback;
    struct legacy_intent_result result =
        execute((void *)(uintptr_t)context, (const void *)(uintptr_t)intent);
    results[0].outcome = result.outcome;
    results[0].reason = result.reason;
}

uint32_t chupa_host_ai_traversal_availability(uint64_t callback,
    uint64_t context, uint32_t traversal_id, uint32_t source,
    uint32_t destination)
{
    if (!callback) return 0;
    uint32_t (*fn)(void *, uint32_t, uint32_t, uint32_t) =
        (uint32_t (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)callback;
    return fn((void *)(uintptr_t)context, traversal_id, source, destination);
}

uint32_t chupa_host_ai_traversal_reserve(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination,
    uint64_t *reservation, size_t reservation_len)
{
    if (reservation && reservation_len) reservation[0] = 0;
    if (!callback) return 0;
    uint32_t (*fn)(void *, uint32_t, uint32_t, uint32_t, uint64_t *) =
        (uint32_t (*)(void *, uint32_t, uint32_t, uint32_t, uint64_t *))
        (uintptr_t)callback;
    return fn((void *)(uintptr_t)context, traversal_id, source, destination,
              reservation);
}

uint32_t chupa_host_ai_traversal_execute(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint32_t source, uint32_t destination,
    uint64_t reservation)
{
    if (!callback) return 0;
    uint32_t (*fn)(void *, uint32_t, uint32_t, uint32_t, uint64_t) =
        (uint32_t (*)(void *, uint32_t, uint32_t, uint32_t, uint64_t))
        (uintptr_t)callback;
    return fn((void *)(uintptr_t)context, traversal_id, source, destination,
              reservation);
}

void chupa_host_ai_traversal_release(uint64_t callback, uint64_t context,
    uint32_t traversal_id, uint64_t reservation, uint32_t reason)
{
    if (!callback) return;
    void (*fn)(void *, uint32_t, uint64_t, uint32_t) =
        (void (*)(void *, uint32_t, uint64_t, uint32_t))(uintptr_t)callback;
    fn((void *)(uintptr_t)context, traversal_id, reservation, reason);
}

bool chupa_host_assets_read_at_raw(uint64_t callback, uint64_t context,
    uint64_t offset, uint64_t destination, uint64_t bytes)
{
    if (!callback) return false;
    int (*read_at)(void *, uint64_t, void *, size_t) =
        (int (*)(void *, uint64_t, void *, size_t))(uintptr_t)callback;
    return read_at((void *)(uintptr_t)context, offset,
        (void *)(uintptr_t)destination, (size_t)bytes) != 0;
}

bool chupa_host_assets_decode_raw(uint64_t callback, uint64_t encoded,
    uint64_t encoded_bytes, uint64_t decoded, uint64_t decoded_bytes)
{
    if (!callback) return false;
    int (*decode)(const void *, size_t, void *, size_t) =
        (int (*)(const void *, size_t, void *, size_t))(uintptr_t)callback;
    return decode((const void *)(uintptr_t)encoded, (size_t)encoded_bytes,
        (void *)(uintptr_t)decoded, (size_t)decoded_bytes) != 0;
}

typedef int (*legacy_asset_read_fn)(void *, uint64_t, void *, size_t);
struct legacy_asset_source {
    legacy_asset_read_fn read_at;
    void *context;
    uint64_t bytes;
};

static bool legacy_source_read(const struct legacy_asset_source *source,
    uint64_t offset, unsigned char *out, size_t bytes)
{
    if (!source || !source->read_at || offset > source->bytes ||
        bytes > source->bytes - offset) return false;
    if (bytes == 0) return true;
    if (!out) return false;
    return source->read_at(source->context, offset, out, bytes) != 0;
}

bool chupa_host_assets_media_read(uint64_t token, uint64_t offset,
    unsigned char *out, size_t bytes)
{
    return legacy_source_read(
        (const struct legacy_asset_source *)(uintptr_t)token,
        offset, out, bytes);
}

bool chupa_host_media_asset_read(uint64_t source, uint64_t offset,
    uint64_t out, uint64_t bytes)
{
    return legacy_source_read(
        (const struct legacy_asset_source *)(uintptr_t)source,
        offset, (unsigned char *)(uintptr_t)out, (size_t)bytes);
}

bool chupa_host_core_sort_after(uint64_t callback, uint64_t context,
    uint64_t left, uint64_t right)
{
    if (!callback) return false;
    bool (*after)(const void *, const void *, void *) =
        (bool (*)(const void *, const void *, void *))(uintptr_t)callback;
    return after((const void *)(uintptr_t)left, (const void *)(uintptr_t)right,
                 (void *)(uintptr_t)context);
}

bool chupa_host_entities_codec_encode(uint64_t callback, uint64_t wire,
    uint64_t payload)
{
    if (!callback) return false;
    int (*encode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return encode((unsigned char *)(uintptr_t)wire,
                  (const unsigned char *)(uintptr_t)payload) != 0;
}

bool chupa_host_entities_codec_decode(uint64_t callback, uint64_t payload,
    uint64_t wire)
{
    if (!callback) return false;
    int (*decode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return decode((unsigned char *)(uintptr_t)payload,
                  (const unsigned char *)(uintptr_t)wire) != 0;
}

uint32_t chupa_host_memory_hash_inspect(uint64_t callback, uint64_t context,
    uint64_t index, uint64_t *state, size_t state_len)
{
    (void)state; (void)state_len;
    if (!callback) return 1;
    uint32_t (*inspect)(void *, size_t) =
        (uint32_t (*)(void *, size_t))(uintptr_t)callback;
    return inspect((void *)(uintptr_t)context, (size_t)index);
}

int32_t chupa_host_surface_read_polygon(uint64_t callback, uint64_t context,
    uint32_t index, void *out, size_t out_len)
{
    if (!callback || !out || out_len < 1) return -1;
    int32_t (*read)(void *, uint32_t, void *) =
        (int32_t (*)(void *, uint32_t, void *))(uintptr_t)callback;
    return read((void *)(uintptr_t)context, index, out);
}

struct legacy_point { float x, y, z; };

bool chupa_host_surface_segment_clear(uint64_t callback, uint64_t context,
    float ax, float ay, float az, uint32_t ap,
    float bx, float by, float bz, uint32_t bp)
{
    if (!callback) return false;
    bool (*clear)(void *, struct legacy_point, uint32_t,
                  struct legacy_point, uint32_t) =
        (bool (*)(void *, struct legacy_point, uint32_t,
                  struct legacy_point, uint32_t))(uintptr_t)callback;
    return clear((void *)(uintptr_t)context,
        (struct legacy_point){ax, ay, az}, ap,
        (struct legacy_point){bx, by, bz}, bp);
}

bool chupa_host_surface_jobs_clear(uint64_t callback, uint64_t context,
    uint32_t client, uint64_t token, float ax, float ay, float az, uint32_t ap,
    float bx, float by, float bz, uint32_t bp)
{
    if (!callback) return false;
    bool (*clear)(void *, uint32_t, uint64_t, struct legacy_point, uint32_t,
                  struct legacy_point, uint32_t) =
        (bool (*)(void *, uint32_t, uint64_t, struct legacy_point, uint32_t,
                  struct legacy_point, uint32_t))(uintptr_t)callback;
    return clear((void *)(uintptr_t)context, client, token,
        (struct legacy_point){ax, ay, az}, ap,
        (struct legacy_point){bx, by, bz}, bp);
}

bool chupa_host_physics_bsp2d_read(uint64_t callback, uint64_t context,
    uint64_t index, void *out, size_t out_len)
{
    (void)out_len;
    if (!callback || !out) return false;
    bool (*read)(const void *, size_t, void *) =
        (bool (*)(const void *, size_t, void *))(uintptr_t)callback;
    return read((const void *)(uintptr_t)context, (size_t)index, out);
}

uint64_t chupa_host_state_save(uint64_t callback, uint64_t context,
    uint64_t out, uint64_t capacity)
{
    if (!callback) return 0;
    size_t (*save)(void *, unsigned char *, size_t) =
        (size_t (*)(void *, unsigned char *, size_t))(uintptr_t)callback;
    return (uint64_t)save((void *)(uintptr_t)context,
        (unsigned char *)(uintptr_t)out, (size_t)capacity);
}

bool chupa_host_state_stage(uint64_t callback, uint64_t context,
    uint64_t data, uint64_t bytes)
{
    if (!callback) return false;
    int (*stage)(void *, const unsigned char *, size_t) =
        (int (*)(void *, const unsigned char *, size_t))(uintptr_t)callback;
    return stage((void *)(uintptr_t)context,
        (const unsigned char *)(uintptr_t)data, (size_t)bytes) != 0;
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
