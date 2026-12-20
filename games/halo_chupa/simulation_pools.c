#include "simulation_pools.h"
#include "../halo/gameplay/devices/device_group.h"
#include "../../engine/assets/content_bytes.h"
#include "../../engine/serialization/schema.h"

static const struct chupa_field group_fields[] = {
    {offsetof(struct device_group_datum, flags)-2, 2},
    {offsetof(struct device_group_datum, actual_value)-2, 4}
};
/* The two unused bytes between generation and definition are never saved. */
static const struct chupa_field volume_fields[] = {{2, 4}};
static const struct chupa_schema groups = {group_fields, 2, 6, 6};
static const struct chupa_schema volumes = {volume_fields, 1, 6, 4};

static int group_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&groups, out, in) && content_u16le(out) <= 7;
}

static int group_decode(unsigned char *out, const unsigned char *in)
{
    return content_u16le(in) <= 7 && chupa_schema_decode(&groups, out, in);
}

static int volume_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&volumes, out, in) && content_u32le(out) != UINT32_MAX;
}

static int volume_decode(unsigned char *out, const unsigned char *in)
{
    return content_u32le(in) != UINT32_MAX && chupa_schema_decode(&volumes, out, in);
}

const struct chupa_datum_codec halo_group_codec = {
    1, 6, sizeof(struct device_group_datum), group_encode, group_decode
};
const struct chupa_datum_codec halo_volume_codec = {3, 4, 8, volume_encode, volume_decode};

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

int halo_pool_regions(struct chupa_state *state, struct chupa_region regions[2],
                      struct halo_pool_region pools[2])
{
    if (!state || !regions || !pools || pools[0].codec != &halo_group_codec ||
        pools[1].codec != &halo_volume_codec) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        struct halo_pool_region *r = pools+i;
        if (!r->live || !r->live->records || !r->candidate.records ||
            r->live->records == r->candidate.records || r->live->capacity != r->candidate.capacity ||
            r->live->stride != r->candidate.stride || r->live->stride != r->codec->stride) return 0;
        regions[i] = (struct chupa_region){r->codec->schema, 1, r, pool_save, pool_stage, halo_pool_publish};
    }
    return chupa_state_init(state, regions, 2);
}

/* Both historical rows are eight bytes with the logical payload right-aligned.
 * The row position supplies the slot half of the full handle. */
int halo_pool_capture(const struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                      void *slot, size_t size)
{
    unsigned char *image = slot;
    if (!image || !p->records || !p->next || p->stride != 8 || codec->stride != 8 ||
        codec->bytes > 6 || size != HALO_DATUM_HEADER + 8u*p->capacity) return 0;
    uint16_t counts[] = {p->cursor, p->end, p->live, p->next};
    memcpy(image + HALO_DATUM_COUNTS, counts, sizeof(counts));
    memset(image + HALO_DATUM_HEADER, 0, size - HALO_DATUM_HEADER);
    int32_t start = 0;
    for (unsigned i = 0; i < p->live; ++i) {
        uint32_t handle = chupa_datum_scan(p, start, 1);
        const unsigned char *src = chupa_datum_get(p, handle);
        if (!src) return 0;
        unsigned char *row = image + HALO_DATUM_HEADER + 8u*chupa_entity_slot(handle);
        memcpy(row, src, 2);
        if (!codec->encode(row + 8 - codec->bytes, src + 2)) return 0;
        start = chupa_entity_slot(handle) + 1;
    }
    return 1;
}

int halo_pool_stage(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                    const void *slot, size_t size)
{
    const unsigned char *image = slot;
    if (!image || !p->records || p->stride != 8 || codec->stride != 8 ||
        codec->bytes > 6 || size != HALO_DATUM_HEADER + 8u*p->capacity) return 0;
    uint16_t counts[4];
    memcpy(counts, image + HALO_DATUM_COUNTS, sizeof(counts));
    if (counts[0] > counts[2] || counts[2] > counts[1] || counts[1] > p->capacity || !counts[3])
        return 0;
    chupa_datum_reset(p, counts[3]);
    for (unsigned i = 0; i < p->capacity; ++i) {
        const unsigned char *row = image + HALO_DATUM_HEADER + 8u*i;
        uint16_t id = content_u16le(row);
        if (!id) {
            if (i < counts[0]) return 0;
            continue;
        }
        uint32_t handle = chupa_entity_handle(i, id);
        if (chupa_datum_new_at(p, handle) != handle ||
            !codec->decode(p->records + 8u*i + 2, row + 8 - codec->bytes)) return 0;
    }
    p->cursor = counts[0];
    p->next = counts[3];
    return p->end == counts[1] && p->live == counts[2];
}
