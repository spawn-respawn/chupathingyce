#ifndef ROOM_ENCOUNTER_H
#define ROOM_ENCOUNTER_H
#include "../../physics/bsp_query.h"
#include "../../render/renderer3.h"

struct encounter {
    bool active, equipped;
    unsigned spawn, rounds, delay, interval;
    struct bsp_point pickup, target;
    double radius, height, health, shield, speed, range, damage;
    struct chupa_draw_pose *poses;
    size_t count, first[3], length[3];
};

bool encounter_load(struct encounter *out, const unsigned char *bytes, size_t size,
                    const struct chupa_scene3 *scene);
bool encounter_step(struct encounter *e, const struct bsp_view *bsp, struct bsp_point eye,
                    double yaw, double pitch, bool interact, bool fire);
bool encounter_blocks(const struct encounter *e, struct bsp_point center, double radius, double half_height);
void encounter_pose(struct encounter *e, struct chupa_camera3 camera);
#endif
