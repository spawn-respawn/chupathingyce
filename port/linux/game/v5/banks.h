/* Converted Halo resources. Offsets in the tag graph address the packed banks,
 * not the source file. The original simulation still owns Xbox pointer fixups. */
#ifndef CHUPA_BANKS_H
#define CHUPA_BANKS_H
#include <stdint.h>
#include <string.h>
#include "../../../../../engine/serialization/content_sha256.h"
#include "../../../../../engine/assets/content_bytes.h"

enum { PIXELS, SAMPLES, STRUCTURES, TAGS, BANK_COUNT };
enum { BANK_BASE = 2048, BANK_LIMIT = 0x11600000, TAG_LIMIT = 0x1600000 };
static const char *const bank_names[BANK_COUNT] = {"pixels", "samples", "structures", "tags"};
struct bank_index {
    char name[32], build[32];
    uint32_t type, checksum, size[BANK_COUNT];
    unsigned char sha[BANK_COUNT][CONTENT_SHA256_SIZE];
};

#if defined(CHUPA_BLOOD_IMPORT) || defined(CHUPA_BLOOD_BANKS)
#include <assert.h>
#include <stddef.h>
static_assert(sizeof(struct bank_index) == 216 && offsetof(struct bank_index,type) == 64 &&
               offsetof(struct bank_index,size) == 72 && offsetof(struct bank_index,sha) == 88,
               "chupa.halo_banks.Index ABI");
#endif

/* CHB1 is a fixed little-endian record, never a dump of struct bank_index. */
enum { BANK_SIZES = 76, BANK_HASHES = BANK_SIZES + 4*BANK_COUNT,
       BANK_INDEX_BYTES = BANK_HASHES + CONTENT_SHA256_SIZE*BANK_COUNT };

static inline void bank_put_u32(unsigned char *out, uint32_t value)
{
    for (unsigned i=0; i<4; i++) out[i] = (unsigned char)(value >> (8*i));
}

static inline void bank_index_encode(unsigned char out[BANK_INDEX_BYTES], const struct bank_index *index)
{
    memcpy(out,"CHB1",4);
    memcpy(out+4,index->name,32);
    memcpy(out+36,index->build,32);
    bank_put_u32(out+68,index->type);
    bank_put_u32(out+72,index->checksum);
    for (unsigned i=0; i<BANK_COUNT; i++) bank_put_u32(out+BANK_SIZES+4*i,index->size[i]);
    memcpy(out+BANK_HASHES,index->sha,sizeof(index->sha));
}

static inline int bank_index_decode(struct bank_index *index, const unsigned char in[BANK_INDEX_BYTES])
{
    if (memcmp(in,"CHB1",4)) return 0;
    memcpy(index->name,in+4,32);
    memcpy(index->build,in+36,32);
    index->type = content_u32le(in+68);
    index->checksum = content_u32le(in+72);
    for (unsigned i=0; i<BANK_COUNT; i++) index->size[i] = content_u32le(in+BANK_SIZES+4*i);
    memcpy(index->sha,in+BANK_HASHES,sizeof(index->sha));
    return 1;
}

static inline int bank_name_valid(const char *name)
{
    size_t n = strnlen(name,32);
    return n > 0 && n < 32 && strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789_-") == n;
}
#endif
