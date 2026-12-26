#include "script_frames.h"
#include <string.h>

/* TOP carries a version and a row offset. Other non-null references are
 * row offsets, or a globals slot number tagged separately. */
#define STACK_V1 UINT64_C(0x4853310000000000)
#define GLOBAL UINT64_C(0x10000)

static uint64_t load(const unsigned char *p)
{
    uint64_t value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static void put(unsigned char *p, uint64_t value)
{
    memcpy(p, &value, sizeof(value));
}

int halo_script_frames(unsigned char *dst, const unsigned char *src,
                       const struct halo_script_bases *b, int save)
{
    if (!dst || !src || dst == src || !b || src[2] >= 3 || (src[3] & ~7u) || b->global_count > 1024) return 0;
    uint64_t top = load(src+HS_TOP);
    int encoded = !save && (top >> 32) == (STACK_V1 >> 32);
    uint64_t base = save ? b->row : b->legacy_row;
    uint64_t globals = save ? b->globals : b->legacy_globals;
    if (!encoded && !base) return 0;
    uint64_t cursor = encoded ? top - STACK_V1 : top - base;
    if (cursor < HS_STACK || cursor > HS_STACK+HS_STACK_BYTES-HS_FRAME) return 0;
    memset(dst, 0, HS_ROW);
    memcpy(dst, src, HS_TOP);
    memcpy(dst+HS_RESULT, src+HS_RESULT, 4);
    put(dst+HS_TOP, (save ? STACK_V1 : b->row) + cursor);
    for (unsigned child = 0;;) {
        const unsigned char *in = src + cursor;
        unsigned char *out = dst + cursor;
        uint16_t size;
        memcpy(&size, in+HS_SIZE, 2);
        if (size > HS_STACK+HS_STACK_BYTES-cursor-HS_DATA ||
            (child && cursor+HS_FRAME+size != child)) return 0;
        memcpy(out+HS_EXPRESSION, in+HS_EXPRESSION, 4);
        memcpy(out+HS_SIZE, in+HS_SIZE, 2+size);
        /* A result is live only while the child supplying it is active. */
        if (child) {
            uint64_t dest = load(in+HS_DEST);
            uint64_t local = encoded ? dest : dest-base;
            uint64_t global = encoded ? dest-GLOBAL : (dest-globals-4)/8;
            if (local == HS_RESULT || (size >= 4 && local >= cursor+HS_DATA &&
                                      local <= cursor+HS_DATA+size-4)) {
                put(out+HS_DEST, (save ? 0 : b->row)+local);
            } else if (global < b->global_count && (encoded || (globals && dest == globals+global*8+4))) {
                put(out+HS_DEST, save ? GLOBAL+global : b->globals+global*8+4);
            } else return 0;
        }
        uint64_t previous = load(in+HS_PREVIOUS);
        if (cursor == HS_STACK) return previous == 0;
        previous = encoded ? previous : previous-base;
        if (previous < HS_STACK || previous > cursor-HS_FRAME || cursor < HS_STACK+HS_FRAME) return 0;
        put(out+HS_PREVIOUS, (save ? 0 : b->row)+previous);
        child = (unsigned)cursor;
        cursor = previous;
    }
}

/* HST1 is carried by CST1 (which supplies length, version and checksum).
 * A row stores its full handle, type/flags, script and sleep scalars, result,
 * then root-to-leaf frames. A zero result destination terminates the chain.
 * Frames are implicit neighbours: no frame pointers or unused bytes on wire.
 * VM data is same-map little-endian, not a portable script interchange. */
enum { THREAD_HEADER = 10, THREAD_FIELDS = 22, FRAME_FIELDS = 10 };

static int destination_valid(uint32_t destination, const struct chupa_datum_pool *globals)
{
    if (destination < GLOBAL) return 1; /* local span checked by halo_script_frames */
    unsigned slot = destination-GLOBAL;
    if (slot >= globals->end) return 0;
    const unsigned char *row = globals->records + slot*globals->stride;
    return row[0] || row[1];
}

static int thread_shape(const struct chupa_datum_pool *threads, const struct chupa_datum_pool *globals)
{
    return threads && threads->records && threads->stride == HS_ROW && threads->capacity &&
        threads->capacity <= 256 && globals && globals->records && globals->stride == 8 &&
        globals->end <= globals->capacity && globals->capacity <= 1024;
}

size_t halo_threads_save(const struct chupa_datum_pool *threads, const struct chupa_datum_pool *globals,
                         unsigned char *out, size_t capacity)
{
    if (!out || capacity < THREAD_HEADER || !thread_shape(threads, globals) || !threads->next ||
        threads->cursor > threads->live || threads->live > threads->end || threads->end > threads->capacity) return 0;
    uint16_t counts[] = {threads->capacity, threads->cursor, threads->end, threads->live, threads->next};
    memcpy(out, counts, sizeof(counts));
    size_t at = THREAD_HEADER;
    unsigned live = 0, end = 0;
    for (unsigned i = 0; i < threads->end; ++i) {
        const unsigned char *row = threads->records + i*HS_ROW;
        uint16_t generation;
        memcpy(&generation, row, 2);
        if (!generation) {
            if (i < threads->cursor) return 0;
            continue;
        }
        unsigned char encoded[HS_ROW];
        struct halo_script_bases bases = {(uintptr_t)row, (uintptr_t)globals->records, 0, 0, globals->end};
        if (capacity-at < THREAD_FIELDS || !halo_script_frames(encoded, row, &bases, 1)) return 0;
        uint32_t id = chupa_entity_handle(i, generation);
        memcpy(out+at, &id, 4);
        memcpy(out+at+4, encoded+2, 14);
        memcpy(out+at+18, encoded+HS_RESULT, 4);
        at += THREAD_FIELDS;
        unsigned cursor = HS_STACK;
        for (;;) {
            const unsigned char *frame = encoded+cursor;
            uint16_t size;
            memcpy(&size, frame+HS_SIZE, 2);
            uint32_t dest = (uint32_t)load(frame+HS_DEST);
            if (capacity-at < (size_t)FRAME_FIELDS+size || !destination_valid(dest, globals)) return 0;
            memcpy(out+at, frame+HS_EXPRESSION, 4);
            memcpy(out+at+4, &dest, 4);
            memcpy(out+at+8, frame+HS_SIZE, 2+size);
            at += FRAME_FIELDS+size;
            if (!dest) break;
            cursor += HS_FRAME+size;
        }
        ++live;
        end = i+1;
    }
    return live == threads->live && end == threads->end ? at : 0;
}

int halo_threads_stage(const struct chupa_datum_pool *threads, const struct chupa_datum_pool *globals,
                       struct chupa_datum_pool *candidate, const unsigned char *in, size_t bytes)
{
    if (!in || bytes < THREAD_HEADER || !thread_shape(threads, globals) ||
        !candidate || !candidate->records || candidate->records == threads->records ||
        candidate->stride != HS_ROW || candidate->capacity != threads->capacity) return 0;
    uint16_t counts[5];
    memcpy(counts, in, sizeof(counts));
    unsigned cursor = counts[1], end = counts[2], live = counts[3];
    if (counts[0] != threads->capacity || cursor > live || live > end || end > counts[0] || !counts[4]) return 0;
    chupa_datum_reset(candidate, counts[4]);
    size_t at = THREAD_HEADER;
    for (unsigned i = 0; i < live; ++i) {
        if (bytes-at < THREAD_FIELDS) return 0;
        uint32_t id;
        memcpy(&id, in+at, 4);
        unsigned slot = chupa_entity_slot(id);
        if (slot < candidate->end || slot >= end || (i < cursor && slot != i) ||
            chupa_datum_new_at(candidate, id) == UINT32_MAX) return 0;
        unsigned char encoded[HS_ROW] = {0};
        uint16_t generation = chupa_entity_generation(id);
        memcpy(encoded, &generation, 2);
        memcpy(encoded+2, in+at+4, 14);
        memcpy(encoded+HS_RESULT, in+at+18, 4);
        at += THREAD_FIELDS;
        unsigned frame = HS_STACK, previous = 0;
        for (;;) {
            if (frame > HS_STACK+HS_STACK_BYTES-HS_FRAME || bytes-at < FRAME_FIELDS) return 0;
            uint32_t dest;
            uint16_t size;
            memcpy(&dest, in+at+4, 4);
            memcpy(&size, in+at+8, 2);
            if (size > bytes-at-FRAME_FIELDS || size > HS_STACK+HS_STACK_BYTES-frame-HS_DATA ||
                !destination_valid(dest, globals)) return 0;
            put(encoded+frame+HS_PREVIOUS, previous);
            memcpy(encoded+frame+HS_EXPRESSION, in+at, 4);
            put(encoded+frame+HS_DEST, dest);
            memcpy(encoded+frame+HS_SIZE, in+at+8, 2+size);
            at += FRAME_FIELDS+size;
            if (!dest) break;
            previous = frame;
            frame += HS_FRAME+size;
        }
        put(encoded+HS_TOP, STACK_V1+frame);
        struct halo_script_bases bases = {(uintptr_t)(threads->records + slot*HS_ROW),
                                         (uintptr_t)globals->records, 0, 0, globals->end};
        if (!halo_script_frames(candidate->records + slot*HS_ROW, encoded, &bases, 0)) return 0;
    }
    candidate->cursor = cursor;
    candidate->next = counts[4];
    return at == bytes && candidate->end == end;
}
