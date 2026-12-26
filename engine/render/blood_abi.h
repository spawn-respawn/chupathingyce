/* Blood-owned texture ABI. The public engine headers in render/ remain the
 * C-facing contracts; these declarations are used only by the optional C
 * bridge units when CHUPA_BLOOD_RENDER is selected. Inputs and outputs are
 * borrowed for the synchronous call and are never retained. */
#ifndef CHUPA_RENDER_BLOOD_ABI_H
#define CHUPA_RENDER_BLOOD_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool chupa_blood_render_bc_decode(uint32_t format, uint32_t width, uint32_t height,
    uint32_t depth, const void *source, size_t source_bytes,
    void *destination, size_t destination_bytes);

bool chupa_blood_render_texel_decode(uint32_t format, uint32_t width, uint32_t height,
    uint32_t depth, uint32_t order, uint64_t pitch_bytes,
    const void *source, size_t source_bytes, const void *palette, size_t palette_bytes,
    void *destination, size_t destination_bytes);

struct chupa_blood_lens_result { bool ok; float xx, xz, yy, yz; };
struct chupa_blood_lens_result chupa_blood_render_perspective_from_crop(
    float width, float height, float half_fov_tangent, const void *crop);
bool chupa_blood_render_perspective_matrix(const void *lens, const void *near_plane,
    float far_depth, float *out, size_t out_len);
bool chupa_blood_render_frustum_build(const void *lens, float near_depth, float far_depth,
    const void *pose, unsigned char *out, size_t out_bytes);
uint32_t chupa_blood_render_view_project(float xx, float xz, float yy, float yz,
    float vx, float vy, float vw, float vh, float px, float py, float pz,
    void *out, size_t out_len);
bool chupa_blood_render_view_box_overlaps_sphere(float min_x, float min_y, float min_z,
    float max_x, float max_y, float max_z, float cx, float cy, float cz, float radius);
uint32_t chupa_blood_render_view_classify_sphere(const void *planes, size_t planes_len,
    uint32_t reject_only, float cx, float cy, float cz, float radius);
#endif
