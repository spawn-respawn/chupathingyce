#ifdef CHUPA_BLOOD_PHYSICS
#include "convex_edge2.h"
#include "blood_abi.h"
#include <assert.h>

enum chupa_edge_region chupa_convex_edge_region(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 *projected)
{
    assert(projected);
    struct chupa_blood_edge_result result =
        chupa_blood_physics_convex_edge_region(&start, &end, &point);
    if (result.kind == CHUPA_EDGE_PROJECTED) {
        projected->x = result.x;
        projected->y = result.y;
    }
    return (enum chupa_edge_region)result.kind;
}

enum chupa_line_edge_kind chupa_convex_line_edge(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 direction,
    bool reversed, float *t)
{
    assert(t);
    struct chupa_blood_line_edge_result result =
        chupa_blood_physics_convex_line_edge(&start, &end, &point, &direction, reversed);
    if (result.kind == CHUPA_LINE_EDGE_ENTER || result.kind == CHUPA_LINE_EDGE_EXIT)
        *t = result.t;
    return (enum chupa_line_edge_kind)result.kind;
}

#else
#include "convex_edge2.h"

#include <assert.h>

enum chupa_edge_region chupa_convex_edge_region(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 *projected)
{
    float edge_x = end.x - start.x, edge_y = end.y - start.y;
    float point_x = point.x - start.x, point_y = point.y - start.y;
    float dot, length_squared, t;

    assert(projected);
    if (!(point_x * edge_y - point_y * edge_x > 0.0f)) return CHUPA_EDGE_INSIDE;
    dot = point_x * edge_x + point_y * edge_y;
    if (dot < 0.0f) return CHUPA_EDGE_BEFORE;
    length_squared = edge_x * edge_x + edge_y * edge_y;
    if (dot > length_squared) return CHUPA_EDGE_AFTER;
    /* A nonzero but extremely short edge can square to zero. */
    t = length_squared > 0.0f ? dot / length_squared : 0.0f;
    *projected = (struct chupa_point2){t * edge_x + start.x, t * edge_y + start.y};
    return CHUPA_EDGE_PROJECTED;
}

enum chupa_line_edge_kind chupa_convex_line_edge(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 direction,
    bool reversed, float *t)
{
    float edge_x = end.x - start.x, edge_y = end.y - start.y;
    float point_x = point.x - start.x, point_y = point.y - start.y;
    /* Retain the legacy single-precision rounding before the division. */
    volatile float edge_cross = direction.x * edge_y - direction.y * edge_x;
    float point_cross = edge_x * point_y - edge_y * point_x;

    assert(t);
    if (edge_cross == 0.0f)
        return ((point_cross < 0.0f) != reversed) ? CHUPA_LINE_EDGE_REJECT : CHUPA_LINE_EDGE_NONE;
    *t = point_cross / edge_cross;
    return ((edge_cross < 0.0f) != reversed) ? CHUPA_LINE_EDGE_ENTER : CHUPA_LINE_EDGE_EXIT;
}
#endif
