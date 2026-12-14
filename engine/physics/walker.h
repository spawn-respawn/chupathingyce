#ifndef CHUPA_WALKER_H
#define CHUPA_WALKER_H
#include "bsp_query.h"

struct walker {
    struct bsp_point center;
    double vertical_speed;
    bool grounded, jump_held;
};
struct walker_config {
    double radius, half_axis, gravity, jump_speed, min_ground_z, skin;
};
/* Horizontal inputs are requested velocities, not displacements. */
bool walker_step(const struct bsp_view *world, const struct walker_config *config,
                 struct walker *player, double vx, double vy, bool jump, double seconds);
#endif
