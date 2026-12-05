#ifndef CHUPA_CONVEX_EDGE2_H
#define CHUPA_CONVEX_EDGE2_H

#include <stdbool.h>

struct chupa_point2 {
    float x, y;
};

enum chupa_edge_region {
    CHUPA_EDGE_INSIDE,
    CHUPA_EDGE_BEFORE,
    CHUPA_EDGE_AFTER,
    CHUPA_EDGE_PROJECTED
};

/* Classify a point outside an oriented convex edge by its closest feature.
 * Interior and boundary points return INSIDE without writing projected. */
enum chupa_edge_region chupa_convex_edge_region(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 *projected);

enum chupa_line_edge_kind {
    CHUPA_LINE_EDGE_NONE,
    CHUPA_LINE_EDGE_ENTER,
    CHUPA_LINE_EDGE_EXIT,
    CHUPA_LINE_EDGE_REJECT
};

/* Classify one half-plane constraint on a line. Write t only for ENTER/EXIT.
 * reversed flips edge ownership without changing the intersection arithmetic. */
enum chupa_line_edge_kind chupa_convex_line_edge(struct chupa_point2 start,
    struct chupa_point2 end, struct chupa_point2 point, struct chupa_point2 direction,
    bool reversed, float *t);

#endif
