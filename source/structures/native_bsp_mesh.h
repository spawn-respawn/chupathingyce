/* Halo's normalized, compressed BSP material payload -> native mesh data. */
#ifndef HALO_NATIVE_BSP_MESH_H
#define HALO_NATIVE_BSP_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct halo_bsp_mesh_source
{
	const void *vertex_data; /* LE environment records, then LE lightmap records */
	size_t vertex_bytes;
	uint32_t vertex_count;
	uint32_t lightmap_vertex_count;
	const void *surfaces; /* host-order triples of uint16_t, after tag loading */
	size_t surface_bytes;
	uint32_t surface_count;
	uint32_t first_surface;
	uint32_t material_surface_count;
};

struct halo_bsp_mesh_vertex
{
	float position[3];
	float uv[2];
	float lightmap_uv[2];
	/* Retain all four directional fields for later NV2A lighting parity. */
	uint32_t normal, binormal, tangent, incident_radiosity;
	/* The compatibility shader fetches the original signed-normalized shorts. */
	uint16_t lightmap_uv_packed[2];
};

/* Counts are in elements. The source and both output spans must not alias.
 * The mesh belongs to the caller and keeps no pointers to the input.
 * On false, discard the output (either span may be partially written).
 * Unlit materials have zeroed lightmap fields. Indices are material-local, in
 * the original BSP surface order, so visibility can still use BSP surface IDs. */
bool halo_bsp_mesh_compile(const struct halo_bsp_mesh_source *source,
	struct halo_bsp_mesh_vertex *vertices, size_t vertex_capacity,
	uint16_t *indices, size_t index_capacity);

/* Gather triples from a compiled mesh into the caller's separate index span.
 * The source has material_surface_count triples. IDs are absolute BSP surface
 * IDs. Order and duplicates are kept; discard the output on failure. */
bool halo_bsp_mesh_gather_indices(const uint16_t *mesh_indices,
	uint32_t first_surface, uint32_t material_surface_count,
	const int32_t *visible_surfaces, size_t visible_count,
	uint16_t *indices, size_t index_capacity);

#endif
