/* Synthetic v5 fixture: two adjacent images and an empty middle slot. */
#include "../../games/halo/assets/media/v5/v5_media.h"
#include "../../games/halo/assets/media/v5/banks.h"
#include <assert.h>

int main(void)
{
    enum { GROUP_START = 36+2*32, ITEMS = GROUP_START+108 };
    const uint32_t base = 0x803a6000u;
    unsigned char tags[ITEMS+3*48] = {0};
    unsigned char pixels[] = {1,2,3,4,5,6,7,8};
    struct chupa_asset_source source = chupa_asset_memory(pixels,sizeof(pixels));
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,2);
    memcpy(tags+32,"sgat",4);
    memcpy(tags+68,"mtib",4);
    bank_put_u32(tags+68+20,base+GROUP_START);
    bank_put_u32(tags+GROUP_START+96,3);
    bank_put_u32(tags+GROUP_START+100,base+ITEMS);
    for (unsigned i=0; i<3; i++) {
        unsigned char *p = tags+ITEMS+i*48;
        memcpy(p,"mtib",4);
        p[4] = p[6] = p[8] = 1;
        p[12] = 11;
        bank_put_u32(p+24,i == 1 ? 0 : BANK_BASE+i*2);
        bank_put_u32(p+28,i == 1 ? 0 : 4);
    }
    struct bitmap_catalog catalog = {0};
    assert(bitmap_catalog_open(&catalog,tags,sizeof(tags),source));
    assert(catalog.count == 3);
    assert(!bitmap_catalog_find(&catalog,0,0));
    assert(!bitmap_catalog_find(&catalog,1,3));
    const struct chupa_bitmap *b = bitmap_catalog_find(&catalog,1,2);
    assert(b && b->offset == 4 && b->bytes == 4 && b->format == 11 && b->width == 1);
    unsigned char out[4] = {0};
    assert(!bitmap_catalog_read(&catalog,3,2,out) && !out[0]);
    assert(!bitmap_catalog_read(&catalog,0,UINT32_MAX,out));
    assert(!bitmap_catalog_read(&catalog,8,1,out));
    assert(bitmap_catalog_read(&catalog,1,3,out) && !memcmp(out,pixels+1,3));
    assert(bitmap_catalog_read(&catalog,4,4,out) && !memcmp(out,pixels+4,4));
    bitmap_catalog_close(&catalog);
    assert(!bitmap_catalog_find(&catalog,1,2));
    assert(!bitmap_catalog_open(&catalog,tags,sizeof(tags)-1,source));
    bank_put_u32(tags+ITEMS+24,BANK_BASE+1);
    assert(!bitmap_catalog_open(&catalog,tags,sizeof(tags),source));
    bank_put_u32(tags+ITEMS+24,BANK_BASE);
    bank_put_u32(tags+GROUP_START+100,base-1);
    assert(!bitmap_catalog_open(&catalog,tags,sizeof(tags),source));
    bank_put_u32(tags+GROUP_START+100,base+ITEMS);
    bank_put_u32(tags+GROUP_START+96,UINT32_MAX);
    assert(!bitmap_catalog_open(&catalog,tags,sizeof(tags),source));
    assert(!catalog.entries && !catalog.count);
    return 0;
}
