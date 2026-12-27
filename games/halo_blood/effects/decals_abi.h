#ifndef CHUPA_HALO_DECALS_ABI_H
#define CHUPA_HALO_DECALS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

#define CHUPA_HALO_DECAL_MAX_LAYERS 5
#define CHUPA_HALO_DECAL_MAX_CLUSTERS 512
#define CHUPA_HALO_DECAL_GLOBALS_INDEX_COUNT 2560
#define CHUPA_HALO_DECAL_MAX_VERTICES 1024
#define CHUPA_HALO_DECAL_MAX_SURFACE_QUEUE 1024
#define CHUPA_HALO_DECAL_MAX_RING_EDGES 8

#define CHUPA_HALO_DECAL_UPDATE_FLAG_EXPIRED 1u
#define CHUPA_HALO_DECAL_UPDATE_FLAG_UNLOCKED 2u
#define CHUPA_HALO_DECAL_UPDATE_FLAG_DELETE_VERTICES 4u

#define CHUPA_HALO_DECAL_UNLOCK_FLAG_LOCKED_CLEARED 1u
#define CHUPA_HALO_DECAL_UNLOCK_FLAG_PERMANENT_CLEARED 2u

#define CHUPA_HALO_DECAL_DELETE_PLAN_HAS_NEXT 1u
#define CHUPA_HALO_DECAL_DELETE_PLAN_HAS_PREVIOUS 2u
#define CHUPA_HALO_DECAL_DELETE_PLAN_DISCONNECTED_HEAD 4u
#define CHUPA_HALO_DECAL_DELETE_PLAN_CLUSTER_HEAD 8u
#define CHUPA_HALO_DECAL_DELETE_PLAN_REPORT_LOCKED 16u
#define CHUPA_HALO_DECAL_DELETE_PLAN_REPORT_PERMANENT 32u

#define CHUPA_HALO_DECAL_FLAG_LOCKED 1u
#define CHUPA_HALO_DECAL_FLAG_PERMANENT 2u

struct chupa_halo_decal_rgb_color {
    float red;
    float green;
    float blue;
};

struct chupa_halo_decal_datum {
    int16_t identifier;
    uint16_t flags;
    int16_t cluster_index;
    int16_t layer;
    struct chupa_halo_camera_point3 position;
    int32_t creation_time;
    uint8_t sequence_index;
    uint8_t unused_was_frames_remaining;
    uint8_t sprite_index;
    uint8_t bitmap_index;
    float lifetime;
    float decay_time;
    uint32_t color;
    uint8_t intensity;
    uint8_t unused;
    int16_t quad_count;
    int32_t definition_index;
    int32_t previous_decal_index;
    int32_t next_decal_index;
};

struct chupa_halo_decal_globals {
    int32_t first_decal_indices[CHUPA_HALO_DECAL_GLOBALS_INDEX_COUNT];
    int32_t first_disconnected_decal_index;
    int32_t locked_count;
    int32_t permanent_count;
};

struct chupa_halo_decal_point2d {
    float x;
    float y;
};

struct chupa_halo_decal_vector2d {
    float i;
    float j;
};

struct chupa_halo_decal_plane2d {
    float x;
    float y;
    float distance;
};

struct chupa_halo_decal_plane3d {
    struct chupa_halo_camera_vector3 normal;
    float distance;
};

struct chupa_halo_decal_bounds2d {
    float x0;
    float x1;
    float y0;
    float y1;
};

struct chupa_halo_decal_vertex {
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_decal_point2d texcoord;
    uint8_t clipped;
    uint8_t pad015[3];
};

struct chupa_halo_decal_geometry {
    struct chupa_halo_decal_vertex decal_vertices[CHUPA_HALO_DECAL_MAX_VERTICES];
    int16_t decal_vertex_count;
    int16_t decal_surface_vertex_counts[CHUPA_HALO_DECAL_MAX_SURFACE_QUEUE];
    int16_t decal_surface_count;
    int32_t decal_surface_indices[CHUPA_HALO_DECAL_MAX_SURFACE_QUEUE];
};

struct chupa_halo_decal_render_vertex {
    struct chupa_halo_camera_point3 position;
    int16_t texcoord[2];
};

struct chupa_halo_decal_quad {
    struct chupa_halo_decal_render_vertex vertices[4];
};

struct chupa_halo_decal_projection {
    struct chupa_halo_camera_matrix4x3 basis;
    struct chupa_halo_decal_bounds2d extent;
    struct chupa_halo_decal_plane3d plane;
    int16_t projection;
    uint8_t sign;
    uint8_t pad057;
    struct chupa_halo_decal_point2d decal_points2d[4];
    struct chupa_halo_decal_vector2d texture_u_axis;
    struct chupa_halo_decal_vector2d texture_v_axis;
    float texture_scale;
};

