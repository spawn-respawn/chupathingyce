#include "../../engine/serialization/datum_checkpoint.h"
#include "../../engine/memory/arena.h"
#include <assert.h>
#include <string.h>

/* Logical state is one byte. The second payload byte is transient. */
static int copy_value(unsigned char *out, const unsigned char *in)
{
    if (*in == 255) return 0;
    *out = *in;
    return 1;
}

static int fail_late(unsigned char *out, const unsigned char *in)
{
    return *in != 42 && copy_value(out,in);
}

int main(void)
{
    unsigned char storage[32], scratch[16], wire[128];
    struct chupa_arena arena = {storage,sizeof(storage),0};
    struct chupa_datum_pool p;
    unsigned char *records = chupa_arena_allocate(&arena,16,2);
    assert(!chupa_datum_init(&p,records,15,4,4,1));
    assert(!chupa_datum_init(&p,records,16,4,1,1));
    assert(chupa_datum_init(&p,records,16,4,4,0xffff));
    uint32_t last = chupa_entity_handle(3,7);
    assert(!chupa_datum_get(&p,last));
    assert(chupa_datum_new_at(&p,last) == last && p.cursor == 0 && p.next == 0x8000);
    assert(chupa_datum_new_at(&p,last) == UINT32_MAX);
    assert(chupa_datum_new_at(&p,2) == UINT32_MAX && !chupa_datum_get(&p,3));
    unsigned char *stable = chupa_datum_get(&p,last);
    stable[2] = 42;
    stable[3] = 87;
    uint32_t a = chupa_datum_new(&p), b = chupa_datum_new(&p);
    assert(a == 0x80000000u && b == 0x80010001u);
    assert(chupa_datum_delete(&p,a) && !chupa_datum_delete(&p,a));
    assert(chupa_datum_get(&p,last) == stable && !chupa_datum_get(&p,a));
    assert(chupa_datum_scan(&p,0,1) == b && chupa_datum_scan(&p,2,-1) == b);
    assert(chupa_datum_scan(&p,0,-1) == UINT32_MAX);
    struct chupa_datum_codec codec = {1,1,4,copy_value,copy_value};
    size_t size = chupa_datum_save(&p,&codec,wire,sizeof(wire));
    assert(size == 34 && !chupa_datum_save(&p,&codec,wire,size-1));
    uint32_t reuse = chupa_datum_new(&p);
    assert(reuse == 0x80020000u && !chupa_datum_get(&p,a));
    assert(chupa_datum_new(&p) == 0x80030002u);
    assert(chupa_datum_new(&p) == UINT32_MAX && p.cursor == 4);
    unsigned char before[16];
    memcpy(before,records,16);
    codec.decode = fail_late;
    assert(!chupa_datum_restore(&p,&codec,wire,size,scratch,sizeof(scratch)));
    codec.decode = copy_value;
    assert(!chupa_datum_restore(&p,&codec,wire,size-1,scratch,sizeof(scratch)));
    assert(!chupa_datum_restore(&p,&codec,wire,size,scratch,15));
    wire[25] ^= 1;
    assert(!chupa_datum_restore(&p,&codec,wire,size,scratch,sizeof(scratch)));
    wire[25] ^= 1;
    assert(!memcmp(before,records,16) && p.live == 4 && p.cursor == 4);
    assert(chupa_datum_restore(&p,&codec,wire,size,scratch,sizeof(scratch)));
    assert(p.cursor == 0 && p.live == 2 && p.end == 4 && chupa_datum_get(&p,last) == stable);
    assert(stable[2] == 42 && !stable[3] && chupa_datum_new(&p) == reuse);
    assert(chupa_datum_delete(&p,last) && p.end == 2);
    assert(chupa_datum_delete(&p,b) && chupa_datum_delete(&p,reuse) && !p.end && !p.live);
    return 0;
}
