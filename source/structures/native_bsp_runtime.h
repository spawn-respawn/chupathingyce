/* Game-side BSP lifetime and surface draw hooks (macOS Metal). */
#ifndef HALO_NATIVE_BSP_RUNTIME_H
#define HALO_NATIVE_BSP_RUNTIME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct structure_bsp;
struct vertex_buffer;
struct render_fog;
/* Explicit fixed-tick rendering fixtures; never change loaded tags. */
enum native_bsp_fixture { NATIVE_BSP_FIXTURE_NONE, NATIVE_BSP_FIXTURE_MIRROR, NATIVE_BSP_FIXTURE_FOG };
enum native_bsp_fixture structure_render_native_bsp_fixture(void);
void rasterizer_native_bsp_fixture_fog(struct render_fog *fog);
/* Borrow the current secondary render target; never bind it to a legacy texture stage. */
uint32_t rasterizer_native_bsp_mirror_target(void);
uint32_t rasterizer_native_bsp_shadow_target(bool convolved);
bool structure_render_native_bsp_shadow_enabled(void);
struct metal_bsp_fog_screen;
bool structure_render_native_bsp_fog_screen_mask(int32_t density_tag, const float plane[4],
	float near_ratio, bool equal_depth, bool write_depth);
bool structure_render_native_bsp_fog_screen(int32_t map_tag, unsigned layers, const short *frames,
	const struct metal_bsp_fog_screen *params, bool multipass, bool second_pass);
struct metal_bsp_shadow;
bool structure_render_native_bsp_shadow(uint32_t shadow_map, bool reject_stencil,
	const struct metal_bsp_shadow *params);
void structure_render_native_bsp_load(const struct structure_bsp *bsp,
	const void *bsp_bytes, size_t bsp_size);
void structure_render_native_bsp_dispose(void);
struct metal_world_lighting_view;
/* Called after BSP visibility preparation. False means no passes were submitted. */
bool structure_render_native_bsp_schedule_lighting(const struct metal_world_lighting_view *view);
/* Coverage of the latest window's BSP passes, for fixed-tick captures. */
void structure_render_native_bsp_report(void);

struct shader_environment_properties;
struct metal_bsp_specular;
/* The caller supplies the authored light projection and the per-material UV transform.
 * The draw borrows the game's current light textures. */
bool structure_render_native_bsp_dynamic_light(const struct shader_environment_properties *env,
	const struct metal_bsp_specular *params);

struct tag_reference;
struct shader;
void structure_render_native_bsp_preload_map(const struct tag_reference *map, short permutation, bool default_base);
void rasterizer_native_bsp_preload_generic(const struct shader *shader, short permutation);
void rasterizer_native_bsp_preload_water(const struct shader *shader, short permutation);
struct metal_bsp_additive;
bool structure_render_native_bsp_transparency_enabled(void);
bool structure_render_native_bsp_additive(const struct vertex_buffer *vertices, int32_t buffer,
	int32_t first, int32_t count, const struct tag_reference *const bitmaps[4], short permutation,
	const unsigned sampler_flags[4], float bias, struct metal_bsp_additive *params);

struct metal_bsp_water;
struct transparent_geometry_group;
bool structure_render_native_bsp_water_enabled(void);
bool structure_render_native_bsp_water(const struct transparent_geometry_group *group,
	const struct tag_reference *base, const struct tag_reference *reflection, uint32_t ripples,
	struct metal_bsp_water *params);
uint32_t rasterizer_native_bsp_water_ripples(short levels);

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
