#include "walker.h"
#include <math.h>
#ifdef CHUPA_BLOOD_PHYSICS
#include "blood_abi.h"
#include <assert.h>
#include <stddef.h>

/* The Blood ABI mirrors these C records; validate before crossing once. */
static_assert(sizeof(struct bsp_point) == sizeof(struct chupa_blood_bsp_point), "point ABI");
static_assert(sizeof(struct bsp_hit) == sizeof(struct chupa_blood_bsp_hit), "hit ABI");
static_assert(offsetof(struct bsp_hit, normal) == offsetof(struct chupa_blood_bsp_hit, normal), "hit normal ABI");
static_assert(sizeof(struct walker_config) == sizeof(struct chupa_blood_walker_config), "config ABI");
static_assert(sizeof(struct walker) == sizeof(struct chupa_blood_walker), "walker ABI");

bool walker_step(const struct bsp_view *world, const struct walker_config *c,
                 struct walker *player, double vx, double vy, bool jump, double dt)
{
    if (!world || !c || !player || !world->data || !world->size) return false;
    struct chupa_blood_walker_config config = {
        c->radius, c->half_axis, c->gravity, c->jump_speed, c->min_ground_z, c->skin,
    };
    struct chupa_blood_walker state = {
        {player->center.x, player->center.y, player->center.z},
        player->vertical_speed, player->grounded, player->jump_held,
    };
    struct chupa_blood_walker_result result = chupa_blood_physics_walker_step(
        world->data, world->size, &config, &state, vx, vy, jump, dt);
    if (!result.ok) return false;
    player->center.x = result.player.center.x;
    player->center.y = result.player.center.y;
    player->center.z = result.player.center.z;
    player->vertical_speed = result.player.vertical_speed;
    player->grounded = result.player.grounded;
    player->jump_held = result.player.jump_held;
    return true;
}

#else
static double dot(struct bsp_point a, struct bsp_point b)
{
    return a.x*b.x+a.y*b.y+a.z*b.z;
}

static void advance(struct bsp_point *a, struct bsp_point b, double fraction)
{
    a->x += b.x*fraction;
    a->y += b.y*fraction;
    a->z += b.z*fraction;
}

bool walker_step(const struct bsp_view *world, const struct walker_config *c,
                 struct walker *player, double vx, double vy, bool jump, double dt)
{
    if (!world || !c || !player || !(dt > 0 && dt <= .1) || !(c->radius > c->skin && c->skin > 0) ||
        !(c->min_ground_z > 0 && c->min_ground_z <= 1) || !(c->gravity > 0 && c->jump_speed > 0))
        return false;
    struct walker next = *player;
    if (jump && !next.jump_held && next.grounded) next.vertical_speed = c->jump_speed;
    next.jump_held = jump;
    next.grounded = false;
    next.vertical_speed -= c->gravity*dt;
    struct bsp_point delta = {vx*dt,vy*dt,next.vertical_speed*dt};
    for (unsigned i=0; i<5; i++) {
        double distance = sqrt(dot(delta,delta));
        if (distance < 1e-10) break;
        struct bsp_hit hit;
        if (!bsp_sweep(world,next.center,delta,c->radius,c->half_axis,&hit)) return false;
        if (!hit.hit) {
            advance(&next.center,delta,1);
            break;
        }
        double travel = fmax(0,hit.fraction-c->skin/distance);
        advance(&next.center,delta,travel);
        advance(&delta,delta,-travel);
        struct bsp_point n = hit.normal;
        if (n.z >= c->min_ground_z && next.vertical_speed <= 0) {
            next.grounded = true;
            next.vertical_speed = 0;
            delta.z = -(delta.x*n.x+delta.y*n.y)/n.z;
        } else {
            if (n.z < 0 && next.vertical_speed > 0) next.vertical_speed = 0;
            advance(&delta,n,-dot(delta,n));
            if (n.z > 0 && n.z < c->min_ground_z && next.vertical_speed <= 0)
                delta.z = fmin(0,delta.z);
        }
    }
    if (next.vertical_speed <= 0) {
        double snap = c->skin*3 + (player->grounded ? hypot(vx,vy)*dt : 0);
        struct bsp_point down = {0,0,-snap};
        struct bsp_hit floor;
        if (!bsp_sweep(world,next.center,down,c->radius,c->half_axis,&floor)) return false;
        next.grounded = floor.hit && floor.normal.z >= c->min_ground_z;
        if (next.grounded) {
            next.center.z -= fmax(0,snap*floor.fraction-c->skin);
            next.vertical_speed = 0;
        }
    }
    *player = next;
    return true;
}
#endif
