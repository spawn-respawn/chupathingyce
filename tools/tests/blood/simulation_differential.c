#include "../../../source/physics/bsp_query.h"
#include "../../../source/physics/walker.h"
#include "../../../source/simulation/blood_abi.h"
#include "../../../source/main/preview/encounter.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool ref_bsp_open(struct bsp_view *, const unsigned char *, size_t);
bool ref_bsp_sweep(const struct bsp_view *, struct bsp_point, struct bsp_point,
                   double, double, struct bsp_hit *);
bool ref_walker_step(const struct bsp_view *, const struct walker_config *,
                     struct walker *, double, double, bool, double);
bool ref_encounter_step(struct encounter *, const struct bsp_view *, struct bsp_point,
                        double, double, bool, bool);
bool ref_encounter_blocks(const struct encounter *, struct bsp_point, double, double);
void ref_encounter_pose(struct encounter *, struct chupa_camera3);

enum { FIXTURE_BYTES = 458, ROUTE_POINTS = 6, TICKS = 400 };
static const double route[ROUTE_POINTS][2] = {
    {0.10, -0.10}, {0.20, -0.10}, {0.20, -0.20},
    {0.30, -0.20}, {0.30, -0.12}, {0.30, 0.0},
};
static const struct walker_config walker_cfg = {.12, .18, 3.22, 1.55, .70, .0003};

static uint64_t rng = 0xd1b54a32d192ed03ull;
static uint64_t next(void)
{
    rng = rng * 6364136223846793005ull + 1442695040888963407ull;
    return rng;
}
static bool close_value(double a, double b)
{
    return fabs(a - b) <= 1e-9 * (1.0 + fmax(fabs(a), fabs(b)));
}

struct test_input {
    int x, y, turn, tilt, rise;
    bool jump, interact, fire, guide, walk;
};

struct ref_world {
    struct walker player;
    double facing, pitch;
    bool trigger_held;
    struct encounter encounter;
    size_t waypoint;
};

static void ref_guide(struct ref_world *world, struct test_input *input)
{
    struct encounter *e = &world->encounter;
    struct bsp_point p = world->player.center;
    input->x = input->y = input->turn = input->tilt = 0;
    world->pitch = 0;
    if (e->equipped) {
        world->facing = atan2(e->target.y-p.y, e->target.x-p.x);
        return;
    }
    while (world->waypoint < ROUTE_POINTS) {
        double x = route[world->waypoint][0]-p.x;
        double y = route[world->waypoint][1]-p.y;
        world->facing = atan2(y, x);
        bool last = world->waypoint + 1 == ROUTE_POINTS;
        if (last) world->pitch = -.83;
        if (hypot(x, y) > (last ? .4 : .03)) { input->y = -1; return; }
        if (last) return;
        world->waypoint++;
    }
}

struct ref_effects { bool picked_up, shot, empty, hit; };

static bool ref_tick(struct ref_world *world, const struct bsp_view *bsp,
                     struct test_input input, struct ref_effects *fx)
{
    memset(fx, 0, sizeof(*fx));
    if (world->encounter.active && input.guide) ref_guide(world, &input);
    world->facing -= input.turn * .035;
    world->pitch = fmax(-1.5, fmin(1.5, world->pitch + input.tilt * .03));
    double x = cos(world->facing), y = sin(world->facing);
    double speed = input.x && input.y ? 1.06 : 1.5;
    if (input.walk) speed *= .5;
    struct walker next = world->player;
    if (!ref_walker_step(bsp, &walker_cfg, &next,
        speed*(-input.y*x+input.x*y), speed*(-input.y*y-input.x*x), input.jump, 1.0/60))
        return false;
    if (ref_encounter_blocks(&world->encounter, next.center,
        walker_cfg.radius, walker_cfg.half_axis+walker_cfg.radius)) {
        if (!ref_walker_step(bsp, &walker_cfg, &world->player, 0, 0, input.jump, 1.0/60))
            return false;
    } else {
        world->player = next;
    }
    struct bsp_point eye = world->player.center;
    eye.z += .23;
    struct encounter *e = &world->encounter;
    unsigned rounds = e->rounds;
    bool equipped = e->equipped;
    double vitality = e->shield + e->health;
    if (!ref_encounter_step(e, bsp, eye, world->facing, world->pitch, input.interact, input.fire))
        return false;
    fx->picked_up = e->equipped && !equipped;
    fx->shot = e->rounds < rounds;
    fx->empty = equipped && !rounds && input.fire && !world->trigger_held;
    world->trigger_held = input.fire;
    fx->hit = e->health + e->shield < vitality;
    return true;
}

