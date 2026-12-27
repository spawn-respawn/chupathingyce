#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../../engine/ai/utility.h"
#include "../../../games/halo_blood/features/bots/bot_decision_abi.h"
#include "../../../games/halo/features/bots/bot_ambitions.h"

/* Mirrors the plain-data declarations and entry points from
 * games/halo/features/bots/bot_decision.h and bot_goal_policy_ce.h so this
 * differential can be syntax-checked without the C build include paths. */
enum bot_decision_leaf_mirror {
    _bot_leaf_none = 0, _bot_leaf_retreat, _bot_leaf_fight, _bot_leaf_roam,
    _bot_leaf_acquire_weapon, _bot_leaf_vehicle, _bot_leaf_take,
    _bot_leaf_acquire_equipment, _bot_leaf_enter_vehicle, _bot_leaf_deliver,
    _bot_leaf_return, _bot_leaf_guard, _bot_leaf_hunt, _bot_leaf_hold,
    _bot_leaf_reach, _bot_leaf_hide, _bot_leaf_avoid,
    BOT_BEHAVIOR_COUNT = _bot_leaf_avoid
};
enum bot_goal_output_mirror {
    BOT_GOAL_TRAVERSAL = 0, BOT_GOAL_WEAPON, BOT_GOAL_PICKUP, BOT_GOAL_DELIVER,
    BOT_GOAL_UNUSED_FIGHT, BOT_GOAL_GUARD, BOT_GOAL_EQUIPMENT,
    BOT_GOAL_INTERACT, BOT_GOAL_HIDE, BOT_GOAL_PASSENGER_ENTER,
    BOT_GOAL_HUNT, BOT_GOAL_CONTEST, BOT_GOAL_PASSENGER_RIDE,
    BOT_GOAL_DRIVER_ENTER, BOT_GOAL_OUTPUT_COUNT
};
enum bot_target_source {
    _bot_target_none = 0, _bot_target_seen, _bot_target_attacker,
    _bot_target_remembered, _bot_target_shared
};
struct bot_utility_tuning {
    float vehicle, roam, scavenge_weapon, scavenge_powerup, scavenge_vehicle,
        scavenge_in_reach;
    engine_ai_utility_curve scavenge_distance;
    engine_ai_utility_curve scavenge_vehicle_distance;
    float confidence_weights[4];
    float teammate_radius;
};
struct bot_decision_inputs {
    float confidence, shields;
    bool seated, navigation_only, danger, fight_disabled, playfighting, objective_valid;
    enum bot_ambition_kind objective_kind;
    float objective_value;
    bool target_known;
    enum bot_target_source target_source;
    float target_distance;
    bool retreat_allowed, opportunity_relevant, opportunity_vehicle, opportunity_powerup,
        opportunity_in_reach, opportunity_distance_known;
    float opportunity_distance;
    bool offered_ride;
};
uint32_t bot_decision_objective_leaf(enum bot_ambition_kind kind);
uint32_t bot_decision_pickup_leaf(bool vehicle, bool equipment);
bool bot_decision_is_objective_leaf(uint32_t leaf);
bool bot_decision_is_pickup_leaf(uint32_t leaf);
struct bot_utility_tuning const *bot_decision_default_tuning(void);
void bot_decision_evaluate(struct bot_decision_inputs const *inputs,
    float const outputs[BOT_GOAL_OUTPUT_COUNT], float scores[BOT_BEHAVIOR_COUNT]);
void bot_decision_score(struct bot_utility_tuning const *tuning,
    struct bot_decision_inputs const *inputs, float scores[BOT_BEHAVIOR_COUNT]);
float bot_goal_policy_ce_objective_value(enum bot_ambition_kind kind);
void bot_goal_policy_ce_outputs(struct bot_utility_tuning const *tuning,
    struct bot_decision_inputs const *inputs, float outputs[BOT_GOAL_OUTPUT_COUNT]);

typedef char curve_size_check[
    sizeof(struct chupa_halo_bot_decision_utility_curve) ==
    sizeof(engine_ai_utility_curve) ? 1 : -1];
typedef char curve_align_check[
    _Alignof(struct chupa_halo_bot_decision_utility_curve) ==
    _Alignof(engine_ai_utility_curve) ? 1 : -1];
typedef char curve_kind_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, kind) ==
    offsetof(engine_ai_utility_curve, kind) ? 1 : -1];
typedef char curve_x0_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, x0) ==
    offsetof(engine_ai_utility_curve, x0) ? 1 : -1];
