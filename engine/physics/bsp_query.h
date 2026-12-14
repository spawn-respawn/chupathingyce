#ifndef CHUPA_BSP_QUERY_H
#define CHUPA_BSP_QUERY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct bsp_point { double x, y, z; };
struct bsp_hit {
    bool hit;
    double fraction;
    struct bsp_point normal;
    uint32_t surface, tested;
    int material;
};
struct bsp_table { const unsigned char *bytes; uint32_t count; };
struct bsp_view { struct bsp_table table[9]; };

/* The immutable backing bytes must outlive the view. Source axes, Z up.
 * False means malformed data or exhaustion of a bounded traversal, not a miss.
 * A zero radius and half_axis test a segment. A positive radius sweeps a sphere;
 * half_axis extends its center up and down to form a vertical capsule.
 * Initial contacts block only inward motion. */
bool bsp_open(struct bsp_view *view, const unsigned char *data, size_t size);
bool bsp_sweep(const struct bsp_view *view, struct bsp_point center, struct bsp_point delta,
               double radius, double half_axis, struct bsp_hit *hit);
bool bsp_raycast(const struct bsp_view *view, struct bsp_point start, struct bsp_point direction,
                 double distance, struct bsp_hit *hit);
#endif