static void init_ref_encounter(struct encounter *e)
{
    *e = (struct encounter){
        .active = true, .equipped = false, .spawn = 0,
        .rounds = 60, .delay = 0, .interval = 4,
        .pickup = {.30, 0.0, .50}, .target = {1.50, 0.0, .50},
        .radius = .2, .height = .7, .health = 75, .shield = 75,
        .speed = 10.8, .range = 10, .damage = 10,
    };
}

static void to_blood_encounter(const struct encounter *src, struct chupa_blood_sim_encounter *dst)
{
    *dst = (struct chupa_blood_sim_encounter){
        .active = src->active, .equipped = src->equipped, .spawn = src->spawn,
        .rounds = src->rounds, .delay = src->delay, .interval = src->interval,
        .pickup = {src->pickup.x, src->pickup.y, src->pickup.z},
        .target = {src->target.x, src->target.y, src->target.z},
        .radius = src->radius, .height = src->height, .health = src->health,
        .shield = src->shield, .speed = src->speed, .range = src->range,
        .damage = src->damage,
    };
}

static bool compare_state(const struct ref_world *ref,
    const struct chupa_blood_sim_state *blood, const char *phase, int tick)
{
    const struct chupa_blood_sim_walker *w = &blood->player.walker;
    if (!close_value(ref->player.center.x, w->center.x) ||
        !close_value(ref->player.center.y, w->center.y) ||
        !close_value(ref->player.center.z, w->center.z) ||
        !close_value(ref->player.vertical_speed, w->vertical_speed) ||
        ref->player.grounded != w->grounded || ref->player.jump_held != w->jump_held ||
        !close_value(ref->facing, blood->player.facing) ||
        !close_value(ref->pitch, blood->player.pitch) ||
        ref->trigger_held != blood->player.trigger_held ||
        ref->waypoint != blood->waypoint) {
        fprintf(stderr, "%s tick %d player mismatch\n", phase, tick);
        return false;
    }
    const struct chupa_blood_sim_encounter *e = &blood->encounter;
    if (ref->encounter.active != e->active || ref->encounter.equipped != e->equipped ||
        ref->encounter.spawn != e->spawn || ref->encounter.rounds != e->rounds ||
        ref->encounter.delay != e->delay || ref->encounter.interval != e->interval ||
        !close_value(ref->encounter.pickup.x, e->pickup.x) ||
        !close_value(ref->encounter.pickup.y, e->pickup.y) ||
        !close_value(ref->encounter.pickup.z, e->pickup.z) ||
        !close_value(ref->encounter.target.x, e->target.x) ||
        !close_value(ref->encounter.target.y, e->target.y) ||
        !close_value(ref->encounter.target.z, e->target.z) ||
        !close_value(ref->encounter.radius, e->radius) ||
        !close_value(ref->encounter.height, e->height) ||
        !close_value(ref->encounter.health, e->health) ||
        !close_value(ref->encounter.shield, e->shield) ||
        !close_value(ref->encounter.speed, e->speed) ||
        !close_value(ref->encounter.range, e->range) ||
        !close_value(ref->encounter.damage, e->damage)) {
        fprintf(stderr, "%s tick %d encounter mismatch rounds=%u/%u health=%g/%g\n",
                phase, tick, ref->encounter.rounds, e->rounds,
                ref->encounter.health, e->health);
        return false;
    }
    return true;
}

static struct chupa_blood_sim_config make_config(const struct encounter *encounter)
{
    struct chupa_blood_sim_config config = {
        .walker = {walker_cfg.radius, walker_cfg.half_axis, walker_cfg.gravity,
                   walker_cfg.jump_speed, walker_cfg.min_ground_z, walker_cfg.skin},
        .guide_count = ROUTE_POINTS,
    };
    for (int i = 0; i < ROUTE_POINTS; i++)
        config.guide_route[i] = (struct chupa_blood_sim_point){
            route[i][0], route[i][1], 0.0,
        };
    config.guide_route[ROUTE_POINTS - 1] = (struct chupa_blood_sim_point){
        encounter->pickup.x, encounter->pickup.y, 0.0,
    };
    return config;
}

