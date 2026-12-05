/* Game-side BSP lifetime and the opaque lightmap draw hook (macOS Metal). */
#ifndef HALO_NATIVE_BSP_RUNTIME_H
#define HALO_NATIVE_BSP_RUNTIME_H
#include <stdbool.h>
#include <stddef.h>

struct structure_bsp;
void structure_render_native_bsp_load(const struct structure_bsp *bsp,
	const void *bsp_bytes, size_t bsp_size);
void structure_render_native_bsp_dispose(void);
/* Coverage of the latest opaque lightmap pass, for fixed-tick captures. */
void structure_render_native_bsp_report(void);
/* True only if the scoped opaque lightmap draw was encoded. */
bool structure_render_native_lightmap_draw(void);
#endif
