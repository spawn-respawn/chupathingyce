#ifndef HALO_METAL_HDR_H
#define HALO_METAL_HDR_H

#include <stdint.h>

enum metal_hdr_glow
{
    METAL_HDR_GLOW_NONE, METAL_HDR_GLOW_WEAPON, METAL_HDR_GLOW_HUD, METAL_HDR_GLOW_LIGHT
};

/* Inputs use macOS EDR's desktop-white units, except the user settings
   in nits (zero selects the system/default value). */
void macos_metal_hdr_enable_output(void);
void macos_metal_hdr_display(float headroom, int32_t paper_nits, int32_t peak_nits, int32_t ui_nits);
float macos_metal_hdr_headroom(void);
void macos_metal_tone_map(uint32_t handle, const int32_t corners[4], float curve, float exposure);

#endif
