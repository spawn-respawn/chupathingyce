/* Included by structure_render.c for the macOS Metal game build only. */
#include "native_bsp_runtime.h"
#include "native_bsp_mesh.h"
#include "metal_bsp.h"
#include <stdio.h>
#include <stdlib.h>

/* Bound both retained Metal storage and the amount of decoding at BSP load. */
enum
{
	NATIVE_BSP_MESH_LIMIT = 512,
	NATIVE_BSP_BYTE_LIMIT = 32 * 1024 * 1024,
	NATIVE_BSP_MATERIAL_LIMIT = 4096,
};

struct native_bsp_mesh
{
	const struct structure_material *material;
	gpu_buffer vertices, indices;
	uint16_t *cpu_indices;
	uint32_t first_surface, surface_count;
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
	"lightmap", "diffuse", "specular", "reflection-mask", "mirror",
};

static void native_bsp_reset_coverage(enum native_bsp_pass pass)
{
	for (unsigned i = 0; i < NATIVE_BSP_RESULT_COUNT; ++i)
	{
		native_bsp_coverage[pass][i].chunks = 0;
		native_bsp_coverage[pass][i].triangles = 0;
	}
}

static struct
{
	const struct native_bsp_mesh *mesh;
	const long *sparse_surfaces; /* borrowed for the duration of the material callback */
	uint32_t first, count;
	enum native_bsp_draw_result result;
	enum native_bsp_pass pass;
	bool requested;
} native_bsp_draw_selection;

static uint16_t native_bsp_sparse_indices[MAXIMUM_RENDERED_ENVIRONMENT_SURFACES * 3];

void structure_render_native_bsp_report(void)
{
	if (!native_bsp.count)
		return;
	for (unsigned pass = 0; pass < NATIVE_BSP_PASS_COUNT; ++pass)
		fprintf(stderr, "Metal native BSP: opaque %s pass (chunks/triangles): "
			"persistent=%u/%u streamed=%u/%u unbuffered=%u/%u draw-rejected=%u/%u\n",
			native_bsp_pass_names[pass],
			native_bsp_coverage[pass][NATIVE_BSP_ENCODED].chunks, native_bsp_coverage[pass][NATIVE_BSP_ENCODED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_STREAMED].chunks, native_bsp_coverage[pass][NATIVE_BSP_STREAMED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_UNBUFFERED].chunks, native_bsp_coverage[pass][NATIVE_BSP_UNBUFFERED].triangles,
			native_bsp_coverage[pass][NATIVE_BSP_DRAW_REJECTED].chunks, native_bsp_coverage[pass][NATIVE_BSP_DRAW_REJECTED].triangles);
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
	native_bsp_draw_selection.mesh = NULL;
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

void structure_render_native_bsp_load(const struct structure_bsp *bsp, const void *base, size_t size)
{
	structure_render_native_bsp_dispose();
	const char *enabled = getenv("HALO_METAL_NATIVE_BSP");
	if (!enabled || strcmp(enabled, "1") || !base ||
		!native_bsp_contains(base, size, bsp, sizeof(*bsp)))
		return;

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
		if (!materials || lightmap->bitmap_index < 0)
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
				material->lightmap_vertices.type != _rasterizer_vertex_type_environment_lightmap_compressed ||
				material->vertices.count != material->lightmap_vertices.count ||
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
			native_bsp.meshes[native_bsp.count++] = (struct native_bsp_mesh){
				material, vertex_buffer, index_buffer, indices, first, source.material_surface_count,
			};
			native_bsp.surface_slot[first] = (uint16_t)native_bsp.count;
			used_bytes += vertex_bytes + index_bytes;
		}
	}
finished:
	fprintf(stderr, "Metal native BSP: uploaded %u meshes (%u bytes)\n", native_bsp.count, used_bytes);
}