static int run_ticks(const struct bsp_view *bsp, bool guided)
{
    struct ref_world reference = {
        .player = {.center = {0.0, 0.0, .3003}},
        .facing = 0.0, .pitch = 0.0,
    };
    init_ref_encounter(&reference.encounter);
    struct chupa_blood_sim_state blood = {
        .player = {
            .walker = {.center = {0, 0, .3003}},
            .facing = 0.0, .pitch = 0.0, .trigger_held = false,
        },
        .waypoint = 0,
    };
    to_blood_encounter(&reference.encounter, &blood.encounter);
    struct chupa_blood_sim_config config = make_config(&reference.encounter);
    for (int tick = 0; tick < TICKS; tick++) {
        struct test_input input = {
            .x = guided ? 0 : (int)(next() % 3) - 1,
            .y = guided ? 0 : (int)(next() % 3) - 1,
            .turn = guided ? 0 : (int)(next() % 3) - 1,
            .tilt = guided ? 0 : (int)(next() % 3) - 1,
            .jump = !guided && (next() % 37) == 0,
            .interact = guided ? (reference.waypoint == ROUTE_POINTS ||
                                  (reference.waypoint + 1 == ROUTE_POINTS)) : (next() % 5) == 0,
            .fire = guided ? reference.encounter.equipped : (next() % 3) == 0,
            .walk = !guided && (next() % 7) == 0,
            .guide = guided,
        };
        struct ref_effects expected;
        bool ok = ref_tick(&reference, bsp, input, &expected);
        struct chupa_blood_sim_input frame = {
            .x = input.x, .y = input.y, .turn = input.turn, .tilt = input.tilt,
            .rise = input.rise, .jump = input.jump, .interact = input.interact,
            .fire = input.fire, .guide = input.guide, .walk = input.walk,
        };
        struct chupa_blood_sim_tick_result result = chupa_blood_sim_tick(
            bsp->data, bsp->size, &config, &blood, &frame);
        if (ok != result.ok) {
            fprintf(stderr, "%s tick %d ok mismatch %d/%d\n",
                    guided ? "guide" : "random", tick, ok, result.ok);
            return 0;
        }
        blood = result.state;
        if (!compare_state(&reference, &blood, guided ? "guide" : "random", tick))
            return 0;
        if (expected.picked_up != result.effects.picked_up ||
            expected.shot != result.effects.shot ||
            expected.empty != result.effects.empty ||
            expected.hit != result.effects.hit) {
            fprintf(stderr, "%s tick %d effect mismatch\n",
                    guided ? "guide" : "random", tick);
            return 0;
        }
        if (!ok) break;
    }
    return 1;
}

static int test_spawn(void)
{
    unsigned char spawns[28 * 3];
    memset(spawns, 0, sizeof(spawns));
    for (int i = 0; i < 3; i++) {
        float v[4] = {(float)i, (float)(i + 1), (float)(i + 2), 0.5f * (float)i};
        memcpy(spawns + i * 28, v, sizeof(v));
    }
    const struct chupa_blood_sim_walker_config config = {
        walker_cfg.radius, walker_cfg.half_axis, walker_cfg.gravity,
        walker_cfg.jump_speed, walker_cfg.min_ground_z, walker_cfg.skin,
    };
    for (uint32_t spawn_index = 0; spawn_index < 3; spawn_index++) {
        struct chupa_blood_sim_spawn_result result =
            chupa_blood_sim_spawn(spawns, sizeof(spawns), spawn_index, &config);
        if (!result.ok || !close_value(result.center.x, (double)spawn_index) ||
            !close_value(result.center.y, (double)(spawn_index + 1)) ||
            !close_value(result.center.z, spawn_index + 2 + .3003) ||
            !close_value(result.facing, .5 * (double)spawn_index)) {
            fprintf(stderr, "spawn %u mismatch\n", spawn_index);
            return 0;
        }
    }
    if (chupa_blood_sim_spawn(spawns, sizeof(spawns), 3, &config).ok ||
        chupa_blood_sim_spawn(spawns, sizeof(spawns) - 1, 0, &config).ok) {
        fprintf(stderr, "malformed spawn accepted\n");
        return 0;
    }
    unsigned char infinite[28];
    memset(infinite, 0, sizeof(infinite));
    float nan_value = NAN;
    memcpy(infinite + 12, &nan_value, sizeof(nan_value));
    if (chupa_blood_sim_spawn(infinite, sizeof(infinite), 0, &config).ok) {
        fprintf(stderr, "nonfinite facing accepted\n");
        return 0;
    }
    return 1;
}

