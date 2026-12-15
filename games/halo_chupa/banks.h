/* Converted Halo resources. Offsets in the tag graph address the packed banks,
 * not the source file. The original simulation still owns Xbox pointer fixups. */
#ifndef CHUPA_BANKS_H
#define CHUPA_BANKS_H
#include <stdint.h>
#include <string.h>
#include "../../engine/serialization/content_sha256.h"

enum { PIXELS, SAMPLES, STRUCTURES, TAGS, BANK_COUNT };
enum { BANK_BASE = 2048, BANK_LIMIT = 0x11600000, TAG_LIMIT = 0x1600000 };
static const char *const bank_names[BANK_COUNT] = {"pixels", "samples", "structures", "tags"};
struct bank_index {
    char magic[4], name[32], build[32];
    uint32_t type, checksum, size[BANK_COUNT];
    unsigned char sha[BANK_COUNT][CONTENT_SHA256_SIZE];
};

static inline int bank_name_valid(const char *name)
{
    size_t n = strnlen(name,32);
    return n > 0 && n < 32 && strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789_-") == n;
}
#endif
