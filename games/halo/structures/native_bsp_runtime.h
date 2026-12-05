/* Game-side BSP lifetime and opaque draw hooks (macOS Metal). */
#ifndef HALO_NATIVE_BSP_RUNTIME_H
#define HALO_NATIVE_BSP_RUNTIME_H
#include <stdbool.h>
#include <stddef.h>

struct structure_bsp;
void structure_render_native_bsp_load(const struct structure_bsp *bsp,
	const void *bsp_bytes, size_t bsp_size);
void structure_render_native_bsp_dispose(void);
/* Coverage of the latest opaque passes, for fixed-tick captures. */
void structure_render_native_bsp_report(void);

enum native_bsp_pass
{
	NATIVE_BSP_LIGHTMAP, NATIVE_BSP_DIFFUSE, NATIVE_BSP_SPECULAR,
	NATIVE_BSP_REFLECTION_MASK, NATIVE_BSP_MIRROR, NATIVE_BSP_PASS_COUNT,
};

/* True only if the matching scoped opaque draw was encoded. */
bool structure_render_native_bsp_draw(enum native_bsp_pass pass);
#endif