static int test_pose(void)
{
    struct encounter encounter = {0};
    init_ref_encounter(&encounter);
    struct chupa_draw_pose poses[3] = {0};
    encounter.poses = poses;
    for (int group = 0; group < 3; group++) {
        encounter.first[group] = (size_t)group;
        encounter.length[group] = 1;
    }
    struct chupa_camera3 cameras[] = {
        {{0.0f, 0.0f, 0.5f}, 0.0f, 0.0f, 1.0f, .03f, 100.0f},
        {{1.0f, -2.0f, .7f}, .7f, -.3f, 1.0f, .03f, 100.0f},
    };
    for (unsigned c = 0; c < sizeof(cameras) / sizeof(cameras[0]); c++) {
        for (int equipped = 0; equipped < 2; equipped++) {
            for (int health = 0; health < 2; health++) {
                encounter.equipped = equipped != 0;
                encounter.health = health ? 10.0 : 0.0;
                encounter.delay = 2;
                encounter.interval = 4;
                ref_encounter_pose(&encounter, cameras[c]);
                struct chupa_blood_sim_pose_snapshot snapshot = chupa_blood_sim_pose(
                    true, encounter.equipped, encounter.health, encounter.delay,
                    encounter.interval, cameras[c].yaw, cameras[c].pitch,
                    cameras[c].eye.x, cameras[c].eye.y, cameras[c].eye.z);
                if (!snapshot.active) return 0;
                for (int pose = 0; pose < 3; pose++)
                    if (poses[pose].hidden != snapshot.hidden[pose]) {
                        fprintf(stderr, "pose hidden mismatch c=%u e=%d h=%d i=%d\n",
                                c, equipped, health, pose);
                        return 0;
                    }
                for (int element = 0; element < 16; element++)
                    if (poses[2].world.m[element] - snapshot.held_world[element] > 1e-6f ||
                        snapshot.held_world[element] - poses[2].world.m[element] > 1e-6f) {
                        fprintf(stderr, "pose matrix mismatch c=%u e=%d h=%d i=%d: %g/%g\n",
                                c, equipped, health, element, poses[2].world.m[element],
                                snapshot.held_world[element]);
                        return 0;
                    }
            }
        }
    }
    struct chupa_blood_sim_pose_snapshot inactive =
        chupa_blood_sim_pose(false, false, 0, 0, 1, 0, 0, 0, 0, 0);
    if (inactive.active) { fprintf(stderr, "inactive pose accepted\n"); return 0; }
    return 1;
}

static int test_encounter_errors(void)
{
    const struct chupa_blood_sim_encounter encounter = {
        .active = true, .equipped = true, .rounds = 1, .interval = 1,
        .pickup = {0, 0, 0}, .target = {1, 0, 0},
        .radius = .2, .height = .7, .health = 1, .shield = 1,
        .speed = 1, .range = 1, .damage = 1,
    };
    const struct chupa_blood_sim_point eye = {0, 0, 0};
    struct chupa_blood_sim_encounter_result bad = chupa_blood_sim_encounter_step(
        NULL, 0, &encounter, &eye, 0, 0, false, true);
    if (bad.ok) { fprintf(stderr, "null collision accepted\n"); return 0; }
    return 1;
}

int main(void)
{
    static unsigned char fixtures[3][FIXTURE_BYTES];
    for (int read_index = 0; read_index < 3; read_index++)
        if (fread(fixtures[read_index], 1, FIXTURE_BYTES, stdin) != FIXTURE_BYTES) return 2;
    for (int fixture_index = 0; fixture_index < 3; fixture_index++) {
        struct bsp_view bsp = {0};
        if (!ref_bsp_open(&bsp, fixtures[fixture_index], FIXTURE_BYTES)) return 2;
        if (!run_ticks(&bsp, false) || !run_ticks(&bsp, true)) return 1;
    }
    if (!test_spawn() || !test_pose() || !test_encounter_errors()) return 1;
    puts("simulation differential: spawn, player, encounter, snapshot and guide matched");
    return 0;
}