typedef char curve_x1_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, x1) ==
    offsetof(engine_ai_utility_curve, x1) ? 1 : -1];
typedef char curve_y0_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, y0) ==
    offsetof(engine_ai_utility_curve, y0) ? 1 : -1];
typedef char curve_y1_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, y1) ==
    offsetof(engine_ai_utility_curve, y1) ? 1 : -1];
typedef char curve_power_check[
    offsetof(struct chupa_halo_bot_decision_utility_curve, power) ==
    offsetof(engine_ai_utility_curve, power) ? 1 : -1];

typedef char tuning_size_check[
    sizeof(struct chupa_halo_bot_decision_tuning) ==
    sizeof(struct bot_utility_tuning) ? 1 : -1];
typedef char tuning_align_check[
    _Alignof(struct chupa_halo_bot_decision_tuning) ==
    _Alignof(struct bot_utility_tuning) ? 1 : -1];
typedef char tuning_vehicle_check[
    offsetof(struct chupa_halo_bot_decision_tuning, vehicle) ==
    offsetof(struct bot_utility_tuning, vehicle) ? 1 : -1];
typedef char tuning_roam_check[
    offsetof(struct chupa_halo_bot_decision_tuning, roam) ==
    offsetof(struct bot_utility_tuning, roam) ? 1 : -1];
typedef char tuning_weapon_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_weapon) ==
    offsetof(struct bot_utility_tuning, scavenge_weapon) ? 1 : -1];
typedef char tuning_powerup_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_powerup) ==
    offsetof(struct bot_utility_tuning, scavenge_powerup) ? 1 : -1];
typedef char tuning_vehicle_scavenge_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_vehicle) ==
    offsetof(struct bot_utility_tuning, scavenge_vehicle) ? 1 : -1];
typedef char tuning_in_reach_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_in_reach) ==
    offsetof(struct bot_utility_tuning, scavenge_in_reach) ? 1 : -1];
typedef char tuning_distance_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_distance) ==
    offsetof(struct bot_utility_tuning, scavenge_distance) ? 1 : -1];
typedef char tuning_vehicle_distance_check[
    offsetof(struct chupa_halo_bot_decision_tuning, scavenge_vehicle_distance) ==
    offsetof(struct bot_utility_tuning, scavenge_vehicle_distance) ? 1 : -1];
typedef char tuning_weights_check[
    offsetof(struct chupa_halo_bot_decision_tuning, confidence_weights) ==
    offsetof(struct bot_utility_tuning, confidence_weights) ? 1 : -1];
typedef char tuning_radius_check[
    offsetof(struct chupa_halo_bot_decision_tuning, teammate_radius) ==
    offsetof(struct bot_utility_tuning, teammate_radius) ? 1 : -1];

typedef char input_size_check[
    sizeof(struct chupa_halo_bot_decision_inputs) ==
    sizeof(struct bot_decision_inputs) ? 1 : -1];
typedef char input_align_check[
    _Alignof(struct chupa_halo_bot_decision_inputs) ==
    _Alignof(struct bot_decision_inputs) ? 1 : -1];
typedef char input_confidence_check[
    offsetof(struct chupa_halo_bot_decision_inputs, confidence) ==
    offsetof(struct bot_decision_inputs, confidence) ? 1 : -1];
typedef char input_shields_check[
    offsetof(struct chupa_halo_bot_decision_inputs, shields) ==
    offsetof(struct bot_decision_inputs, shields) ? 1 : -1];
typedef char input_seated_check[
    offsetof(struct chupa_halo_bot_decision_inputs, seated) ==
    offsetof(struct bot_decision_inputs, seated) ? 1 : -1];
typedef char input_navigation_check[
    offsetof(struct chupa_halo_bot_decision_inputs, navigation_only) ==
    offsetof(struct bot_decision_inputs, navigation_only) ? 1 : -1];
typedef char input_danger_check[
    offsetof(struct chupa_halo_bot_decision_inputs, danger) ==
    offsetof(struct bot_decision_inputs, danger) ? 1 : -1];
typedef char input_fight_disabled_check[
    offsetof(struct chupa_halo_bot_decision_inputs, fight_disabled) ==
    offsetof(struct bot_decision_inputs, fight_disabled) ? 1 : -1];
typedef char input_playfighting_check[
    offsetof(struct chupa_halo_bot_decision_inputs, playfighting) ==
    offsetof(struct bot_decision_inputs, playfighting) ? 1 : -1];
typedef char input_objective_valid_check[
    offsetof(struct chupa_halo_bot_decision_inputs, objective_valid) ==
    offsetof(struct bot_decision_inputs, objective_valid) ? 1 : -1];
