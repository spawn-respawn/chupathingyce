#ifndef CHUPA_PHYSICS_BLOOD_ABI_H
#define CHUPA_PHYSICS_BLOOD_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct chupa_point2;
struct chupa_box2;

struct chupa_blood_bsp_point { double x, y, z; };
struct chupa_blood_bsp_hit {
    bool hit;
    double fraction;
    struct chupa_blood_bsp_point normal;
    uint32_t surface, tested;
    int32_t material;
};
struct chupa_blood_bsp_result { bool ok; struct chupa_blood_bsp_hit hit; };
struct chupa_blood_ground_result {
    bool ok, hit;
    double height;
    uint32_t surface;
    int32_t material;
};
struct chupa_blood_walker_config {
    double radius, half_axis, gravity, jump_speed, min_ground_z, skin;
};
struct chupa_blood_walker {
    struct chupa_blood_bsp_point center;
    double vertical_speed;
    bool grounded, jump_held;
};
struct chupa_blood_walker_result { bool ok; struct chupa_blood_walker player; };
struct chupa_blood_edge_result { uint32_t kind; float x, y; };
struct chupa_blood_line_edge_result { uint32_t kind; float t; };

bool chupa_blood_physics_bsp_valid(const unsigned char *data, size_t bytes);
struct chupa_blood_bsp_result chupa_blood_physics_bsp_sweep(
    const unsigned char *data, size_t bytes,
    const struct chupa_blood_bsp_point *center, const struct chupa_blood_bsp_point *delta,
    double radius, double axis);
struct chupa_blood_bsp_result chupa_blood_physics_bsp_raycast(
    const unsigned char *data, size_t bytes,
    const struct chupa_blood_bsp_point *start, const struct chupa_blood_bsp_point *direction,
    double distance);
struct chupa_blood_ground_result chupa_blood_physics_ground_query(
    const unsigned char *data, size_t bytes,
    double x, double y, double z,
    bool initial_hit, double initial_height,
    uint32_t initial_surface, int32_t initial_material);
struct chupa_blood_walker_result chupa_blood_physics_walker_step(
    const unsigned char *data, size_t bytes,
    const struct chupa_blood_walker_config *config,
    const struct chupa_blood_walker *player,
    double vx, double vy, bool jump, double seconds);
struct chupa_blood_edge_result chupa_blood_physics_convex_edge_region(
    const struct chupa_point2 *start, const struct chupa_point2 *end,
    const struct chupa_point2 *point);
struct chupa_blood_line_edge_result chupa_blood_physics_convex_line_edge(
    const struct chupa_point2 *start, const struct chupa_point2 *end,
    const struct chupa_point2 *point, const struct chupa_point2 *direction, bool reversed);
struct chupa_point2 chupa_blood_physics_room_move(const struct chupa_box2 *bounds,
    const struct chupa_box2 *solids, size_t solid_count,
    const struct chupa_point2 *start, const struct chupa_point2 *delta, float half_extent);
struct chupa_bsp2d_ref chupa_blood_physics_bsp2d_query(const struct chupa_bsp2d_ref *root,
    size_t node_count, size_t visit_budget, float x, float y,
    uint64_t callback, uint64_t context);

#endif
