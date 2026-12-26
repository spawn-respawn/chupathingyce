/* Requires structure_render.c's private material and render declarations. */
#ifdef HALO_NATIVE_BSP_RUNTIME_IMPLEMENTATION
#include "native_bsp_runtime.h"
#include "native_bsp_mesh.h"
#include "metal_bsp.h"
#include "metal_world_schedule.h"
#include "../bitmaps/bitmap_group.h"
#include "../bitmaps/bitmaps.h"
#include "../cache/cache_files.h"
#include "../main/main.h"
#include "../math/periodic_functions.h"
#include "../game/game_globals.h"
#include "../scenario/scenario.h"
#include "../scenario/fog_definitions.h"
#include "../tag_files/tag_files.h"
#include "../render/bc_decode.h"
#include "../render/texel_decode.h"
#include "../rasterizer/rasterizer_console_vars.h"
#include "../rasterizer/rasterizer_transparent_geometry.h"
#include "../shaders/shader_environment_definition.h"
#include <xtl.h>
#include "../../port/linux/src/xgpu.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* Bound both retained Metal storage and the amount of decoding at BSP load. */
enum
{
	NATIVE_BSP_MESH_LIMIT = 512,
	NATIVE_BSP_BYTE_LIMIT = 32 * 1024 * 1024,
	NATIVE_BSP_MATERIAL_LIMIT = 4096,
};

enum native_opaque_result
{
	NATIVE_OPAQUE_UNSEEN, NATIVE_OPAQUE_NATIVE, NATIVE_OPAQUE_FRAME, NATIVE_OPAQUE_GEOMETRY,
	NATIVE_OPAQUE_NO_LIGHTMAP, NATIVE_OPAQUE_SHADER, NATIVE_OPAQUE_COMBINER,
	NATIVE_OPAQUE_MISSING_MAP, NATIVE_OPAQUE_BITMAP, NATIVE_OPAQUE_DRAW, NATIVE_OPAQUE_NO_BAKED,
};

static const char *const native_opaque_results[] = {
	"unseen", "native", "frame-state", "geometry", "no-lightmap", "shader-kind", "combiner",
	"missing-map", "bitmap-format-or-budget", "draw-rejected", "no-baked-draw",
};

struct native_bsp_opaque_material
{
	metal_bsp_material_id binding;
	const struct bitmap_data *lightmap;
	float params[16];
	enum native_opaque_result prepared;
	int32_t draw_buffer, draw_first, draw_count;
	uint32_t draw_window;
};

struct native_bsp_mesh
{
	const struct structure_material *material;
	gpu_buffer vertices, indices;
	uint16_t *cpu_indices;
	uint32_t first_surface, surface_count;
	struct native_bsp_opaque_material opaque;
	short lightmap_index;
};

static struct
{
	struct native_bsp_mesh meshes[NATIVE_BSP_MESH_LIMIT];
	uint16_t surface_slot[MAXIMUM_SURFACES_PER_STRUCTURE]; /* zero = not uploaded */
	uint32_t count;
	bool announced_draw[NATIVE_BSP_PASS_COUNT];
} native_bsp;

enum native_bsp_draw_result
{
	NATIVE_BSP_UNBUFFERED, NATIVE_BSP_DRAW_REJECTED, NATIVE_BSP_ENCODED, NATIVE_BSP_STREAMED,
	NATIVE_BSP_RESULT_COUNT,
};

static struct
{
	uint32_t chunks, triangles;
} native_bsp_coverage[NATIVE_BSP_PASS_COUNT][NATIVE_BSP_RESULT_COUNT];

static const char *const native_bsp_pass_names[NATIVE_BSP_PASS_COUNT] = {
	"lightmap", "diffuse", "specular", "reflection-mask", "mirror", "reflection",
	"fog", "fog-screen", "specular-light", "diffuse-light", "shadow", "transparent",
};

static void native_bsp_reset_coverage(enum native_bsp_pass pass)
{
	for (unsigned i = 0; i < NATIVE_BSP_RESULT_COUNT; ++i)
	{
		native_bsp_coverage[pass][i].chunks = 0;
		native_bsp_coverage[pass][i].triangles = 0;
	}
}

struct native_bsp_selection
{
	struct native_bsp_mesh *mesh;
	const struct vertex_buffer *vertices;
	const int32_t *sparse_surfaces;
	uint32_t first, count;
	int32_t buffer, first_triangle, triangle_count;
	enum native_bsp_draw_result result;
	enum native_bsp_pass pass;
	bool requested;
};

static struct native_bsp_selection native_bsp_draw_selection;
/* Queued BSP groups borrow the current window's visibility list until
   the transparent queue is drained. Never carry them to another window. */
static struct native_bsp_selection native_bsp_deferred[NATIVE_BSP_MESH_LIMIT];
static uint32_t native_bsp_deferred_count;

static struct
{
	bool enabled, mirror_enabled, water_enabled, specular_enabled, point_specular_enabled;
	bool dynamic_enabled, fog_screen_enabled;
	uint32_t fog_screen_masks[2], fog_screen_composites[2];
	uint32_t dynamic_triangles[2], dynamic_legacy_triangles[2];
	uint32_t paired_light_triangles, paired_lit_surfaces;
	uint32_t lighting_schedules, batched_triangles[2];
	uint32_t light_draws[MAXIMUM_SURFACES_PER_STRUCTURE];
	uint32_t specular_triangles, specular_legacy_triangles, point_specular_triangles;
	uint32_t water_triangles, water_legacy_triangles;
	uint32_t mirror_triangles, mirror_legacy_triangles;
	uint32_t triangles, window;
	uint32_t fog_triangles, fog_legacy_triangles, fog_list_triangles;
	uint32_t shadow_triangles, shadow_legacy_triangles;
	uint32_t additive_triangles, transparent_legacy_triangles;
	uint32_t reflection_triangles[2], reflection_legacy_triangles[2];
	struct {
		int32_t shader;
		uint32_t triangles[2];
		enum native_opaque_result result[2];
	} coverage[MAXIMUM_SURFACES_PER_STRUCTURE];
} native_bsp_opaque;

static void native_bsp_begin_window(void)
{
	native_bsp_draw_selection.vertices = NULL;
	native_bsp_deferred_count = 0;
	native_bsp_opaque.lighting_schedules = 0;
	memset(native_bsp_opaque.batched_triangles, 0, sizeof(native_bsp_opaque.batched_triangles));
	memset(native_bsp_opaque.fog_screen_masks, 0, sizeof(native_bsp_opaque.fog_screen_masks));
	memset(native_bsp_opaque.fog_screen_composites, 0, sizeof(native_bsp_opaque.fog_screen_composites));
	native_bsp_opaque.mirror_triangles = 0;
	native_bsp_opaque.mirror_legacy_triangles = 0;
	native_bsp_opaque.specular_triangles = 0;
	native_bsp_opaque.specular_legacy_triangles = 0;
	native_bsp_opaque.point_specular_triangles = 0;
	memset(native_bsp_opaque.dynamic_triangles, 0, sizeof(native_bsp_opaque.dynamic_triangles));
	memset(native_bsp_opaque.dynamic_legacy_triangles, 0, sizeof(native_bsp_opaque.dynamic_legacy_triangles));
	native_bsp_opaque.water_triangles = 0;
	native_bsp_opaque.water_legacy_triangles = 0;
	if (native_bsp_opaque.enabled && native_bsp_opaque.dynamic_enabled)
	{
		native_bsp_opaque.paired_light_triangles = 0;
		native_bsp_opaque.paired_lit_surfaces = 0;
		memset(native_bsp_opaque.light_draws, 0, sizeof(native_bsp_opaque.light_draws));
	}
	if (native_bsp_opaque.enabled)
	{
		if (++native_bsp_opaque.window == 0)
		{
			for (uint32_t i = 0; i < native_bsp.count; ++i)
				native_bsp.meshes[i].opaque.draw_window = 0;
			native_bsp_opaque.window = 1;
		}
		native_bsp_opaque.triangles = 0;
		native_bsp_opaque.fog_triangles = 0;
		native_bsp_opaque.fog_list_triangles = 0;
		native_bsp_opaque.fog_legacy_triangles = 0;
		native_bsp_opaque.shadow_triangles = 0;
		native_bsp_opaque.shadow_legacy_triangles = 0;
		native_bsp_opaque.additive_triangles = 0;
		native_bsp_opaque.transparent_legacy_triangles = 0;
		memset(native_bsp_opaque.reflection_triangles, 0, sizeof(native_bsp_opaque.reflection_triangles));
		memset(native_bsp_opaque.reflection_legacy_triangles, 0, sizeof(native_bsp_opaque.reflection_legacy_triangles));
		memset(native_bsp_opaque.coverage, 0, sizeof(native_bsp_opaque.coverage));
	}
	for (unsigned pass = 0; pass < NATIVE_BSP_PASS_COUNT; ++pass)
		native_bsp_reset_coverage((enum native_bsp_pass)pass);
}

struct native_bsp_lighting_scope
{
	struct metal_world_lighting_inputs inputs;
	struct gpu_depth_stencil_state baked_depth;
	bool reject_albedo_stencil;
};

/* Old synchronous submitters have no scene argument yet. Borrow this scope
 * only during the schedule, never between windows or frames. */
static const struct native_bsp_lighting_scope *native_bsp_lighting;
static void native_bsp_clip_transform(const struct render_frustum *frustum, float clip[4][4]);
static bool structure_render_collect_opaque(struct metal_bsp_opaque_batch *batch);

bool structure_render_native_bsp_schedule_lighting(const struct metal_world_lighting_view *view)
{
	if (!view || !view->submit || native_bsp_lighting || !native_bsp_opaque.enabled ||
		!native_bsp.count || !render.environment_surface_count ||
		global_window_parameters.has_mirror || global_window_parameters.rasterizer_target != 0 ||
		global_window_parameters.window_index != 0 || render.local_player_index == NONE ||
		!global_window_parameters.frustum.projection_valid || main_get_window_count() != 1)
		return false;
	const rectangle2d *viewport = &global_window_parameters.camera.viewport_bounds;
	const int width = viewport->x1 - viewport->x0, height = viewport->y1 - viewport->y0;
	struct native_bsp_lighting_scope scope = {0};
	if (width <= 0 || height <= 0 ||
		!xgpu_shadow_receiver_targets(&scope.inputs.color, &scope.inputs.depth_stencil, width, height))
		return false;
	scope.inputs.logical_size[0] = width;
	scope.inputs.logical_size[1] = height;
	native_bsp_clip_transform(&global_window_parameters.frustum, scope.inputs.clip);
	/* Baked inherits stencil from the preceding object pass; albedo selects
	 * the legacy mode-5 test independently after the decal passes. */
	xgpu_bsp_additive_depth(&scope.baked_depth);
	scope.baked_depth.depth_test = scope.baked_depth.depth_write = 1;
	scope.baked_depth.depth_function = GPU_COMPARE_LESS_EQUAL;
	scope.reject_albedo_stencil = rasterizer_debug_options.stencil_mask_enabled;
	struct metal_world_lighting_view request = *view;
	request.inputs = &scope.inputs;
	struct metal_bsp_opaque_batch batch = {
		.baked_depth = scope.baked_depth, .reject_albedo_stencil = scope.reject_albedo_stencil,
	};
	native_bsp_lighting = &scope;
	const bool prepared = structure_render_collect_opaque(&batch);
	const bool scheduled = metal_bsp_schedule_lighting(&request, prepared ? &batch : NULL);
	native_bsp_lighting = NULL;
	if (!scheduled)
		return false;
	++native_bsp_opaque.lighting_schedules;
	return true;
}

static uint16_t native_bsp_sparse_indices[MAXIMUM_RENDERED_ENVIRONMENT_SURFACES * 3];

