#ifndef CHUPA_SIMULATION_BLOOD_ABI_H
#define CHUPA_SIMULATION_BLOOD_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct chupa_blood_sim_point { double x, y, z; };
struct chupa_blood_sim_input {
    int32_t x, y, turn, tilt, rise;
    bool jump, interact, fire, guide, walk;
};
struct chupa_blood_sim_walker_config {
    double radius, half_axis, gravity, jump_speed, min_ground_z, skin;
};
struct chupa_blood_sim_encounter {
    bool active, equipped;
    uint32_t spawn, rounds, delay, interval;
    struct chupa_blood_sim_point pickup, target;
    double radius, height, health, shield, speed, range, damage;
};
struct chupa_blood_sim_walker {
    struct chupa_blood_sim_point center;
    double vertical_speed;
    bool grounded, jump_held;
};
struct chupa_blood_sim_player {
    struct chupa_blood_sim_walker walker;
    double facing, pitch;
    bool trigger_held;
};
struct chupa_blood_sim_state {
    struct chupa_blood_sim_player player;
    struct chupa_blood_sim_encounter encounter;
    uint32_t waypoint;
};
struct chupa_blood_sim_config {
    struct chupa_blood_sim_walker_config walker;
    uint32_t guide_count;
    struct chupa_blood_sim_point guide_route[8];
};
struct chupa_blood_sim_effects {
    bool picked_up, shot, empty, hit;
};
struct chupa_blood_sim_spawn_result {
    bool ok;
    struct chupa_blood_sim_point center;
    double facing;
};
struct chupa_blood_sim_tick_result {
    bool ok;
    struct chupa_blood_sim_state state;
    struct chupa_blood_sim_effects effects;
};
struct chupa_blood_sim_encounter_result {
    bool ok;
    struct chupa_blood_sim_encounter encounter;
    bool picked_up, hit;
};
struct chupa_blood_sim_pose_snapshot {
    bool active;
    bool hidden[3];
    float held_world[16];
};

struct chupa_blood_sim_encounter chupa_blood_sim_load_encounter(
    const unsigned char *data, size_t data_bytes);
struct chupa_blood_sim_spawn_result chupa_blood_sim_spawn(
    const unsigned char *spawns, size_t spawns_bytes, uint32_t index,
    const struct chupa_blood_sim_walker_config *config);
struct chupa_blood_sim_tick_result chupa_blood_sim_tick(
    const unsigned char *collision, size_t collision_bytes,
    const struct chupa_blood_sim_config *config,
    const struct chupa_blood_sim_state *initial,
    const struct chupa_blood_sim_input *input);
struct chupa_blood_sim_encounter_result chupa_blood_sim_encounter_step(
    const unsigned char *collision, size_t collision_bytes,
    const struct chupa_blood_sim_encounter *encounter,
    const struct chupa_blood_sim_point *eye,
    double yaw, double pitch, bool interact, bool fire);
bool chupa_blood_sim_encounter_blocks(
    const struct chupa_blood_sim_encounter *encounter,
    const struct chupa_blood_sim_point *center,
    double radius, double half_height);
struct chupa_blood_sim_pose_snapshot chupa_blood_sim_pose(
    bool active, bool equipped, double health,
    uint32_t delay, uint32_t interval,
    float yaw, float pitch, float eye_x, float eye_y, float eye_z);

#endif