typedef char input_objective_kind_check[
    offsetof(struct chupa_halo_bot_decision_inputs, objective_kind) ==
    offsetof(struct bot_decision_inputs, objective_kind) ? 1 : -1];
typedef char input_objective_value_check[
    offsetof(struct chupa_halo_bot_decision_inputs, objective_value) ==
    offsetof(struct bot_decision_inputs, objective_value) ? 1 : -1];
typedef char input_target_known_check[
    offsetof(struct chupa_halo_bot_decision_inputs, target_known) ==
    offsetof(struct bot_decision_inputs, target_known) ? 1 : -1];
typedef char input_target_source_check[
    offsetof(struct chupa_halo_bot_decision_inputs, target_source) ==
    offsetof(struct bot_decision_inputs, target_source) ? 1 : -1];
typedef char input_target_distance_check[
    offsetof(struct chupa_halo_bot_decision_inputs, target_distance) ==
    offsetof(struct bot_decision_inputs, target_distance) ? 1 : -1];
typedef char input_retreat_allowed_check[
    offsetof(struct chupa_halo_bot_decision_inputs, retreat_allowed) ==
    offsetof(struct bot_decision_inputs, retreat_allowed) ? 1 : -1];
typedef char input_opportunity_relevant_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_relevant) ==
    offsetof(struct bot_decision_inputs, opportunity_relevant) ? 1 : -1];
typedef char input_opportunity_vehicle_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_vehicle) ==
    offsetof(struct bot_decision_inputs, opportunity_vehicle) ? 1 : -1];
typedef char input_opportunity_powerup_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_powerup) ==
    offsetof(struct bot_decision_inputs, opportunity_powerup) ? 1 : -1];
typedef char input_opportunity_in_reach_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_in_reach) ==
    offsetof(struct bot_decision_inputs, opportunity_in_reach) ? 1 : -1];
typedef char input_opportunity_distance_known_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_distance_known) ==
    offsetof(struct bot_decision_inputs, opportunity_distance_known) ? 1 : -1];
typedef char input_opportunity_distance_check[
    offsetof(struct chupa_halo_bot_decision_inputs, opportunity_distance) ==
    offsetof(struct bot_decision_inputs, opportunity_distance) ? 1 : -1];
typedef char input_offered_ride_check[
    offsetof(struct chupa_halo_bot_decision_inputs, offered_ride) ==
    offsetof(struct bot_decision_inputs, offered_ride) ? 1 : -1];

typedef char behavior_count_check[
    CHUPA_HALO_BOT_DECISION_BEHAVIOR_COUNT == BOT_BEHAVIOR_COUNT ? 1 : -1];
typedef char output_count_check[
    CHUPA_HALO_BOT_DECISION_OUTPUT_COUNT == BOT_GOAL_OUTPUT_COUNT ? 1 : -1];

