/* Two pitch ranges, a linked pair, an empty record and a final sample. */
#include "../../games/halo/assets/media/v5/v5_media.h"
#include "../../games/halo/assets/media/v5/banks.h"
#include <assert.h>

int main(void)
{
    enum { GROUP = 36+32, RANGES = GROUP+164, ITEMS = RANGES+2*72, START = BANK_BASE+512 };
    const uint32_t base = 0x803a6000u;
    unsigned char tags[ITEMS+4*124] = {0};
    const unsigned char samples[] = {1,2,3,4,5,6,7,8,9};
    struct chupa_asset_source source = chupa_asset_memory(samples,sizeof(samples));
    bank_put_u32(tags,base+36);
    bank_put_u32(tags+12,1);
    memcpy(tags+32,"sgat!dns",8);
    bank_put_u32(tags+36+20,base+GROUP);
    tags[GROUP+6] = tags[GROUP+108] = 1;
    bank_put_u32(tags+GROUP+152,2);
    bank_put_u32(tags+GROUP+156,base+RANGES);
    for (unsigned i=0; i<2; i++) {
        bank_put_u32(tags+RANGES+72*i+60,2);
        bank_put_u32(tags+RANGES+72*i+64,base+ITEMS+2*i*124);
    }
    unsigned cursor = 0;
    for (unsigned i=0; i<4; i++) {
        unsigned char *p = tags+ITEMS+i*124;
        unsigned size = i == 2 ? 0 : 3;
        p[40] = 1;
        p[42] = i ? 255 : 1;
        p[43] = i ? 255 : 0;
        bank_put_u32(p+64,size);
        bank_put_u32(p+72,size ? START+cursor : 0);
        cursor += size;
    }
    struct sample_catalog catalog = {0};
    assert(sample_catalog_open(&catalog,tags,sizeof(tags),START,source));
    assert(catalog.count == 4);
    const struct chupa_sample *first = sample_catalog_find(&catalog,0,0,0);
    assert(first && first->channels == 2 && first->rate_hz == 44100 && first->compression == 1);
    assert(first->next == 1 && first->offset == 0 && first->bytes == 3);
    const struct chupa_sample *second = sample_catalog_find(&catalog,0,0,first->next);
    assert(second && second->next == -1 && second->offset == 3);
    assert(sample_catalog_find(&catalog,0,1,0)->bytes == 0);
    assert(sample_catalog_find(&catalog,0,1,1)->offset == 6);
    assert(!sample_catalog_find(&catalog,0,0,2));
    assert(!sample_catalog_find(&catalog,0,2,0));
    assert(!sample_catalog_find(&catalog,1,0,0));
    unsigned char out[3] = {0};
    assert(!sample_catalog_read(&catalog,2,2,out) && !out[0]);
    assert(!sample_catalog_read(&catalog,0,UINT32_MAX,out));
    assert(!sample_catalog_read(&catalog,9,1,out));
    assert(sample_catalog_read(&catalog,4,2,out) && !memcmp(out,samples+4,2));
    assert(sample_catalog_read(&catalog,6,3,out) && !memcmp(out,samples+6,3));
    sample_catalog_close(&catalog);
    assert(!sample_catalog_find(&catalog,0,0,0));
    assert(!sample_catalog_open(&catalog,tags,sizeof(tags)-1,START,source));
    assert(!sample_catalog_open(&catalog,tags,sizeof(tags),START+1,source));
    tags[ITEMS+42] = 2; /* Link outside the first pitch range. */
    assert(!sample_catalog_open(&catalog,tags,sizeof(tags),START,source));
    tags[ITEMS+42] = 1;
    bank_put_u32(tags+RANGES+64,base-1);
    assert(!sample_catalog_open(&catalog,tags,sizeof(tags),START,source));
    bank_put_u32(tags+RANGES+64,base+ITEMS);
    bank_put_u32(tags+RANGES+60,UINT32_MAX);
    assert(!sample_catalog_open(&catalog,tags,sizeof(tags),START,source));
    assert(!catalog.count && !catalog.entries);
    return 0;
}
