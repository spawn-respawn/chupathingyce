#include "../../games/halo/assets/media/v5/banks.h"
#include "../../games/halo_chupa/bsp_catalog.h"
#include "../../engine/physics/bsp_query.h"
#include <assert.h>

int main(void)
{
    enum { SCENARIO = 36+2*32, REFS = SCENARIO+1456, START = BANK_BASE+1024,
           ROOT = 24, BLOCKS = ROOT+648, MATERIAL = BLOCKS+96, NODE = MATERIAL+20,
           PLANE = NODE+12, SIZE = PLANE+16 };
    const uint32_t base = 0x803a6000u, magic = 0x81500000u;
    unsigned char tags[REFS+64] = {0}, bank[2*SIZE] = {0};
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,2);
    memcpy(tags+32,"sgatrncs",8);
    bank_put_u32(tags+36+20,base+SCENARIO);
    memcpy(tags+68,"psbs",4);
    bank_put_u32(tags+SCENARIO+1444,2);
    bank_put_u32(tags+SCENARIO+1448,base+REFS);
    for (unsigned i=0; i<2; i++) {
        unsigned char *ref = tags+REFS+32*i;
        unsigned char *s = bank+SIZE*i;
        uint32_t address = magic+i*2048;
        bank_put_u32(ref,START+SIZE*i);
        bank_put_u32(ref+4,SIZE);
        bank_put_u32(ref+8,address);
        bank_put_u32(ref+28,1);
        bank_put_u32(s,address+ROOT);
        memcpy(s+20,"psbs",4);
        if (!i) continue; /* No collision in the first section. */
        bank_put_u32(s+ROOT+164,1);
        bank_put_u32(s+ROOT+168,address+MATERIAL);
        bank_put_u32(s+ROOT+176,1);
        bank_put_u32(s+ROOT+180,address+BLOCKS);
        bank_put_u32(s+BLOCKS,1);
        bank_put_u32(s+BLOCKS+4,address+NODE);
        bank_put_u32(s+BLOCKS+12,1);
        bank_put_u32(s+BLOCKS+16,address+PLANE);
        s[MATERIAL+18] = 7;
        memset(s+NODE+4,255,8); /* two empty children */
        bank_put_u32(s+PLANE+8,0x3f800000);
    }
    struct chupa_bsp_info info;
    unsigned char output[BSP_HEADER_BYTES+12+16+2] = {0};
    assert(bsp_catalog_open(tags,sizeof(tags),bank,sizeof(bank),START));
    assert(chupa_bsp_count() == 2 && !chupa_bsp_info(2,&info));
    assert(chupa_bsp_info(0,&info) && !info.bytes && !chupa_bsp_read(0,output,sizeof(output)));
    assert(chupa_bsp_info(1,&info) && info.bytes == sizeof(output) && info.tag == 1);
    assert(info.nodes == 1 && info.planes == 1 && info.materials == 1);
    assert(!chupa_bsp_read(1,output,sizeof(output)-1) && !output[0]);
    assert(chupa_bsp_read(1,output,sizeof(output)));
    bsp_catalog_close();
    assert(!chupa_bsp_count() && !chupa_bsp_read(1,output,sizeof(output)));
    struct bsp_view view;
    assert(bsp_open(&view,output,sizeof(output)) && content_u16le(view.table[8].bytes) == 7);
    struct bsp_hit hit;
    assert(bsp_raycast(&view,(struct bsp_point){0,0,1},(struct bsp_point){0,0,-1},2,&hit) && !hit.hit);
    /* Neither a truncated bank nor a reference into the adjacent section may publish. */
    assert(!bsp_catalog_open(tags,sizeof(tags),bank,sizeof(bank)-1,START));
    bank_put_u32(bank+SIZE+NODE,1);
    assert(!bsp_catalog_open(tags,sizeof(tags),bank,sizeof(bank),START));
    bank_put_u32(bank+SIZE+NODE,0);
    bank_put_u32(bank+SIZE+BLOCKS+4,magic+NODE);
    assert(!bsp_catalog_open(tags,sizeof(tags),bank,sizeof(bank),START));
    assert(!chupa_bsp_count());
    return 0;
}
