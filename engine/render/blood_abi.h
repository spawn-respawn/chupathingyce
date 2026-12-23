/* Blood-owned texture ABI. The public engine headers in render/ remain the
 * C-facing contracts; these declarations are used only by the optional C
 * bridge units when CHUPA_BLOOD_RENDER is selected. Inputs and outputs are
 * borrowed for the synchronous call and are never retained. */
#ifndef CHUPA_RENDER_BLOOD_ABI_H
#define CHUPA_RENDER_BLOOD_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool chupa_blood_render_bc_decode(uint32_t format, uint32_t width, uint32_t height,
    uint32_t depth, const void *source, size_t source_bytes,
    void *destination, size_t destination_bytes);

bool chupa_blood_render_texel_decode(uint32_t format, uint32_t width, uint32_t height,
    uint32_t depth, uint32_t order, uint64_t pitch_bytes,
    const void *source, size_t source_bytes, const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes);

#endif
