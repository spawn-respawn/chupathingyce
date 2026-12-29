#include "bsp_catalog.h"
#ifdef CHUPA_BLOOD_BSP
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

extern uint64_t chupa_blood_halo_bsp_catalog(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *structures, size_t structure_bytes,
    uint32_t bank_start, unsigned char *out, size_t out_bytes);
extern uint32_t chupa_blood_halo_bsp_catalog_validate(
    const unsigned char *blob, size_t bytes);
extern bool chupa_blood_halo_bsp_catalog_info(
    const unsigned char *blob, size_t bytes, uint32_t section, uint64_t out);
extern bool chupa_blood_halo_bsp_catalog_read(
    const unsigned char *blob, size_t bytes, uint32_t section,
    uint64_t out, uint32_t capacity);

static unsigned char *portal_blob;
static size_t portal_bytes;
static uint32_t portal_count;

void bsp_catalog_close(void)
{
    free(portal_blob);
    portal_blob = NULL;
    portal_bytes = 0;
    portal_count = 0;
}

int bsp_catalog_open(const unsigned char *data, uint32_t tag_bytes,
                     const unsigned char *structures, uint32_t structure_bytes,
                     uint32_t bank_start)
{
    if (portal_blob || !data || (!structures && structure_bytes)) return 0;
    uint64_t required = chupa_blood_halo_bsp_catalog(data, tag_bytes, structures,
        structure_bytes, bank_start, NULL, 0);
    if (!required || required > SIZE_MAX) return 0;
    unsigned char *blob = malloc((size_t)required);
    if (!blob) return 0;
    if (chupa_blood_halo_bsp_catalog(data, tag_bytes, structures, structure_bytes,
                                     bank_start, blob, (size_t)required) != required) {
        free(blob);
        return 0;
    }
    uint32_t count = chupa_blood_halo_bsp_catalog_validate(blob, (size_t)required);
    if (count == UINT32_MAX) { free(blob); return 0; }
    portal_blob = blob;
    portal_bytes = (size_t)required;
    portal_count = count;
    return 1;
}

uint32_t chupa_bsp_count(void)
{
    return portal_count;
}

int chupa_bsp_info(uint32_t section, struct chupa_bsp_info *out)
{
    if (!out || section >= portal_count) return 0;
    return chupa_blood_halo_bsp_catalog_info(portal_blob, portal_bytes,
        section, (uint64_t)(uintptr_t)out) ? 1 : 0;
}

int chupa_bsp_read(uint32_t section, void *out, uint32_t capacity)
{
    if (!out || section >= portal_count) return 0;
    return chupa_blood_halo_bsp_catalog_read(portal_blob, portal_bytes,
        section, (uint64_t)(uintptr_t)out, capacity) ? 1 : 0;
}
#else
#include "../halo/assets/media/v5/v5_tags.h"
#include "../../engine/physics/bsp_query.h"
#include <stdlib.h>

enum { MAX_SECTIONS = 16, REF_BYTES = 32, ROOT_BYTES = 648, MATERIAL_BYTES = 20,
       GEOMETRY_TABLES = 8, COLLISION_BYTES = GEOMETRY_TABLES*12 };
struct section {
    struct bsp_view view;
    unsigned char *materials;
    uint32_t tag, bytes;
};
struct bsp_catalog {
    struct section sections[MAX_SECTIONS];
    uint32_t count;
};
static struct bsp_catalog active;

static void release(struct bsp_catalog *catalog)
{
    for (uint32_t i=0; i<catalog->count; i++) free(catalog->sections[i].materials);
    *catalog = (struct bsp_catalog){0};
}

void bsp_catalog_close(void)
{
    release(&active);
}