void structure_render_native_bsp_report(void)
{
	if (!native_bsp.count && !native_bsp_opaque.enabled && !native_bsp_opaque.mirror_enabled &&
		!native_bsp_opaque.water_enabled && !native_bsp_opaque.specular_enabled &&
		!native_bsp_opaque.point_specular_enabled && !native_bsp_opaque.dynamic_enabled &&
		!native_bsp_opaque.fog_screen_enabled)
		return;
	if (native_bsp_opaque.fog_screen_enabled)
		fprintf(stderr, "Metal BSP fog-screen material: native=%u/%u legacy=%u/%u at capture\n",
			native_bsp_opaque.fog_screen_masks[0], native_bsp_opaque.fog_screen_composites[0],
			native_bsp_opaque.fog_screen_masks[1], native_bsp_opaque.fog_screen_composites[1]);
	if (native_bsp_opaque.dynamic_enabled)
		for (unsigned i = 0; i < 2; ++i)
			fprintf(stderr, "Metal BSP %s material: native=%u legacy=%u triangles at capture\n",
				i ? "spot specular" : "dynamic diffuse", native_bsp_opaque.dynamic_triangles[i],
				native_bsp_opaque.dynamic_legacy_triangles[i]);
	if (native_bsp_opaque.enabled && native_bsp_opaque.dynamic_enabled)
		fprintf(stderr, "Metal BSP world lighting: %u dynamic triangles overlap %u paired material surfaces\n",
			native_bsp_opaque.paired_light_triangles, native_bsp_opaque.paired_lit_surfaces);
	if (native_bsp_opaque.point_specular_enabled)
		fprintf(stderr, "Metal BSP point specular material: native=%u triangles at capture\n",
			native_bsp_opaque.point_specular_triangles);
	if (native_bsp_opaque.specular_enabled)
		fprintf(stderr, "Metal BSP specular material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.specular_triangles, native_bsp_opaque.specular_legacy_triangles);
	if (native_bsp_opaque.water_enabled)
		fprintf(stderr, "Metal BSP water material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.water_triangles, native_bsp_opaque.water_legacy_triangles);
	if (native_bsp_opaque.mirror_enabled)
		fprintf(stderr, "Metal BSP mirror material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.mirror_triangles, native_bsp_opaque.mirror_legacy_triangles);
	const struct metal_bsp_resource_stats stats = metal_bsp_resources_stats();
	fprintf(stderr, "Metal BSP sealed resources: preload=%u live=%u misses=%u at capture\n",
		stats.preload_textures, stats.textures, stats.lookup_misses);
	if (native_bsp_opaque.enabled)
	{
		fprintf(stderr, "Metal BSP resources: %u load-prepared materials, %u preload/%u live textures, "
			"%llu resident bytes, %u budget bytes at capture\n", stats.materials, stats.preload_textures,
			stats.textures, (unsigned long long)stats.resident_bytes, stats.budget_bytes);
		fprintf(stderr, "Metal BSP opaque lighting schedules: %u at capture\n", native_bsp_opaque.lighting_schedules);
		fprintf(stderr, "Metal BSP opaque lists: baked=%u albedo=%u triangles at capture\n",
			native_bsp_opaque.batched_triangles[0], native_bsp_opaque.batched_triangles[1]);
		fprintf(stderr, "Metal native opaque: %u triangles at capture\n", native_bsp_opaque.triangles);
		fprintf(stderr, "Metal BSP fog list: %u triangles at capture\n", native_bsp_opaque.fog_list_triangles);
		fprintf(stderr, "Metal BSP fog material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.fog_triangles, native_bsp_opaque.fog_legacy_triangles);
		fprintf(stderr, "Metal BSP shadow material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.shadow_triangles, native_bsp_opaque.shadow_legacy_triangles);
		fprintf(stderr, "Metal BSP transparent material: native=%u legacy=%u triangles at capture\n",
			native_bsp_opaque.additive_triangles, native_bsp_opaque.transparent_legacy_triangles);
		for (unsigned slot = 0; slot < 2; ++slot)
			fprintf(stderr, "Metal BSP %s material: native=%u legacy=%u triangles at capture\n",
				slot == 0 ? "reflection-mask" : "reflection", native_bsp_opaque.reflection_triangles[slot],
				native_bsp_opaque.reflection_legacy_triangles[slot]);
		for (uint32_t i = 0; i < MAXIMUM_SURFACES_PER_STRUCTURE; ++i)
		{
			const typeof(native_bsp_opaque.coverage[0]) *row = &native_bsp_opaque.coverage[i];
			if (!row->triangles[0] && !row->triangles[1])
				continue;
			const char *name = tag_get_name(row->shader);
			fprintf(stderr, "Metal native opaque material: surface=%u tag=%s lightmap=%s/%u diffuse=%s/%u\n",
				i, name ? name : "(unnamed)", native_opaque_results[row->result[0]], row->triangles[0],
				native_opaque_results[row->result[1]], row->triangles[1]);
		}
	}
	for (unsigned pass = 0; pass < NATIVE_BSP_PASS_COUNT; ++pass)
		fprintf(stderr, "Metal native BSP: %s%s pass (chunks/triangles): "
			"persistent=%u/%u streamed=%u/%u unbuffered=%u/%u draw-rejected=%u/%u\n",
			pass == NATIVE_BSP_TRANSPARENT ? "" : "opaque ", native_bsp_pass_names[pass],
			native_bsp_coverage[pass][NATIVE_BSP_ENCODED].chunks, native_bsp_coverage[pass][NATIVE_BSP_ENCODED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_STREAMED].chunks, native_bsp_coverage[pass][NATIVE_BSP_STREAMED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_UNBUFFERED].chunks, native_bsp_coverage[pass][NATIVE_BSP_UNBUFFERED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_DRAW_REJECTED].chunks, native_bsp_coverage[pass][NATIVE_BSP_DRAW_REJECTED].triangles);
}

enum native_bsp_fixture structure_render_native_bsp_fixture(void)
{
	extern int halo_render_regression_enabled(void);
	static bool initialized;
	static enum native_bsp_fixture fixture;

	if (!initialized)
	{
		initialized = true;
		const char *value = halo_render_regression_enabled() ? getenv("HALO_METAL_BSP_FIXTURE") : NULL;
		if (value && !strcmp(value, "mirror"))
			fixture = NATIVE_BSP_FIXTURE_MIRROR;
		else if (value && !strcmp(value, "fog-screen"))
			fixture = NATIVE_BSP_FIXTURE_FOG;
	}
	return fixture;
}

static bool native_bsp_contains(const void *base, size_t size, const void *data, size_t bytes)
{
	uintptr_t start = (uintptr_t)base, address = (uintptr_t)data;

	return data && address >= start && address - start <= size && bytes <= size - (address - start);
}

static const void *native_bsp_block(const struct tag_block *block, size_t stride, size_t alignment,
	size_t limit, const void *base, size_t size)
{
	if (block->count <= 0 || (size_t)block->count > limit)
		return NULL;
	const void *data = xbox_pointer(block->address);
	if ((uintptr_t)data % alignment || !native_bsp_contains(base, size, data, (size_t)block->count * stride))
		return NULL;
	return data;
}

void structure_render_native_bsp_dispose(void)
{
	native_bsp_draw_selection.vertices = NULL;
	native_bsp_deferred_count = 0;
	metal_bsp_resources_dispose();
	memset(&native_bsp_opaque, 0, sizeof(native_bsp_opaque));
	if (!native_bsp.count)
		return;
	for (uint32_t i = 0; i < native_bsp.count; ++i)
	{
		metal_bsp_buffer_destroy(native_bsp.meshes[i].vertices);
		metal_bsp_buffer_destroy(native_bsp.meshes[i].indices);
		free(native_bsp.meshes[i].cpu_indices);
	}
	fprintf(stderr, "Metal native BSP: released %u meshes\n", native_bsp.count);
	memset(&native_bsp, 0, sizeof(native_bsp));
}

static void native_bsp_preload_opaque(struct native_bsp_mesh *mesh, const struct tag_reference *group,
	short bitmap_index);
static void native_bsp_preload_pass_maps(const struct structure_bsp *bsp);

void structure_render_native_bsp_load(const struct structure_bsp *bsp, const void *base, size_t size)
{
	structure_render_native_bsp_dispose();
	const char *enabled = getenv("HALO_METAL_NATIVE_BSP");
	if (!enabled || strcmp(enabled, "1") || !base ||
		!native_bsp_contains(base, size, bsp, sizeof(*bsp)))
		return;

	extern int halo_render_regression_enabled(void);
	const char *opaque = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_OPAQUE") : NULL;
	native_bsp_opaque.enabled = opaque && !strcmp(opaque, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *fog_screen = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_FOG_SCREEN") : NULL;
	native_bsp_opaque.fog_screen_enabled = fog_screen && !strcmp(fog_screen, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *mirror = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_MIRROR") : NULL;
	native_bsp_opaque.mirror_enabled = mirror && !strcmp(mirror, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *specular = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_SPECULAR") : NULL;
	native_bsp_opaque.specular_enabled = specular && !strcmp(specular, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *point = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_POINT_SPECULAR") : NULL;
	native_bsp_opaque.point_specular_enabled = point && !strcmp(point, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *dynamic = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_DYNAMIC") : NULL;
	native_bsp_opaque.dynamic_enabled = dynamic && !strcmp(dynamic, "1") && !CACHE_FILE_TAGS_ARE_CE();
	const char *water = halo_render_regression_enabled() ? getenv("HALO_METAL_NATIVE_WATER") : NULL;
	native_bsp_opaque.water_enabled = water && !strcmp(water, "1") && !CACHE_FILE_TAGS_ARE_CE();

	/* First cut: only blocks and packed vertices inside the validated BSP
	   allocation. CE conversions and MCC can have separate allocations. */
	const struct structure_lightmap *lightmaps = native_bsp_block(&bsp->lightmaps,
		sizeof(*lightmaps), __alignof__(*lightmaps), 128, base, size);
	const struct structure_surface *surfaces = native_bsp_block(&bsp->surfaces,
		sizeof(*surfaces), __alignof__(*surfaces), MAXIMUM_SURFACES_PER_STRUCTURE, base, size);
	if (!lightmaps || !surfaces)
		return;

	uint32_t attempted = 0, used_bytes = 0, decoded_bytes = 0;
	for (size_t i = 0; i < (size_t)bsp->lightmaps.count; ++i)
	{
		const struct structure_lightmap *lightmap = &lightmaps[i];
		const struct structure_material *materials = native_bsp_block(&lightmap->materials,
			sizeof(*materials), __alignof__(*materials), NATIVE_BSP_MATERIAL_LIMIT, base, size);
		if (!materials)
			continue;
		for (size_t j = 0; j < (size_t)lightmap->materials.count; ++j)
		{
			if (++attempted > NATIVE_BSP_MATERIAL_LIMIT || native_bsp.count == NATIVE_BSP_MESH_LIMIT)
				goto finished;
			const struct structure_material *material = &materials[j];
			if (material->first_surface_index < 0 || material->first_surface_index >= bsp->surfaces.count ||
				material->surface_count <= 0 || material->surface_count > bsp->surfaces.count - material->first_surface_index ||
				material->vertices.count <= 0 || material->vertices.count > 65536 ||
				material->vertices.type != _rasterizer_vertex_type_environment_compressed ||
				(material->lightmap_vertices.count != 0 &&
				 (material->lightmap_vertices.type != _rasterizer_vertex_type_environment_lightmap_compressed ||
				  material->vertices.count != material->lightmap_vertices.count)) ||
				material->compressed_vertex_data.size <= 0)
				continue;
			uint32_t first = (uint32_t)material->first_surface_index;
			if (native_bsp.surface_slot[first])
				continue;
			const void *packed = xbox_pointer(material->compressed_vertex_data.address);
			if (!native_bsp_contains(base, size, packed, (size_t)material->compressed_vertex_data.size))
				continue;

			const struct halo_bsp_mesh_source source = {
				.vertex_data = packed,
				.vertex_bytes = (size_t)material->compressed_vertex_data.size,
				.vertex_count = (uint32_t)material->vertices.count,
				.lightmap_vertex_count = (uint32_t)material->lightmap_vertices.count,
				.surfaces = surfaces,
				.surface_bytes = (size_t)bsp->surfaces.count * sizeof(*surfaces),
				.surface_count = (uint32_t)bsp->surfaces.count,
				.first_surface = first,
				.material_surface_count = (uint32_t)material->surface_count,
			};
			uint32_t vertex_bytes = source.vertex_count * sizeof(struct halo_bsp_mesh_vertex);
			uint32_t index_count = source.material_surface_count * 3;
			uint32_t index_bytes = index_count * sizeof(uint16_t);
			/* Count both copies of the indices against the load budget. */
			uint32_t mesh_bytes = vertex_bytes + 2 * index_bytes;
			if (mesh_bytes > NATIVE_BSP_BYTE_LIMIT - decoded_bytes)
				goto finished;
			decoded_bytes += mesh_bytes;
			struct halo_bsp_mesh_vertex *vertices = malloc(vertex_bytes);
			uint16_t *indices = malloc(index_bytes);
			gpu_buffer vertex_buffer = 0, index_buffer = 0;
			if (vertices && indices && halo_bsp_mesh_compile(&source, vertices, source.vertex_count,
				indices, index_count))
			{
				vertex_buffer = metal_bsp_buffer_create(vertices, vertex_bytes);
				if (vertex_buffer)
					index_buffer = metal_bsp_buffer_create(indices, index_bytes);
			}
			free(vertices);
			if (!index_buffer)
			{
				free(indices);
				metal_bsp_buffer_destroy(vertex_buffer);
				continue;
			}
			struct native_bsp_mesh *mesh = &native_bsp.meshes[native_bsp.count++];
			*mesh = (struct native_bsp_mesh){
				material, vertex_buffer, index_buffer, indices, first, source.material_surface_count,
			};
			mesh->lightmap_index = lightmap->bitmap_index;
			if (native_bsp_opaque.enabled)
				native_bsp_preload_opaque(mesh, &bsp->lightmap_group, lightmap->bitmap_index);
			native_bsp.surface_slot[first] = (uint16_t)native_bsp.count;
			used_bytes += vertex_bytes + index_bytes;
		}
	}
finished:
	if (native_bsp.count)
		native_bsp_preload_pass_maps(bsp);
	metal_bsp_resources_finish_load();
	fprintf(stderr, "Metal native BSP: uploaded %u meshes (%u bytes)\n", native_bsp.count, used_bytes);
}

static void native_bsp_select(enum native_bsp_pass pass, const struct structure_material *material,
	const int32_t *surfaces, short count, int32_t buffer, int32_t first_triangle)
{
	native_bsp_draw_selection = (struct native_bsp_selection){
		.vertices = &material->vertices, .buffer = buffer, .first_triangle = first_triangle,
		.triangle_count = count, .pass = pass, .result = NATIVE_BSP_UNBUFFERED,
	};
	if (!native_bsp.count || count <= 0 || material->first_surface_index < 0 ||
		material->first_surface_index >= MAXIMUM_SURFACES_PER_STRUCTURE)
		return;
	uint16_t slot = native_bsp.surface_slot[material->first_surface_index];
	if (!slot)
		return;
	struct native_bsp_mesh *mesh = &native_bsp.meshes[slot - 1];
	if (mesh->material != material || surfaces[0] < (int32_t)mesh->first_surface)
		return;
	uint32_t first = (uint32_t)surfaces[0] - mesh->first_surface;
	if (first >= mesh->surface_count)
		return;
	/* Use the immutable GPU indices if the entire selection is a run.
	   Otherwise gather from the validated CPU copy without reordering. */
	const int32_t *sparse = (uint32_t)count > mesh->surface_count - first ? surfaces : NULL;
	for (short i = 1; !sparse && i < count; ++i)
		if (surfaces[i] != surfaces[0] + i)
			sparse = surfaces;
	native_bsp_draw_selection.mesh = mesh;
	native_bsp_draw_selection.sparse_surfaces = sparse;
	native_bsp_draw_selection.first = first * 3;
	native_bsp_draw_selection.count = (uint32_t)count * 3;
	native_bsp_draw_selection.result = NATIVE_BSP_DRAW_REJECTED;
}

/* Read authored levels through the map cache, not the D3D texture cache. */
static gpu_texture native_bsp_bitmap(const void *source)
{
	const struct bitmap_data *bitmap = source;
	if (!bitmap || (bitmap->type != 0 && bitmap->type != 2) ||
		(bitmap->type == 2 && bitmap->width != bitmap->height) || bitmap->depth != 1 || bitmap->width <= 0 ||
		bitmap->height <= 0 || bitmap->width > 1024 || bitmap->height > 1024 ||
		bitmap->pixels_offset < 0 || bitmap->mipmap_count < 0 || bitmap->mipmap_count > 10)
		return 0;
	enum chupa_bc_format bc = 0;
	enum chupa_texel_format texel = 0;
	uint32_t texel_bytes = 0;
	switch (bitmap->format)
	{
	case 0: texel = CHUPA_TEXEL_A8; texel_bytes = 1; break;
	case 1: texel = CHUPA_TEXEL_L8; texel_bytes = 1; break;
	case 2: texel = CHUPA_TEXEL_AL8; texel_bytes = 1; break;
	case 3: texel = CHUPA_TEXEL_A8L8; texel_bytes = 2; break;
	case 6: texel = CHUPA_TEXEL_R5G6B5; texel_bytes = 2; break;
	case 10: texel = CHUPA_TEXEL_X8R8G8B8; texel_bytes = 4; break;
	case 11: texel = CHUPA_TEXEL_A8R8G8B8; texel_bytes = 4; break;
	case 14: bc = CHUPA_BC1; break;
	case 15: bc = CHUPA_BC2; break;
	case 16: bc = CHUPA_BC3; break;
	case 17: texel = CHUPA_TEXEL_P8; texel_bytes = 1; break;
	default: return 0;
	}
	if (!(bitmap->flags & (bc ? 2 : 8)))
		return 0;
	const bool bump = texel == CHUPA_TEXEL_P8;
	uint32_t width = bitmap->width, height = bitmap->height;
	uint32_t levels = 1;
	/* Stock block-compressed chains stop at one block on the larger axis. */
	for (uint32_t max = width > height ? width : height;
		levels <= (uint32_t)bitmap->mipmap_count && max > (bc ? 4u : 1u); max /= 2)
		++levels;
	uint32_t bytes = 0, sizes[11], w = width, h = height;
	for (uint32_t i = 0; i < levels; ++i)
	{
		sizes[i] = bc ? ((w + 3) / 4) * ((h + 3) / 4) * (bc == CHUPA_BC1 ? 8 : 16) : w * h * texel_bytes;
		bytes += sizes[i];
		if (i + 1 < levels && w == 1 && h == 1)
			return 0;
		w = w > 1 ? w / 2 : 1;
		h = h > 1 ? h / 2 : 1;
	}
	const uint32_t faces = bitmap->type == 2 ? 6 : 1;
	const uint32_t alignment = D3DTEXTURE_CUBEFACE_ALIGNMENT;
	const uint32_t face_stride = (bytes + alignment - 1) & ~(alignment - 1);
	const uint32_t read_bytes = (faces - 1) * face_stride + bytes;
	if (bitmap->pixels_size < (int32_t)read_bytes)
		return 0;
	unsigned char *packed = malloc((read_bytes + 511) & ~511u);
	void *pixels = malloc(width * height * 4);
	gpu_texture texture = 0;
	if (packed && pixels)
	{
		boolean completed = FALSE;
		cache_file_read(bitmap->tag_index, bitmap->pixels_offset, read_bytes, packed, &completed, TRUE);
		while (!*(volatile boolean *)&completed)
			SwitchToThread();
		CACHE_FILE_READ_SEEN();
		const struct gpu_texture_description description = {
			.type = faces == 6 ? GPU_TEXTURE_CUBE : GPU_TEXTURE_2D, .format = GPU_FORMAT_BGRA8,
			.width = width, .height = height, .depth = 1, .levels = levels,
		};
		if (completed == TRUE)
			texture = gpu_texture_create(&description);
		for (uint32_t face = 0; texture && face < faces; ++face)
		{
			uint32_t offset = face * face_stride;
			w = width;
			h = height;
			for (uint32_t i = 0; texture && i < levels; ++i)
			{
				uint32_t pixel_bytes = w * h * 4;
				const struct chupa_texel_layout layout = {texel, w, h, 1, CHUPA_TEXEL_MORTON, 0};
				bool decoded = bc ? chupa_bc_decode(bc, w, h, 1, packed + offset,
					sizes[i], pixels, pixel_bytes) : chupa_texel_decode(&layout, packed + offset,
					sizes[i], bump ? global_vector_palette : NULL,
					bump ? sizeof(global_vector_palette) : 0, pixels, pixel_bytes);
				if (!decoded)
				{
					gpu_texture_destroy(texture);
					texture = 0;
					break;
				}
				gpu_texture_upload(texture, face, i, pixels, pixel_bytes);
				offset += sizes[i];
				w = w > 1 ? w / 2 : 1;
				h = h > 1 ? h / 2 : 1;
			}
		}
	}
	free(pixels);
	free(packed);
	return texture;
}

static gpu_texture native_bsp_cached_bitmap(const struct bitmap_data *bitmap)
{
	if (!bitmap || bitmap->width <= 0 || bitmap->width > 1024 ||
		bitmap->height <= 0 || bitmap->height > 1024)
		return 0;
	/* Eight bytes per top-level pixel bounds the full BGRA8 mip chain. */
	const uint32_t bytes = (uint32_t)bitmap->width * bitmap->height * 8 * (bitmap->type == 2 ? 6 : 1);
	return metal_bsp_texture_acquire((uintptr_t)bitmap, bytes, native_bsp_bitmap, bitmap);
}

static const struct bitmap_data *native_bsp_tag_bitmap(const struct tag_reference *ref, short permutation)
{
	if (ref->group_tag != BITMAP_GROUP_TAG || ref->index == NONE || permutation < 0)
		return NULL;
	const struct bitmap_group *group = bitmap_group_get(ref->index);
	if (!group || group->bitmaps.count <= 0)
		return NULL;
	return bitmap_group_try_and_get_bitmap(ref->index, permutation % group->bitmaps.count);
}

enum native_bsp_bitmap_usage
{
	NATIVE_BSP_BASE_MAP = 1,
	NATIVE_BSP_DETAIL_MAP = 2,
	NATIVE_BSP_BUMP_MAP = 3,
};

static const struct bitmap_data *native_bsp_material_bitmap(const struct tag_reference *ref,
	short permutation, enum native_bsp_bitmap_usage usage)
{
	const struct bitmap_data *bitmap = native_bsp_tag_bitmap(ref, permutation);
	if (bitmap && bitmap->type == 0)
		return bitmap;

	const struct game_globals *globals = scenario_get_game_globals();
	if (!globals || globals->rasterizer_data.count <= 0)
		return NULL;
	const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
		&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
	const struct tag_reference *defaults = &data->default_textures[0];
	if (defaults->group_tag != BITMAP_GROUP_TAG || defaults->index == NONE)
		return NULL;
	/* Unlike a material permutation, a missing default slot must not wrap. */
	return bitmap_group_try_and_get_bitmap(defaults->index, (short)usage);
}

_Static_assert(_shader_environment_type_normal == 0 && _shader_environment_type_blended == 1 &&
	_shader_environment_type_blended_base_specular == 2, "MSL environment modes");
_Static_assert(_detail_map_function_double_biased_multiply == 0 && _detail_map_function_multiply == 1 &&
	_detail_map_function_double_biased_add == 2, "MSL detail operations");

static enum native_opaque_result native_bsp_prepare_opaque(struct native_bsp_mesh *mesh,
	const struct shader *shader, const struct bitmap_data *lightmap)
{
	if (tag_get_group_tag(mesh->material->shader.index) != SHADER_ENVIRONMENT_GROUP_TAG)
		return NATIVE_OPAQUE_SHADER;
	const struct shader_environment_properties *env = &((const struct shader_environment_definition *)shader)->environment;
	const struct shader_environment_diffuse_properties *diffuse = &env->diffuse;
	if ((env->flags & ~FLAG(_shader_environment_alpha_tested_bit)) ||
		!VALID_INDEX(env->type, NUMBER_OF_SHADER_ENVIRONMENT_TYPES) ||
		(env->self_illumination.map.index != NONE &&
			((env->self_illumination.flags & ~1u) || !isfinite(env->self_illumination.map_scale))) ||
		(diffuse->flags & ~((1u << _shader_environment_diffuse_rescale_detail_maps_bit) |
			(1u << _shader_environment_diffuse_rescale_bump_map_bit))) ||
		!VALID_INDEX(diffuse->detail_map_function, NUMBER_OF_DETAIL_MAP_FUNCTIONS) ||
		!VALID_INDEX(diffuse->micro_detail_map_function, NUMBER_OF_DETAIL_MAP_FUNCTIONS))
		return NATIVE_OPAQUE_COMBINER;

	struct native_bsp_opaque_material *opaque = &mesh->opaque;
	const short permutation = mesh->material->permutation_index;
	const struct bitmap_data *base = native_bsp_material_bitmap(&diffuse->base_map, permutation, NATIVE_BSP_BASE_MAP);
	const struct bitmap_data *detail = native_bsp_material_bitmap(&diffuse->primary_detail_map, permutation, NATIVE_BSP_DETAIL_MAP);
	const struct bitmap_data *secondary = native_bsp_material_bitmap(&diffuse->secondary_detail_map, permutation, NATIVE_BSP_DETAIL_MAP);
	const struct bitmap_data *micro = native_bsp_material_bitmap(&diffuse->micro_detail_map, permutation, NATIVE_BSP_DETAIL_MAP);
	const struct bitmap_data *bump = native_bsp_material_bitmap(&diffuse->bump_map, permutation, NATIVE_BSP_BUMP_MAP);
	if (!base || !detail || !secondary || !micro || !bump)
		return NATIVE_OPAQUE_MISSING_MAP;
	if (detail->width <= 0 || detail->height <= 0 || micro->width <= 0 || micro->height <= 0 ||
		secondary->width <= 0 || secondary->height <= 0 || lightmap->format != 6)
		return NATIVE_OPAQUE_BITMAP;

	float params[16] = {
		diffuse->primary_detail_map_scale, diffuse->primary_detail_map_scale,
		diffuse->micro_detail_map_scale, diffuse->micro_detail_map_scale,
		diffuse->runtime_bump_map_scale.i, diffuse->runtime_bump_map_scale.j, 0, 0,
		diffuse->material_color.red, diffuse->material_color.green, diffuse->material_color.blue,
		diffuse->detail_map_function + 4 * diffuse->micro_detail_map_function,
		diffuse->secondary_detail_map_scale, diffuse->secondary_detail_map_scale, env->type, 1,
	};
	if (TEST_FLAG(diffuse->flags, _shader_environment_diffuse_rescale_detail_maps_bit))
	{
		params[0] *= (float)base->width / detail->width;
		params[1] *= (float)base->height / detail->height;
		params[2] *= (float)base->width / micro->width;
		params[3] *= (float)base->height / micro->height;
		params[12] *= (float)base->width / secondary->width;
		params[13] *= (float)base->height / secondary->height;
	}
	for (unsigned i = 0; i < 6; ++i)
		if (!(params[i] >= 0 && params[i] <= 1024))
			return NATIVE_OPAQUE_COMBINER;
	for (unsigned channel = 8; channel < 11; ++channel)
		if (!(params[channel] >= 0 && params[channel] <= 1))
			return NATIVE_OPAQUE_COMBINER;

	if (!(params[12] >= 0 && params[12] <= 1024 && params[13] >= 0 && params[13] <= 1024))
		return NATIVE_OPAQUE_COMBINER;

	const struct bitmap_data *emission = native_bsp_tag_bitmap(&env->self_illumination.map, permutation);
	const struct metal_bsp_material_maps maps = {
		.base = native_bsp_cached_bitmap(base), .detail = native_bsp_cached_bitmap(detail),
		.secondary = native_bsp_cached_bitmap(secondary), .micro = native_bsp_cached_bitmap(micro),
		.bump = native_bsp_cached_bitmap(bump), .light = native_bsp_cached_bitmap(lightmap),
		.emission = native_bsp_cached_bitmap(emission),
	};
	if (env->self_illumination.map.index != NONE && !maps.emission)
		return NATIVE_OPAQUE_BITMAP;
	opaque->binding = metal_bsp_material_register(&maps);
	if (!opaque->binding)
		return NATIVE_OPAQUE_BITMAP;
	opaque->lightmap = lightmap;
	memcpy(opaque->params, params, sizeof(params));
	return NATIVE_OPAQUE_NATIVE;
}

static void native_bsp_preload_opaque(struct native_bsp_mesh *mesh, const struct tag_reference *group,
	short bitmap_index)
{
	mesh->opaque.prepared = NATIVE_OPAQUE_NO_LIGHTMAP;
	if (!mesh->material->lightmap_vertices.count || group->index == NONE || bitmap_index < 0 ||
		tag_get_group_tag(group->index) != BITMAP_GROUP_TAG)
		return;
	const struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(group->index, bitmap_index);
	if (!bitmap)
		return;
	const int32_t shader = mesh->material->shader.index;
	mesh->opaque.prepared = NATIVE_OPAQUE_SHADER;
	if (shader != NONE && tag_get_group_tag(shader) == SHADER_ENVIRONMENT_GROUP_TAG)
		mesh->opaque.prepared = native_bsp_prepare_opaque(mesh, shader_definition_get(shader), bitmap);
}

void structure_render_native_bsp_preload_map(const struct tag_reference *map, short permutation, bool default_base)
{
	const struct bitmap_data *bitmap = default_base ?
		native_bsp_material_bitmap(map, permutation, NATIVE_BSP_BASE_MAP) : native_bsp_tag_bitmap(map, permutation);
	native_bsp_cached_bitmap(bitmap);
}

static void native_bsp_preload_fog_screens(void)
{
	struct tag_iterator iterator;
	tag_iterator_new(&iterator, FOG_TAG);
	for (unsigned i = 0; i < 256; ++i)
	{
		const int32_t index = tag_iterator_next(&iterator);
		if (index == NONE)
			break;
		const struct fog_definition *fog = fog_definition_get(index);
		if (!fog || fog->screen_map.group_tag != BITMAP_GROUP_TAG || fog->screen_map.index == NONE)
			continue;
		const struct bitmap_group *group = bitmap_group_get(fog->screen_map.index);
		for (short frame = 0; group && frame < group->bitmaps.count && frame < 256; ++frame)
			structure_render_native_bsp_preload_map(&fog->screen_map, frame, false);
	}
}

static void native_bsp_preload_pass_maps(const struct structure_bsp *bsp)
{
	const bool lighting = native_bsp_opaque.dynamic_enabled || native_bsp_opaque.specular_enabled ||
		native_bsp_opaque.point_specular_enabled;
	const bool reflection = native_bsp_opaque.enabled || native_bsp_opaque.mirror_enabled;
	const struct game_globals *globals = scenario_get_game_globals();
	if (globals && globals->rasterizer_data.count > 0)
	{
		const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
			&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
		if (lighting || reflection || native_bsp_opaque.water_enabled)
			structure_render_native_bsp_preload_map(&data->vector_normalization, 0, false);
		if (native_bsp_opaque.enabled)
		{
			structure_render_native_bsp_preload_map(&data->atmospheric_fog_density, 0, false);
			structure_render_native_bsp_preload_map(&data->linear_corner_fade, 0, false);
		}
		if (native_bsp_opaque.enabled || native_bsp_opaque.fog_screen_enabled)
			structure_render_native_bsp_preload_map(&data->planar_fog_density, 0, false);
	}
	if (native_bsp_opaque.fog_screen_enabled)
		native_bsp_preload_fog_screens();
	if (!lighting && !reflection && !native_bsp_opaque.water_enabled)
		return;
	for (uint32_t i = 0; i < native_bsp.count; ++i)
	{
		const struct native_bsp_mesh *mesh = &native_bsp.meshes[i];
		const int32_t tag = mesh->material->shader.index;
		if (tag == NONE)
			continue;
		const short permutation = mesh->material->permutation_index;
		switch (tag_get_group_tag(tag))
		{
		case SHADER_ENVIRONMENT_GROUP_TAG:
		{
			const struct shader_environment_definition *shader = (const void *)shader_definition_get(tag);
			const struct shader_environment_properties *env = &shader->environment;
			if (lighting || (reflection && (env->reflection.view_perpendicular_brightness > 0 ||
				env->reflection.view_parallel_brightness > 0)))
				native_bsp_cached_bitmap(native_bsp_material_bitmap(&env->diffuse.bump_map, permutation, NATIVE_BSP_BUMP_MAP));
			if (native_bsp_opaque.dynamic_enabled && TEST_FLAG(env->flags, _shader_environment_bump_map_is_specular_mask_bit))
			{
				const struct tag_reference missing = {.index = NONE};
				native_bsp_cached_bitmap(native_bsp_material_bitmap(&missing, permutation, NATIVE_BSP_BUMP_MAP));
			}
			if (native_bsp_opaque.specular_enabled && mesh->lightmap_index >= 0 && bsp->lightmap_group.index != NONE &&
				env->specular.brightness > 0 && TEST_FLAG(env->specular.flags, _shader_environment_specular_lightmap_bit))
				native_bsp_cached_bitmap(bitmap_group_try_and_get_bitmap(bsp->lightmap_group.index, mesh->lightmap_index));
			if (reflection)
				structure_render_native_bsp_preload_map(&env->reflection.cube_map, permutation, false);
			break;
		}
		case 'sotr':
			if (native_bsp_opaque.enabled)
				rasterizer_native_bsp_preload_generic(shader_definition_get(tag), permutation);
			break;
		case 'swat':
			if (native_bsp_opaque.water_enabled)
				rasterizer_native_bsp_preload_water(shader_definition_get(tag), permutation);
			break;
		}
	}
}

static void native_bsp_clip_transform(const struct render_frustum *frustum, float clip[4][4])
{
	/* Keep the same operation order as the other world passes. */
	for (unsigned c = 0; c < 4; ++c)
	{
		for (unsigned r = 0; r < 4; ++r)
		{
			const float *n = frustum->world_to_view.n[r];
			clip[c][r] = n[0] * frustum->projection_matrix[0][c] +
				n[1] * frustum->projection_matrix[1][c] + n[2] * frustum->projection_matrix[2][c];
		}
		clip[c][3] += frustum->projection_matrix[3][c];
	}
}

static bool native_bsp_baked_depth_matches(const struct native_bsp_selection *selection)
{
	if (!selection->mesh)
		return false;
	const struct native_bsp_opaque_material *opaque = &selection->mesh->opaque;
	return opaque->draw_window == native_bsp_opaque.window && opaque->draw_buffer == selection->buffer &&
		opaque->draw_first == selection->first_triangle && opaque->draw_count == selection->triangle_count;
}

static bool native_bsp_material_indices(const struct native_bsp_selection *selection,
	uint32_t *first, const uint16_t **streamed)
{
	*first = selection->first;
	*streamed = NULL;
	if (selection->sparse_surfaces)
	{
		const struct native_bsp_mesh *mesh = selection->mesh;
		if (!halo_bsp_mesh_gather_indices(mesh->cpu_indices, mesh->first_surface, mesh->surface_count,
			selection->sparse_surfaces, selection->count / 3, native_bsp_sparse_indices,
			sizeof(native_bsp_sparse_indices) / sizeof(*native_bsp_sparse_indices)))
			return false;
		*streamed = native_bsp_sparse_indices;
		*first = 0;
	}
	return true;
}

static float native_bsp_fog_byte(float value);

static void native_bsp_emission_color(float target[4], real_rgb_color off, real_rgb_color on, float value)
{
	for (unsigned i = 0; i < 3; ++i)
		target[i] = native_bsp_fog_byte(off.n[i] * (1 - value) + on.n[i] * value);
}

static bool native_bsp_emission_params(const struct shader_environment_self_illumination_properties *tag,
	struct metal_bsp_emission *params)
{
	const float time = global_frame_parameters.game_time_sec;
	const float phases[3] = {
		(time + tag->primary_animation_phase) / tag->primary_animation_period,
		(time + tag->secondary_animation_phase) / tag->secondary_animation_period,
		(time + tag->plasma_animation_phase) / tag->plasma_animation_period,
	};
	for (unsigned i = 0; i < 3; ++i)
		if (!isfinite(phases[i]))
			return false;
	const float primary = periodic_function_evaluate(tag->primary_animation_function, phases[0]);
	const float secondary = periodic_function_evaluate(tag->secondary_animation_function, phases[1]);
	const float plasma = periodic_function_evaluate(tag->plasma_animation_function, phases[2]);
	native_bsp_emission_color(params->primary, tag->primary_off_color, tag->primary_on_color, primary);
	native_bsp_emission_color(params->secondary, tag->secondary_off_color, tag->secondary_on_color, secondary);
	native_bsp_emission_color(params->plasma_on, tag->plasma_off_color, tag->plasma_on_color, 1);
	native_bsp_emission_color(params->plasma_off, tag->plasma_off_color, tag->plasma_on_color, 0);
	params->controls[0] = 1;
	params->controls[1] = tag->map_scale;
	params->controls[2] = native_bsp_fog_byte(plasma);
	params->controls[3] = TEST_FLAG(tag->flags, 0);
	return true;
}

/* Successful native draws have already validated these index selections. */
static void native_bsp_record_shared_lighting(const struct native_bsp_selection *selection, bool light)
{
	if (!native_bsp_opaque.enabled || !native_bsp_opaque.dynamic_enabled)
		return;
	const uint32_t start = selection->mesh->first_surface + selection->first / 3;
	for (uint32_t i = 0; i < selection->count / 3; ++i)
	{
		const int32_t surface = selection->sparse_surfaces ? selection->sparse_surfaces[i] : start + i;
		if (!VALID_INDEX(surface, MAXIMUM_SURFACES_PER_STRUCTURE))
			continue;
		uint32_t *draws = &native_bsp_opaque.light_draws[surface];
		if (light)
			++*draws;
		else if (*draws)
		{
			native_bsp_opaque.paired_light_triangles += *draws;
			native_bsp_opaque.paired_lit_surfaces++;
		}
	}
}

static enum native_opaque_result native_bsp_prepare_draw(const struct native_bsp_selection *selection,
	const struct shader *shader, const struct bitmap_data *lightmap, struct metal_bsp_opaque_draw *draw)
{
	struct native_bsp_mesh *mesh = selection->mesh;
	if (!mesh)
		return NATIVE_OPAQUE_GEOMETRY;
	struct native_bsp_opaque_material *opaque = &mesh->opaque;
	if (!lightmap || !mesh->material->lightmap_vertices.count)
		return NATIVE_OPAQUE_NO_LIGHTMAP;
	if (rasterizer_debug_options.drawing_mode || rasterizer_globals.lightmap_mode ||
		!rasterizer_debug_options.draw_environment_lightmaps || !rasterizer_debug_options.draw_environment_textures ||
		!rasterizer_debug_options.bump_mapping_enabled || !rasterizer_debug_options.lightmap_incident_radiosity_enabled ||
		!rasterizer_debug_options.lightmap_filtering_enabled || !rasterizer_debug_options.environment_specular_mask_enabled)
		return NATIVE_OPAQUE_FRAME;
	if (opaque->prepared != NATIVE_OPAQUE_NATIVE)
		return opaque->prepared;
	if (lightmap != opaque->lightmap)
		return NATIVE_OPAQUE_FRAME;
	*draw = (struct metal_bsp_opaque_draw){
		.vertices = mesh->vertices, .indices = mesh->indices, .count = selection->count,
		.material = opaque->binding,
	};
	if (!native_bsp_material_indices(selection, &draw->first, &draw->streamed))
		return NATIVE_OPAQUE_GEOMETRY;
	memcpy(draw->params, opaque->params, sizeof(draw->params));
	shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec,
		&draw->params[6], &draw->params[7]);
	if (!isfinite(draw->params[6]) || !isfinite(draw->params[7]))
		return NATIVE_OPAQUE_FRAME;
	const struct shader_environment_properties *env = &((const struct shader_environment_definition *)shader)->environment;
	if (TEST_FLAG(env->flags, _shader_environment_alpha_tested_bit) &&
		rasterizer_debug_options.environment_alpha_testing_enabled)
		draw->params[15] = 2;
	if (selection->pass == NATIVE_BSP_LIGHTMAP && env->self_illumination.map.index != NONE &&
		!native_bsp_emission_params(&env->self_illumination, &draw->emission_params))
		return NATIVE_OPAQUE_FRAME;
	return NATIVE_OPAQUE_NATIVE;
}

static void native_bsp_note_opaque(const struct native_bsp_selection *selection, bool baked)
{
	struct native_bsp_opaque_material *opaque = &selection->mesh->opaque;
	if (baked)
	{
		opaque->draw_window = native_bsp_opaque.window;
		opaque->draw_buffer = selection->buffer;
		opaque->draw_first = selection->first_triangle;
		opaque->draw_count = selection->triangle_count;
		native_bsp_opaque.triangles += selection->count / 3;
	}
	else
		native_bsp_record_shared_lighting(selection, false);
}

static enum native_opaque_result native_bsp_draw_opaque(const struct shader *shader, const struct bitmap_data *lightmap)
{
	const struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const struct native_bsp_lighting_scope *lighting = native_bsp_lighting;
	if (!lighting)
		return NATIVE_OPAQUE_FRAME;
	const bool baked = selection->pass == NATIVE_BSP_LIGHTMAP;
	if (!baked && !native_bsp_baked_depth_matches(selection))
		return NATIVE_OPAQUE_NO_BAKED;
	struct metal_bsp_opaque_draw draw;
	enum native_opaque_result result = native_bsp_prepare_draw(selection, shader, lightmap, &draw);
	if (result != NATIVE_OPAQUE_NATIVE)
		return result;
	const enum metal_bsp_opaque_stage stage = baked ? METAL_BSP_BAKED_ILLUMINATION : METAL_BSP_ALBEDO;
	if (!metal_bsp_draw_opaque(&lighting->inputs, stage, !baked && lighting->reject_albedo_stencil,
		baked ? &lighting->baked_depth : NULL, &draw))
		return NATIVE_OPAQUE_DRAW;
	native_bsp_note_opaque(selection, baked);
	return NATIVE_OPAQUE_NATIVE;
}

/* Only used during the synchronous opaque group. All eligible material chunks
 * are collected in legacy order; one unsupported chunk rejects the list. */
static struct
{
	struct native_bsp_selection selections[NATIVE_BSP_MESH_LIMIT];
	struct metal_bsp_opaque_draw draws[NATIVE_BSP_MESH_LIMIT];
	uint16_t indices[MAXIMUM_RENDERED_ENVIRONMENT_SURFACES * 3];
	uint32_t count, index_count;
	bool collecting, rejected, complete[2];
} native_opaque_list;

static void native_bsp_collect_draw(const struct shader *shader, const struct bitmap_data *lightmap)
{
	if (native_opaque_list.rejected)
		return;
	if (native_opaque_list.count == NATIVE_BSP_MESH_LIMIT)
	{
		native_opaque_list.rejected = true;
		return;
	}
	const struct native_bsp_selection *selection = &native_bsp_draw_selection;
	struct metal_bsp_opaque_draw *draw = &native_opaque_list.draws[native_opaque_list.count];
	if (native_bsp_prepare_draw(selection, shader, lightmap, draw) != NATIVE_OPAQUE_NATIVE)
	{
		native_opaque_list.rejected = true;
		return;
	}
	if (draw->streamed)
	{
		if (draw->count > sizeof(native_opaque_list.indices) / sizeof(*draw->streamed) - native_opaque_list.index_count)
		{
			native_opaque_list.rejected = true;
			return;
		}
		uint16_t *indices = native_opaque_list.indices + native_opaque_list.index_count;
		memcpy(indices, draw->streamed, draw->count * sizeof(*indices));
		draw->streamed = indices;
		native_opaque_list.index_count += draw->count;
	}
	native_opaque_list.selections[native_opaque_list.count++] = *selection;
}

static void native_bsp_complete_list(enum metal_world_lighting_pass pass, uint32_t encoded, uint32_t count)
{
	const bool baked = pass == METAL_WORLD_BAKED;
	const unsigned stage = !baked;
	native_opaque_list.complete[stage] = encoded == count;
	for (uint32_t i = 0; i < encoded; ++i)
	{
		const struct native_bsp_selection *selection = &native_opaque_list.selections[i];
		const struct native_bsp_mesh *mesh = selection->mesh;
		native_bsp_note_opaque(selection, baked);
		typeof(native_bsp_opaque.coverage[0]) *row = &native_bsp_opaque.coverage[mesh->first_surface];
		row->shader = mesh->material->shader.index;
		row->triangles[stage] = selection->count / 3;
		row->result[stage] = NATIVE_OPAQUE_NATIVE;
		native_bsp_opaque.batched_triangles[stage] += selection->count / 3;
	}
}

static bool native_bsp_try_opaque(const struct structure_material *material,
	const struct shader *shader, const struct bitmap_data *lightmap)
{
	const struct native_bsp_selection *selection = &native_bsp_draw_selection;
	if (!native_bsp_opaque.enabled ||
		(selection->pass != NATIVE_BSP_LIGHTMAP && selection->pass != NATIVE_BSP_DIFFUSE))
		return false;
	const int32_t surface = material->first_surface_index;
	const unsigned pass = selection->pass == NATIVE_BSP_DIFFUSE;
	/* The backend stops at the first failed draw. Never replay its prefix. */
	if (native_bsp_opaque.batched_triangles[pass] && VALID_INDEX(surface, MAXIMUM_SURFACES_PER_STRUCTURE) &&
		native_bsp_opaque.coverage[surface].result[pass] == NATIVE_OPAQUE_NATIVE)
		return true;
	enum native_opaque_result result = native_bsp_draw_opaque(shader, lightmap);
	if (surface >= 0 && surface < MAXIMUM_SURFACES_PER_STRUCTURE)
	{
		typeof(native_bsp_opaque.coverage[0]) *row = &native_bsp_opaque.coverage[surface];
		row->shader = material->shader.index;
		row->triangles[pass] += (uint32_t)selection->triangle_count;
		row->result[pass] = result;
	}
	return result == NATIVE_OPAQUE_NATIVE;
}

struct native_bsp_fog_pass
{
	struct metal_bsp_fog params;
	gpu_texture atmospheric, planar;
	float clip[4][4], logical_size[2];
};

static float native_bsp_fog_byte(float value)
{
	return (float)(nearbyint((double)PIN(value, 0.0f, 1.0f) * 255.0) / 255.0);
}

static bool native_bsp_encode_specular(const struct shader_environment_properties *env,
	struct metal_bsp_specular *params, gpu_texture light, gpu_texture attenuation,
	const struct gpu_sampler_state *sampler)
{
	struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const struct native_bsp_mesh *mesh = selection->mesh;
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	if (!light || !mesh || !frustum->projection_valid || global_window_parameters.has_mirror ||
		global_window_parameters.rasterizer_target != 0 || global_window_parameters.window_index != 0 ||
		main_get_window_count() != 1)
		return false;

	const struct game_globals *globals = scenario_get_game_globals();
	if (!globals || globals->rasterizer_data.count <= 0)
		return false;
	const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
		&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
	const gpu_texture normalization = native_bsp_cached_bitmap(
		native_bsp_tag_bitmap(&data->vector_normalization, 0));
	struct tag_reference default_bump = {.index = NONE};
	const bool bump_is_mask = TEST_FLAG(env->flags, _shader_environment_bump_map_is_specular_mask_bit);
	const struct tag_reference *bump_ref =
		params->mode == METAL_BSP_LIGHT_DIFFUSE && bump_is_mask ? &default_bump : &env->diffuse.bump_map;
	const gpu_texture bump = native_bsp_cached_bitmap(native_bsp_material_bitmap(
		bump_ref, mesh->material->permutation_index, NATIVE_BSP_BUMP_MAP));
	uint32_t first;
	const uint16_t *streamed;
	if (!normalization || !bump || !native_bsp_material_indices(selection, &first, &streamed))
		return false;

	const struct render_camera *camera = &global_window_parameters.camera;
	params->eye[0] = camera->position.x;
	params->eye[1] = camera->position.y;
	params->eye[2] = camera->position.z;
	params->bump_is_mask = TEST_FLAG(env->flags, _shader_environment_bump_map_is_specular_mask_bit);
	params->extra_shiny = TEST_FLAG(env->specular.flags, _shader_environment_specular_extra_shiny_bit);
	params->overbright = TEST_FLAG(env->specular.flags, _shader_environment_specular_overbright_bit);
	for (unsigned i = 0; i < 4; ++i)
		if (!isfinite(params->uv[i]))
			return false;
	const struct metal_world_lighting_inputs *inputs = native_bsp_lighting && params->mode == METAL_BSP_LIGHT_DIFFUSE ?
		&native_bsp_lighting->inputs : NULL;
	float clip[4][4], size[2];
	if (!inputs)
	{
		native_bsp_clip_transform(frustum, clip);
		size[0] = camera->viewport_bounds.x1 - camera->viewport_bounds.x0;
		size[1] = camera->viewport_bounds.y1 - camera->viewport_bounds.y0;
	}
	if (!metal_bsp_draw_specular(inputs, mesh->vertices, mesh->indices, first, streamed, selection->count,
		bump, light, normalization, attenuation, sampler, params,
		inputs ? &inputs->clip[0][0] : &clip[0][0], inputs ? inputs->logical_size : size))
		return false;
	selection->requested = true;
	selection->result = streamed ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	return true;
}

static bool native_bsp_try_specular(const struct structure_material *material,
	const struct shader *shader, const struct bitmap_data *lightmap)
{
	if (rasterizer_debug_options.drawing_mode || !rasterizer_debug_options.draw_environment_specular_lightmaps ||
		rasterizer_globals.lightmap_mode != _rasterizer_lightmap_mode_normal || !lightmap)
		return true;

	const uint32_t count = (uint32_t)native_bsp_draw_selection.triangle_count;
	if (tag_get_group_tag(material->shader.index) == SHADER_ENVIRONMENT_GROUP_TAG)
	{
		const struct shader_environment_properties *env =
			&((const struct shader_environment_definition *)shader)->environment;
		if (!(env->specular.brightness > 0) ||
			!TEST_FLAG(env->specular.flags, _shader_environment_specular_lightmap_bit))
			return true;
		const struct native_bsp_mesh *mesh = native_bsp_draw_selection.mesh;
		const real_rgb_color p = env->specular.view_perpendicular_color;
		const real_rgb_color g = env->specular.view_parallel_color;
		struct metal_bsp_specular params = {
			.eye[3] = native_bsp_fog_byte(env->specular.brightness),
			.uv = {env->diffuse.runtime_bump_map_scale.i, env->diffuse.runtime_bump_map_scale.j},
			.perpendicular = {native_bsp_fog_byte(p.red), native_bsp_fog_byte(p.green), native_bsp_fog_byte(p.blue)},
			.parallel = {native_bsp_fog_byte(g.red), native_bsp_fog_byte(g.green), native_bsp_fog_byte(g.blue)},
		};
		shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec,
			&params.uv[2], &params.uv[3]);
		if (mesh && mesh->material->lightmap_vertices.count && rasterizer_debug_options.lightmap_filtering_enabled &&
			native_bsp_encode_specular(env, &params, native_bsp_cached_bitmap(lightmap), 0, NULL))
		{
			native_bsp_opaque.specular_triangles += count;
			return true;
		}
	}
	native_bsp_opaque.specular_legacy_triangles += count;
	return false;
}

static bool native_bsp_dynamic_projection_valid(const struct metal_bsp_specular *params)
{
	if (!(params->light[3] > 0))
		return false;
	for (unsigned i = 0; i < 4; ++i)
	{
		if (!isfinite(params->light[i]))
			return false;
		for (unsigned axis = 0; axis < 4; ++axis)
			if (!isfinite(params->gel[axis][i]))
				return false;
	}
	return true;
}

static bool native_bsp_encode_dynamic(const struct shader_environment_properties *env,
	const struct metal_bsp_specular *input)
{
	if (!native_bsp_dynamic_projection_valid(input))
		return false;
	struct metal_bsp_specular params = *input;
	if (params.mode == METAL_BSP_LIGHT_POINT)
		return native_bsp_encode_specular(env, &params, xgpu_bsp_point_attenuation(), 0, NULL);
	if (params.mode == METAL_BSP_LIGHT_SPOT && !xgpu_bsp_spot_vertex_fade())
		return false;
	gpu_texture gel = xgpu_bsp_light_texture(1, GPU_TEXTURE_CUBE, NULL);
	if (params.mode == METAL_BSP_LIGHT_SPOT)
		return native_bsp_encode_specular(env, &params, gel, 0, NULL);
	struct gpu_sampler_state sampler;
	gpu_texture attenuation = xgpu_bsp_light_texture(2, GPU_TEXTURE_3D, &sampler);
	return attenuation && native_bsp_encode_specular(env, &params, gel, attenuation, &sampler);
}

bool structure_render_native_bsp_dynamic_light(const struct shader_environment_properties *env,
	const struct metal_bsp_specular *params)
{
	const struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const bool diffuse = params->mode == METAL_BSP_LIGHT_DIFFUSE;
	const bool point = params->mode == METAL_BSP_LIGHT_POINT;
	if ((!diffuse && !point && params->mode != METAL_BSP_LIGHT_SPOT) ||
		!(point ? native_bsp_opaque.point_specular_enabled : native_bsp_opaque.dynamic_enabled) ||
		!selection->vertices ||
		selection->pass != (diffuse ? NATIVE_BSP_DIFFUSE_LIGHT : NATIVE_BSP_SPECULAR_LIGHT))
		return false;

	const uint32_t count = (uint32_t)selection->triangle_count;
	const bool drawn = selection->mesh && native_bsp_encode_dynamic(env, params);
	if (point)
		native_bsp_opaque.point_specular_triangles += drawn ? count : 0;
	else if (drawn)
	{
		native_bsp_opaque.dynamic_triangles[!diffuse] += count;
		if (diffuse)
			native_bsp_record_shared_lighting(selection, true);
	}
	else
		native_bsp_opaque.dynamic_legacy_triangles[!diffuse] += count;
	return drawn;
}

static bool native_bsp_fog_screen_targets(gpu_texture *color, gpu_texture *depth, float size[2])
{
	const rectangle2d *bounds = &global_window_parameters.camera.viewport_bounds;
	const int width = bounds->x1 - bounds->x0, height = bounds->y1 - bounds->y0;
	if (!native_bsp.count || global_window_parameters.window_index != 0 ||
		global_window_parameters.rasterizer_target != 0 || main_get_window_count() != 1 ||
		width <= 0 || height <= 0)
		return false;
	struct gpu_depth_stencil_state state;
	xgpu_bsp_additive_depth(&state);
	if (state.stencil_test)
		return false;
	size[0] = width;
	size[1] = height;
	return xgpu_shadow_receiver_targets(color, depth, width, height);
}

static gpu_texture native_bsp_fog_screen_map(int32_t tag, short frame)
{
	const struct tag_reference ref = {.group_tag = BITMAP_GROUP_TAG, .index = tag};
	const struct bitmap_data *bitmap = native_bsp_tag_bitmap(&ref, frame);
	return bitmap && bitmap->type == 0 ? native_bsp_cached_bitmap(bitmap) : 0;
}

static bool native_bsp_encode_fog_screen_mask(struct native_bsp_selection *selection,
	int32_t density_tag, const float plane[4], float near_ratio, bool equal_depth, bool write_depth)
{
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	const struct native_bsp_mesh *mesh = selection->mesh;
	if (!mesh || !frustum->projection_valid || !plane || !isfinite(near_ratio))
		return false;
	for (unsigned i = 0; i < 4; ++i)
		if (!isfinite(plane[i]))
			return false;
	gpu_texture color, depth;
	float size[2];
	if (!native_bsp_fog_screen_targets(&color, &depth, size))
		return false;
	const gpu_texture density = native_bsp_fog_screen_map(density_tag, 0);
	const uint16_t *streamed;
	uint32_t first;
	if (!density || !native_bsp_material_indices(selection, &first, &streamed))
		return false;
	float clip[4][4];
	native_bsp_clip_transform(frustum, clip);
	if (!metal_bsp_draw_fog_screen_mask(color, depth, mesh->vertices, mesh->indices, first, streamed,
		selection->count, density, plane, native_bsp_fog_byte(near_ratio), equal_depth, write_depth,
		&clip[0][0], size))
		return false;
	selection->requested = true;
	selection->result = streamed ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	return true;
}

bool structure_render_native_bsp_fog_screen_mask(int32_t density_tag, const float plane[4],
	float near_ratio, bool equal_depth, bool write_depth)
{
	struct native_bsp_selection *selection = &native_bsp_draw_selection;
	if (!native_bsp_opaque.fog_screen_enabled || !selection->vertices || selection->pass != NATIVE_BSP_FOG_SCREEN)
		return false;
	const bool drawn = native_bsp_encode_fog_screen_mask(selection, density_tag, plane, near_ratio,
		equal_depth, write_depth);
	native_bsp_opaque.fog_screen_masks[!drawn] += (uint32_t)selection->triangle_count;
	return drawn;
}

bool structure_render_native_bsp_fog_screen(int32_t map_tag, unsigned layers, const short *frames,
	const struct metal_bsp_fog_screen *params, bool multipass, bool second_pass)
{
	if (!native_bsp_opaque.fog_screen_enabled || !layers || layers > METAL_BSP_FOG_SCREEN_LAYERS)
		return false;
	gpu_texture color, depth, maps[METAL_BSP_FOG_SCREEN_LAYERS] = {0};
	float size[2];
	bool ready = native_bsp_fog_screen_targets(&color, &depth, size);
	for (unsigned i = 0; ready && i < layers; ++i)
	{
		for (unsigned row = 0; row < 2; ++row)
			for (unsigned j = 0; j < 4; ++j)
				ready = ready && isfinite(params->uv[i][row][j]);
		maps[i] = ready ? native_bsp_fog_screen_map(map_tag, frames[i]) : 0;
		ready = maps[i] != 0;
	}
	const enum metal_bsp_fog_screen_composite mode = !multipass ? METAL_BSP_FOG_SCREEN_DIRECT :
		second_pass ? METAL_BSP_FOG_SCREEN_ADDITIVE : METAL_BSP_FOG_SCREEN_TRANSMITTANCE;
	const bool drawn = ready && metal_bsp_draw_fog_screen(color, depth, maps, layers, params, mode, size);
	native_bsp_opaque.fog_screen_composites[!drawn]++;
	return drawn;
}

static void native_bsp_fog_parameters(struct metal_bsp_fog *params, const struct render_fog *fog,
	const struct render_camera *camera)
{
	const float range = 1.0f / (fog->atmospheric_maximum_distance - fog->atmospheric_minimum_distance);
	const float depth = 1.0f / fog->planar_maximum_depth;
	const float distance = 1.0f / fog->planar_maximum_distance;
	const float view = dot_product3d((const real_vector3d *)&camera->position, &camera->forward);
	const float height = plane3d_distance_to_point(&fog->plane, &camera->position);
	float eye_atmosphere = PIN(height / fog->atmospheric_maximum_distance, 0.0f, 1.0f);
	const float eye_planar = PIN(-(height / fog->planar_maximum_depth), 0.0f, 1.0f);
	/* Matches the atmosphere-dominant flag in the legacy environment fog pass. */
	if (TEST_FLAG(fog->fog_definition_flags, 1))
		eye_atmosphere = 1.0f;
	*params = (struct metal_bsp_fog){
		.coordinates = {
			{camera->forward.i * range, camera->forward.j * range, camera->forward.k * range,
				-((fog->atmospheric_minimum_distance + view) * range)},
			{-fog->plane.n.i * depth, -fog->plane.n.j * depth, -fog->plane.n.k * depth,
				fog->plane.d * depth},
			{camera->forward.i * distance, camera->forward.j * distance, camera->forward.k * distance,
				-(distance * view)},
		},
		.atmosphere = {native_bsp_fog_byte(fog->atmospheric_color.red),
			native_bsp_fog_byte(fog->atmospheric_color.green), native_bsp_fog_byte(fog->atmospheric_color.blue),
			native_bsp_fog_byte(eye_atmosphere)},
		.planar = {native_bsp_fog_byte(fog->planar_color.red), native_bsp_fog_byte(fog->planar_color.green),
			native_bsp_fog_byte(fog->planar_color.blue)},
		.density = {native_bsp_fog_byte(fog->atmospheric_maximum_density),
			native_bsp_fog_byte(eye_atmosphere * fog->atmospheric_maximum_density),
			native_bsp_fog_byte((1.0f - eye_planar) * fog->planar_maximum_density),
			native_bsp_fog_byte(eye_planar * fog->planar_maximum_density)},
	};
}

static bool native_bsp_prepare_fog(struct native_bsp_fog_pass *pass)
{
	const struct render_fog *fog = &global_window_parameters.fog;
	const struct render_camera *camera = &global_window_parameters.camera;
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	if (!frustum->projection_valid || !(fog->atmospheric_maximum_distance > 0) ||
		!(fog->atmospheric_maximum_distance > fog->atmospheric_minimum_distance) ||
		!(fog->planar_maximum_depth > 0) || !(fog->planar_maximum_distance > 0))
		return false;
	const struct game_globals *globals = scenario_get_game_globals();
	if (!globals || globals->rasterizer_data.count <= 0)
		return false;
	const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
		&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
	pass->atmospheric = native_bsp_cached_bitmap(native_bsp_tag_bitmap(&data->atmospheric_fog_density, 0));
	pass->planar = native_bsp_cached_bitmap(native_bsp_tag_bitmap(&data->planar_fog_density, 0));
	if (!pass->atmospheric || !pass->planar)
		return false;
	native_bsp_fog_parameters(&pass->params, fog, camera);
	native_bsp_clip_transform(frustum, pass->clip);
	pass->logical_size[0] = camera->viewport_bounds.x1 - camera->viewport_bounds.x0;
	pass->logical_size[1] = camera->viewport_bounds.y1 - camera->viewport_bounds.y0;
	return pass->logical_size[0] > 0 && pass->logical_size[1] > 0;
}

static bool native_bsp_draw_fog(const struct native_bsp_fog_pass *pass,
	const struct native_bsp_selection *selection, const struct metal_bsp_opaque_draw *prepared)
{
	/* Depth equality is guaranteed only for the same native baked selection. */
	if (!native_bsp_baked_depth_matches(selection))
		return false;
	const uint16_t *streamed;
	uint32_t first;
	if (prepared)
	{
		first = prepared->first;
		streamed = prepared->streamed;
	}
	else if (!native_bsp_material_indices(selection, &first, &streamed))
		return false;
	const struct native_bsp_mesh *mesh = selection->mesh;
	return metal_bsp_draw_fog(mesh->vertices, mesh->indices, first, streamed, selection->count,
		pass->atmospheric, pass->planar, &pass->params, &pass->clip[0][0], pass->logical_size);
}

/* Reuse the already gathered opaque selections and index ranges. On a
 * rejected draw, leave the suffix for the normal mixed fog traversal. */
static uint32_t native_bsp_draw_fog_list(void)
{
	struct native_bsp_fog_pass fog;
	if (!native_bsp_lighting || !native_opaque_list.complete[0] || rasterizer_debug_options.drawing_mode ||
		!rasterizer_debug_options.draw_environment_fog || !native_bsp_prepare_fog(&fog))
		return 0;
	uint32_t count = 0;
	while (count < native_opaque_list.count)
	{
		const struct native_bsp_selection *selection = &native_opaque_list.selections[count];
		if (!native_bsp_draw_fog(&fog, selection, &native_opaque_list.draws[count]))
			break;
		native_bsp_opaque.fog_triangles += selection->count / 3;
		native_bsp_opaque.fog_list_triangles += selection->count / 3;
		++count;
	}
	return count;
}

struct native_bsp_reflection_pass
{
	struct metal_bsp_reflection params;
	gpu_texture light, bump, normalization, reflection;
};

static bool native_bsp_reflection_textures(struct native_bsp_reflection_pass *pass,
	const struct shader_environment_properties *env, short permutation, bool mirror)
{
	const struct game_globals *globals = scenario_get_game_globals();
	if (!globals || globals->rasterizer_data.count <= 0)
		return false;
	const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
		&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
	if (mirror)
		pass->reflection = rasterizer_native_bsp_mirror_target();
	else
	{
		const struct bitmap_data *cube = native_bsp_tag_bitmap(&env->reflection.cube_map, permutation);
		if (!cube || cube->type != 2)
			return false;
		pass->reflection = native_bsp_cached_bitmap(cube);
	}
	const struct bitmap_data *normal = native_bsp_tag_bitmap(&data->vector_normalization, 0);
	if (!normal || normal->type != 2)
		return false;
	pass->normalization = native_bsp_cached_bitmap(normal);
	pass->bump = native_bsp_cached_bitmap(native_bsp_material_bitmap(
		&env->diffuse.bump_map, permutation, NATIVE_BSP_BUMP_MAP));
	return pass->reflection && pass->normalization && pass->bump;
}

static bool native_bsp_reflection_parameters(struct metal_bsp_reflection *params,
	const struct shader_environment_properties *env, const struct shader *shader, bool mirror)
{
	const struct render_camera *camera = &global_window_parameters.camera;
	const real_rgb_color perpendicular = env->specular.view_perpendicular_color;
	const real_rgb_color parallel = env->specular.view_parallel_color;
	const bool has_bump = env->diffuse.bump_map.index != NONE;
	const bool use_mask = TEST_FLAG(env->flags, _shader_environment_bump_map_is_specular_mask_bit);
	const short mode = env->reflection.type;
	if (!mirror && (mode < METAL_BSP_REFLECTION_BUMPED || mode > METAL_BSP_REFLECTION_RADIOSITY))
		return false;
	*params = (struct metal_bsp_reflection){
		.eye = {camera->position.x, camera->position.y, camera->position.z},
		.facing = {2 * native_bsp_fog_byte(0.5f - 0.5f * camera->forward.i) - 1,
			2 * native_bsp_fog_byte(0.5f - 0.5f * camera->forward.j) - 1,
			2 * native_bsp_fog_byte(0.5f - 0.5f * camera->forward.k) - 1},
		.perpendicular = {native_bsp_fog_byte(perpendicular.red), native_bsp_fog_byte(perpendicular.green),
			native_bsp_fog_byte(perpendicular.blue), native_bsp_fog_byte(env->reflection.view_perpendicular_brightness)},
		.parallel = {native_bsp_fog_byte(parallel.red), native_bsp_fog_byte(parallel.green),
			native_bsp_fog_byte(parallel.blue), native_bsp_fog_byte(env->reflection.view_parallel_brightness)},
		.uv = {env->diffuse.runtime_bump_map_scale.i, env->diffuse.runtime_bump_map_scale.j},
		.mode = !has_bump || use_mask ? METAL_BSP_REFLECTION_FLAT : mode,
		.has_bump = has_bump,
		.mask_with_bump = use_mask,
	};
	shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec,
		&params->uv[2], &params->uv[3]);
	if (mirror)
	{
		params->mode = METAL_BSP_REFLECTION_PLANAR;
		params->eye[0] = -camera->forward.i;
		params->eye[1] = -camera->forward.j;
		params->eye[2] = -camera->forward.k;
	}
	return true;
}

static bool native_bsp_draw_reflection(const struct shader_environment_properties *env,
	const struct shader *shader, bool mask)
{
	const struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	const bool mirror = selection->pass == NATIVE_BSP_MIRROR;
	const struct native_bsp_mesh *mesh = selection->mesh;
	if (!frustum->projection_valid || !mesh || (!mirror && !native_bsp_baked_depth_matches(selection)))
		return false;
	struct native_bsp_reflection_pass pass = {0};
	if (mask)
	{
		if (!rasterizer_debug_options.lightmap_filtering_enabled)
			return false;
		pass.light = metal_bsp_material_lightmap(mesh->opaque.binding);
		if (!pass.light)
			return false;
		pass.params.parallel[3] = native_bsp_fog_byte(env->reflection.lightmap_brightness_scale);
	}
	else if (!native_bsp_reflection_parameters(&pass.params, env, shader, mirror) ||
		!native_bsp_reflection_textures(&pass, env, mesh->material->permutation_index, mirror))
		return false;
	uint32_t first;
	const uint16_t *streamed;
	if (!native_bsp_material_indices(selection, &first, &streamed))
		return false;
	const rectangle2d *viewport = &global_window_parameters.camera.viewport_bounds;
	const float size[2] = {viewport->x1 - viewport->x0, viewport->y1 - viewport->y0};
	float clip[4][4];
	native_bsp_clip_transform(frustum, clip);
	return metal_bsp_draw_reflection(mesh->vertices, mesh->indices, first, streamed, selection->count,
		pass.light, pass.bump, pass.normalization, pass.reflection, &pass.params, &clip[0][0], size);
}

static bool native_bsp_try_reflection(const struct structure_material *material,
	const struct shader *shader, const struct bitmap_data *lightmap, bool mask)
{
	if (rasterizer_debug_options.drawing_mode || !rasterizer_debug_options.draw_environment_reflections ||
		(mask && (!rasterizer_debug_options.draw_environment_reflection_lightmap_masks ||
			rasterizer_globals.lightmap_mode || !lightmap)))
		return true;
	const unsigned slot = mask ? 0 : 1;
	const uint32_t count = (uint32_t)native_bsp_draw_selection.triangle_count;
	if (tag_get_group_tag(material->shader.index) != SHADER_ENVIRONMENT_GROUP_TAG)
	{
		native_bsp_opaque.reflection_legacy_triangles[slot] += count;
		return false;
	}
	const struct shader_environment_properties *env = &((const struct shader_environment_definition *)shader)->environment;
	const struct shader_environment_reflection_properties *reflection = &env->reflection;
	if (!(reflection->view_perpendicular_brightness > 0 || reflection->view_parallel_brightness > 0) ||
		(mask ? !(reflection->lightmap_brightness_scale < 1) : reflection->cube_map.index == NONE))
		return true;
	if (native_bsp_draw_reflection(env, shader, mask))
	{
		native_bsp_opaque.reflection_triangles[slot] += count;
		return true;
	}
	native_bsp_opaque.reflection_legacy_triangles[slot] += count;
	return false;
}

static bool native_bsp_try_mirror(const struct structure_material *material, const struct shader *shader)
{
	if (rasterizer_debug_options.drawing_mode || !rasterizer_debug_options.draw_environment_reflection_mirrors ||
		!global_window_parameters.has_mirror || global_window_parameters.rasterizer_target != 0)
		return true;
	struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const uint32_t count = (uint32_t)selection->triangle_count;
	if (tag_get_group_tag(material->shader.index) == SHADER_ENVIRONMENT_GROUP_TAG)
	{
		const struct shader_environment_properties *env = &((const struct shader_environment_definition *)shader)->environment;
		const struct shader_environment_reflection_properties *reflection = &env->reflection;
		enum { reflection_dynamic_mirror_bit = 0 };
		if ((!TEST_FLAG(reflection->flags, reflection_dynamic_mirror_bit) &&
			structure_render_native_bsp_fixture() != NATIVE_BSP_FIXTURE_MIRROR) ||
			!(reflection->view_perpendicular_brightness > 0 || reflection->view_parallel_brightness > 0))
			return true;
		if (native_bsp_draw_reflection(env, shader, false))
		{
			native_bsp_opaque.mirror_triangles += count;
			selection->requested = true;
			selection->result = selection->sparse_surfaces ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
			return true;
		}
	}
	native_bsp_opaque.mirror_legacy_triangles += count;
	return false;
}

bool structure_render_native_bsp_shadow_enabled(void)
{
	return native_bsp_opaque.enabled && native_bsp_draw_selection.vertices &&
		native_bsp_draw_selection.pass == NATIVE_BSP_SHADOW;
}

static gpu_texture native_bsp_shadow_fade(void)
{
	const struct game_globals *globals = scenario_get_game_globals();
	if (!globals || globals->rasterizer_data.count <= 0)
		return 0;
	const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
		&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
	const struct bitmap_data *bitmap = native_bsp_tag_bitmap(&data->linear_corner_fade, 0);
	return bitmap && bitmap->type == 0 ? native_bsp_cached_bitmap(bitmap) : 0;
}

static bool native_bsp_encode_shadow(const struct native_bsp_selection *selection,
	gpu_texture shadow_map, bool reject_stencil, const struct metal_bsp_shadow *params)
{
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	if (!shadow_map || !selection->mesh || !frustum->projection_valid ||
		global_window_parameters.window_index != 0 || main_get_window_count() != 1)
		return false;
	const gpu_texture fade = native_bsp_shadow_fade();
	if (!fade || !native_bsp_lighting)
		return false;
	uint32_t first;
	const uint16_t *streamed;
	if (!native_bsp_material_indices(selection, &first, &streamed))
		return false;
	const struct native_bsp_mesh *mesh = selection->mesh;
	const struct metal_world_lighting_inputs *inputs = &native_bsp_lighting->inputs;
	return metal_bsp_draw_shadow(inputs->color, inputs->depth_stencil, mesh->vertices, mesh->indices, first, streamed,
		selection->count, shadow_map, fade, reject_stencil, params, &inputs->clip[0][0], inputs->logical_size);
}

bool structure_render_native_bsp_shadow(uint32_t shadow_map, bool reject_stencil,
	const struct metal_bsp_shadow *params)
{
	if (!structure_render_native_bsp_shadow_enabled())
		return false;
	struct native_bsp_selection *selection = &native_bsp_draw_selection;
	const uint32_t count = (uint32_t)selection->triangle_count;
	if (!native_bsp_encode_shadow(selection, shadow_map, reject_stencil, params))
	{
		native_bsp_opaque.shadow_legacy_triangles += count;
		return false;
	}
	native_bsp_opaque.shadow_triangles += count;
	selection->requested = true;
	selection->result = selection->sparse_surfaces ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	return true;
}

static void native_bsp_record(const struct native_bsp_selection *selection)
{
	if (!native_bsp.count || !selection->requested)
		return;
	native_bsp_coverage[selection->pass][selection->result].chunks++;
	native_bsp_coverage[selection->pass][selection->result].triangles += (uint32_t)selection->triangle_count;
}

static void native_bsp_finish(void)
{
	native_bsp_record(&native_bsp_draw_selection);
	native_bsp_draw_selection.vertices = NULL;
}

static void native_bsp_defer(void)
{
	if (native_bsp.count && native_bsp_deferred_count < NATIVE_BSP_MESH_LIMIT)
		native_bsp_deferred[native_bsp_deferred_count++] = native_bsp_draw_selection;
	native_bsp_draw_selection.vertices = NULL;
}

static bool native_bsp_matches(const struct native_bsp_selection *selection,
	const struct vertex_buffer *vertices, int32_t buffer, int32_t first, int32_t count)
{
	return selection->vertices == vertices && selection->buffer == buffer &&
		selection->first_triangle == first && selection->triangle_count == count;
}

static bool native_bsp_encode_selection(struct native_bsp_selection *selection,
	const struct vertex_buffer *lightmap)
{
	const struct native_bsp_mesh *mesh = selection->mesh;
	enum native_bsp_pass pass = selection->pass;
	selection->requested = true;
	if (!mesh)
		return false;
	enum metal_bsp_stream1 stream1 = METAL_BSP_STREAM1_NONE;
	if (lightmap == selection->vertices)
		stream1 = METAL_BSP_STREAM1_ALIAS;
	else if (lightmap)
	{
		if (lightmap != &mesh->material->lightmap_vertices || !lightmap->count)
			return false;
		stream1 = METAL_BSP_STREAM1_LIGHTMAP;
	}
	uint32_t first = selection->first;
	const uint16_t *streamed = NULL;
	gpu_buffer index_buffer = mesh->indices;
	if (selection->sparse_surfaces)
	{
		if (!halo_bsp_mesh_gather_indices(mesh->cpu_indices, mesh->first_surface, mesh->surface_count,
			selection->sparse_surfaces, selection->count / 3,
			native_bsp_sparse_indices, sizeof(native_bsp_sparse_indices) / sizeof(*native_bsp_sparse_indices)))
			return false;
		streamed = native_bsp_sparse_indices;
		index_buffer = 0;
		first = 0;
	}
	if (!metal_bsp_draw(stream1, mesh->vertices, index_buffer, first, streamed, selection->count))
		return false;
	selection->result = streamed ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	if (!native_bsp.announced_draw[pass])
	{
		fprintf(stderr, "Metal native BSP: encoded %s draw (%u triangles)\n",
			native_bsp_pass_names[pass], selection->count / 3);
		native_bsp.announced_draw[pass] = true;
	}
	return true;
}

static const struct native_bsp_selection *native_bsp_find_deferred(const struct vertex_buffer *vertices,
	int32_t buffer, int32_t first, int32_t count)
{
	/* Registrations are in increasing first-triangle order. Sorting of the
	   transparent queue does not change the original geometry identity. */
	uint32_t lo = 0, hi = native_bsp_deferred_count;
	while (lo < hi)
	{
		uint32_t mid = lo + (hi - lo) / 2;
		if (native_bsp_deferred[mid].first_triangle < first)
			lo = mid + 1;
		else
			hi = mid;
	}
	if (lo == native_bsp_deferred_count ||
		!native_bsp_matches(&native_bsp_deferred[lo], vertices, buffer, first, count))
		return NULL;
	return &native_bsp_deferred[lo];
}

bool structure_render_native_bsp_water_enabled(void)
{
	return native_bsp_opaque.water_enabled && native_bsp_deferred_count;
}

static bool native_bsp_water_textures(const struct tag_reference *base,
	const struct tag_reference *reflection, short permutation, gpu_texture textures[4],
	const struct metal_bsp_water *params)
{
	if (params->depth_only)
		return true;
	if (!textures[1])
		return false;
	const struct bitmap_data *cube = native_bsp_tag_bitmap(reflection, permutation);
	if (!cube || cube->type != 2 || !(textures[3] = native_bsp_cached_bitmap(cube)))
		return false;
	if (params->alpha_mask || params->background)
	{
		const struct bitmap_data *bitmap = native_bsp_material_bitmap(base, permutation, NATIVE_BSP_BASE_MAP);
		if (!bitmap || !(textures[0] = native_bsp_cached_bitmap(bitmap)))
			return false;
	}
	if (params->alpha_mask)
	{
		const struct game_globals *globals = scenario_get_game_globals();
		if (!globals || globals->rasterizer_data.count <= 0)
			return false;
		const struct game_globals_rasterizer_data *data = TAG_BLOCK_GET_ELEMENT(
			&globals->rasterizer_data, 0, struct game_globals_rasterizer_data);
		const struct bitmap_data *normal = native_bsp_tag_bitmap(&data->vector_normalization, 0);
		if (!normal || normal->type != 2 || !(textures[2] = native_bsp_cached_bitmap(normal)))
			return false;
	}
	return true;
}

static bool native_bsp_encode_water(const struct native_bsp_selection *selection,
	const struct transparent_geometry_group *group, const struct tag_reference *base,
	const struct tag_reference *reflection, gpu_texture ripples, struct metal_bsp_water *params)
{
	const struct render_camera *camera = &global_window_parameters.camera;
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	if (!selection->mesh || !frustum->projection_valid || global_window_parameters.rasterizer_target != 0 ||
		global_window_parameters.window_index != 0 || main_get_window_count() != 1)
		return false;
	params->eye[0] = camera->position.x;
	params->eye[1] = camera->position.y;
	params->eye[2] = camera->position.z;
	if (params->opacity[3])
	{
		const struct render_fog *fog = &global_window_parameters.fog;
		if (!(fog->atmospheric_maximum_distance > fog->atmospheric_minimum_distance))
			return false;
		struct metal_bsp_fog fog_params;
		native_bsp_fog_parameters(&fog_params, fog, camera);
		memcpy(params->fog, fog_params.coordinates[0], sizeof(params->fog));
	}
	gpu_texture textures[4] = {0, ripples, 0, 0};
	if (!native_bsp_water_textures(base, reflection, group->shader_permutation_index, textures, params))
		return false;
	const rectangle2d *viewport = &camera->viewport_bounds;
	const int width = viewport->x1 - viewport->x0, height = viewport->y1 - viewport->y0;
	gpu_texture color, depth;
	if (width <= 0 || height <= 0 || !xgpu_shadow_receiver_targets(&color, &depth, width, height))
		return false;
	struct gpu_depth_stencil_state depth_params;
	xgpu_bsp_additive_depth(&depth_params);
	depth_params.depth_test = 1;
	depth_params.depth_write = params->write_depth != 0;
	depth_params.depth_function = GPU_COMPARE_LESS_EQUAL;
	uint32_t first;
	const uint16_t *streamed;
	if (!native_bsp_material_indices(selection, &first, &streamed))
		return false;
	float clip[4][4];
	native_bsp_clip_transform(frustum, clip);
	const float size[2] = {width, height};
	return metal_bsp_draw_water(color, depth, selection->mesh->vertices, selection->mesh->indices,
		first, streamed, selection->count, textures, &depth_params, params, &clip[0][0], size);
}

bool structure_render_native_bsp_water(const struct transparent_geometry_group *group,
	const struct tag_reference *base, const struct tag_reference *reflection, uint32_t ripples,
	struct metal_bsp_water *params)
{
	if (!structure_render_native_bsp_water_enabled() || !group->vertex_buffer || group->triangle_buffer)
		return false;
	const struct native_bsp_selection *selection = native_bsp_find_deferred(group->vertex_buffer,
		group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count);
	if (!selection)
		return false;
	if (!native_bsp_encode_water(selection, group, base, reflection, ripples, params))
	{
		native_bsp_opaque.water_legacy_triangles += (uint32_t)selection->triangle_count;
		return false;
	}
	if (!params->depth_only)
		native_bsp_opaque.water_triangles += (uint32_t)selection->triangle_count;
	struct native_bsp_selection recorded = *selection;
	recorded.requested = true;
	recorded.result = recorded.sparse_surfaces ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	native_bsp_record(&recorded);
	return true;
}

bool structure_render_native_bsp_transparency_enabled(void)
{
	return native_bsp_opaque.enabled && native_bsp_deferred_count;
}

static bool native_bsp_additive_maps(const struct tag_reference *const bitmaps[4], short permutation,
	const unsigned flags[4], gpu_texture maps[4], struct gpu_sampler_state samplers[4])
{
	enum { point_filter_bit = 0, clamp_u_bit, clamp_v_bit };
	for (unsigned i = 0; i < 4; ++i)
	{
		if (!bitmaps[i])
		{
			maps[i] = maps[0];
			samplers[i] = samplers[0];
			continue;
		}
		const struct bitmap_data *image = native_bsp_tag_bitmap(bitmaps[i], permutation);
		if (!image || image->type != 0 || !(maps[i] = native_bsp_cached_bitmap(image)))
			return false;
		const unsigned min_filter = TEST_FLAG(flags[i], point_filter_bit) ? GPU_FILTER_POINT : GPU_FILTER_LINEAR;
		samplers[i] = (struct gpu_sampler_state){
			.min_filter = min_filter,
			.mag_filter = GPU_FILTER_LINEAR,
			.mip_filter = min_filter,
			.address_u = TEST_FLAG(flags[i], clamp_u_bit) ? GPU_ADDRESS_CLAMP : GPU_ADDRESS_WRAP,
			.address_v = TEST_FLAG(flags[i], clamp_v_bit) ? GPU_ADDRESS_CLAMP : GPU_ADDRESS_WRAP,
		};
	}
	return true;
}

bool structure_render_native_bsp_additive(const struct vertex_buffer *vertices, int32_t buffer,
	int32_t first_triangle, int32_t count, const struct tag_reference *const bitmaps[4], short permutation,
	const unsigned sampler_flags[4], float bias, struct metal_bsp_additive *params)
{
	if (!native_bsp_opaque.enabled)
		return false;
	const struct native_bsp_selection *selection =
		native_bsp_find_deferred(vertices, buffer, first_triangle, count);
	const struct render_frustum *frustum = &global_window_parameters.frustum;
	if (!selection || !selection->mesh || !frustum->projection_valid ||
		global_window_parameters.rasterizer_target != 0 ||
		global_window_parameters.window_index != 0 || main_get_window_count() != 1)
		return false;

	const struct render_fog *fog = &global_window_parameters.fog;
	const struct render_camera *camera = &global_window_parameters.camera;
	if (rasterizer_debug_options.draw_environment_fog)
	{
		if (!(fog->atmospheric_maximum_distance > fog->atmospheric_minimum_distance) ||
			!(fog->atmospheric_maximum_distance > 0) ||
			!(fog->planar_maximum_depth > 0) || !(fog->planar_maximum_distance > 0))
			return false;
		params->facing[0] = camera->forward.i;
		params->facing[1] = camera->forward.j;
		params->facing[2] = camera->forward.k;
		params->facing[3] = 1.0f;
		struct metal_bsp_fog fog_params;
		native_bsp_fog_parameters(&fog_params, fog, camera);
		memcpy(params->fog, fog_params.coordinates, sizeof(params->fog));
		params->weight[0] = PIN(fog->atmospheric_maximum_density, 0.0f, 1.0f);
		params->weight[1] = PIN(-(1.0f / fog->planar_maximum_depth) *
			plane3d_distance_to_point(&fog->plane, &camera->position), 0.0f, 1.0f);
		params->weight[2] = PIN(fog->planar_maximum_density, 0.0f, 1.0f);
	}
	else
		params->weight[3] = 1.0f;
	gpu_texture maps[4];
	struct gpu_sampler_state samplers[4];
	if (!bitmaps[0] || !native_bsp_additive_maps(bitmaps, permutation, sampler_flags, maps, samplers))
		return false;

	const rectangle2d *viewport = &camera->viewport_bounds;
	const int width = viewport->x1 - viewport->x0, height = viewport->y1 - viewport->y0;
	gpu_texture color, depth;
	if (width <= 0 || height <= 0 || !xgpu_shadow_receiver_targets(&color, &depth, width, height))
		return false;
	/* The caller has already set common transparent depth and stencil state. */
	struct gpu_depth_stencil_state depth_params;
	xgpu_bsp_additive_depth(&depth_params);
	uint32_t first;
	const uint16_t *streamed;
	if (!native_bsp_material_indices(selection, &first, &streamed))
		return false;
	float clip[4][4];
	native_bsp_clip_transform(frustum, clip);
	const float size[2] = {width, height};
	const struct native_bsp_mesh *mesh = selection->mesh;
	if (!metal_bsp_draw_additive(color, depth, mesh->vertices, mesh->indices, first, streamed,
		selection->count, maps, samplers, &depth_params, bias, params, &clip[0][0], size))
		return false;
	native_bsp_opaque.additive_triangles += (uint32_t)count;
	struct native_bsp_selection recorded = *selection;
	recorded.requested = true;
	recorded.result = streamed ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	native_bsp_record(&recorded);
	return true;
}

bool structure_render_native_bsp_draw(const struct vertex_buffer *vertices,
	const struct vertex_buffer *lightmap, int32_t buffer, int32_t first, int32_t count)
{
	if (!native_bsp.count)
		return false;
	if (native_bsp_draw_selection.vertices)
	{
		if (!native_bsp_matches(&native_bsp_draw_selection, vertices, buffer, first, count))
			return false;
		return native_bsp_encode_selection(&native_bsp_draw_selection, lightmap);
	}
	const struct native_bsp_selection *deferred = native_bsp_find_deferred(vertices, buffer, first, count);
	if (!deferred)
		return false;
	struct native_bsp_selection selection = *deferred;
	if (native_bsp_opaque.enabled)
		native_bsp_opaque.transparent_legacy_triangles += (uint32_t)count;
	bool drawn = native_bsp_encode_selection(&selection, lightmap);
	native_bsp_record(&selection);
	return drawn;
}
#endif /* HALO_NATIVE_BSP_RUNTIME_IMPLEMENTATION */
