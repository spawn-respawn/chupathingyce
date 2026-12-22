/* HOB1: same-map object region. Slots are implicit in handles, physical
 * order in record order. Offsets retain holes, not the bytes in them.
 * The disjoint input is the payload staging area until all checks pass. */
#ifdef CHUPA_SHELL
#include "object_fields.inl"
#include "simulation_pools.h"
#include "map_arrays.h"
#include "ai/actors.h"
#include "../../../engine/serialization/crc32.h"

struct hob_header {
    byte magic[4];
    uint16_t cursor, end, live, next;
};
struct hob_record {
    uint32_t owner, offset;
    byte flags, type;
    int16_t cluster;
    uint16_t nodes, reserved;
};
typedef char hob_layout_check[sizeof(struct hob_header) == 12 && sizeof(struct hob_record) == 16 &&
    sizeof(real_matrix4x3) == 52 && sizeof(real_orientation) == 32 ? 1 : -1];

struct hob_entry {
    struct hob_record record;
    uint32_t parent, child, sibling, widget;
    uint32_t actor, swarm, next_unit, prev_unit;
    uint16_t size, fixed;
    byte attached, visited;
};
/* Reused at simulation barriers. Never part of authoritative state. */
static struct hob_entry hob_entries[MAXIMUM_OBJECTS_PER_MAP];

struct hob_stream {
    byte *out;
    const byte *in;
    size_t pos, limit;
};

static int hob_transfer(struct hob_stream *s, void *field, size_t bytes)
{
    if (bytes > s->limit - s->pos) return 0;
    if (s->out) memcpy(s->out+s->pos, field, bytes);
    else memcpy(field, s->in+s->pos, bytes);
    s->pos += bytes;
    return 1;
}

static int hob_part(struct hob_stream *s, byte *data, const struct object_field *fields, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
        if (!hob_transfer(s, data+fields[i].offset, fields[i].bytes)) return 0;
    return 1;
}

/* Equipment, sound scenery and placeholders have reserved storage but no
 * additional gameplay fields. Garbage uses just the lifetime after item. */
static int hob_fixed(struct hob_stream *s, byte *data, unsigned type)
{
#define PART(name, offset) hob_part(s, data+(offset), name##_fields, NUMBEROF(name##_fields))
    if (!PART(object, 0)) return 0;
    if (TEST_FLAG(_object_mask_unit, type) && !PART(unit, offsetof(struct unit_datum, unit))) return 0;
    if ((TEST_FLAG(_object_mask_item, type) || type == _object_type_projectile) &&
        !PART(item, offsetof(struct item_datum, item))) return 0;
    if (TEST_FLAG(_object_mask_device, type) && !PART(device, offsetof(struct device_datum, device))) return 0;
    switch (type) {
    case _object_type_biped: return PART(biped, offsetof(struct biped_datum, biped));
    case _object_type_vehicle: return PART(vehicle, offsetof(struct vehicle_datum, vehicle));
    case _object_type_weapon: return PART(weapon, offsetof(struct weapon_datum, weapon));
    case _object_type_projectile: return PART(projectile, offsetof(struct projectile_datum, projectile));
    case _object_type_machine: return PART(machine, offsetof(struct machine_datum, machine));
    case _object_type_control: return PART(control, offsetof(struct control_datum, control));
    case _object_type_light_fixture: return PART(light_fixture, offsetof(struct light_fixture_datum, light_fixture));
    case _object_type_garbage: return hob_transfer(s, data+offsetof(struct garbage_datum, lifetime_ticks), 2);
    case _object_type_scenery: return hob_transfer(s, data+offsetof(struct scenery_datum, flags), 4);
    case _object_type_equipment: case _object_type_placeholder: case _object_type_sound_scenery: return 1;
    default: return 0;
    }
#undef PART
}