struct chupa_halo_decal_wrap_parameters {
    float minimum_wrap_angle_degrees;
    float minimum_skip_angle_degrees;
    float radius_exclusion_multiplier;
    uint8_t wrap;
    uint8_t pad[3];
};

struct chupa_halo_decal_ring_edge {
    struct chupa_halo_camera_point3 start;
    struct chupa_halo_camera_point3 end;
    int32_t adjacent_surface_index;
};

struct chupa_halo_decal_clip_input {
    struct chupa_halo_decal_projection projection;
    struct chupa_halo_decal_plane3d surface_plane;
    uint32_t surface_flags;
    float radius;
    float zoffset;
    int32_t surface_index;
    uint8_t surface_valid;
    uint8_t update_surface_queue;
    uint8_t ring_closed;
    uint8_t pad0;
    int16_t decal_type;
    int16_t pad1;
    int32_t surface_queue_write_index;
    int32_t deviant_surface_count;
    int32_t ring_edge_count;
    struct chupa_halo_decal_ring_edge ring_edges[CHUPA_HALO_DECAL_MAX_RING_EDGES];
};

struct chupa_halo_decal_basis_result {
    struct chupa_halo_camera_matrix4x3 basis;
    float radius;
    int16_t sequence_index;
    uint8_t sequence_clamped;
    uint8_t pad0;
};

struct chupa_halo_decal_metadata_input {
    int32_t definition_index;
    uint32_t flags;
    int32_t sequence_index;
    int32_t bitmap_index;
    int32_t creation_time;
    int32_t quad_count;
    struct chupa_halo_camera_point3 position;
    float lifetime_lower;
    float lifetime_upper;
    float decay_lower;
    float decay_upper;
    float intensity_lower;
    float intensity_upper;
    struct chupa_halo_decal_rgb_color color_lower;
    struct chupa_halo_decal_rgb_color color_upper;
};

struct chupa_halo_decal_delete_plan {
    int32_t previous_decal_index;
    int32_t next_decal_index;
    int16_t cluster_index;
    int16_t layer;
    uint32_t flags;
};

struct chupa_halo_decal_reinsert_plan {
    int32_t first_decal_index;
    int32_t neighbor_previous_index;
    int32_t previous_decal_index;
    int32_t next_decal_index;
    int16_t cluster_index;
    int16_t layer;
};

struct chupa_halo_decal_wrap_result {
    struct chupa_halo_decal_projection projection;
    struct chupa_halo_camera_matrix4x3 basis;
    uint8_t normalized;
    uint8_t pad[3];
};

void chupa_blood_halo_decals_geometry_reset(
    struct chupa_halo_decal_geometry *geometry, size_t geometry_len);

void chupa_blood_halo_decals_globals_reset(
    struct chupa_halo_decal_globals *globals, size_t globals_len);

int32_t chupa_blood_halo_decal_get_first_decal_index(
    const struct chupa_halo_decal_globals *globals, size_t globals_len,
    int16_t cluster_index, int16_t layer);

void chupa_blood_halo_decal_set_first_decal_index(
    struct chupa_halo_decal_globals *globals, size_t globals_len,
    int16_t cluster_index, int16_t layer, int32_t decal_index);

uint32_t chupa_blood_halo_decal_real_a_rgb_color_to_pixel32(
    float alpha,
    const struct chupa_halo_decal_rgb_color *color, size_t color_len);

void chupa_blood_halo_decal_rgb_colors_interpolate(
    uint32_t flags,
    const struct chupa_halo_decal_rgb_color *lower, size_t lower_len,
    const struct chupa_halo_decal_rgb_color *upper, size_t upper_len,
    float u,
    struct chupa_halo_decal_rgb_color *out, size_t out_len);

uint32_t chupa_blood_halo_decal_update_datum(
    struct chupa_halo_decal_datum *datum, size_t datum_len,
    int32_t game_time);

uint32_t chupa_blood_halo_decal_unlock_datum(
    struct chupa_halo_decal_datum *datum, size_t datum_len,
    bool permanent);

uint32_t chupa_blood_halo_decal_clear_permanent(
    struct chupa_halo_decal_datum *datum, size_t datum_len);

uint32_t chupa_blood_halo_decal_clear_locked(
    struct chupa_halo_decal_datum *datum, size_t datum_len);

void chupa_blood_halo_decal_delete_plan(
    const struct chupa_halo_decal_datum *datum, size_t datum_len,
    struct chupa_halo_decal_delete_plan *out, size_t out_len);

void chupa_blood_halo_decal_reinsert_plan(
    int32_t first_decal_index, int16_t cluster_index, int16_t layer,
    int32_t decal_index,
    struct chupa_halo_decal_reinsert_plan *out, size_t out_len);

