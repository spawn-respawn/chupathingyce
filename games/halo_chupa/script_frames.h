#ifndef HALO_SCRIPT_FRAMES_H
#define HALO_SCRIPT_FRAMES_H

#include <stdint.h>

/* LP64 inline thread shape. Game-side assertions guard these offsets.
 * Stack frames need not be aligned, including on arm64 macOS. */
enum {
    HS_TOP = 16, HS_RESULT = 24, HS_STACK = 28, HS_STACK_BYTES = 2048, HS_ROW = 2080,
    HS_PREVIOUS = 0, HS_EXPRESSION = 8, HS_DEST = 16, HS_SIZE = 24, HS_DATA = 26, HS_FRAME = 32
};

/* Save: src points to a live row, dst to an isolated image slot.
 * Stage: dst is scratch. Pointers must target the final live row/globals,
 * never scratch. Legacy pointers are accepted only relative to their slot. */
struct halo_script_bases {
    uintptr_t row, globals, legacy_row, legacy_globals;
    unsigned global_count;
};
int halo_script_frames(unsigned char *dst, const unsigned char *src,
                       const struct halo_script_bases *bases, int save);

#endif