/* These three blocks are appended in this exact order by object_new. */
static int hob_shape(struct hob_entry *e)
{
    unsigned type = e->record.type, count = e->record.nodes;
    if (type >= NUMBER_OF_OBJECT_TYPES || !count) return 0;
    static const uint16_t sizes[] = {0x480, 0x47c, 0x27c, 0x1f4, 0x1f4, 0x228,
                                     0x1a8, 0x1d8, 0x1cc, 0x1dc, 0x1fc, 0x1a8};
    if (type >= NUMBEROF(sizes) || sizes[type] != object_type_definition_get(type)->game_datum_size) return 0;
    unsigned fixed = sizes[type];
    unsigned matrices = count * sizeof(real_matrix4x3);
    unsigned orientations = TEST_FLAG(_object_mask_cannot_interpolate, type) ? 0 : count * sizeof(real_orientation);
    unsigned size = fixed + matrices + 2*orientations;
    if (fixed < sizeof(struct object_datum) || fixed > sizeof(struct biped_datum) || size > INT16_MAX) return 0;
    e->size = size;
    e->fixed = fixed;
    return 1;
}

static int hob_references(const struct hob_entry *e, struct object_datum *object, int save)
{
    unsigned fixed = e->fixed, matrices = e->record.nodes * sizeof(real_matrix4x3);
    unsigned orientations = (e->size - fixed - matrices)/2;
    struct object_header_block_reference m = {matrices, fixed}, a = {0}, b = {0};
    if (orientations) {
        a.size = b.size = orientations;
        a.offset = fixed + matrices;
        b.offset = a.offset + orientations;
    }
    if (save) return !memcmp(&object->object.node_matrices, &m, sizeof(m)) &&
        !memcmp(&object->object.node_orientations, &a, sizeof(a)) &&
        !memcmp(&object->object.original_node_orientations, &b, sizeof(b));
    object->object.node_matrices = m;
    object->object.node_orientations = a;
    object->object.original_node_orientations = b;
    return 1;
}

static int hob_exists(uint32_t id)
{
    unsigned i = chupa_entity_slot(id);
    return id && i < MAXIMUM_OBJECTS_PER_MAP && hob_entries[i].record.owner == id;
}

/* Validate only current AI ownership. Damage attribution, old targets and
 * other historical handles are allowed to outlive the referenced object. */
static int hob_actor_links(unsigned end, const struct chupa_datum_pool *actors)
{
    unsigned linked = 0, claimed = 0;
    for (unsigned i = 0; i < end; ++i) {
        const struct hob_entry *e = hob_entries+i;
        if (!e->record.owner || !TEST_FLAG(_object_mask_unit, e->record.type)) continue;
        if (e->actor != UINT32_MAX && e->swarm != UINT32_MAX) return 0;
        if (e->actor != UINT32_MAX || e->swarm != UINT32_MAX) ++linked;
    }
    for (unsigned j = 0; j < actors->end; ++j) {
        const struct actor_datum *actor = (const void *)(actors->records + j*actors->stride);
        if (!actor->identifier) continue;
        uint32_t owner = chupa_entity_handle(j, actor->identifier);
        if (!actor->meta.swarm) {
            uint32_t id = actor->meta.unit_index;
            if (id == UINT32_MAX) continue;
            if (!hob_exists(id)) return 0;
            const struct hob_entry *unit = hob_entries+chupa_entity_slot(id);
            if (!TEST_FLAG(_object_mask_unit, unit->record.type) || unit->actor != owner) return 0;
            ++claimed;
            continue;
        }
        uint32_t id = actor->meta.swarm_unit_index, previous = UINT32_MAX;
        if ((unsigned)actor->meta.swarm_unit_count > end) return 0;
        for (int n = 0; n < actor->meta.swarm_unit_count; ++n) {
            if (!hob_exists(id)) return 0;
            const struct hob_entry *unit = hob_entries+chupa_entity_slot(id);
            if (!TEST_FLAG(_object_mask_unit, unit->record.type) || unit->swarm != owner ||
                unit->prev_unit != previous) return 0;
            ++claimed;
            previous = id;
            id = unit->next_unit;
        }
        if (id != UINT32_MAX) return 0;
    }
    return linked == claimed;
}

/* Actor chains and active caches can have different orders after
 * swap-delete. The cache validator proves uniqueness and equal counts;
 * require every member to belong to the same actor, not the same index. */
