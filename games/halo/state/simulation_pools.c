#include "simulation_pools.h"
#include "../gameplay/devices/device_group.h"
#include "../../../engine/assets/content_bytes.h"
#include "../../../engine/serialization/schema.h"

static const struct chupa_field group_fields[] = {
    {offsetof(struct device_group_datum, flags)-2, 2},
    {offsetof(struct device_group_datum, actual_value)-2, 4}
};
/* The two unused bytes between generation and definition are never saved. */
static const struct chupa_field definition_fields[] = {{2, 4}};
static const struct chupa_field widget_fields[] = {{0, 2}, {2, 4}, {6, 4}};
static const struct chupa_schema widgets = {widget_fields, 3, 10, 10};
static const struct chupa_schema groups = {group_fields, 2, 6, 6};
static const struct chupa_schema definitions = {definition_fields, 1, 6, 4};

static int group_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&groups, out, in) && content_u16le(out) <= 7;
}

static int group_decode(unsigned char *out, const unsigned char *in)
{
    return content_u16le(in) <= 7 && chupa_schema_decode(&groups, out, in);
}

static int definition_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&definitions, out, in) && content_u32le(out) != UINT32_MAX;
}

static int definition_decode(unsigned char *out, const unsigned char *in)
{
    return content_u32le(in) != UINT32_MAX && chupa_schema_decode(&definitions, out, in);
}

static int widget_valid(const unsigned char *wire)
{
    return content_u16le(wire) < HALO_WIDGET_TYPES && content_u32le(wire+2) != UINT32_MAX;
}

static int widget_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&widgets, out, in) && widget_valid(out);
}

static int widget_decode(unsigned char *out, const unsigned char *in)
{
    return widget_valid(in) && chupa_schema_decode(&widgets, out, in);
}

const struct chupa_datum_codec halo_widget_codec = {5, 10, 12, widget_encode, widget_decode};
const struct chupa_datum_codec halo_group_codec = {
    1, 6, sizeof(struct device_group_datum), group_encode, group_decode
};
const struct chupa_datum_codec halo_volume_codec = {3, 4, 8, definition_encode, definition_decode};
const struct chupa_datum_codec halo_lightning_codec = {4, 4, 8, definition_encode, definition_decode};

static size_t pool_save(void *context, unsigned char *out, size_t capacity)
{
    struct halo_pool_region *r = context;
    return chupa_datum_save(r->live, r->codec, out, capacity);
}

static int pool_stage(void *context, const unsigned char *in, size_t bytes)
{
    struct halo_pool_region *r = context;
    return chupa_datum_stage(&r->candidate, r->codec, in, bytes);
}

void halo_pool_publish(void *context)
{
    struct halo_pool_region *r = context;
    unsigned char *rows = r->live->records;
    memcpy(rows, r->candidate.records, (size_t)r->candidate.capacity * r->candidate.stride);
    *r->live = r->candidate;
    r->live->records = rows;
}

/* Script globals use the same four-byte projection as definitions but
 * every bit pattern is meaningful, including NONE, NaN and signed zero. */
static int global_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&definitions, out, in);
}

static int global_decode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_decode(&definitions, out, in);
}

static const struct chupa_datum_codec global_codec = {0x31475348, 4, 8, global_encode, global_decode};

static int globals_stage(void *context, const unsigned char *in, size_t bytes)
{
    struct halo_pool_region *r = context;
    const struct chupa_datum_pool *live = r->live, *candidate = &r->candidate;
    /* Designators index the map's fixed global slots. A valid DPM1 pool
     * with a different slot set would silently retarget suspended calls. */
    if (!pool_stage(r, in, bytes) || candidate->live != live->live || candidate->end != live->end ||
        candidate->next != live->next || candidate->cursor != live->cursor) return 0;
    for (unsigned i = 0; i < live->end; ++i) {
        size_t offset = i * live->stride;
        if (memcmp(candidate->records+offset, live->records+offset, 2)) return 0;
    }
    return 1;
}

int halo_globals_region(struct chupa_region *region, struct halo_pool_region *globals,
                        struct chupa_datum_pool *live, unsigned char *scratch, size_t bytes)
{
    if (!region || !globals || !live || !live->records || live->stride != global_codec.stride ||
        live->records == scratch || !chupa_datum_init(&globals->candidate, scratch, bytes,
            live->capacity, live->stride, 1)) return 0;
    globals->live = live;
    globals->codec = &global_codec;
    *region = (struct chupa_region){global_codec.schema, 1, globals, pool_save, globals_stage, halo_pool_publish};
    return 1;
}

/* Widgets own disjoint, singly linked chains. Only migrated child pools can
 * be checked here; object roots, flags, antennas and glow remain external. */
