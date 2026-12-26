#ifndef CHUPA_STRUCTURES_BLOOD_ABI_H
#define CHUPA_STRUCTURES_BLOOD_ABI_H

#include "native_bsp_mesh.h"

bool chupa_blood_structures_bsp_mesh_compile(
    const unsigned char *vertex_data, size_t vertex_bytes,
    uint32_t vertex_count, uint32_t lightmap_vertex_count,
    const unsigned char *surfaces, size_t surface_bytes,
    uint32_t surface_count, uint32_t first_surface,
    uint32_t material_surface_count,
    struct halo_bsp_mesh_vertex *vertices, size_t vertex_capacity,
    uint16_t *indices, size_t index_capacity);
bool chupa_blood_structures_bsp_mesh_gather(
    const uint16_t *mesh_indices, size_t mesh_index_count,
    uint32_t first_surface, uint32_t material_surface_count,
    const int32_t *visible_surfaces, size_t visible_count,
    uint16_t *indices, size_t index_capacity);

#endif
