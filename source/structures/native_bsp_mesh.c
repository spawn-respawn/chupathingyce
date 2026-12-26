#ifdef CHUPA_BLOOD_STRUCTURES
#include "native_bsp_mesh.h"
#include "blood_abi.h"

bool halo_bsp_mesh_compile(const struct halo_bsp_mesh_source *source,
	struct halo_bsp_mesh_vertex *vertices, size_t vertex_capacity,
	uint16_t *indices, size_t index_capacity)
{
	if (!source || !vertices || !indices || !source->vertex_data || !source->surfaces)
		return false;
	return chupa_blood_structures_bsp_mesh_compile(
		(const unsigned char *)source->vertex_data, source->vertex_bytes,
		source->vertex_count, source->lightmap_vertex_count,
		(const unsigned char *)source->surfaces, source->surface_bytes,
		source->surface_count, source->first_surface, source->material_surface_count,
		vertices, vertex_capacity, indices, index_capacity);
}

bool halo_bsp_mesh_gather_indices(const uint16_t *mesh_indices,
	uint32_t first_surface, uint32_t material_surface_count,
	const int32_t *visible_surfaces, size_t visible_count,
	uint16_t *indices, size_t index_capacity)
{
	if (!mesh_indices || !visible_surfaces || !indices || !visible_count ||
		visible_count > index_capacity / 3)
		return false;
	if ((uint64_t)material_surface_count * 6 > SIZE_MAX)
		return false;
	return chupa_blood_structures_bsp_mesh_gather(mesh_indices,
		(size_t)material_surface_count * 3, first_surface, material_surface_count,
		visible_surfaces, visible_count, indices, index_capacity);
}
#else
#include "native_bsp_mesh.h"

#include "../../port/linux/game/content_bytes.h"

#include <float.h>

enum
{
	BSP_ENVIRONMENT_VERTEX_BYTES = 32,
	BSP_LIGHTMAP_VERTEX_BYTES = 8,
	BSP_SURFACE_INDICES = 3,
	BSP_SURFACE_BYTES = BSP_SURFACE_INDICES * sizeof(uint16_t),
};

typedef char bsp_float_must_be_binary32[
	sizeof(float) == 4 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128 ? 1 : -1];
typedef char bsp_vertex_must_be_48_bytes[sizeof(struct halo_bsp_mesh_vertex) == 48 ? 1 : -1];

static bool bsp_float_read(const unsigned char *bytes, float *value)
{
	uint32_t bits = content_u32le(bytes);

	/* Check the exponent directly, including in builds that assume finite floats. */
	if ((bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000))
		return false;
	memcpy(value, &bits, sizeof(bits));
	return true;
}

static float bsp_lightmap_uv(const unsigned char *bytes)
{
	int32_t value = content_u16le(bytes);

	if (value >= 32768)
		value -= 65536;
	/* Match the existing BSP vertex decompressor, not Metal's SNORM16. */
	return (2.0f * (float)value + 1.0f) * (1.0f / 65535.0f);
}

bool halo_bsp_mesh_compile(const struct halo_bsp_mesh_source *source,
	struct halo_bsp_mesh_vertex *vertices, size_t vertex_capacity,
	uint16_t *indices, size_t index_capacity)
{
	if (!source || !vertices || !indices || !source->vertex_data || !source->surfaces)
		return false;
	if (source->vertex_count == 0 || source->vertex_count > UINT16_MAX + UINT32_C(1) ||
		source->vertex_count > vertex_capacity)
		return false;
	if (source->lightmap_vertex_count != 0 && source->lightmap_vertex_count != source->vertex_count)
		return false;
	if (source->material_surface_count == 0 || source->first_surface > source->surface_count ||
		source->material_surface_count > source->surface_count - source->first_surface ||
		source->surface_count > source->surface_bytes / BSP_SURFACE_BYTES ||
		source->material_surface_count > index_capacity / BSP_SURFACE_INDICES)
		return false;

	const size_t environment_bytes = (size_t)source->vertex_count * BSP_ENVIRONMENT_VERTEX_BYTES;
	const size_t lightmap_bytes = (size_t)source->lightmap_vertex_count * BSP_LIGHTMAP_VERTEX_BYTES;
	if (source->vertex_bytes < environment_bytes + lightmap_bytes)
		return false;

	const unsigned char *surface = (const unsigned char *)source->surfaces +
		(size_t)source->first_surface * BSP_SURFACE_BYTES;
	const size_t index_count = (size_t)source->material_surface_count * BSP_SURFACE_INDICES;
	for (size_t i = 0; i < index_count; ++i)
	{
		uint16_t index;
		memcpy(&index, surface + i * sizeof(index), sizeof(index));
		if (index >= source->vertex_count)
			return false;
		indices[i] = index;
	}

	const unsigned char *environment = source->vertex_data;
	const unsigned char *lightmaps = environment + environment_bytes;
	for (size_t vertex_index = 0; vertex_index < source->vertex_count; ++vertex_index)
	{
		const unsigned char *record = environment + vertex_index * BSP_ENVIRONMENT_VERTEX_BYTES;
		struct halo_bsp_mesh_vertex vertex = {0};

		for (size_t axis = 0; axis < 3; ++axis)
			if (!bsp_float_read(record + axis * 4, &vertex.position[axis]))
				return false;
		if (!bsp_float_read(record + 24, &vertex.uv[0]) || !bsp_float_read(record + 28, &vertex.uv[1]))
			return false;
		vertex.normal = content_u32le(record + 12);
		vertex.binormal = content_u32le(record + 16);
		vertex.tangent = content_u32le(record + 20);
		if (source->lightmap_vertex_count)
		{
			const unsigned char *lightmap = lightmaps + vertex_index * BSP_LIGHTMAP_VERTEX_BYTES;
			vertex.incident_radiosity = content_u32le(lightmap);
			vertex.lightmap_uv_packed[0] = content_u16le(lightmap + 4);
			vertex.lightmap_uv_packed[1] = content_u16le(lightmap + 6);
			vertex.lightmap_uv[0] = bsp_lightmap_uv(lightmap + 4);
			vertex.lightmap_uv[1] = bsp_lightmap_uv(lightmap + 6);
		}
		vertices[vertex_index] = vertex;
	}
	return true;
}

bool halo_bsp_mesh_gather_indices(const uint16_t *mesh_indices,
	uint32_t first_surface, uint32_t material_surface_count,
	const int32_t *visible_surfaces, size_t visible_count,
	uint16_t *indices, size_t index_capacity)
{
	if (!mesh_indices || !visible_surfaces || !indices || !visible_count ||
		visible_count > index_capacity / BSP_SURFACE_INDICES)
		return false;
	const uint64_t source_bytes = (uint64_t)material_surface_count * BSP_SURFACE_BYTES;
	if (source_bytes > SIZE_MAX)
		return false;
	for (size_t i = 0; i < visible_count; ++i)
	{
		int32_t surface = visible_surfaces[i];
		if (surface < 0 || (uint32_t)surface < first_surface)
			return false;
		uint32_t local = (uint32_t)surface - first_surface;
		if (local >= material_surface_count)
			return false;
		memcpy(indices + i * BSP_SURFACE_INDICES,
			mesh_indices + (size_t)local * BSP_SURFACE_INDICES, BSP_SURFACE_BYTES);
	}
	return true;
}
#endif
