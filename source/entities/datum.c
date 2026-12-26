#ifdef CHUPA_BLOOD_ENTITIES
#include "datum.h"
#include <string.h>

struct chupa_blood_datum_state {
    uint32_t stride;
    uint16_t capacity, cursor, end, live, next;
};

extern uint32_t chupa_blood_entities_datum_init(unsigned char *, size_t,
    struct chupa_blood_datum_state *, size_t, uint32_t, uint32_t, uint16_t);
extern void chupa_blood_entities_datum_reset(unsigned char *, size_t,
    struct chupa_blood_datum_state *, size_t, uint16_t);
extern uint32_t chupa_blood_entities_datum_new(unsigned char *, size_t,
    struct chupa_blood_datum_state *, size_t);
extern uint32_t chupa_blood_entities_datum_new_at(unsigned char *, size_t,
    struct chupa_blood_datum_state *, size_t, uint32_t);
extern int64_t chupa_blood_entities_datum_get(const unsigned char *, size_t,
    const struct chupa_blood_datum_state *, size_t, uint32_t);
extern uint32_t chupa_blood_entities_datum_delete(unsigned char *, size_t,
    struct chupa_blood_datum_state *, size_t, uint32_t);
extern uint32_t chupa_blood_entities_datum_scan(const unsigned char *, size_t,
    const struct chupa_blood_datum_state *, size_t, int32_t, int32_t);

static struct chupa_blood_datum_state state_of(const struct chupa_datum_pool *p)
{
    return (struct chupa_blood_datum_state){
        .stride = p->stride, .capacity = p->capacity, .cursor = p->cursor,
        .end = p->end, .live = p->live, .next = p->next,
    };
}

static void store_state(struct chupa_datum_pool *p, struct chupa_blood_datum_state s)
{
    p->stride = s.stride;
    p->capacity = s.capacity;
    p->cursor = s.cursor;
    p->end = s.end;
    p->live = s.live;
    p->next = s.next;
}

int chupa_datum_init(struct chupa_datum_pool *p, void *records, size_t bytes,
                     uint32_t capacity, uint32_t stride, uint16_t seed)
{
    if (!p || !records) return 0;
    struct chupa_blood_datum_state state = {0};
    if (!chupa_blood_entities_datum_init(records, bytes, &state, 1,
                                         capacity, stride, seed))
        return 0;
    p->records = records;
    store_state(p, state);
    return 1;
}

void chupa_datum_reset(struct chupa_datum_pool *p, uint16_t seed)
{
    if (!p || !p->records) return;
    struct chupa_blood_datum_state state = state_of(p);
    chupa_blood_entities_datum_reset(p->records,
        (size_t)p->capacity * p->stride, &state, 1, seed);
    store_state(p, state);
}

uint32_t chupa_datum_new(struct chupa_datum_pool *p)
{
    if (!p || !p->records) return UINT32_MAX;
    struct chupa_blood_datum_state state = state_of(p);
    uint32_t handle = chupa_blood_entities_datum_new(p->records,
        (size_t)p->capacity * p->stride, &state, 1);
    store_state(p, state);
    return handle;
}

uint32_t chupa_datum_new_at(struct chupa_datum_pool *p, uint32_t handle)
{
    if (!p || !p->records) return UINT32_MAX;
    struct chupa_blood_datum_state state = state_of(p);
    uint32_t result = chupa_blood_entities_datum_new_at(p->records,
        (size_t)p->capacity * p->stride, &state, 1, handle);
    store_state(p, state);
    return result;
}

void *chupa_datum_get(const struct chupa_datum_pool *p, uint32_t handle)
{
    if (!p || !p->records) return NULL;
    struct chupa_blood_datum_state state = state_of(p);
    int64_t offset = chupa_blood_entities_datum_get(p->records,
        (size_t)p->capacity * p->stride, &state, 1, handle);
    return offset < 0 ? NULL : p->records + (size_t)offset;
}

int chupa_datum_delete(struct chupa_datum_pool *p, uint32_t handle)
{
    if (!p || !p->records) return 0;
    struct chupa_blood_datum_state state = state_of(p);
    uint32_t result = chupa_blood_entities_datum_delete(p->records,
        (size_t)p->capacity * p->stride, &state, 1, handle);
    store_state(p, state);
    return (int)result;
}

uint32_t chupa_datum_scan(const struct chupa_datum_pool *p, int32_t start, int direction)
{
    if (!p || !p->records) return UINT32_MAX;
    struct chupa_blood_datum_state state = state_of(p);
    return chupa_blood_entities_datum_scan(p->records,
        (size_t)p->capacity * p->stride, &state, 1, start, direction);
}

#else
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
#endif
