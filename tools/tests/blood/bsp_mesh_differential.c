#include "../../../source/structures/native_bsp_mesh.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

bool ref_halo_bsp_mesh_compile(const struct halo_bsp_mesh_source *, struct halo_bsp_mesh_vertex *,
                               size_t, uint16_t *, size_t);
bool ref_halo_bsp_mesh_gather_indices(const uint16_t *, uint32_t, uint32_t,
                                      const int32_t *, size_t, uint16_t *, size_t);

static uint32_t state = 0x12345678u;
static uint32_t next(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static void put32(unsigned char *out, size_t at, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) out[at + i] = (unsigned char)(value >> (8 * i));
}

static void make_float(unsigned char *out, size_t at)
{
    uint32_t bits = next();
    if ((bits & 0x7f800000u) == 0x7f800000u) bits ^= 0x00800000u;
    put32(out, at, bits);
}

int main(void)
{
    unsigned char vertex_data[4096];
    uint16_t surface_data[300];
    uint16_t out_ref[300], out_blood[300];
    struct halo_bsp_mesh_vertex ref_vertices[8], blood_vertices[8];
    for (unsigned round = 0; round < 300; ++round) {
        uint32_t vertex_count = 1 + next() % 8;
        uint32_t lightmaps = (next() & 1) ? vertex_count : 0;
        uint32_t surface_count = 1 + next() % 20;
        uint32_t first = next() % (surface_count + 1);
        uint32_t materials = 1 + next() % 20;
        size_t vertex_bytes = (size_t)vertex_count * 32 + (size_t)lightmaps * 8;
        size_t surface_bytes = (size_t)surface_count * 6;
        for (size_t i = 0; i < vertex_bytes; ++i)
            vertex_data[i] = (unsigned char)next();
        for (size_t i = 0; i < vertex_count; ++i) {
            make_float(vertex_data, i * 32);
            make_float(vertex_data, i * 32 + 4);
            make_float(vertex_data, i * 32 + 8);
            make_float(vertex_data, i * 32 + 24);
            make_float(vertex_data, i * 32 + 28);
        }
        for (size_t i = 0; i < surface_count * 3; ++i)
            surface_data[i] = (uint16_t)(next() % (vertex_count + 2));
        struct halo_bsp_mesh_source source = {
            .vertex_data = vertex_data, .vertex_bytes = vertex_bytes,
            .vertex_count = vertex_count, .lightmap_vertex_count = lightmaps,
            .surfaces = surface_data, .surface_bytes = surface_bytes,
            .surface_count = surface_count, .first_surface = first,
            .material_surface_count = materials,
        };
        memset(ref_vertices, 0x5a, sizeof(ref_vertices));
        memset(blood_vertices, 0x5a, sizeof(blood_vertices));
        memset(out_ref, 0x5a, sizeof(out_ref));
        memset(out_blood, 0x5a, sizeof(out_blood));
        bool r = ref_halo_bsp_mesh_compile(&source, ref_vertices, 8, out_ref, 300);
        bool b = halo_bsp_mesh_compile(&source, blood_vertices, 8, out_blood, 300);
        if (r != b) {
            fprintf(stderr, "compile disagreement round %u: ref=%d blood=%d\n",
                    round, r, b);
            return 1;
        }
        if (r && memcmp(ref_vertices, blood_vertices, sizeof(ref_vertices)) != 0) {
            fprintf(stderr, "vertex mismatch round %u\n", round);
            return 1;
        }
        if (r && memcmp(out_ref, out_blood, sizeof(out_ref)) != 0) {
            fprintf(stderr, "index mismatch round %u\n", round);
            return 1;
        }
        /* gather */
        uint32_t mesh_count = 1 + next() % 10;
        uint16_t mesh_indices[30];
        for (uint32_t i = 0; i < mesh_count * 3; ++i)
            mesh_indices[i] = (uint16_t)next();
        size_t visible_count = 1 + next() % 8;
        int32_t visible[8];
        uint32_t first_g = next() % 15;
        for (size_t i = 0; i < visible_count; ++i)
            visible[i] = (int32_t)(next() % (mesh_count + 4)) - 2 + (int32_t)first_g;
        memset(out_ref, 0x33, sizeof(out_ref));
        memset(out_blood, 0x33, sizeof(out_blood));
        bool rg = ref_halo_bsp_mesh_gather_indices(mesh_indices, first_g, mesh_count,
                                                   visible, visible_count, out_ref, 200);
        bool bg = halo_bsp_mesh_gather_indices(mesh_indices, first_g, mesh_count,
                                               visible, visible_count, out_blood, 200);
        if (rg != bg) {
            fprintf(stderr, "gather disagreement round %u: ref=%d blood=%d\n", round, rg, bg);
            return 1;
        }
        if (rg && memcmp(out_ref, out_blood, sizeof(out_ref)) != 0) {
            fprintf(stderr, "gather mismatch round %u\n", round);
            return 1;
        }
        /* malformed and rejected cases must agree */
        source.lightmap_vertex_count = vertex_count + 1;
        if (halo_bsp_mesh_compile(&source, blood_vertices, 8, out_blood, 300) ||
            ref_halo_bsp_mesh_compile(&source, ref_vertices, 8, out_ref, 300)) {
            fprintf(stderr, "invalid lightmap accepted round %u\n", round);
            return 1;
        }
    }
    puts("bsp mesh differential passed");
    return 0;
}
