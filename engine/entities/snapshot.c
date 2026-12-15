#include "snapshot.h"
#include <math.h>

int chupa_entity_bind(struct chupa_entity_binding *slots, uint32_t capacity,
                      const struct chupa_entity_snapshot *frame, uint32_t count)
{
    uint32_t next[CHUPA_ENTITY_BATCH_LIMIT] = {0};
    unsigned char retained[CHUPA_ENTITY_BATCH_LIMIT] = {0};
    uint32_t i, j;
    if (capacity > CHUPA_ENTITY_BATCH_LIMIT || count > capacity ||
        (capacity && !slots) || (count && !frame)) return 0;

    for (i=0; i<count; i++) {
        for (j=0; j<16; j++) if (!isfinite(frame[i].world[j])) return 0;
        for (j=0; j<i; j++) {
            if (chupa_entity_slot(frame[i].handle) == chupa_entity_slot(frame[j].handle)) return 0;
        }
        for (j=0; j<capacity; j++) {
            if (!slots[j].source || slots[j].handle != frame[i].handle ||
                slots[j].definition != frame[i].definition) continue;
            next[j] = i+1;
            retained[i] = 1;
            break;
        }
    }
    /* New arrivals cannot steal a slot from a later retained entity. */
    for (i=0; i<count; i++) {
        if (retained[i]) continue;
        for (j=0; j<capacity; j++) {
            if (!next[j] && slots[j].definition == frame[i].definition) break;
        }
        if (j == capacity) return 0;
        next[j] = i+1;
    }
    for (j=0; j<capacity; j++) {
        slots[j].source = next[j];
        slots[j].handle = next[j] ? frame[next[j]-1].handle : 0;
    }
    return 1;
}
