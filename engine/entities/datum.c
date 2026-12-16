#include "datum.h"
#include <string.h>

static unsigned char *row(const struct chupa_datum_pool *p, uint32_t slot)
{
    return p->records + (size_t)slot*p->stride;
}

/* Do not require aligned records or alias a caller's structure type. */
static uint16_t generation(const struct chupa_datum_pool *p, uint32_t slot)
{
    uint16_t value;
    memcpy(&value,row(p,slot),sizeof(value));
    return value;
}

void chupa_datum_reset(struct chupa_datum_pool *p, uint16_t seed)
{
    p->cursor = p->end = p->live = 0;
    p->next = seed ? seed : 0x8000;
    for (uint32_t i=0; i<p->capacity; i++) memset(row(p,i),0,2);
}

int chupa_datum_init(struct chupa_datum_pool *p, void *records, size_t bytes,
                     uint32_t capacity, uint32_t stride, uint16_t seed)
{
    if (!p || !records || !capacity || capacity > UINT16_MAX || stride < 2 ||
        capacity > bytes/stride) return 0;
    p->records = records;
    p->capacity = (uint16_t)capacity;
    p->stride = stride;
    chupa_datum_reset(p,seed);
    return 1;
}

static uint32_t insert(struct chupa_datum_pool *p, uint16_t slot, uint16_t id)
{
    unsigned char *record = row(p,slot);
    memset(record,0,p->stride);
    memcpy(record,&id,sizeof(id));
    if (slot >= p->end) p->end = (uint16_t)(slot+1);
    p->live++;
    /* Explicit allocation also consumes a generation, but not the cursor. */
    if (++p->next == 0) p->next = 0x8000;
    return chupa_entity_handle(slot,id);
}

uint32_t chupa_datum_new(struct chupa_datum_pool *p)
{
    while (p->cursor < p->capacity) {
        uint16_t slot = p->cursor++;
        if (!generation(p,slot)) return insert(p,slot,p->next);
    }
    return UINT32_MAX;
}

uint32_t chupa_datum_new_at(struct chupa_datum_pool *p, uint32_t handle)
{
    uint16_t slot = chupa_entity_slot(handle), id = chupa_entity_generation(handle);
    if (!id || slot >= p->capacity || generation(p,slot)) return UINT32_MAX;
    return insert(p,slot,id);
}

void *chupa_datum_get(const struct chupa_datum_pool *p, uint32_t handle)
{
    uint16_t slot = chupa_entity_slot(handle), id = chupa_entity_generation(handle);
    return id && slot < p->end && generation(p,slot) == id ? row(p,slot) : NULL;
}

int chupa_datum_delete(struct chupa_datum_pool *p, uint32_t handle)
{
    void *record = chupa_datum_get(p,handle);
    if (!record) return 0;
    memset(record,0,2);
    uint16_t slot = chupa_entity_slot(handle);
    if (slot < p->cursor) p->cursor = slot;
    while (p->end && !generation(p,p->end-1)) p->end--;
    p->live--;
    return 1;
}

uint32_t chupa_datum_scan(const struct chupa_datum_pool *p, int32_t start, int direction)
{
    if (direction != 1 && direction != -1) return UINT32_MAX;
    for (int32_t i=start; i>=0 && i<p->end; i+=direction) {
        uint16_t id = generation(p,(uint32_t)i);
        if (id) return chupa_entity_handle((uint16_t)i,id);
    }
    return UINT32_MAX;
}
