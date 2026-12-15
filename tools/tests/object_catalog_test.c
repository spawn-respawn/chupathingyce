#include "../../games/halo_chupa/object_catalog.h"
#include "../../games/halo_chupa/banks.h"
#include <assert.h>

int main(void)
{
    enum { OBJECT = 36+3*32 };
    unsigned char tags[OBJECT+144] = {0};
    const uint32_t base = 0x803a6000u, model = 0xe1720001u, graph = 0xe1740002u;
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,3);
    memcpy(tags+32,"sgatihevtinuejbo",16);
    bank_put_u32(tags+36+20,base+OBJECT);
    memcpy(tags+68,"edom",4);
    bank_put_u32(tags+68+12,model);
    memcpy(tags+100,"rtna",4);
    bank_put_u32(tags+100+12,graph);
    unsigned char *p = tags+OBJECT;
    p[0] = 1;
    bank_put_u32(p+4,0x40000000);
    bank_put_u32(p+12,0xbf800000);
    bank_put_u32(p+28,0x3f000000);
    bank_put_u32(p+52,model);
    bank_put_u32(p+68,graph);
    bank_put_u32(p+124,UINT32_MAX);
    bank_put_u32(p+140,UINT32_MAX);
    struct chupa_object_info info;
    assert(object_catalog_open(tags,sizeof(tags)));
    bank_put_u32(p+52,graph); /* No live pointers back to the input. */
    assert(chupa_object_info(0,&info) && info.model == 1 && info.animation_graph == 2);
    assert(info.type == 1 && info.radius == 2 && info.center[1] == -1 && info.origin[2] == .5f);
    assert(info.collision_model == UINT32_MAX && info.physics == UINT32_MAX);
    assert(!chupa_object_info(1,&info) && !chupa_object_info(0,NULL));
    object_catalog_close();
    assert(!chupa_object_info(0,&info));
    assert(!object_catalog_open(tags,sizeof(tags))); /* wrong resource class */
    bank_put_u32(p+52,model ^ 0x10000u);
    assert(!object_catalog_open(tags,sizeof(tags))); /* stale identifier */
    bank_put_u32(p+52,model);
    assert(!object_catalog_open(tags,sizeof(tags)-1));
    bank_put_u32(p+4,0x7fc00000);
    assert(!object_catalog_open(tags,sizeof(tags)));
    assert(!chupa_object_info(0,&info));
    return 0;
}
