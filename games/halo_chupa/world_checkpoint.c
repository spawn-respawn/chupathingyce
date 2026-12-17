#include "world_checkpoint.h"
#include "../../engine/assets/content_bytes.h"
#include "../../engine/serialization/datum_checkpoint.h"
#include "../../engine/serialization/schema.h"

/* DPM1 owns the first two bytes (generation). Project only named fields. */
#define FIELD(type, name) {offsetof(struct type, name) - 2, sizeof(((struct type *)0)->name)}
static const struct chupa_field group_fields[] = {
    FIELD(device_group_datum, flags), FIELD(device_group_datum, actual_value)
};
static const struct chupa_field header_fields[] = {
    FIELD(halo_object_header, flags), FIELD(halo_object_header, type),
    FIELD(halo_object_header, cluster), FIELD(halo_object_header, size)
};
#undef FIELD

static const struct chupa_schema group_schema = {group_fields, 2, sizeof(struct device_group_datum)-2, 6};
static const struct chupa_schema header_schema = {header_fields, 4, sizeof(struct halo_object_header)-2, 6};

static int group_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&group_schema, out, in) && content_u16le(out) <= 7;
}

static int group_decode(unsigned char *out, const unsigned char *in)
{
    return content_u16le(in) <= 7 && chupa_schema_decode(&group_schema, out, in);
}

static int header_encode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_encode(&header_schema, out, in);
}

static int header_decode(unsigned char *out, const unsigned char *in)
{
    return chupa_schema_decode(&header_schema, out, in);
}

static const struct chupa_datum_codec group_codec = {
    1, 6, sizeof(struct device_group_datum), group_encode, group_decode
};
static const struct chupa_datum_codec header_codec = {
    2, 6, sizeof(struct halo_object_header), header_encode, header_decode
};

static size_t groups_save(void *context, unsigned char *out, size_t size)
{
    struct halo_checkpoint *c = context;
    return chupa_datum_save(&c->groups->pool, &group_codec, out, size);
}

static int groups_stage(void *context, const unsigned char *in, size_t size)
{
    struct halo_checkpoint *c = context;
    return chupa_datum_restore(&c->staged_groups.pool, &group_codec, in, size, c->scratch, c->scratch_bytes);
}

static void groups_publish(void *context)
{
    struct halo_checkpoint *c = context;
    device_group_publish(c->groups, &c->staged_groups);
}

static void put32(unsigned char *out, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) out[i] = (unsigned char)(value >> (8 * i));
}

/* Header stream length, DPM1 headers, then (owner, logical bytes) in slot
 * order. Sizes come from validated headers. No holes, padding or addresses. */
static size_t objects_save(void *context, unsigned char *out, size_t size)
{
    const struct halo_object_store *s = ((struct halo_checkpoint *)context)->objects;
    if (size < 4) return 0;
    size_t length = chupa_datum_save(&s->headers, &header_codec, out + 4, size - 4);
    if (!length || length > UINT32_MAX) return 0;
    put32(out, (uint32_t)length);
    size_t at = 4 + length;
    for (int32_t start = 0; start < s->headers.end;) {
        uint32_t owner = chupa_datum_scan(&s->headers, start, 1);
        const struct halo_object_header *h = chupa_datum_get(&s->headers, owner);
        uint32_t bytes;
        const void *data = chupa_block_get(&s->blocks, owner, &bytes);
        if (!h || !data || bytes != h->size || size - at < 4u + h->size) return 0;
        put32(out + at, owner);
        memcpy(out + at + 4, data, bytes);
        at += 4u + bytes;
        start = chupa_entity_slot(owner) + 1;
    }
    return at;
}

static int objects_stage(void *context, const unsigned char *in, size_t size)
{
    struct halo_checkpoint *c = context;
    struct halo_object_store *s = c->staged_objects;
    struct chupa_block_pool *p = &s->blocks;
    if (size < 4) return 0;
    size_t length = content_u32le(in);
    if (length > size - 4 || !chupa_datum_restore(&s->headers, &header_codec, in + 4, length,
                                                  c->scratch, c->scratch_bytes) ||
        !chupa_blocks_init(p, p->bytes, p->capacity, p->slots, p->count)) return 0;
    size_t at = 4 + length;
    for (int32_t start = 0; start < s->headers.end;) {
        uint32_t owner = chupa_datum_scan(&s->headers, start, 1);
        const struct halo_object_header *h = chupa_datum_get(&s->headers, owner);
        if (!h || size - at < 4u + h->size || content_u32le(in + at) != owner ||
            !chupa_block_allocate(p, owner, h->size)) return 0;
        memcpy(chupa_block_get(p, owner, NULL), in + at + 4, h->size);
        at += 4u + h->size;
        start = chupa_entity_slot(owner) + 1;
    }
    return at == size;
}

static void objects_publish(void *context)
{
    struct halo_checkpoint *c = context;
    struct halo_object_store old = *c->objects;
    *c->objects = *c->staged_objects;
    *c->staged_objects = old;
}

int halo_checkpoint_init(struct halo_checkpoint *c, struct device_group_store *groups,
                         struct halo_object_store *objects, struct halo_object_store *candidate,
                         void *scratch, size_t scratch_bytes)
{
    if (!c || !groups || !objects || !candidate || !scratch ||
        groups->pool.records != (unsigned char *)groups->rows ||
        objects->headers.records == candidate->headers.records ||
        objects->blocks.bytes == candidate->blocks.bytes || objects->blocks.slots == candidate->blocks.slots ||
        objects->headers.capacity != candidate->headers.capacity ||
        objects->blocks.capacity != candidate->blocks.capacity ||
        scratch_bytes < sizeof(groups->rows) ||
        scratch_bytes < objects->headers.capacity * sizeof(struct halo_object_header)) return 0;
    c->groups = groups;
    c->objects = objects;
    c->staged_objects = candidate;
    c->scratch = scratch;
    c->scratch_bytes = scratch_bytes;
    c->regions[0] = (struct chupa_region){1, 1, c, groups_save, groups_stage, groups_publish};
    c->regions[1] = (struct chupa_region){2, 1, c, objects_save, objects_stage, objects_publish};
    return device_group_store_open(&c->staged_groups, 1) && chupa_state_init(&c->state, c->regions, 2);
}
