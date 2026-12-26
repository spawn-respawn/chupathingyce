#include "../../games/halo/structures/native_bsp_mesh.h"

#include <assert.h>
#include <string.h>

static const unsigned char vertex_payload[] = {
	/* Position (-1, 0, 1), packed tangent frame, UV (0.25, 0.75). */
	0,0,128,191, 0,0,0,0, 0,0,128,63,
	0x01,0x23,0x45,0x67, 0x89,0xab,0xcd,0xef, 1,0,0,0,
	0,0,128,62, 0,0,64,63,
	0,0,128,63, 0,0,0,0, 0,0,128,63,
	0,0,0,0, 0,0,0,0, 0,0,0,0,
	0,0,0,0, 0,0,0,0,
	0,0,0,0, 0,0,128,63, 0,0,128,63,
	0,0,0,0, 0,0,0,0, 0,0,0,0,
	0,0,0,0, 0,0,0,0,
	/* Lightmap records start after all environment records, not interleaved. */
	0x12,0x34,0x56,0x78, 0,128, 255,127,
	0,0,0,0, 0,0, 255,255,
	0,0,0,0, 0,0, 0,0,
};

int main(void)
{
	unsigned char bytes[sizeof(vertex_payload) + 1];
	uint16_t surfaces[][3] = {{99,99,99}, {2,0,1}, {1,0,2}};
	uint16_t indices[7] = {0,0,0,0,0,0,42};
	struct halo_bsp_mesh_vertex vertices[4] = {0};
	struct halo_bsp_mesh_source source = {
		.vertex_data = bytes + 1, .vertex_bytes = sizeof(vertex_payload),
		.vertex_count = 3, .lightmap_vertex_count = 3,
		.surfaces = surfaces, .surface_bytes = sizeof(surfaces), .surface_count = 3,
		.first_surface = 1, .material_surface_count = 2,
	};

	memcpy(bytes + 1, vertex_payload, sizeof(vertex_payload));
	vertices[3].position[0] = 42;
	assert(halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	assert(indices[0] == 2 && indices[1] == 0 && indices[2] == 1);
	assert(indices[3] == 1 && indices[4] == 0 && indices[5] == 2 && indices[6] == 42);
	assert(vertices[0].position[0] == -1 && vertices[0].position[2] == 1);
	assert(vertices[1].position[0] == 1 && vertices[3].position[0] == 42);
	assert(vertices[0].uv[0] == 0.25f && vertices[0].uv[1] == 0.75f);
	assert(vertices[0].normal == 0x67452301 && vertices[0].binormal == 0xefcdab89);
	assert(vertices[0].tangent == 1 && vertices[0].incident_radiosity == 0x78563412);
	assert(vertices[0].lightmap_uv[0] == -1 && vertices[0].lightmap_uv[1] == 1);
	assert(vertices[0].lightmap_uv_packed[0] == 0x8000 && vertices[0].lightmap_uv_packed[1] == 0x7fff);
	assert(vertices[1].lightmap_uv[0] > 0 && vertices[1].lightmap_uv[1] < 0);
	assert(vertices[1].lightmap_uv[0] == -vertices[1].lightmap_uv[1]);

	assert(!halo_bsp_mesh_compile(&source, vertices, 2, indices, 7));
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 5));
	source.vertex_bytes--;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	source.vertex_bytes++;
	source.lightmap_vertex_count = 2;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	source.surface_bytes--;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	source.surface_bytes++;
	source.first_surface = UINT32_MAX;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	source.first_surface = 2;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	source.first_surface = 1;
	source.lightmap_vertex_count = 0;
	source.vertex_bytes = 96;
	surfaces[1][0] = 3;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	surfaces[1][0] = 2;
	assert(halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	assert(vertices[0].lightmap_uv[0] == 0 && vertices[0].lightmap_uv[1] == 0);
	assert(vertices[0].incident_radiosity == 0);
	assert(vertices[0].lightmap_uv_packed[0] == 0 && vertices[0].lightmap_uv_packed[1] == 0);

	/* Sparse visibility preserves winding, order and repeated surfaces. */
	const uint16_t mesh_indices[] = {2,0,1, 5,4,3, 1,0,2};
	const int32_t visible[] = {10,12,10};
	const uint16_t expected[] = {2,0,1, 1,0,2, 2,0,1};
	uint16_t gathered[10] = {0};
	gathered[9] = 42;
	assert(halo_bsp_mesh_gather_indices(mesh_indices, 10, 3, visible, 3, gathered, 10));
	assert(!memcmp(gathered, expected, sizeof(expected)));
	assert(gathered[9] == 42);
	const int32_t bad_ids[] = {-1, 9, 13};
	for (size_t i = 0; i < sizeof(bad_ids) / sizeof(*bad_ids); ++i)
		assert(!halo_bsp_mesh_gather_indices(mesh_indices, 10, 3, &bad_ids[i], 1, gathered, 10));
	assert(!halo_bsp_mesh_gather_indices(mesh_indices, 10, 3, visible, 3, gathered, 8));
	assert(!halo_bsp_mesh_gather_indices(mesh_indices, 10, 3, visible, 0, gathered, 10));

	/* A NaN position and an infinite UV must fail even under fast math. */
	bytes[1 + 2] = 0xc0;
	bytes[1 + 3] = 0x7f;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	memcpy(bytes + 1, vertex_payload, sizeof(vertex_payload));
	bytes[1 + 24 + 2] = 0x80;
	bytes[1 + 24 + 3] = 0x7f;
	assert(!halo_bsp_mesh_compile(&source, vertices, 4, indices, 7));
	return 0;
}
