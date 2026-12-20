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