uint16_t chupa_blood_halo_decal_insert_roll(
    bool permanent, uint32_t *seed, size_t seed_len);

bool chupa_blood_halo_decal_insert_unlock_roll(
    uint32_t *seed, size_t seed_len, bool cluster_disconnected);

void chupa_blood_halo_decal_basis_from_collision(
    uint16_t definition_flags,
    const struct chupa_halo_camera_point3 *collision_point,
    size_t collision_point_len,
    const struct chupa_halo_camera_vector3 *plane_normal,
    size_t plane_normal_len,
    const struct chupa_halo_camera_vector3 *velocity,
    size_t velocity_len,
    float radius_lower, float radius_upper, float radius_modifier,
    int16_t sequence_count, int16_t forced_sequence_index,
    uint32_t *seed, size_t seed_len,
    struct chupa_halo_decal_basis_result *out, size_t out_len);

void chupa_blood_halo_decal_bounds_for_definition(
    uint16_t definition_flags, float runtime_maximum_sprite_extent,
    int16_t bitmap_group_type, int32_t bitmap_width, int32_t bitmap_height,
    const struct chupa_halo_decal_bounds2d *sprite_bounds,
    size_t sprite_bounds_len,
    const struct chupa_halo_decal_point2d *registration_point,
    size_t registration_point_len,
    float radius,
    struct chupa_halo_decal_bounds2d *out_sprite_bounds,
    size_t out_sprite_bounds_len,
    struct chupa_halo_decal_bounds2d *out_extent, size_t out_extent_len);

void chupa_blood_halo_decal_projection_create(
    const struct chupa_halo_camera_matrix4x3 *basis, size_t basis_len,
    const struct chupa_halo_decal_bounds2d *extent, size_t extent_len,
    struct chupa_halo_decal_projection *out, size_t out_len);

void chupa_blood_halo_decal_clip_to_surface(
    struct chupa_halo_decal_geometry *geometry, size_t geometry_len,
    struct chupa_halo_decal_clip_input *input, size_t input_len,
    int32_t *surface_queue, size_t surface_queue_len,
    int32_t *deviant_surface_list, size_t deviant_surface_list_len);

void chupa_blood_halo_decal_wrap_parameters(
    int16_t decal_type,
    struct chupa_halo_decal_wrap_parameters *out, size_t out_len);

int32_t chupa_blood_halo_decal_geometry_quad_count(
    const struct chupa_halo_decal_geometry *geometry, size_t geometry_len);

int32_t chupa_blood_halo_decal_build_quads(
    const struct chupa_halo_decal_geometry *geometry, size_t geometry_len,
    const struct chupa_halo_decal_bounds2d *sprite_bounds,
    size_t sprite_bounds_len,
    const struct chupa_halo_camera_point3 *offset, size_t offset_len,
    struct chupa_halo_decal_quad *quads, size_t quads_len);

void chupa_blood_halo_decal_datum_metadata(
    struct chupa_halo_decal_datum *datum, size_t datum_len,
    const struct chupa_halo_decal_metadata_input *meta, size_t meta_len,
    uint32_t *seed, size_t seed_len);

int32_t chupa_blood_halo_decal_wrap_bunch_select(
    int32_t *deviant_surface_list, size_t deviant_surface_list_len,
    const struct chupa_halo_decal_plane3d *planes, size_t planes_len,
    int32_t count, float minimum_wrap_angle_degrees,
    int32_t *bunch, size_t bunch_len);

void chupa_blood_halo_decal_wrap_projection(
    const struct chupa_halo_camera_matrix4x3 *basis, size_t basis_len,
    const struct chupa_halo_decal_bounds2d *extent, size_t extent_len,
    const struct chupa_halo_decal_plane3d *closest_plane,
    size_t closest_plane_len,
    const struct chupa_halo_camera_point3 *vertex1, size_t vertex1_len,
    const struct chupa_halo_camera_point3 *vertex2, size_t vertex2_len,
    const struct chupa_halo_decal_projection *projection,
    size_t projection_len,
    struct chupa_halo_decal_wrap_result *out, size_t out_len);

int32_t chupa_blood_halo_decals_valid(
    const struct chupa_halo_decal_datum *rows, size_t rows_len,
    int32_t pool_live, bool staged,
    const struct chupa_halo_decal_globals *live_globals,
    size_t live_globals_len,
    const uint8_t *tag_valid, size_t tag_valid_len,
    const uint8_t *storage_valid, size_t storage_valid_len,
    struct chupa_halo_decal_globals *out_staged,
    size_t out_staged_len);

void chupa_blood_halo_decals_publish(
    struct chupa_halo_decal_globals *globals, size_t globals_len,
    const struct chupa_halo_decal_globals *staged, size_t staged_len);

void chupa_blood_halo_decal_new_from_media_collision(void);

#endif