static int decode(struct section *out, const struct v5_tags *section)
{
    const unsigned char *data = section->data;
    if (section->bytes < 24 || memcmp(data+20,"psbs",4)) return 0;
    const unsigned char *root = v5_resolve(section,content_u32le(data),ROOT_BYTES);
    if (!root) return 0;
    uint32_t count = content_u32le(root+176);
    if (!count) return 1;
    if (count != 1) return 0;
    const unsigned char *blocks = v5_resolve(section,content_u32le(root+180),COLLISION_BYTES);
    if (!blocks) return 0;
    uint32_t total = BSP_HEADER_BYTES;
    for (unsigned i=0; i<GEOMETRY_TABLES; i++) {
        const unsigned char *block = blocks+i*12;
        uint32_t rows = content_u32le(block);
        if (!rows) continue;
        size_t stride = bsp_table_stride(i);
        if (!stride || rows > (section->bytes-total)/stride) return 0;
        uint32_t bytes = (uint32_t)(rows*stride);
        const unsigned char *table = v5_resolve(section,content_u32le(block+4),bytes);
        if (!table) return 0;
        out->view.table[i] = (struct bsp_table){table,rows};
        total += bytes;
    }
    uint32_t materials = content_u32le(root+164);
    if (materials) {
        if (materials > (section->bytes-total)/MATERIAL_BYTES) return 0;
        const unsigned char *items = v5_resolve(section,content_u32le(root+168),materials*MATERIAL_BYTES);
        if (!items) return 0;
        out->materials = malloc(2*materials);
        if (!out->materials) return 0;
        for (uint32_t i=0; i<materials; i++) memcpy(out->materials+i*2,items+i*MATERIAL_BYTES+18,2);
        out->view.table[GEOMETRY_TABLES] = (struct bsp_table){out->materials,materials};
        total += 2*materials;
    }
    out->bytes = total;
    return bsp_tables_valid(&out->view);
}

int bsp_catalog_open(const unsigned char *data, uint32_t tag_bytes, const unsigned char *structures,
                     uint32_t structure_bytes, uint32_t bank_start)
{
    struct v5_tags tags;
    if (active.count || !v5_tags_open(&tags,data,tag_bytes) || (!structures && structure_bytes) ||
        bank_start < BANK_BASE || !chupa_asset_range_valid(BANK_LIMIT,bank_start,structure_bytes)) return 0;
    struct bsp_catalog catalog = {0};
    uint32_t cursor = 0;
    for (uint32_t tag=0; tag<tags.count; tag++) {
        const unsigned char *entry = data + V5_HEADER + tag*V5_ENTRY;
        if (memcmp(entry,"rncs",4)) continue;
        const unsigned char *scenario = v5_resolve(&tags,content_u32le(entry+20),1456);
        if (!scenario) goto invalid;
        uint32_t count = content_u32le(scenario+1444);
        if (!count) continue;
        if (count > MAX_SECTIONS-catalog.count) goto invalid;
        const unsigned char *refs = v5_resolve(&tags,content_u32le(scenario+1448),count*REF_BYTES);
        if (!refs) goto invalid;
        for (uint32_t i=0; i<count; i++) {
            const unsigned char *ref = refs+i*REF_BYTES;
            uint32_t size = content_u32le(ref+4), slot = content_u16le(ref+28);
            if (!size || content_u32le(ref) != bank_start+cursor ||
                !chupa_asset_range_valid(structure_bytes,cursor,size) || slot >= tags.count ||
                memcmp(data+V5_HEADER+slot*V5_ENTRY,"psbs",4)) goto invalid;
            struct v5_tags section = {.data=structures+cursor, .bytes=size, .base=content_u32le(ref+8)};
            struct section *out = &catalog.sections[catalog.count++];
            out->tag = slot;
            if (!decode(out,&section)) goto invalid;
            cursor += size;
        }
    }
    if (cursor != structure_bytes) goto invalid;
    active = catalog;
    return 1;
invalid:
    release(&catalog);
    return 0;
}

uint32_t chupa_bsp_count(void)
{
    return active.count;
}

int chupa_bsp_info(uint32_t section, struct chupa_bsp_info *out)
{
    if (!out || section >= active.count) return 0;
    const struct section *s = &active.sections[section];
    const struct bsp_table *t = s->view.table;
    *out = (struct chupa_bsp_info){s->tag,s->bytes,t[0].count,t[1].count,t[2].count,t[3].count,
                                   t[4].count,t[5].count,t[6].count,t[7].count,t[8].count};
    return 1;
}

int chupa_bsp_read(uint32_t section, void *out, uint32_t capacity)
{
    if (!out || section >= active.count) return 0;
    const struct section *s = &active.sections[section];
    if (!s->bytes || capacity < s->bytes) return 0;
    unsigned char *buffer = out;
    memcpy(buffer,"CBSP",4);
    bank_put_u32(buffer+4,1);
    size_t cursor = BSP_HEADER_BYTES;
    for (unsigned i=0; i<BSP_TABLE_COUNT; i++) {
        const struct bsp_table *table = &s->view.table[i];
        bank_put_u32(buffer+8+4*i,table->count);
        size_t bytes = table->count*bsp_table_stride(i);
        if (bytes) memcpy(buffer+cursor,table->bytes,bytes);
        cursor += bytes;
    }
    return 1;
}
#endif