int halo_pool_links_valid(const void *context)
{
    const struct halo_pool_region *pools = context;
    const struct chupa_datum_pool *nodes = &pools[HALO_WIDGETS].candidate;
    if (nodes->capacity > HALO_WIDGET_LIMIT) return 0;
    enum { INCOMING = 1, OWNS_VOLUME = 2, OWNS_LIGHTNING = 4 };
    unsigned char marks[HALO_WIDGET_LIMIT] = {0};
    for (unsigned i = 0; i < nodes->end; ++i) {
        const unsigned char *row = nodes->records + i*nodes->stride;
        if (!content_s16(row)) continue;
        int type = content_s16(row+2);
        uint32_t child = content_u32(row+4), next = content_u32(row+8);
        if (type == HALO_WIDGET_VOLUME || type == HALO_WIDGET_LIGHTNING) {
            unsigned pool = type == HALO_WIDGET_VOLUME ? HALO_VOLUMES : HALO_LIGHTNINGS;
            unsigned bit = type == HALO_WIDGET_VOLUME ? OWNS_VOLUME : OWNS_LIGHTNING;
            unsigned slot = chupa_entity_slot(child);
            if (slot >= HALO_WIDGET_LIMIT || (marks[slot] & bit) ||
                !chupa_datum_get(&pools[pool].candidate, child)) return 0;
            marks[slot] |= bit;
        }
        if (next != UINT32_MAX) {
            unsigned slot = chupa_entity_slot(next);
            if (!chupa_datum_get(nodes, next) || (marks[slot] & INCOMING)) return 0;
            marks[slot] |= INCOMING;
        }
    }
    /* With at most one incoming edge, cycles have no head and cannot be
     * reached from another chain. Count all rows reachable from heads. */
    unsigned visited = 0;
    for (unsigned i = 0; i < nodes->end; ++i) {
        const unsigned char *row = nodes->records + i*nodes->stride;
        if (!content_s16(row) || (marks[i] & INCOMING)) continue;
        while (row) {
            if (++visited > nodes->live) return 0;
            row = chupa_datum_get(nodes, content_u32(row+8));
        }
    }
    return visited == nodes->live;
}

int halo_pool_regions(struct chupa_state *state, struct chupa_region regions[HALO_POOL_COUNT],
                      struct halo_pool_region pools[HALO_POOL_COUNT])
{
    if (!state || !regions || !pools || pools[HALO_GROUPS].codec != &halo_group_codec ||
        pools[HALO_VOLUMES].codec != &halo_volume_codec || pools[HALO_LIGHTNINGS].codec != &halo_lightning_codec ||
        pools[HALO_WIDGETS].codec != &halo_widget_codec) return 0;
    for (unsigned i = 0; i < HALO_POOL_COUNT; ++i) {
        struct halo_pool_region *r = pools+i;
        if (!r->live || !r->live->records || !r->candidate.records ||
            r->live->records == r->candidate.records || r->live->capacity != r->candidate.capacity ||
            r->live->stride != r->candidate.stride || r->live->stride != r->codec->stride) return 0;
        regions[i] = (struct chupa_region){r->codec->schema, 1, r, pool_save, pool_stage, halo_pool_publish};
    }
    if (!chupa_state_init(state, regions, HALO_POOL_COUNT)) return 0;
    state->validate = halo_pool_links_valid;
    state->validation_context = pools;
    return 1;
}

/* Historical rows have the logical payload right-aligned.
 * The row position supplies the slot half of the full handle. */
int halo_pool_capture(const struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                      void *slot, size_t size)
{
    unsigned char *image = slot;
    if (!image || !p->records || !p->next || p->stride != codec->stride || p->stride < 2 ||
        codec->bytes > p->stride-2 || size != HALO_DATUM_HEADER + (size_t)p->stride*p->capacity) return 0;
    uint16_t counts[] = {p->cursor, p->end, p->live, p->next};
    memcpy(image + HALO_DATUM_COUNTS, counts, sizeof(counts));
    memset(image + HALO_DATUM_HEADER, 0, size - HALO_DATUM_HEADER);
    int32_t start = 0;
    for (unsigned i = 0; i < p->live; ++i) {
        uint32_t handle = chupa_datum_scan(p, start, 1);
        const unsigned char *src = chupa_datum_get(p, handle);
        if (!src) return 0;
        unsigned char *row = image + HALO_DATUM_HEADER + p->stride*chupa_entity_slot(handle);
        memcpy(row, src, 2);
        if (!codec->encode(row + p->stride - codec->bytes, src + 2)) return 0;
        start = chupa_entity_slot(handle) + 1;
    }
    return 1;
}

int halo_pool_stage(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                    const void *slot, size_t size)
{
    const unsigned char *image = slot;
    if (!image || !p->records || p->stride != codec->stride || p->stride < 2 ||
        codec->bytes > p->stride-2 || size != HALO_DATUM_HEADER + (size_t)p->stride*p->capacity) return 0;
    uint16_t counts[4];
    memcpy(counts, image + HALO_DATUM_COUNTS, sizeof(counts));
    if (counts[0] > counts[2] || counts[2] > counts[1] || counts[1] > p->capacity || !counts[3])
        return 0;
    chupa_datum_reset(p, counts[3]);
    for (unsigned i = 0; i < p->capacity; ++i) {
        const unsigned char *row = image + HALO_DATUM_HEADER + p->stride*i;
        uint16_t id = content_u16le(row);
        if (!id) {
            if (i < counts[0]) return 0;
            continue;
        }
        uint32_t handle = chupa_entity_handle(i, id);
        if (chupa_datum_new_at(p, handle) != handle ||
            !codec->decode(p->records + p->stride*i + 2, row + p->stride - codec->bytes)) return 0;
    }
    p->cursor = counts[0];
    p->next = counts[3];
    return p->end == counts[1] && p->live == counts[2];
}