static int hob_swarm_links(const struct chupa_datum_pool *swarms)
{
    for (unsigned i = 0; i < swarms->end; ++i) {
        const struct swarm_datum *s = (const void *)(swarms->records + i*swarms->stride);
        if (!s->identifier) continue;
        if ((unsigned)s->unit_count > NUMBEROF(s->unit_indices)) return 0;
        for (int j = 0; j < s->unit_count; ++j) {
            uint32_t id = s->unit_indices[j];
            if (!hob_exists(id)) return 0;
            const struct hob_entry *e = hob_entries + chupa_entity_slot(id);
            if (!TEST_FLAG(_object_mask_unit, e->record.type) || e->swarm != (uint32_t)s->actor_index) return 0;
        }
    }
    return 1;
}

static int hob_live_actor_links(unsigned end)
{
    const struct data_array *a = halo_map_arrays[HALO_ACTORS].live;
    if (!a) return 0;
    const struct chupa_datum_pool actors = {(byte *)(a+1), a->size, a->maximum_count,
        a->first_free_absolute_index, a->valid ? a->count : 0, a->actual_count, a->next_identifier};
    const struct data_array *s = halo_map_arrays[HALO_SWARMS].live;
    if (!s) return 0;
    const struct chupa_datum_pool swarms = {(byte *)(s+1), s->size, s->maximum_count,
        s->first_free_absolute_index, s->valid ? s->count : 0, s->actual_count, s->next_identifier};
    return hob_actor_links(end, &actors) && hob_swarm_links(&swarms);
}

/* A child belongs to exactly one parent's chain. Following parent links
 * must cover the entire forest, including disconnected-cycle detection. */
static int hob_links(unsigned end, const struct chupa_datum_pool *widgets)
{
    byte seen[HALO_WIDGET_LIMIT] = {0};
    for (unsigned i = 0; i < end; ++i) {
        struct hob_entry *e = hob_entries+i;
        if (!e->record.owner) continue;
        if (e->parent == UINT32_MAX && e->sibling != UINT32_MAX) return 0;
        uint32_t child = e->child;
        while (child != UINT32_MAX) {
            if (!hob_exists(child)) return 0;
            struct hob_entry *c = hob_entries+chupa_entity_slot(child);
            if (c->attached || c->parent != e->record.owner) return 0;
            c->attached = 1;
            child = c->sibling;
        }
        uint32_t widget = e->widget;
        while (widget != UINT32_MAX) {
            unsigned slot = chupa_entity_slot(widget);
            const byte *node = widgets ? chupa_datum_get(widgets, widget) : NULL;
            if (!node || slot >= HALO_WIDGET_LIMIT || seen[slot]) return 0;
            seen[slot] = 1;
            memcpy(&widget, node+offsetof(struct widget_datum, next_widget_index), 4);
        }
    }
    for (unsigned j = 0; j < end; ++j) {
        struct hob_entry *e = hob_entries+j;
        if (!e->record.owner) continue;
        while (e->visited == 0 && e->parent != UINT32_MAX) {
            if (!e->attached) return 0;
            e->visited = 1;
            e = hob_entries+chupa_entity_slot(e->parent);
        }
        if (e->visited == 1) return 0;
        e = hob_entries+j;
        while (e->visited == 1) {
            e->visited = 2;
            e = hob_entries+chupa_entity_slot(e->parent);
        }
    }
    return 1;
}

static void hob_relations(struct hob_entry *e, const struct object_datum *object)
{
    e->parent = object->object.parent_object_index;
    e->child = object->object.first_child_object_index;
    e->sibling = object->object.next_object_index;
    e->widget = object->object.first_widget_index;
    if (TEST_FLAG(_object_mask_unit, e->record.type)) {
        const byte *data = (const byte *)object;
        memcpy(&e->actor, data+offsetof(struct unit_datum, unit.actor_index), 4);
        memcpy(&e->swarm, data+offsetof(struct unit_datum, unit.swarm_actor_index), 4);
        memcpy(&e->next_unit, data+offsetof(struct unit_datum, unit.swarm_next_unit_index), 4);
        memcpy(&e->prev_unit, data+offsetof(struct unit_datum, unit.swarm_prev_unit_index), 4);
    }
}

