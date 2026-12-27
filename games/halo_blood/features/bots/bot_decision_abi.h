#ifndef CHUPA_HALO_BOT_DECISION_ABI_H
#define CHUPA_HALO_BOT_DECISION_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for recovered bot goal mapping, evaluation and the temporary CE
 * policy. Struct layouts match bot_decision.blood and bot_decision.h.
 * Struct slices validate bool bytes on entry; store only 0 or 1. */
enum {
    CHUPA_HALO_BOT_DECISION_BEHAVIOR_COUNT = 16,
    CHUPA_HALO_BOT_DECISION_OUTPUT_COUNT = 14,
};

struct chupa_halo_bot_decision_utility_curve {
    uint32_t kind;
    float x0;
    float x1;
    float y0;
    float y1;
    uint32_t power;
};

struct chupa_halo_bot_decision_tuning {
    float vehicle;
    float roam;
    float scavenge_weapon;
    float scavenge_powerup;
    float scavenge_vehicle;
    float scavenge_in_reach;
    struct chupa_halo_bot_decision_utility_curve scavenge_distance;
    struct chupa_halo_bot_decision_utility_curve scavenge_vehicle_distance;
    float confidence_weights[4];
    float teammate_radius;
};

struct chupa_halo_bot_decision_inputs {
    float confidence;
    float shields;
    bool seated;
    bool navigation_only;
    bool danger;
    bool fight_disabled;
    bool playfighting;
    bool objective_valid;
    uint32_t objective_kind;
    float objective_value;
    bool target_known;
    uint32_t target_source;
    float target_distance;
    bool retreat_allowed;
    bool opportunity_relevant;
    bool opportunity_vehicle;
    bool opportunity_powerup;
    bool opportunity_in_reach;
    bool opportunity_distance_known;
    float opportunity_distance;
    bool offered_ride;
};

uint32_t chupa_blood_halo_bot_decision_objective_leaf(uint32_t kind);
uint32_t chupa_blood_halo_bot_decision_pickup_leaf(bool vehicle, bool equipment);
bool chupa_blood_halo_bot_decision_is_objective_leaf(uint32_t leaf);
bool chupa_blood_halo_bot_decision_is_pickup_leaf(uint32_t leaf);
bool chupa_blood_halo_bot_decision_default_tuning(
    struct chupa_halo_bot_decision_tuning *out, size_t out_len);
float chupa_blood_halo_bot_decision_goal_policy_objective_value(uint32_t kind);
bool chupa_blood_halo_bot_decision_evaluate(
    const struct chupa_halo_bot_decision_inputs *inputs, size_t inputs_len,
    const float *outputs, size_t outputs_len,
    float *scores, size_t scores_len);
bool chupa_blood_halo_bot_decision_goal_policy_outputs(
    const struct chupa_halo_bot_decision_tuning *tuning, size_t tuning_len,
    const struct chupa_halo_bot_decision_inputs *inputs, size_t inputs_len,
    float *outputs, size_t outputs_len);
bool chupa_blood_halo_bot_decision_score(
    const struct chupa_halo_bot_decision_inputs *inputs, size_t inputs_len,
    float *scores, size_t scores_len);

#endif