static void native_bsp_select(enum native_bsp_pass pass, const struct structure_material *material,
	const long *surfaces, short count)
{
	native_bsp_draw_selection.mesh = NULL;
	native_bsp_draw_selection.pass = pass;
	native_bsp_draw_selection.requested = false;
	native_bsp_draw_selection.result = NATIVE_BSP_UNBUFFERED;
	if (!native_bsp.count || count <= 0 || material->first_surface_index < 0 ||
		material->first_surface_index >= MAXIMUM_SURFACES_PER_STRUCTURE)
		return;
	uint16_t slot = native_bsp.surface_slot[material->first_surface_index];
	if (!slot)
		return;
	const struct native_bsp_mesh *mesh = &native_bsp.meshes[slot - 1];
	if (mesh->material != material || surfaces[0] < (long)mesh->first_surface)
		return;
	uint32_t first = (uint32_t)surfaces[0] - mesh->first_surface;
	if (first >= mesh->surface_count)
		return;
	/* Use the immutable GPU indices if the entire selection is a run.
	   Otherwise gather from the validated CPU copy without reordering. */
	const long *sparse = (uint32_t)count > mesh->surface_count - first ? surfaces : NULL;
	for (short i = 1; !sparse && i < count; ++i)
		if (surfaces[i] != surfaces[0] + i)
			sparse = surfaces;
	native_bsp_draw_selection.mesh = mesh;
	native_bsp_draw_selection.sparse_surfaces = sparse;
	native_bsp_draw_selection.first = first * 3;
	native_bsp_draw_selection.count = (uint32_t)count * 3;
	native_bsp_draw_selection.result = NATIVE_BSP_DRAW_REJECTED;
}

static void native_bsp_finish(enum native_bsp_pass pass, short count)
{
	native_bsp_draw_selection.mesh = NULL;
	/* Optional effects skip materials before reaching geometry submission. */
	bool optional = pass != NATIVE_BSP_LIGHTMAP && pass != NATIVE_BSP_DIFFUSE;
	if (!native_bsp.count || count <= 0 || (optional && !native_bsp_draw_selection.requested))
		return;
	enum native_bsp_draw_result result = native_bsp_draw_selection.result;
	native_bsp_coverage[pass][result].chunks++;
	native_bsp_coverage[pass][result].triangles += (uint32_t)count;
}

bool structure_render_native_bsp_draw(enum native_bsp_pass pass)
{
	const struct native_bsp_mesh *mesh = native_bsp_draw_selection.mesh;
	if (pass != native_bsp_draw_selection.pass)
		return false;
	native_bsp_draw_selection.requested = true;
	if (!mesh)
		return false;
	uint32_t first = native_bsp_draw_selection.first;
	const uint16_t *streamed = NULL;
	gpu_buffer index_buffer = mesh->indices;
	if (native_bsp_draw_selection.sparse_surfaces)
	{
		if (!halo_bsp_mesh_gather_indices(mesh->cpu_indices, mesh->first_surface, mesh->surface_count,
			native_bsp_draw_selection.sparse_surfaces, native_bsp_draw_selection.count / 3,
			native_bsp_sparse_indices, sizeof(native_bsp_sparse_indices) / sizeof(*native_bsp_sparse_indices)))
			return false;
		streamed = native_bsp_sparse_indices;
		index_buffer = 0;
		first = 0;
	}
	bool lightmap_stream = pass == NATIVE_BSP_LIGHTMAP || pass == NATIVE_BSP_SPECULAR ||
		pass == NATIVE_BSP_REFLECTION_MASK;
	if (!metal_bsp_draw(lightmap_stream, mesh->vertices, index_buffer,
		first, streamed, native_bsp_draw_selection.count))
		return false;
	native_bsp_draw_selection.result = streamed ? NATIVE_BSP_STREAMED : NATIVE_BSP_ENCODED;
	if (!native_bsp.announced_draw[pass])
	{
		fprintf(stderr, "Metal native BSP: encoded opaque %s draw (%u triangles)\n",
			native_bsp_pass_names[pass], native_bsp_draw_selection.count / 3);
		native_bsp.announced_draw[pass] = true;
	}
	return true;
}