static uint32_t hob_crc(const byte *in, size_t size)
{
    return ~chupa_crc32_update(chupa_crc32_begin(), in, size);
}

static size_t hob_save(void *context, byte *out, size_t capacity)
{
    const struct halo_object_candidate *candidate = context;
    const struct chupa_datum_pool *h = &chupa_objects.store.headers;
    const struct chupa_block_pool *p = &chupa_objects.store.blocks;
    struct hob_header header = {{'H','O','B','1'}, h->cursor, h->end, h->live, h->next};
    struct hob_stream s = {out, NULL, 0, capacity};
    if (!out || h->capacity != MAXIMUM_OBJECTS_PER_MAP || !hob_transfer(&s, &header, sizeof(header))) return 0;
    memset(hob_entries, 0, sizeof(hob_entries));
    unsigned count = 0;
    for (uint16_t i = p->first; i != UINT16_MAX; i = p->slots[i].next) {
        if (i >= h->end || ++count > h->live) return 0;
        const struct chupa_block *b = p->slots+i;
        const struct object_header_datum *row = chupa_datum_get(h, b->owner);
        if (row != halo_live_rows(&chupa_objects)+i || row->data_size < (int)sizeof(struct object_datum) ||
            b->length != chupa_objects.prefix + row->data_size || b->length > p->capacity ||
            b->offset > p->capacity-b->length || (byte *)row->datum != p->bytes+b->offset+chupa_objects.prefix) return 0;
        struct hob_entry *e = hob_entries+i;
        e->record = (struct hob_record){b->owner, b->offset, row->flags, row->type, row->cluster_index,
            row->datum->object.node_matrices.size / sizeof(real_matrix4x3), 0};
        if (!hob_shape(e) || e->size != row->data_size || !hob_references(e, row->datum, 1) ||
            row->datum->object.type != row->type ||
            !hob_transfer(&s, &e->record, sizeof(e->record)) || !hob_fixed(&s, (byte *)row->datum, row->type) ||
            !hob_transfer(&s, (byte *)row->datum+e->fixed, e->size-e->fixed)) return 0;
        if (candidate && candidate->live_effects &&
            !halo_effect_attachments_valid(candidate->live_effects, row->datum, b->owner)) return 0;
        hob_relations(e, row->datum);
    }
    if (count != h->live || !hob_links(h->end, chupa_widgets()) || !hob_live_actor_links(h->end)) return 0;
    uint32_t crc = hob_crc(out, s.pos);
    return hob_transfer(&s, &crc, sizeof(crc)) ? s.pos : 0;
}

