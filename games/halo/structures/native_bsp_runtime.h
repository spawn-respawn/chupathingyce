/* Game-side BSP lifetime and surface draw hooks (macOS Metal). */
#ifndef HALO_NATIVE_BSP_RUNTIME_H
#define HALO_NATIVE_BSP_RUNTIME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct structure_bsp;
struct vertex_buffer;
void structure_render_native_bsp_load(const struct structure_bsp *bsp,
	const void *bsp_bytes, size_t bsp_size);
void structure_render_native_bsp_dispose(void);
/* Coverage of the latest window's BSP passes, for fixed-tick captures. */
void structure_render_native_bsp_report(void);

enum native_bsp_pass
{
	NATIVE_BSP_LIGHTMAP, NATIVE_BSP_DIFFUSE, NATIVE_BSP_SPECULAR,
	NATIVE_BSP_REFLECTION_MASK, NATIVE_BSP_MIRROR, NATIVE_BSP_REFLECTION,
	NATIVE_BSP_FOG, NATIVE_BSP_FOG_SCREEN, NATIVE_BSP_SPECULAR_LIGHT,
	NATIVE_BSP_DIFFUSE_LIGHT, NATIVE_BSP_SHADOW, NATIVE_BSP_TRANSPARENT, NATIVE_BSP_PASS_COUNT,
};

/* Only draws with an exact match in the current BSP submission scope. */
bool structure_render_native_bsp_draw(const struct vertex_buffer *vertices,
	const struct vertex_buffer *lightmap, int32_t buffer, int32_t first, int32_t count);
#endif