static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static float float_from_bits(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t bits_from_float(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static void assert_same_float(float reference, float abi)
{
    assert(bits_from_float(reference) == bits_from_float(abi));
}

static struct chupa_halo_bot_decision_tuning abi_tuning(
    const struct bot_utility_tuning *reference)
{
    struct chupa_halo_bot_decision_tuning abi;
    memcpy(&abi, reference, sizeof abi);
    return abi;
}

static struct chupa_halo_bot_decision_inputs abi_inputs(
    const struct bot_decision_inputs *reference)
{
    struct chupa_halo_bot_decision_inputs abi;
    memcpy(&abi, reference, sizeof abi);
    return abi;
}

static void assert_same_tuning(const struct bot_utility_tuning *reference,
                               const struct chupa_halo_bot_decision_tuning *abi)
{
    assert_same_float(reference->vehicle, abi->vehicle);
    assert_same_float(reference->roam, abi->roam);
    assert_same_float(reference->scavenge_weapon, abi->scavenge_weapon);
    assert_same_float(reference->scavenge_powerup, abi->scavenge_powerup);
    assert_same_float(reference->scavenge_vehicle, abi->scavenge_vehicle);
    assert_same_float(reference->scavenge_in_reach, abi->scavenge_in_reach);
    assert((uint32_t)reference->scavenge_distance.kind ==
           abi->scavenge_distance.kind);
    assert_same_float(reference->scavenge_distance.x0, abi->scavenge_distance.x0);
    assert_same_float(reference->scavenge_distance.x1, abi->scavenge_distance.x1);
    assert_same_float(reference->scavenge_distance.y0, abi->scavenge_distance.y0);
    assert_same_float(reference->scavenge_distance.y1, abi->scavenge_distance.y1);
    assert(reference->scavenge_distance.power == abi->scavenge_distance.power);
    assert((uint32_t)reference->scavenge_vehicle_distance.kind ==
           abi->scavenge_vehicle_distance.kind);
    assert_same_float(reference->scavenge_vehicle_distance.x0,
                      abi->scavenge_vehicle_distance.x0);
    assert_same_float(reference->scavenge_vehicle_distance.x1,
                      abi->scavenge_vehicle_distance.x1);
    assert_same_float(reference->scavenge_vehicle_distance.y0,
                      abi->scavenge_vehicle_distance.y0);
    assert_same_float(reference->scavenge_vehicle_distance.y1,
                      abi->scavenge_vehicle_distance.y1);
    assert(reference->scavenge_vehicle_distance.power ==
           abi->scavenge_vehicle_distance.power);
    for (unsigned index = 0; index < 4; ++index)
        assert_same_float(reference->confidence_weights[index],
                          abi->confidence_weights[index]);
    assert_same_float(reference->teammate_radius, abi->teammate_radius);
}

static void assert_same_scores(const float reference[BOT_BEHAVIOR_COUNT],
                               const float abi[BOT_BEHAVIOR_COUNT])
{
    for (uint32_t index = 0; index < BOT_BEHAVIOR_COUNT; ++index)
        assert_same_float(reference[index], abi[index]);
}

static void evaluate_both(const struct bot_decision_inputs *inputs,
                          const float outputs[BOT_GOAL_OUTPUT_COUNT],
                          float scores[BOT_BEHAVIOR_COUNT])
{
    float reference[BOT_BEHAVIOR_COUNT];
    struct chupa_halo_bot_decision_inputs input = abi_inputs(inputs);
    bot_decision_evaluate(inputs, outputs, reference);
    assert(chupa_blood_halo_bot_decision_evaluate(
        &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT,
        scores, BOT_BEHAVIOR_COUNT));
    assert_same_scores(reference, scores);
}

static void goal_policy_outputs_both(
    const struct bot_utility_tuning *tuning,
    const struct bot_decision_inputs *inputs,
    float outputs[BOT_GOAL_OUTPUT_COUNT])
{
    float reference[BOT_GOAL_OUTPUT_COUNT];
    struct chupa_halo_bot_decision_tuning abi_tuning_value = abi_tuning(tuning);
    struct chupa_halo_bot_decision_inputs input = abi_inputs(inputs);
    bot_goal_policy_ce_outputs(tuning, inputs, reference);
    assert(chupa_blood_halo_bot_decision_goal_policy_outputs(
        &abi_tuning_value, 1, &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT));
    for (uint32_t index = 0; index < BOT_GOAL_OUTPUT_COUNT; ++index)
        assert_same_float(reference[index], outputs[index]);
}

static void score_both(const struct bot_decision_inputs *inputs,
                       float scores[BOT_BEHAVIOR_COUNT])
{
    float reference[BOT_BEHAVIOR_COUNT];
    struct chupa_halo_bot_decision_inputs input = abi_inputs(inputs);
    bot_decision_score(bot_decision_default_tuning(), inputs, reference);
    assert(chupa_blood_halo_bot_decision_score(
        &input, 1, scores, BOT_BEHAVIOR_COUNT));
    assert_same_scores(reference, scores);
}

static void test_mappings_and_defaults(void)
{
    for (uint32_t kind = 0; kind < 32; ++kind) {
        enum bot_ambition_kind c_kind = (enum bot_ambition_kind)kind;
        assert(chupa_blood_halo_bot_decision_objective_leaf(kind) ==
               bot_decision_objective_leaf(c_kind));
        assert_same_float(
            chupa_blood_halo_bot_decision_goal_policy_objective_value(kind),
            bot_goal_policy_ce_objective_value(c_kind));
    }
    assert(chupa_blood_halo_bot_decision_objective_leaf(UINT32_MAX) ==
           bot_decision_objective_leaf((enum bot_ambition_kind)UINT32_MAX));
    assert_same_float(
        chupa_blood_halo_bot_decision_goal_policy_objective_value(UINT32_MAX),
        bot_goal_policy_ce_objective_value((enum bot_ambition_kind)UINT32_MAX));

    for (int vehicle = 0; vehicle <= 1; ++vehicle) {
        for (int equipment = 0; equipment <= 1; ++equipment) {
            assert(chupa_blood_halo_bot_decision_pickup_leaf(
                       vehicle != 0, equipment != 0) ==
                   bot_decision_pickup_leaf(vehicle != 0, equipment != 0));
        }
    }
    for (uint32_t leaf = 0; leaf < 32; ++leaf) {
        assert(chupa_blood_halo_bot_decision_is_objective_leaf(leaf) ==
               bot_decision_is_objective_leaf(leaf));
        assert(chupa_blood_halo_bot_decision_is_pickup_leaf(leaf) ==
               bot_decision_is_pickup_leaf(leaf));
    }

    struct bot_utility_tuning reference_tuning = *bot_decision_default_tuning();
    struct chupa_halo_bot_decision_tuning abi_tuning_value;
    memset(&abi_tuning_value, 0xa5, sizeof abi_tuning_value);
    assert(chupa_blood_halo_bot_decision_default_tuning(&abi_tuning_value, 1));
    assert_same_tuning(&reference_tuning, &abi_tuning_value);
    assert_same_float(abi_tuning_value.vehicle, 0.95f);
    assert_same_float(abi_tuning_value.roam, 0.15f);
    assert_same_float(abi_tuning_value.scavenge_weapon, 0.6f);
    assert_same_float(abi_tuning_value.scavenge_powerup, 0.8f);
    assert_same_float(abi_tuning_value.scavenge_vehicle, 0.75f);
    assert_same_float(abi_tuning_value.scavenge_in_reach, 0.95f);
    assert(abi_tuning_value.scavenge_distance.kind == 1);
    assert_same_float(abi_tuning_value.scavenge_distance.x0, 30.0f);
    assert_same_float(abi_tuning_value.scavenge_distance.x1, 0.0f);
    assert_same_float(abi_tuning_value.scavenge_distance.y0, 0.45f);
    assert_same_float(abi_tuning_value.scavenge_distance.y1, 1.0f);
    assert(abi_tuning_value.scavenge_vehicle_distance.kind == 1);
    assert_same_float(abi_tuning_value.scavenge_vehicle_distance.x0, 35.0f);
    assert_same_float(abi_tuning_value.scavenge_vehicle_distance.x1, 0.0f);
    assert_same_float(abi_tuning_value.scavenge_vehicle_distance.y0, 0.2f);
    assert_same_float(abi_tuning_value.scavenge_vehicle_distance.y1, 1.0f);
    assert_same_float(abi_tuning_value.confidence_weights[0], 3.0f);
    assert_same_float(abi_tuning_value.confidence_weights[1], 2.0f);
    assert_same_float(abi_tuning_value.confidence_weights[2], 1.0f);
    assert_same_float(abi_tuning_value.confidence_weights[3], 1.0f);
    assert_same_float(abi_tuning_value.teammate_radius, 15.0f);
    assert(!chupa_blood_halo_bot_decision_default_tuning(&abi_tuning_value, 0));

}

static void test_evaluate_known_vectors(void)
{
    struct bot_decision_inputs in = {0};
    float outputs[BOT_GOAL_OUTPUT_COUNT] = {0};
    float scores[BOT_BEHAVIOR_COUNT];

    outputs[BOT_GOAL_TRAVERSAL] = 0.15f;
    outputs[BOT_GOAL_UNUSED_FIGHT] = 99.0f;
    in.target_known = true;
    in.confidence = 1.0f;
    in.target_distance = 100.0f;
    for (unsigned source = 1; source <= 4; ++source) {
        in.target_source = (enum bot_target_source)source;
        evaluate_both(&in, outputs, scores);
        assert_same_float(scores[_bot_leaf_fight - 1], 0.5f);
        assert_same_float(scores[_bot_leaf_retreat - 1], -2.0f);
    }
    in.playfighting = true;
    evaluate_both(&in, outputs, scores);
    assert_same_float(scores[_bot_leaf_fight - 1], 2.0f);
    in.fight_disabled = true;
    evaluate_both(&in, outputs, scores);
    assert_same_float(scores[_bot_leaf_fight - 1], -2.0f);
    in.fight_disabled = false;
    in.playfighting = false;
    in.objective_valid = true;
    in.objective_kind = _bot_ambition_take;
    outputs[BOT_GOAL_PICKUP] = 0.8f;
    in.danger = true;
    evaluate_both(&in, outputs, scores);
    assert_same_float(scores[_bot_leaf_take - 1], 0.8f);
    assert_same_float(scores[_bot_leaf_fight - 1], 0.5f);
    assert_same_float(scores[_bot_leaf_avoid - 1], 0.9f);
    in.objective_kind = _bot_ambition_deliver;
    outputs[BOT_GOAL_DELIVER] = 1.2f;
    evaluate_both(&in, outputs, scores);
    assert_same_float(scores[_bot_leaf_deliver - 1], 1.2f);
    assert_same_float(scores[_bot_leaf_take - 1], 0.0f);
    in.navigation_only = true;
    evaluate_both(&in, outputs, scores);
    assert_same_float(scores[_bot_leaf_fight - 1], 0.0f);
    assert_same_float(scores[_bot_leaf_avoid - 1], 0.0f);

    struct bot_decision_inputs seated = {0};
    float seated_outputs[BOT_GOAL_OUTPUT_COUNT] = {0};
    seated.seated = true;
    seated.objective_valid = true;
    seated.objective_kind = _bot_ambition_take;
    seated_outputs[BOT_GOAL_PASSENGER_RIDE] = 0.6f;
    seated_outputs[BOT_GOAL_PICKUP] = 0.9f;
    evaluate_both(&seated, seated_outputs, scores);
    assert_same_float(scores[_bot_leaf_vehicle - 1], 0.6f);
    assert_same_float(scores[_bot_leaf_retreat - 1], -2.0f);
    assert_same_float(scores[_bot_leaf_take - 1], 0.0f);
    assert_same_float(scores[_bot_leaf_fight - 1], 0.0f);

    struct bot_decision_inputs objective = {0};
    float objective_outputs[BOT_GOAL_OUTPUT_COUNT] = {0};
    objective.objective_valid = true;
    objective.objective_kind = _bot_ambition_hold;
    objective_outputs[BOT_GOAL_TRAVERSAL] = 0.4f;
    evaluate_both(&objective, objective_outputs, scores);
    assert_same_float(scores[_bot_leaf_hold - 1], 0.4f);
    assert_same_float(scores[_bot_leaf_roam - 1], 0.0f);
    objective.objective_kind = _bot_ambition_reach;
    evaluate_both(&objective, objective_outputs, scores);
    assert_same_float(scores[_bot_leaf_reach - 1], 0.4f);
    assert_same_float(scores[_bot_leaf_roam - 1], 0.0f);
    objective.objective_kind = (enum bot_ambition_kind)99;
    evaluate_both(&objective, objective_outputs, scores);
    assert_same_float(scores[_bot_leaf_roam - 1], 0.4f);

    struct bot_decision_inputs opportunity = {0};
    float opportunity_outputs[BOT_GOAL_OUTPUT_COUNT] = {0};
    opportunity.opportunity_relevant = true;
    opportunity.opportunity_vehicle = true;
    opportunity_outputs[BOT_GOAL_DRIVER_ENTER] = 0.7f;
    evaluate_both(&opportunity, opportunity_outputs, scores);
    assert_same_float(scores[_bot_leaf_enter_vehicle - 1], 0.7f);
    opportunity.opportunity_vehicle = false;
    opportunity.opportunity_powerup = true;
    opportunity_outputs[BOT_GOAL_EQUIPMENT] = 0.65f;
    evaluate_both(&opportunity, opportunity_outputs, scores);
    assert_same_float(scores[_bot_leaf_acquire_equipment - 1], 0.65f);
    opportunity.opportunity_powerup = false;
    opportunity_outputs[BOT_GOAL_WEAPON] = 0.55f;
    evaluate_both(&opportunity, opportunity_outputs, scores);
    assert_same_float(scores[_bot_leaf_acquire_weapon - 1], 0.55f);
}

static void test_goal_policy_known_vectors(void)
{
    struct bot_decision_inputs in = {0};
    float outputs[BOT_GOAL_OUTPUT_COUNT];
    float scores[BOT_BEHAVIOR_COUNT];
    struct bot_utility_tuning tuning = *bot_decision_default_tuning();

    in.objective_valid = true;
    in.objective_value = 0.97f;
    in.target_known = true;
    for (int kind = _bot_ambition_take;
         kind < NUMBER_OF_BOT_AMBITION_KINDS; ++kind) {
        uint32_t leaf;
        in.objective_kind = (enum bot_ambition_kind)kind;
        goal_policy_outputs_both(&tuning, &in, outputs);
        evaluate_both(&in, outputs, scores);
        leaf = bot_decision_objective_leaf(in.objective_kind);
        assert(leaf != _bot_leaf_none);
        assert_same_float(scores[leaf - 1], 0.97f);
        assert_same_float(scores[_bot_leaf_fight - 1], 0.5f);
    }
    in.opportunity_vehicle = true;
    in.opportunity_relevant = true;
    in.offered_ride = true;
    in.objective_kind = _bot_ambition_deliver;
    score_both(&in, scores);
    assert_same_float(scores[_bot_leaf_enter_vehicle - 1], 0.0f);
    assert_same_float(scores[_bot_leaf_deliver - 1], 0.97f);

    struct bot_decision_inputs pickup = {0};
    pickup.opportunity_relevant = true;
    pickup.opportunity_distance_known = true;
    pickup.opportunity_in_reach = true;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.95f);
    pickup.opportunity_in_reach = false;
    pickup.opportunity_distance = 0.0f;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.6f);
    pickup.opportunity_distance = 30.0f;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.27f);
    pickup.opportunity_distance = 45.0f;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.27f);
    pickup.opportunity_powerup = true;
    pickup.opportunity_distance = 0.0f;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_EQUIPMENT], 0.8f);
    pickup.opportunity_powerup = false;
    pickup.opportunity_vehicle = true;
    pickup.opportunity_distance = 0.0f;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_DRIVER_ENTER], 0.75f);
    pickup.opportunity_distance_known = false;
    goal_policy_outputs_both(&tuning, &pickup, outputs);
    assert_same_float(outputs[BOT_GOAL_DRIVER_ENTER], 0.0f);
}

