#ifndef CHUPA_HALO_SCRIPT_FRAMES_ABI_H
#define CHUPA_HALO_SCRIPT_FRAMES_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for the script row frame save/stage pointer rebasing policy. */
enum {
    CHUPA_HALO_SCRIPT_FRAMES_TOP = 16,
    CHUPA_HALO_SCRIPT_FRAMES_RESULT = 24,
    CHUPA_HALO_SCRIPT_FRAMES_STACK = 28,
    CHUPA_HALO_SCRIPT_FRAMES_STACK_BYTES = 2048,
    CHUPA_HALO_SCRIPT_FRAMES_ROW = 2080,
    CHUPA_HALO_SCRIPT_FRAMES_PREVIOUS = 0,
    CHUPA_HALO_SCRIPT_FRAMES_EXPRESSION = 8,
    CHUPA_HALO_SCRIPT_FRAMES_DEST = 16,
    CHUPA_HALO_SCRIPT_FRAMES_SIZE = 24,
    CHUPA_HALO_SCRIPT_FRAMES_DATA = 26,
    CHUPA_HALO_SCRIPT_FRAMES_FRAME = 32,
};

struct chupa_halo_script_frame_bases {
    uint64_t row;
    uint64_t globals;
    uint64_t legacy_row;
    uint64_t legacy_globals;
    uint32_t global_count;
};

bool chupa_blood_halo_script_frames_convert(
    unsigned char *dst, size_t dst_len, const unsigned char *src, size_t src_len,
    const struct chupa_halo_script_frame_bases *bases, size_t bases_len, bool save);

#endif
