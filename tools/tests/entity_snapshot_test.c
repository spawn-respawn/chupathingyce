#include "../../engine/entities/snapshot.h"
#include <assert.h>
#include <math.h>
#include <string.h>

int main(void)
{
    struct chupa_entity_binding slots[3] = {{.definition=7},{.definition=7},{.definition=9}};
    const uint32_t a = chupa_entity_handle(1,2), b = chupa_entity_handle(2,1);
    const uint32_t replacement = chupa_entity_handle(1,3);
    struct chupa_entity_snapshot frame[3] = {
        {.handle=a, .definition=7}, {.handle=b, .definition=7}, {.handle=0, .definition=9}
    };
    assert(chupa_entity_bind(slots,3,frame,3));
    assert(slots[0].handle == a && slots[1].handle == b && slots[2].source == 3);
    frame[0].handle = b;
    frame[1].handle = a;
    assert(chupa_entity_bind(slots,3,frame,2));
    assert(slots[0].source == 2 && slots[1].source == 1 && !slots[2].source);

    /* A newcomer cannot displace a retained instance submitted later. */
    frame[0].handle = chupa_entity_handle(3,1);
    assert(chupa_entity_bind(slots,3,frame,2));
    assert(slots[0].handle == a && slots[1].handle == frame[0].handle);
    /* A reused slot with a new generation is not retained. */
    frame[0].handle = b;
    frame[1].handle = replacement;
    assert(chupa_entity_bind(slots,3,frame,2));
    assert(slots[0].handle == b && slots[1].handle == replacement);
    frame[1].definition = 9;
    assert(chupa_entity_bind(slots,3,frame,2));
    assert(!slots[1].source && slots[2].handle == replacement);

    struct chupa_entity_binding before[3];
    memcpy(before,slots,sizeof(slots));
    frame[0].handle = a; /* two generations of one simulation slot */
    assert(!chupa_entity_bind(slots,3,frame,2));
    frame[0].handle = b;
    frame[0].definition = 9;
    assert(!chupa_entity_bind(slots,3,frame,2));
    frame[0].definition = 7;
    frame[0].world[12] = NAN;
    assert(!chupa_entity_bind(slots,3,frame,2));
    assert(!chupa_entity_bind(slots,3,frame,4));
    assert(!chupa_entity_bind(slots,CHUPA_ENTITY_BATCH_LIMIT+1,frame,0));
    assert(!memcmp(before,slots,sizeof(slots)));
    assert(chupa_entity_bind(slots,3,NULL,0));
    assert(!slots[0].source && !slots[1].source && !slots[2].source);
    return 0;
}