static float pick_float(uint32_t *state, uint32_t selector)
{
    static const uint32_t special[] = {
        0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u,
        0x41f00000u, 0x42c80000u, 0xc2c80000u, 0x3dcccccdU,
    };
    if ((selector & 7) == 0)
        return float_from_bits(special[(selector >> 3) %
            (sizeof special / sizeof special[0])]);
    return (float)((int32_t)next_random(state)) / 1024.0f;
}

static struct bot_utility_tuning random_tuning(uint32_t *state)
{
    struct bot_utility_tuning tuning;
    tuning.vehicle = pick_float(state, next_random(state));
    tuning.roam = pick_float(state, next_random(state));
    tuning.scavenge_weapon = pick_float(state, next_random(state));
    tuning.scavenge_powerup = pick_float(state, next_random(state));
    tuning.scavenge_vehicle = pick_float(state, next_random(state));
    tuning.scavenge_in_reach = pick_float(state, next_random(state));
    tuning.scavenge_distance.kind =
        (engine_ai_utility_curve_kind)(next_random(state) % 7);
    tuning.scavenge_distance.x0 = pick_float(state, next_random(state));
    tuning.scavenge_distance.x1 = pick_float(state, next_random(state));
    tuning.scavenge_distance.y0 = pick_float(state, next_random(state));
    tuning.scavenge_distance.y1 = pick_float(state, next_random(state));
    tuning.scavenge_distance.power = next_random(state) % 10;
    tuning.scavenge_vehicle_distance.kind =
        (engine_ai_utility_curve_kind)(next_random(state) % 7);
    tuning.scavenge_vehicle_distance.x0 = pick_float(state, next_random(state));
    tuning.scavenge_vehicle_distance.x1 = pick_float(state, next_random(state));
    tuning.scavenge_vehicle_distance.y0 = pick_float(state, next_random(state));
    tuning.scavenge_vehicle_distance.y1 = pick_float(state, next_random(state));
    tuning.scavenge_vehicle_distance.power = next_random(state) % 10;
    for (unsigned index = 0; index < 4; ++index)
        tuning.confidence_weights[index] = pick_float(state, next_random(state));
    tuning.teammate_radius = pick_float(state, next_random(state));
    return tuning;
}

