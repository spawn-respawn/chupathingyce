/* Included by the converted objects.c only. The legacy container requires
 * pointers into its registered slots. Never export a live header, owner or
 * block address. Preserve holes: contiguous free space drives gameplay GC.
 * Type-specific payloads are still same-build Halo bytes, not CST1 data. */
#ifdef CHUPA_SHELL
#include "live_objects.h"
#include "memory/memory_pool.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include <string.h>
#include "object_checkpoint.inl"

static uint32_t object_image_charge(uint32_t size)
{
    return (sizeof(struct memory_pool_block) + size + 3u) & ~3u;
}

static struct memory_pool_block *object_image_block(const struct chupa_block_pool *blocks, uint16_t slot)
{
    if (slot == UINT16_MAX) return NULL;
    return (struct memory_pool_block *)((byte *)(chupa_objects.image_blocks + 1) + blocks->slots[slot].offset);
}

int halo_objects_capture_image(void)
{
    const struct chupa_datum_pool *headers = &chupa_objects.store.headers;
    const struct chupa_block_pool *blocks = &chupa_objects.store.blocks;
    const struct object_header_datum *rows = halo_live_rows(&chupa_objects);
    struct data_array *array = chupa_objects.image_headers;
    struct memory_pool *pool = chupa_objects.image_blocks;
    if (!array || !array->valid || !pool || array->maximum_count != headers->capacity ||
        pool->size != blocks->capacity || chupa_objects.prefix != sizeof(struct memory_pool_block)) return 0;
    struct object_header_datum *out = (struct object_header_datum *)(array + 1);
    array->first_free_absolute_index = headers->cursor;
    array->count = headers->end;
    array->actual_count = headers->live;
    array->next_identifier = headers->next;
    memset(out, 0, sizeof(*out)*headers->capacity);
    pool->first_block = object_image_block(blocks, blocks->first);
    pool->last_block = object_image_block(blocks, blocks->last);
    pool->free_size = blocks->free_bytes;
    /* Erase previously occupied bytes, not the unused remainder of 8 MiB. */
    static uint32_t previous_end;
    memset(pool + 1, 0, MAX(previous_end, blocks->end));
    previous_end = blocks->end;
    unsigned count = 0;
    for (uint16_t i = blocks->first; i != UINT16_MAX; i = blocks->slots[i].next) {
        const struct chupa_block *src = &blocks->slots[i];
        if (++count > headers->live || chupa_datum_get(headers, src->owner) != rows+i ||
            rows[i].data_size <= 0 || src->length != sizeof(struct memory_pool_block) + rows[i].data_size ||
            (byte *)rows[i].datum != blocks->bytes + src->offset + sizeof(struct memory_pool_block)) return 0;
        struct memory_pool_block *destination = object_image_block(blocks, i);
        struct memory_pool_block link = {0};
        link.header_signature = 'head';
        link.trailer_signature = 'tail';
        link.reference = (void **)&out[i].datum;
        link.previous_block = object_image_block(blocks, src->prev);
        link.next_block = object_image_block(blocks, src->next);
        link.size = object_image_charge(rows[i].data_size);
        memcpy(destination, &link, sizeof(link));
        memcpy(out+i, rows+i, offsetof(struct object_header_datum, datum));
        out[i].datum = (struct object_datum *)(destination+1);
        memcpy(out[i].datum, rows[i].datum, rows[i].data_size);
    }
    return count == headers->live;
}

/* Attachment links are strong full handles. Do not apply this to historical
 * damage/owner handles that may legitimately outlive their targets. */
static int object_image_link_valid(const struct object_header_datum *rows, unsigned end, uint32_t id)
{
    if (id == UINT32_MAX) return 1;
    unsigned slot = chupa_entity_slot(id);
    return slot < end && rows[slot].identifier &&
           (uint16_t)rows[slot].identifier == chupa_entity_generation(id);
}

static unsigned object_image_slot(const struct memory_pool_block *block)
{
    uintptr_t first = (uintptr_t)(chupa_objects.image_headers + 1) + offsetof(struct object_header_datum, datum);
    uintptr_t delta = (uintptr_t)block->reference - first;
    if (delta % sizeof(struct object_header_datum) ||
        delta / sizeof(struct object_header_datum) >= MAXIMUM_OBJECTS_PER_MAP) return UINT16_MAX;
    return (unsigned)(delta / sizeof(struct object_header_datum));
}

/* The generic image walker has already proved all block spans, links,
 * signatures, back-pointers and free bytes. Narrow owners to live object
 * slots, and validate the allocator and child roots before any publication. */
