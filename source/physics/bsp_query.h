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
enum { BSP_TABLE_COUNT = 9, BSP_HEADER_BYTES = 8 + 4*BSP_TABLE_COUNT };
struct bsp_view {
    struct bsp_table table[BSP_TABLE_COUNT];
    /* Raw CBSP bytes when opened through bsp_open; kept for Blood adapters. */
    const unsigned char *data;
    size_t size;
};

/* CBSP v1 rows: nodes, planes, leaves, references, 2D nodes, surfaces,
 * edges, vertices, materials. Out-of-range table indices return zero. */
size_t bsp_table_stride(unsigned table);
/* The caller supplies bounded tables. Check numeric fields and cross-table
 * indices; cycles are still bounded by the traversal budget. */
bool bsp_tables_valid(const struct bsp_view *view);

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