static struct bot_decision_inputs random_inputs(uint32_t *state)
{
    uint32_t selector;
    struct bot_decision_inputs inputs = {0};
    inputs.confidence = pick_float(state, next_random(state));
    inputs.shields = pick_float(state, next_random(state));
    selector = next_random(state);
    inputs.seated = (selector & 1) != 0;
    inputs.navigation_only = (selector & 2) != 0;
    inputs.danger = (selector & 4) != 0;
    inputs.fight_disabled = (selector & 8) != 0;
    inputs.playfighting = (selector & 16) != 0;
    inputs.objective_valid = (selector & 32) != 0;
    inputs.objective_kind =
        (enum bot_ambition_kind)(next_random(state) % 12);
    inputs.objective_value = pick_float(state, next_random(state));
    selector = next_random(state);
    inputs.target_known = (selector & 1) != 0;
    inputs.target_source = (enum bot_target_source)(selector % 6);
    inputs.target_distance = pick_float(state, next_random(state));
    inputs.retreat_allowed = (selector & 2) != 0;
    inputs.opportunity_relevant = (selector & 4) != 0;
    inputs.opportunity_vehicle = (selector & 8) != 0;
    inputs.opportunity_powerup = (selector & 16) != 0;
    inputs.opportunity_in_reach = (selector & 32) != 0;
    inputs.opportunity_distance_known = (selector & 64) != 0;
    inputs.offered_ride = (selector & 128) != 0;
    inputs.opportunity_distance = pick_float(state, next_random(state));
    return inputs;
}