int halo_objects_validate_image(const struct data_array *array, const struct memory_pool *pool,
                                const struct chupa_datum_pool *widgets)
{
    const struct object_header_datum *rows = (const struct object_header_datum *)(array+1);
    if (!array->valid || array->maximum_count != MAXIMUM_OBJECTS_PER_MAP ||
        array->size != sizeof(*rows) || pool->size != OBJECT_MEMORY_POOL_SIZE ||
        array->first_free_absolute_index > array->actual_count || !array->next_identifier) return 0;
    int end = 0, live = 0;
    for (int i = 0; i < array->maximum_count; ++i) {
        if (!rows[i].identifier) {
            if (i < array->first_free_absolute_index) return 0;
            continue;
        }
        end = i+1;
        ++live;
    }
    if (live != array->actual_count || end != array->count) return 0;
    byte widget_seen[HALO_PORT_MAXIMUM_WIDGETS] = {0};
    const struct memory_pool_block *address = pool->first_block;
    while (address) {
        uintptr_t offset = (uintptr_t)address - (uintptr_t)(chupa_objects.image_blocks+1);
        const byte *bytes = (const byte *)(pool+1) + offset;
        struct memory_pool_block link;
        memcpy(&link, bytes, sizeof(link));
        unsigned slot = object_image_slot(&link);
        if (slot >= (unsigned)end || !rows[slot].identifier || --live < 0) return 0;
        const struct object_header_datum *header = rows+slot;
        if (header->datum != (struct object_datum *)(address+1) ||
            header->type >= NUMBER_OF_OBJECT_TYPES || header->data_size < (int)sizeof(struct object_datum) ||
            header->data_size < object_type_definition_get(header->type)->game_datum_size ||
            link.size != object_image_charge(header->data_size)) return 0;
        struct object_datum object;
        memcpy(&object, bytes+sizeof(link), sizeof(object));
        if (object.object.type != header->type ||
            !object_image_link_valid(rows, end, object.object.parent_object_index) ||
            !object_image_link_valid(rows, end, object.object.first_child_object_index) ||
            !object_image_link_valid(rows, end, object.object.next_object_index)) return 0;
        uint32_t widget = object.object.first_widget_index;
        while (widget != UINT32_MAX) {
            unsigned index = chupa_entity_slot(widget);
            const byte *node = chupa_datum_get(widgets, widget);
            if (!node || index >= HALO_PORT_MAXIMUM_WIDGETS || widget_seen[index]) return 0;
            widget_seen[index] = 1;
            memcpy(&widget, node + offsetof(struct widget_datum, next_widget_index), sizeof(widget));
        }
        address = link.next_block;
    }
    /* A duplicate owner cannot pass the generic back-pointer equality for
     * two disjoint blocks. Equal counts therefore imply a bijection. */
    return live == 0;
}

/* Rebuild only after image validation, legacy copy and MCC restoration. No
 * fallible allocation here. Never follow a saved pointer as a native owner. */
void halo_objects_publish_image(void)
{
    const struct data_array *array = chupa_objects.image_headers;
    const struct object_header_datum *rows = (const struct object_header_datum *)(array+1);
    const struct memory_pool *pool = chupa_objects.image_blocks;
    struct chupa_datum_pool *headers = &chupa_objects.store.headers;
    struct chupa_block_pool *blocks = &chupa_objects.store.blocks;
    struct object_header_datum *out = halo_live_rows(&chupa_objects);
    memset(out, 0, headers->capacity*sizeof(*out));
    memset(blocks->slots, 0, blocks->count*sizeof(*blocks->slots));
    headers->cursor = array->first_free_absolute_index;
    headers->end = array->count;
    headers->live = array->actual_count;
    headers->next = array->next_identifier;
    blocks->first = blocks->last = UINT16_MAX;
    blocks->end = 0;
    blocks->free_bytes = pool->free_size;
    const struct memory_pool_block *address = pool->first_block;
    while (address) {
        struct memory_pool_block link;
        memcpy(&link, address, sizeof(link));
        uint16_t slot = (uint16_t)object_image_slot(&link);
        uint32_t offset = (uint32_t)((const byte *)address - (const byte *)(pool+1));
        uint32_t owner = chupa_entity_handle(slot, (uint16_t)rows[slot].identifier);
        memcpy(out+slot, rows+slot, offsetof(struct object_header_datum, datum));
        blocks->slots[slot] = (struct chupa_block){owner, offset, sizeof(link)+rows[slot].data_size,
                                                  blocks->last, UINT16_MAX};
        if (blocks->last == UINT16_MAX) blocks->first = slot;
        else blocks->slots[blocks->last].next = slot;
        blocks->last = slot;
        blocks->end = offset + link.size;
        memcpy(blocks->bytes + offset + sizeof(link), address+1, rows[slot].data_size);
        address = link.next_block;
    }
    halo_live_rebind(&chupa_objects);
}
#endif /* CHUPA_SHELL */
