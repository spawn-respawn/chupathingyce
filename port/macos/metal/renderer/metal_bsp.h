/* Immutable Metal BSP buffers and a bridge to the current opaque material state. */
#ifndef HALO_METAL_BSP_H
#define HALO_METAL_BSP_H
#include <stdbool.h>
#include "gpu.h"
#include "metal_bsp_opaque.h"
#include "metal_world_schedule.h"

bool metal_bsp_schedule_lighting(const struct metal_world_lighting_view *view);

gpu_buffer metal_bsp_buffer_create(const void *data, uint32_t bytes);
void metal_bsp_buffer_destroy(gpu_buffer buffer);
bool metal_bsp_encode(const struct gpu_draw *draw, const struct gpu_constant_store *constants,
	const struct gpu_uniforms *uniforms);
/* Supply either a persistent index buffer or CPU indices for one transient
 * upload. The latter must stay valid until this call returns. */
enum metal_bsp_stream1 { METAL_BSP_STREAM1_NONE, METAL_BSP_STREAM1_LIGHTMAP, METAL_BSP_STREAM1_ALIAS };
bool metal_bsp_draw(enum metal_bsp_stream1 stream1, gpu_buffer vertices, gpu_buffer indices,
	uint32_t first_index, const uint16_t *streamed_indices, uint32_t index_count);
/* Experimental stock opaque passes on the same scene attachments.
 * Textures are native GPU handles. params packs primary/micro scales, bump
 * scale and UV offset, RGB tint and detail operations, and secondary scale
 * with environment mode and enable flag. logical_size is in
 * game viewport pixels, which can differ from the render target dimensions. */
bool metal_bsp_draw_opaque(const struct metal_world_lighting_inputs *inputs, enum metal_bsp_opaque_stage stage,
	bool reject_stencil, const struct gpu_depth_stencil_state *baked_depth,
	gpu_buffer vertices, gpu_buffer indices, uint32_t first_index,
	const uint16_t *streamed_indices, uint32_t index_count, gpu_texture base, gpu_texture light,
	gpu_texture detail, gpu_texture secondary, gpu_texture micro, gpu_texture bump,
	const float params[16], gpu_texture emission, const struct metal_bsp_emission *emission_params);
bool metal_bsp_draw_fog(gpu_buffer vertices, gpu_buffer indices, uint32_t first_index,
	const uint16_t *streamed_indices, uint32_t index_count, gpu_texture atmospheric,
	gpu_texture planar, const struct metal_bsp_fog *fog, const float clip[16],
	const float logical_size[2]);
bool metal_bsp_draw_fog_screen_mask(gpu_texture color, gpu_texture depth, gpu_buffer vertices,
	gpu_buffer indices, uint32_t first_index, const uint16_t *streamed, uint32_t index_count,
	gpu_texture density, const float plane[4], float near_ratio, bool equal_depth, bool write_depth,
	const float clip[16], const float logical_size[2]);
bool metal_bsp_draw_fog_screen(gpu_texture color, gpu_texture depth,
	const gpu_texture maps[METAL_BSP_FOG_SCREEN_LAYERS], unsigned layer_count,
	const struct metal_bsp_fog_screen *params, enum metal_bsp_fog_screen_composite composite,
	const float logical_size[2]);
bool metal_bsp_draw_reflection(gpu_buffer vertices, gpu_buffer indices, uint32_t first_index,
	const uint16_t *streamed_indices, uint32_t index_count, gpu_texture lightmap,
	gpu_texture bump, gpu_texture normalization, gpu_texture reflection,
	const struct metal_bsp_reflection *params, const float clip[16], const float logical_size[2]);
bool metal_bsp_draw_specular(const struct metal_world_lighting_inputs *inputs, gpu_buffer vertices, gpu_buffer indices, uint32_t first_index,
	const uint16_t *streamed, uint32_t index_count, gpu_texture bump, gpu_texture lightmap,
	gpu_texture normalization, gpu_texture attenuation, const struct gpu_sampler_state *sampler,
	const struct metal_bsp_specular *params,
	const float clip[16], const float logical_size[2]);
bool metal_bsp_draw_shadow(gpu_texture color, gpu_texture depth, gpu_buffer vertices,
	gpu_buffer indices, uint32_t first_index, const uint16_t *streamed_indices, uint32_t index_count,
	gpu_texture map, gpu_texture fade, bool reject_stencil, const struct metal_bsp_shadow *params,
	const float clip[16], const float logical_size[2]);
bool metal_bsp_draw_additive(gpu_texture color, gpu_texture depth, gpu_buffer vertices,
	gpu_buffer indices, uint32_t first_index, const uint16_t *streamed_indices, uint32_t index_count,
	const gpu_texture maps[4], const struct gpu_sampler_state samplers[4],
	const struct gpu_depth_stencil_state *depth_state,
	float bias, const struct metal_bsp_additive *params, const float clip[16], const float logical_size[2]);
bool metal_bsp_draw_water(gpu_texture color, gpu_texture depth, gpu_buffer vertices,
	gpu_buffer indices, uint32_t first_index, const uint16_t *streamed, uint32_t index_count,
	const gpu_texture textures[4], const struct gpu_depth_stencil_state *depth_params,
	const struct metal_bsp_water *params, const float clip[16], const float logical_size[2]);
#endif
