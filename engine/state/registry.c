#include "registry.h"
#include "../assets/content_bytes.h"
#include "../serialization/crc32.h"

int chupa_state_init(struct chupa_state *state, const struct chupa_region *regions, size_t count)
{
    if (!state) return 0;
    *state = (struct chupa_state){0};
    if (!regions || !count || count > CHUPA_STATE_LIMIT) return 0;
    for (size_t i = 0; i < count; ++i) {
        const struct chupa_region *r = &regions[i];
        if (!r->id || !r->version || !r->stage || !r->publish) return 0;
        for (size_t j = 0; j < i; ++j) if (regions[j].id == r->id) return 0;
    }
    state->regions = regions;
    state->count = count;
    return 1;
}

int chupa_state_stage(struct chupa_state *state, const struct chupa_region_view *views, size_t count)
{
    if (!state) return 0;
    state->ready = 0;
    if (!views || !count || count != state->count) return 0;
    for (size_t i = 0; i < count; ++i) {
        const struct chupa_region *r = &state->regions[i];
        size_t j = 0;
        while (j < count && views[j].id != r->id) ++j;
        if (j == count || views[j].version != r->version || !views[j].data || !views[j].bytes ||
            !r->stage(r->context, views[j].data, views[j].bytes)) return 0;
    }
    if (state->validate && !state->validate(state->validation_context)) return 0;
    state->ready = 1;
    return 1;
}

int chupa_state_publish(struct chupa_state *state)
{
    if (!state || !state->ready) return 0;
    state->ready = 0;
    for (size_t i = 0; i < state->count; ++i) {
        const struct chupa_region *r = &state->regions[i];
        r->publish(r->context);
    }
    return 1;
}

static void put32(unsigned char *out, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) out[i] = (unsigned char)(value >> (8 * i));
}

static uint32_t checksum(const unsigned char *in, size_t bytes)
{
    return chupa_crc32_update(chupa_crc32_begin(), in, bytes) ^ UINT32_MAX;
}

size_t chupa_state_save(const struct chupa_state *state, unsigned char *out, size_t capacity)
{
    if (!state || !state->count || !out || capacity < 8) return 0;
    memcpy(out, "CST1", 4);
    size_t at = 4;
    for (size_t i = 0; i < state->count; ++i) {
        const struct chupa_region *r = &state->regions[i];
        if (!r->save || capacity - at < 16) return 0;
        size_t room = capacity - at - 16;
        size_t length = r->save(r->context, out + at + 12, room);
        if (!length || length > room || length > UINT32_MAX) return 0;
        put32(out + at, r->id);
        put32(out + at + 4, r->version);
        put32(out + at + 8, (uint32_t)length);
        at += 12 + length;
    }
    put32(out + at, checksum(out, at));
    return at + 4;
}

int chupa_state_restore(struct chupa_state *state, const unsigned char *in, size_t bytes)
{
    if (!state) return 0;
    state->ready = 0;
    if (!state->count || !in || bytes < 8 || memcmp(in, "CST1", 4) ||
        checksum(in, bytes - 4) != content_u32le(in + bytes - 4)) return 0;
    struct chupa_region_view views[CHUPA_STATE_LIMIT];
    size_t at = 4;
    for (size_t i = 0; i < state->count; ++i) {
        if (bytes - at < 16) return 0;
        size_t length = content_u32le(in + at + 8);
        if (length > bytes - at - 16) return 0;
        views[i] = (struct chupa_region_view){content_u32le(in + at), content_u32le(in + at + 4),
                                              in + at + 12, length};
        at += 12 + length;
    }
    return at == bytes - 4 && chupa_state_stage(state, views, state->count) && chupa_state_publish(state);
}