static void test_invalid_arguments(void)
{
    struct bot_decision_inputs in = {0};
    struct chupa_halo_bot_decision_inputs input = abi_inputs(&in);
    struct bot_utility_tuning tuning = *bot_decision_default_tuning();
    struct chupa_halo_bot_decision_tuning abi_tuning_value = abi_tuning(&tuning);
    float outputs[BOT_GOAL_OUTPUT_COUNT] = {0};
    float scores[BOT_BEHAVIOR_COUNT] = {0};

    assert(!chupa_blood_halo_bot_decision_evaluate(
        &input, 0, outputs, BOT_GOAL_OUTPUT_COUNT, scores, BOT_BEHAVIOR_COUNT));
    assert(!chupa_blood_halo_bot_decision_evaluate(
        &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT - 1, scores, BOT_BEHAVIOR_COUNT));
    assert(!chupa_blood_halo_bot_decision_evaluate(
        &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT, scores, BOT_BEHAVIOR_COUNT - 1));
    assert(!chupa_blood_halo_bot_decision_goal_policy_outputs(
        &abi_tuning_value, 0, &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT));
    assert(!chupa_blood_halo_bot_decision_goal_policy_outputs(
        &abi_tuning_value, 1, &input, 0, outputs, BOT_GOAL_OUTPUT_COUNT));
    assert(!chupa_blood_halo_bot_decision_goal_policy_outputs(
        &abi_tuning_value, 1, &input, 1, outputs, BOT_GOAL_OUTPUT_COUNT - 1));
    assert(!chupa_blood_halo_bot_decision_score(
        &input, 0, scores, BOT_BEHAVIOR_COUNT));
    assert(!chupa_blood_halo_bot_decision_score(
        &input, 1, scores, BOT_BEHAVIOR_COUNT - 1));
}

