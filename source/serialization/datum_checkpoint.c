#ifdef CHUPA_BLOOD_ENTITIES
#include "datum_checkpoint.h"
#include <stdint.h>
#include <stdbool.h>

bool chupa_host_entities_codec_encode(uint64_t callback, uint64_t wire, uint64_t payload)
{
    if (!callback) return false;
    int (*encode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return encode((unsigned char *)(uintptr_t)wire,
                  (const unsigned char *)(uintptr_t)payload) != 0;
}

bool chupa_host_entities_codec_decode(uint64_t callback, uint64_t payload, uint64_t wire)
{
    if (!callback) return false;
    int (*decode)(unsigned char *, const unsigned char *) =
        (int (*)(unsigned char *, const unsigned char *))(uintptr_t)callback;
    return decode((unsigned char *)(uintptr_t)payload,
                  (const unsigned char *)(uintptr_t)wire) != 0;
}

extern uint64_t chupa_blood_entities_datum_save(uint64_t pool, uint64_t codec,
    uint64_t wire, uint64_t capacity);
extern uint32_t chupa_blood_entities_datum_stage(uint64_t pool, uint64_t codec,
    uint64_t wire, uint64_t length);
extern uint32_t chupa_blood_entities_datum_restore(uint64_t pool, uint64_t codec,
    uint64_t wire, uint64_t length, uint64_t scratch, uint64_t bytes);

size_t chupa_datum_save(const struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                        unsigned char *wire, size_t capacity)
{
    if (!p || !codec || !wire) return 0;
    return (size_t)chupa_blood_entities_datum_save((uint64_t)(uintptr_t)p,
        (uint64_t)(uintptr_t)codec, (uint64_t)(uintptr_t)wire, capacity);
}

int chupa_datum_stage(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                      const unsigned char *wire, size_t length)
{
    if (!p || !codec || !wire) return 0;
    return (int)chupa_blood_entities_datum_stage((uint64_t)(uintptr_t)p,
        (uint64_t)(uintptr_t)codec, (uint64_t)(uintptr_t)wire, length);
}

int chupa_datum_restore(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                        const unsigned char *wire, size_t length, void *scratch, size_t bytes)
{
    if (!p || !codec || !wire || !scratch) return 0;
    return (int)chupa_blood_entities_datum_restore((uint64_t)(uintptr_t)p,
        (uint64_t)(uintptr_t)codec, (uint64_t)(uintptr_t)wire, length,
        (uint64_t)(uintptr_t)scratch, bytes);
}
#else
#include "datum_checkpoint.h"
#include "crc32.h"
#include "../../port/linux/game/content_bytes.h"
#include <string.h>

enum { HEADER = 20, TRAILER = 4 };

static void put32(unsigned char *p, uint32_t value)
{
    for (unsigned i=0; i<4; i++) p[i] = (unsigned char)(value >> (8*i));
}

static uint32_t checksum(const unsigned char *wire, size_t length)
{
    return chupa_crc32_update(chupa_crc32_begin(),wire,length-TRAILER) ^ UINT32_MAX;
}

static uint64_t encoded_size(uint16_t live, const struct chupa_datum_codec *codec)
{
    return HEADER + TRAILER + live*(4ull+codec->bytes);
}

size_t chupa_datum_save(const struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                        unsigned char *wire, size_t capacity)
{
    if (!p || !codec || !codec->encode || !wire || codec->stride != p->stride ||
        encoded_size(p->live,codec) > capacity) return 0;
    memcpy(wire,"DPM1",4);
    put32(wire+4,codec->schema);
    put32(wire+8,codec->bytes);
    put32(wire+12,p->capacity | (uint32_t)p->live << 16);
    put32(wire+16,p->cursor | (uint32_t)p->next << 16);
    unsigned char *at = wire+HEADER;
    int32_t start = 0;
    for (uint32_t i=0; i<p->live; i++) {
        uint32_t handle = chupa_datum_scan(p,start,1);
        if (handle == UINT32_MAX) return 0;
        put32(at,handle);
        const unsigned char *record = chupa_datum_get(p,handle);
        if (!codec->encode(at+4,record+2)) return 0;
        at += 4ull+codec->bytes;
        start = chupa_entity_slot(handle)+1;
    }
    size_t length = (size_t)encoded_size(p->live,codec);
    put32(at,checksum(wire,length));
    return length;
}

int chupa_datum_stage(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                      const unsigned char *wire, size_t length)
{
    if (!p || !codec || !codec->decode || !wire || !p->records || !p->capacity || p->stride < 2 ||
        codec->stride != p->stride || length < HEADER+TRAILER || memcmp(wire,"DPM1",4) ||
        content_u32le(wire+4) != codec->schema || content_u32le(wire+8) != codec->bytes ||
        content_u16le(wire+12) != p->capacity) return 0;
    uint16_t live = content_u16le(wire+14), cursor = content_u16le(wire+16), next = content_u16le(wire+18);
    if (!next || cursor > live || live > p->capacity || length != encoded_size(live,codec) ||
        checksum(wire,length) != content_u32le(wire+length-TRAILER)) return 0;
    chupa_datum_reset(p,next);
    const unsigned char *at = wire+HEADER;
    int32_t previous = -1;
    for (uint32_t i=0; i<live; i++) {
        uint32_t handle = content_u32le(at);
        int32_t slot = chupa_entity_slot(handle);
        if (slot <= previous || (i < cursor && (uint32_t)slot != i) ||
            chupa_datum_new_at(p,handle) == UINT32_MAX) return 0;
        unsigned char *record = chupa_datum_get(p,handle);
        if (!codec->decode(record+2,at+4)) return 0;
        previous = slot;
        at += 4ull+codec->bytes;
    }
    p->cursor = cursor;
    p->next = next;
    return 1;
}

int chupa_datum_restore(struct chupa_datum_pool *p, const struct chupa_datum_codec *codec,
                        const unsigned char *wire, size_t length, void *scratch, size_t bytes)
{
    if (!p || !scratch || scratch == p->records || !p->stride ||
        p->capacity > bytes / p->stride) return 0;
    struct chupa_datum_pool temp = *p;
    temp.records = scratch;
    if (!chupa_datum_stage(&temp,codec,wire,length)) return 0;
    /* Keep the destination address and vacant payload bytes, just as reset does. */
    chupa_datum_reset(p,temp.next);
    for (uint32_t slot=0; slot<temp.end; slot++) {
        size_t offset = slot*(size_t)p->stride;
        if (temp.records[offset] || temp.records[offset+1])
            memcpy(p->records+offset,temp.records+offset,p->stride);
    }
    p->cursor = temp.cursor;
    p->end = temp.end;
    p->live = temp.live;
    return 1;
}
#endif