static int hob_stage(void *context, const byte *in, size_t bytes)
{
    struct halo_object_candidate *candidate = context;
    struct chupa_datum_pool *h = &chupa_objects.store.headers;
    struct chupa_block_pool *p = &chupa_objects.store.blocks;
    struct hob_header header;
    uint32_t crc;
    if (!in || bytes < sizeof(header)+4 || bytes > UINT32_MAX || h->capacity != MAXIMUM_OBJECTS_PER_MAP) return 0;
    memcpy(&crc, in+bytes-4, 4);
    struct hob_stream s = {NULL, in, 0, bytes-4};
    if (crc != hob_crc(in, s.limit) || !hob_transfer(&s, &header, sizeof(header)) ||
        memcmp(header.magic, "HOB1", 4) || !header.next || header.cursor > header.live ||
        header.live > header.end || header.end > h->capacity) return 0;
    memset(hob_entries, 0, sizeof(hob_entries));
    unsigned end = 0, high = 0, used = 0;
    for (unsigned n = 0; n < header.live; ++n) {
        struct hob_record record;
        if (!hob_transfer(&s, &record, sizeof(record))) return 0;
        unsigned slot = chupa_entity_slot(record.owner);
        if (slot >= header.end || !chupa_entity_generation(record.owner) || hob_entries[slot].record.owner ||
            record.reserved || (record.offset & 3) || record.offset < high || record.offset >= p->capacity) return 0;
        struct hob_entry *e = hob_entries+slot;
        e->record = record;
        union { struct object_datum object; byte data[sizeof(struct biped_datum)]; } scratch = {0};
        if (!hob_shape(e) || !hob_fixed(&s, scratch.data, record.type) ||
            scratch.object.object.type != record.type || (size_t)(e->size-e->fixed) > s.limit-s.pos) return 0;
        s.pos += e->size-e->fixed;
        if (candidate->effects &&
            !halo_effect_attachments_valid(candidate->effects, &scratch.object, record.owner)) return 0;
        hob_relations(e, &scratch.object);
        unsigned charge = (chupa_objects.prefix + e->size + 3u) & ~3u;
        if (charge > p->capacity-record.offset) return 0;
        high = record.offset + charge;
        used += charge;
        if (slot >= end) end = slot+1;
    }
    if (s.pos != s.limit || header.end != end || !hob_links(end, candidate->widgets)) return 0;
    if (candidate->actors) {
        if (!candidate->swarms || !hob_actor_links(end, candidate->actors) ||
            !hob_swarm_links(candidate->swarms)) return 0;
    } else if (!hob_live_actor_links(end)) return 0;
    for (unsigned j = 0; j < header.cursor; ++j) if (!hob_entries[j].record.owner) return 0;

    candidate->wire = in;
    candidate->bytes = bytes;
    candidate->high = high;
    candidate->used = used;
    return 1;
}

static void hob_publish(void *context)
{
    const struct halo_object_candidate *candidate = context;
    struct chupa_datum_pool *h = &chupa_objects.store.headers;
    struct chupa_block_pool *p = &chupa_objects.store.blocks;
    struct hob_stream s = {NULL, candidate->wire, 0, candidate->bytes-4};
    struct hob_header header;
    hob_transfer(&s, &header, sizeof(header));
    /* All reads below repeat proven spans. No allocation, callbacks or
     * failure paths after publication begins. */
    memset(h->records, 0, h->capacity*h->stride);
    memset(p->slots, 0, p->count*sizeof(*p->slots));
    h->cursor = header.cursor;
    h->end = header.end;
    h->live = header.live;
    h->next = header.next;
    p->first = p->last = UINT16_MAX;
    p->end = candidate->high;
    p->free_bytes = p->capacity-candidate->used;
    for (unsigned k = 0; k < header.live; ++k) {
        struct hob_record r;
        hob_transfer(&s, &r, sizeof(r));
        uint16_t i = chupa_entity_slot(r.owner);
        const struct hob_entry *e = hob_entries+i;
        struct object_header_datum *row = halo_live_rows(&chupa_objects)+i;
        *row = (struct object_header_datum){chupa_entity_generation(r.owner), r.flags, r.type, r.cluster, e->size, NULL};
        p->slots[i] = (struct chupa_block){r.owner, r.offset, chupa_objects.prefix+e->size, p->last, UINT16_MAX};
        if (p->last == UINT16_MAX) p->first = i;
        else p->slots[p->last].next = i;
        p->last = i;
        byte *data = p->bytes+r.offset+chupa_objects.prefix;
        memset(data, 0, e->fixed);
        hob_fixed(&s, data, r.type);
        hob_references(e, (struct object_datum *)data, 0);
        hob_transfer(&s, data+e->fixed, e->size-e->fixed);
    }
    halo_live_rebind(&chupa_objects);
}

size_t halo_objects_save(byte *out, size_t capacity)
{
    return hob_save(NULL, out, capacity);
}

void halo_objects_region(struct chupa_region *region, struct halo_object_candidate *candidate)
{
    *region = (struct chupa_region){0x31424f48, 1, candidate, hob_save, hob_stage, hob_publish};
}

int halo_objects_restore(const byte *in, size_t bytes)
{
    struct halo_object_candidate candidate = {.widgets = chupa_widgets()};
    if (!hob_stage(&candidate, in, bytes)) return 0;
    hob_publish(&candidate);
    return 1;
}
#endif