static void test_invalid_curve_vectors(void)
{
    struct bot_decision_inputs in = {0};
    float outputs[BOT_GOAL_OUTPUT_COUNT];
    struct bot_utility_tuning tuning = *bot_decision_default_tuning();
    in.opportunity_relevant = true;
    in.opportunity_distance_known = true;
    in.opportunity_distance = 5.0f;
    tuning.scavenge_distance.kind = ENGINE_AI_UTILITY_POWER;
    tuning.scavenge_distance.power = 0;
    goal_policy_outputs_both(&tuning, &in, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.0f);
    tuning.scavenge_distance.power = 9;
    goal_policy_outputs_both(&tuning, &in, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.0f);
    tuning.scavenge_distance.kind = ENGINE_AI_UTILITY_LINEAR;
    tuning.scavenge_distance.x0 = float_from_bits(0x7fc00000u);
    goal_policy_outputs_both(&tuning, &in, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.0f);
    in.opportunity_distance = float_from_bits(0x7f800000u);
    goal_policy_outputs_both(&tuning, &in, outputs);
    assert_same_float(outputs[BOT_GOAL_WEAPON], 0.0f);
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x9e3779b9);
    for (uint32_t iteration = 0; iteration < 512; ++iteration) {
        struct bot_utility_tuning tuning = random_tuning(&random);
        struct bot_decision_inputs inputs = random_inputs(&random);
        float policy_outputs[BOT_GOAL_OUTPUT_COUNT];
        float arbitrary_outputs[BOT_GOAL_OUTPUT_COUNT];
        float scores[BOT_BEHAVIOR_COUNT];

        for (uint32_t index = 0; index < BOT_GOAL_OUTPUT_COUNT; ++index)
            arbitrary_outputs[index] = pick_float(&random, next_random(&random));
        goal_policy_outputs_both(&tuning, &inputs, policy_outputs);
        evaluate_both(&inputs, arbitrary_outputs, scores);
        evaluate_both(&inputs, policy_outputs, scores);
        score_both(&inputs, scores);
    }
}

int main(void)
{
    test_mappings_and_defaults();
    test_evaluate_known_vectors();
    test_goal_policy_known_vectors();
    test_invalid_arguments();
    test_invalid_curve_vectors();
    test_random_differential();
    return 0;
}
