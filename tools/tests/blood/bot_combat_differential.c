#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#include "../../../games/halo_blood/features/bots/bot_combat_abi.h"
#include "../../../games/halo/features/bots/bot_combat.h"
#include "../../../games/halo/features/bots/bot_profile.h"

typedef char delay_range_size_check[
    sizeof(struct chupa_halo_bot_delay_range) == sizeof(struct bot_delay_range) ? 1 : -1];
typedef char delay_range_align_check[
    _Alignof(struct chupa_halo_bot_delay_range) == _Alignof(struct bot_delay_range) ? 1 : -1];
typedef char delay_range_min_check[
    offsetof(struct chupa_halo_bot_delay_range, minimum_seconds) ==
    offsetof(struct bot_delay_range, minimum_seconds) ? 1 : -1];
typedef char delay_range_max_check[
    offsetof(struct chupa_halo_bot_delay_range, maximum_seconds) ==
    offsetof(struct bot_delay_range, maximum_seconds) ? 1 : -1];

typedef char profile_size_check[
    sizeof(struct chupa_halo_bot_combat_profile) ==
    sizeof(struct bot_combat_profile) ? 1 : -1];
typedef char profile_align_check[
    _Alignof(struct chupa_halo_bot_combat_profile) ==
    _Alignof(struct bot_combat_profile) ? 1 : -1];
typedef char profile_melee_cooldown_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_cooldown) ==
    offsetof(struct bot_combat_profile, melee_cooldown) ? 1 : -1];
typedef char profile_grenade_cooldown_check[
    offsetof(struct chupa_halo_bot_combat_profile, grenade_cooldown) ==
    offsetof(struct bot_combat_profile, grenade_cooldown) ? 1 : -1];
typedef char profile_melee_close_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_close_range) ==
    offsetof(struct bot_combat_profile, melee_close_range) ? 1 : -1];
typedef char profile_melee_range_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_range) ==
    offsetof(struct bot_combat_profile, melee_range) ? 1 : -1];
typedef char profile_melee_action_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_action_range) ==
    offsetof(struct bot_combat_profile, melee_action_range) ? 1 : -1];
typedef char profile_melee_hard_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_hard_max_range) ==
    offsetof(struct bot_combat_profile, melee_hard_max_range) ? 1 : -1];
typedef char profile_melee_lunge_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_lunge_range) ==
    offsetof(struct bot_combat_profile, melee_lunge_range) ? 1 : -1];
typedef char profile_vulnerable_check[
    offsetof(struct chupa_halo_bot_combat_profile, vulnerable_vitality) ==
    offsetof(struct bot_combat_profile, vulnerable_vitality) ? 1 : -1];
typedef char profile_target_health_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_target_health) ==
    offsetof(struct bot_combat_profile, melee_target_health) ? 1 : -1];
typedef char profile_confidence_check[
    offsetof(struct chupa_halo_bot_combat_profile, melee_confidence_min) ==
    offsetof(struct bot_combat_profile, melee_confidence_min) ? 1 : -1];
typedef char profile_disengage_check[
    offsetof(struct chupa_halo_bot_combat_profile, disengage_confidence) ==
    offsetof(struct bot_combat_profile, disengage_confidence) ? 1 : -1];
typedef char profile_grenade_min_check[
    offsetof(struct chupa_halo_bot_combat_profile, grenade_min_distance) ==
    offsetof(struct bot_combat_profile, grenade_min_distance) ? 1 : -1];
typedef char profile_grenade_max_check[
    offsetof(struct chupa_halo_bot_combat_profile, grenade_max_distance) ==
    offsetof(struct bot_combat_profile, grenade_max_distance) ? 1 : -1];
typedef char profile_grenade_height_check[
    offsetof(struct chupa_halo_bot_combat_profile, grenade_max_height) ==
    offsetof(struct bot_combat_profile, grenade_max_height) ? 1 : -1];
typedef char profile_advanced_check[
    offsetof(struct chupa_halo_bot_combat_profile, advanced_melee) ==
    offsetof(struct bot_combat_profile, advanced_melee) ? 1 : -1];
typedef char profile_lunge_vulnerable_check[
    offsetof(struct chupa_halo_bot_combat_profile, lunge_vulnerable) ==
    offsetof(struct bot_combat_profile, lunge_vulnerable) ? 1 : -1];

typedef char state_size_check[
    sizeof(struct chupa_halo_bot_combat_state) ==
    sizeof(struct bot_combat_state) ? 1 : -1];
typedef char state_align_check[
    _Alignof(struct chupa_halo_bot_combat_state) ==
    _Alignof(struct bot_combat_state) ? 1 : -1];
typedef char state_last_tick_check[
    offsetof(struct chupa_halo_bot_combat_state, last_tick) ==
    offsetof(struct bot_combat_state, last_tick) ? 1 : -1];
typedef char state_melee_ready_check[
    offsetof(struct chupa_halo_bot_combat_state, melee_ready_tick) ==
    offsetof(struct bot_combat_state, melee_ready_tick) ? 1 : -1];
typedef char state_grenade_ready_check[
    offsetof(struct chupa_halo_bot_combat_state, grenade_ready_tick) ==
    offsetof(struct bot_combat_state, grenade_ready_tick) ? 1 : -1];
typedef char state_melee_retry_check[
    offsetof(struct chupa_halo_bot_combat_state, melee_retry_tick) ==
    offsetof(struct bot_combat_state, melee_retry_tick) ? 1 : -1];
typedef char state_grenade_retry_check[
    offsetof(struct chupa_halo_bot_combat_state, grenade_retry_tick) ==
    offsetof(struct bot_combat_state, grenade_retry_tick) ? 1 : -1];
typedef char state_initialized_check[
    offsetof(struct chupa_halo_bot_combat_state, initialized) ==
    offsetof(struct bot_combat_state, initialized) ? 1 : -1];
typedef char state_was_melee_check[
    offsetof(struct chupa_halo_bot_combat_state, was_melee) ==
    offsetof(struct bot_combat_state, was_melee) ? 1 : -1];
typedef char state_was_grenade_check[
    offsetof(struct chupa_halo_bot_combat_state, was_grenade) ==
    offsetof(struct bot_combat_state, was_grenade) ? 1 : -1];

typedef char inputs_size_check[
    sizeof(struct chupa_halo_bot_combat_inputs) ==
    sizeof(struct bot_combat_inputs) ? 1 : -1];
typedef char inputs_align_check[
    _Alignof(struct chupa_halo_bot_combat_inputs) ==
    _Alignof(struct bot_combat_inputs) ? 1 : -1];
typedef char inputs_tick_check[
    offsetof(struct chupa_halo_bot_combat_inputs, tick) ==
    offsetof(struct bot_combat_inputs, tick) ? 1 : -1];
typedef char inputs_mask_check[
    offsetof(struct chupa_halo_bot_combat_inputs, enabled_mask) ==
    offsetof(struct bot_combat_inputs, enabled_mask) ? 1 : -1];
typedef char inputs_distance_check[
    offsetof(struct chupa_halo_bot_combat_inputs, distance) ==
    offsetof(struct bot_combat_inputs, distance) ? 1 : -1];
typedef char inputs_height_check[
    offsetof(struct chupa_halo_bot_combat_inputs, height_difference) ==
    offsetof(struct bot_combat_inputs, height_difference) ? 1 : -1];
typedef char inputs_confidence_check[
    offsetof(struct chupa_halo_bot_combat_inputs, confidence) ==
    offsetof(struct bot_combat_inputs, confidence) ? 1 : -1];
typedef char inputs_vitality_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_vitality) ==
    offsetof(struct bot_combat_inputs, target_vitality) ? 1 : -1];
typedef char inputs_health_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_health) ==
    offsetof(struct bot_combat_inputs, target_health) ? 1 : -1];
typedef char inputs_target_known_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_known) ==
    offsetof(struct bot_combat_inputs, target_known) ? 1 : -1];
typedef char inputs_target_visible_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_visible) ==
    offsetof(struct bot_combat_inputs, target_visible) ? 1 : -1];
typedef char inputs_target_meleeable_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_meleeable) ==
    offsetof(struct bot_combat_inputs, target_meleeable) ? 1 : -1];
typedef char inputs_reaction_ready_check[
    offsetof(struct chupa_halo_bot_combat_inputs, reaction_ready) ==
    offsetof(struct bot_combat_inputs, reaction_ready) ? 1 : -1];
typedef char inputs_busy_check[
    offsetof(struct chupa_halo_bot_combat_inputs, busy) ==
    offsetof(struct bot_combat_inputs, busy) ? 1 : -1];
typedef char inputs_seated_check[
    offsetof(struct chupa_halo_bot_combat_inputs, seated) ==
    offsetof(struct bot_combat_inputs, seated) ? 1 : -1];
typedef char inputs_passenger_check[
    offsetof(struct chupa_halo_bot_combat_inputs, passenger_fight) ==
    offsetof(struct bot_combat_inputs, passenger_fight) ? 1 : -1];
typedef char inputs_playfighting_check[
    offsetof(struct chupa_halo_bot_combat_inputs, playfighting) ==
    offsetof(struct bot_combat_inputs, playfighting) ? 1 : -1];
typedef char inputs_melee_only_check[
    offsetof(struct chupa_halo_bot_combat_inputs, melee_only) ==
    offsetof(struct bot_combat_inputs, melee_only) ? 1 : -1];
typedef char inputs_melee_weapon_check[
    offsetof(struct chupa_halo_bot_combat_inputs, melee_weapon) ==
    offsetof(struct bot_combat_inputs, melee_weapon) ? 1 : -1];
typedef char inputs_out_of_ammo_check[
    offsetof(struct chupa_halo_bot_combat_inputs, out_of_ammo) ==
    offsetof(struct bot_combat_inputs, out_of_ammo) ? 1 : -1];
typedef char inputs_target_meleeing_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_meleeing) ==
    offsetof(struct bot_combat_inputs, target_meleeing) ? 1 : -1];
typedef char inputs_can_counter_check[
    offsetof(struct chupa_halo_bot_combat_inputs, can_counter) ==
    offsetof(struct bot_combat_inputs, can_counter) ? 1 : -1];
typedef char inputs_target_vulnerable_check[
    offsetof(struct chupa_halo_bot_combat_inputs, target_vulnerable) ==
    offsetof(struct bot_combat_inputs, target_vulnerable) ? 1 : -1];
typedef char inputs_lunge_path_check[
    offsetof(struct chupa_halo_bot_combat_inputs, lunge_path_clear) ==
    offsetof(struct bot_combat_inputs, lunge_path_clear) ? 1 : -1];
typedef char inputs_has_grenade_check[
    offsetof(struct chupa_halo_bot_combat_inputs, has_grenade) ==
    offsetof(struct bot_combat_inputs, has_grenade) ? 1 : -1];
typedef char inputs_grenade_path_check[
    offsetof(struct chupa_halo_bot_combat_inputs, grenade_path_clear) ==
    offsetof(struct bot_combat_inputs, grenade_path_clear) ? 1 : -1];
typedef char inputs_retreat_allowed_check[
    offsetof(struct chupa_halo_bot_combat_inputs, retreat_allowed) ==
    offsetof(struct bot_combat_inputs, retreat_allowed) ? 1 : -1];
typedef char inputs_danger_check[
    offsetof(struct chupa_halo_bot_combat_inputs, danger) ==
    offsetof(struct bot_combat_inputs, danger) ? 1 : -1];

typedef char skill_combat_check[
    offsetof(struct chupa_halo_bot_combat_skill, combat) == 0 ? 1 : -1];
typedef char skill_throws_check[
    offsetof(struct chupa_halo_bot_combat_skill, throws_grenades) ==
    sizeof(struct chupa_halo_bot_combat_profile) ? 1 : -1];
typedef char skill_retreats_check[
    offsetof(struct chupa_halo_bot_combat_skill, retreats) ==
    sizeof(struct chupa_halo_bot_combat_profile) + 1 ? 1 : -1];

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static float random_float(uint32_t *random, int32_t min_sixteenths,
                          int32_t max_sixteenths)
{
    int32_t span = max_sixteenths - min_sixteenths + 1;
    int32_t value = min_sixteenths +
        (int32_t)(next_random(random) % (uint32_t)span);
    return (float)value / 16.0f;
}

static bool same_bits(float a, float b)
{
    uint32_t ua;
    uint32_t ub;
    memcpy(&ua, &a, sizeof ua);
    memcpy(&ub, &b, sizeof ub);
    return ua == ub;
}

static struct chupa_halo_bot_combat_skill abi_skill(
    const struct bot_skill *skill)
{
    struct chupa_halo_bot_combat_skill value;
    memset(&value, 0, sizeof value);
    memcpy(&value.combat, &skill->combat, sizeof value.combat);
    value.throws_grenades = skill->throws_grenades;
    value.retreats = skill->retreats;
    return value;
}

static void assert_same_state(const struct bot_combat_state *reference,
                              const struct chupa_halo_bot_combat_state *abi)
{
    assert(reference->last_tick == abi->last_tick);
    assert(reference->melee_ready_tick == abi->melee_ready_tick);
    assert(reference->grenade_ready_tick == abi->grenade_ready_tick);
    assert(reference->melee_retry_tick == abi->melee_retry_tick);
    assert(reference->grenade_retry_tick == abi->grenade_retry_tick);
    assert(reference->initialized == abi->initialized);
    assert(reference->was_melee == abi->was_melee);
    assert(reference->was_grenade == abi->was_grenade);
}

static void reset_both(struct bot_combat_state *reference,
                       struct chupa_halo_bot_combat_state *abi,
                       int64_t tick, uint32_t delay)
{
    bot_combat_reset(reference, tick, delay);
    chupa_blood_halo_bot_combat_reset(abi, 1, tick, delay);
    assert_same_state(reference, abi);
}

static void observe_both(struct bot_combat_state *reference,
                         struct chupa_halo_bot_combat_state *abi,
                         int64_t tick, bool melee_active, bool grenade_active,
                         uint32_t melee_delay, uint32_t grenade_delay)
{
    bot_combat_observe(reference, tick, melee_active, grenade_active,
        melee_delay, grenade_delay);
    chupa_blood_halo_bot_combat_observe(abi, 1, tick, melee_active,
        grenade_active, melee_delay, grenade_delay);
    assert_same_state(reference, abi);
}

static void retry_both(struct bot_combat_state *reference,
                       struct chupa_halo_bot_combat_state *abi,
                       enum bot_combat_action action, int64_t tick,
                       uint32_t delay)
{
    bot_combat_retry(reference, action, tick, delay);
    chupa_blood_halo_bot_combat_retry(abi, 1, (uint32_t)action, tick, delay);
    assert_same_state(reference, abi);
}

static void evaluate_both(const struct bot_skill *base_c,
                          const struct bot_skill *active_c,
                          const struct bot_combat_state *state_c,
                          const struct chupa_halo_bot_combat_state *state_a,
                          const struct bot_combat_inputs *inputs_c,
                          enum bot_combat_action *action_out,
                          float scores_out[BOT_COMBAT_ACTION_COUNT])
{
    struct chupa_halo_bot_combat_skill base_a = abi_skill(base_c);
    struct chupa_halo_bot_combat_skill active_a = abi_skill(active_c);
    struct chupa_halo_bot_combat_inputs inputs_a;
    float c_scores[BOT_COMBAT_ACTION_COUNT];
    float a_scores[BOT_COMBAT_ACTION_COUNT];
    memset(&inputs_a, 0, sizeof inputs_a);
    memcpy(&inputs_a, inputs_c, sizeof inputs_a);
    memset(a_scores, 0, sizeof a_scores);
    enum bot_combat_action c_action =
        bot_combat_evaluate(base_c, active_c, state_c, inputs_c, c_scores);
    uint32_t a_action = chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, &active_a, 1, state_a, 1, &inputs_a, 1,
        a_scores, BOT_COMBAT_ACTION_COUNT);
    assert((uint32_t)c_action == a_action);
    for (uint32_t index = 0; index < BOT_COMBAT_ACTION_COUNT; ++index) {
        assert(same_bits(c_scores[index], a_scores[index]));
    }
    if (action_out != NULL) {
        *action_out = c_action;
    }
    if (scores_out != NULL) {
        memcpy(scores_out, c_scores, sizeof c_scores);
    }
}

static void test_known_vectors(void)
{
    struct bot_combat_state reference;
    struct chupa_halo_bot_combat_state abi;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);

    reset_both(&reference, &abi, 100, 30);
    assert(abi.initialized && abi.last_tick == 100);
    assert(abi.melee_ready_tick == 100 && abi.grenade_ready_tick == 130);
    assert(abi.melee_retry_tick == 0 && abi.grenade_retry_tick == 0);

    reset_both(&reference, &abi, 100, 30);
    observe_both(&reference, &abi, 105, true, false, 10, 20);
    assert(abi.was_melee && !abi.was_grenade);
    observe_both(&reference, &abi, 108, false, false, 10, 20);
    assert(!abi.was_melee);
    assert(abi.melee_ready_tick == 118);
    observe_both(&reference, &abi, 109, true, true, 10, 20);
    observe_both(&reference, &abi, 110, true, false, 10, 20);
    assert(abi.grenade_ready_tick == 130);
    observe_both(&reference, &abi, 40, false, false, 10, 20);
    assert(abi.last_tick == 40 && abi.melee_ready_tick == 40);
    assert(abi.grenade_ready_tick == 40);

    reset_both(&reference, &abi, 200, 0);
    retry_both(&reference, &abi, BOT_COMBAT_MELEE, 205, 15);
    assert(abi.melee_retry_tick == 220);
    retry_both(&reference, &abi, BOT_COMBAT_MELEE, 206, 5);
    assert(abi.melee_retry_tick == 220);
    retry_both(&reference, &abi, BOT_COMBAT_GRENADE, 206, 5);
    assert(abi.grenade_retry_tick == 211);
    retry_both(&reference, &abi, BOT_COMBAT_FIGHT, 300, 50);
    assert(abi.melee_retry_tick == 220 && abi.grenade_retry_tick == 211);

    reset_both(&reference, &abi, INT64_MAX - 1, 10);
    assert(abi.grenade_ready_tick == INT64_MAX);
    observe_both(&reference, &abi, INT64_MAX, false, false, 0, 0);
    assert(abi.melee_ready_tick == INT64_MAX - 1);
    assert(abi.grenade_ready_tick == INT64_MAX);
    observe_both(&reference, &abi, 0, false, false, 0, 0);
    assert(abi.last_tick == 0 && abi.melee_ready_tick == 0);

    reset_both(&reference, &abi, 0, UINT32_MAX);
    assert(abi.grenade_ready_tick == UINT32_MAX);
    observe_both(&reference, &abi, 0, true, true, UINT32_MAX, UINT32_MAX);
    observe_both(&reference, &abi, 1, false, false, UINT32_MAX, UINT32_MAX);
    assert(abi.melee_ready_tick == (int64_t)UINT32_MAX + 1 &&
           abi.grenade_ready_tick == (int64_t)UINT32_MAX + 1);

    for (uint32_t profile = 0; profile < BOT_PROFILE_COUNT; ++profile) {
        const struct bot_skill *base = &bot_skills[profile];
        const struct bot_skill *active = &bot_skills[profile];
        struct bot_combat_inputs inputs;
        memset(&inputs, 0, sizeof inputs);
        reset_both(&reference, &abi, 0, 0);
        inputs.tick = 0;
        inputs.enabled_mask = BOT_COMBAT_ALL;
        inputs.distance = 2.0f;
        inputs.height_difference = 1.0f;
        inputs.confidence = 0.5f;
        inputs.target_vitality = 0.1f;
        inputs.target_health = 0.5f;
        inputs.target_known = true;
        inputs.target_visible = true;
        inputs.target_meleeable = true;
        inputs.reaction_ready = true;
        inputs.has_grenade = true;
        inputs.grenade_path_clear = true;
        inputs.target_vulnerable = true;
        inputs.lunge_path_clear = true;
        inputs.retreat_allowed = true;
        inputs.danger = true;
        enum bot_combat_action action;
        float scores[BOT_COMBAT_ACTION_COUNT];
        evaluate_both(base, active, &reference, &abi, &inputs, &action, scores);
        assert(action >= BOT_COMBAT_NONE && action <= BOT_COMBAT_AVOID);
        if (action == BOT_COMBAT_MELEE) {
            assert(scores[BOT_COMBAT_MELEE - 1] > 0.0f);
        }
    }

    /* Invalid evaluation inputs still fill scores and return NONE. */
    struct bot_skill base = bot_skills[BOT_PROFILE_MARINE];
    struct bot_skill active = bot_skills[BOT_PROFILE_MARINE];
    struct bot_combat_inputs inputs;
    memset(&inputs, 0, sizeof inputs);
    reset_both(&reference, &abi, 10, 0);
    inputs.tick = 10;
    inputs.enabled_mask = BOT_COMBAT_ALL;
    inputs.distance = 1.0f;
    inputs.height_difference = 0.0f;
    inputs.confidence = 0.5f;
    inputs.target_vitality = 0.5f;
    inputs.target_health = 0.5f;
    inputs.target_known = true;
    inputs.target_visible = true;
    inputs.target_meleeable = true;
    inputs.reaction_ready = true;
    enum bot_combat_action action;
    float scores[BOT_COMBAT_ACTION_COUNT];
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action != BOT_COMBAT_NONE);

    inputs.tick = 9; /* rewound vs state.last_tick */
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    for (uint32_t index = 0; index < BOT_COMBAT_ACTION_COUNT; ++index) {
        assert(scores[index] == 0.0f);
    }

    inputs.tick = -1;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);

    inputs.tick = 10;
    inputs.distance = NAN;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.distance = 1.0f;
    inputs.confidence = INFINITY;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.confidence = 0.5f;
    inputs.height_difference = -INFINITY;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.height_difference = 0.0f;
    inputs.target_vitality = NAN;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.target_vitality = 0.5f;
    inputs.target_health = NAN;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.target_health = 0.5f;
    inputs.distance = -1.0f;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    inputs.distance = 1.0f;

    inputs.enabled_mask = 0;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_NONE);
    for (uint32_t index = 0; index < BOT_COMBAT_ACTION_COUNT; ++index) {
        assert(scores[index] == -2.0f);
    }

    struct bot_combat_state uninitialized_c;
    struct chupa_halo_bot_combat_state uninitialized_a;
    memset(&uninitialized_c, 0, sizeof uninitialized_c);
    memset(&uninitialized_a, 0, sizeof uninitialized_a);
    inputs.enabled_mask = BOT_COMBAT_ALL;
    evaluate_both(&base, &active, &uninitialized_c, &uninitialized_a, &inputs,
        &action, scores);
    assert(action == BOT_COMBAT_NONE);
}

static void test_advanced_melee_and_grenades(void)
{
    struct bot_skill base = bot_skills[BOT_PROFILE_MARINE];
    struct bot_skill active = bot_skills[BOT_PROFILE_MARINE];
    struct bot_combat_state reference;
    struct chupa_halo_bot_combat_state abi;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);
    reset_both(&reference, &abi, 0, 0);

    base.throws_grenades = true;
    base.combat.advanced_melee = true;
    base.combat.lunge_vulnerable = true;
    base.combat.melee_range = 3.0f;
    base.combat.melee_lunge_range = 4.0f;
    base.combat.melee_close_range = 1.5f;
    base.combat.melee_hard_max_range = 3.0f;
    base.combat.melee_confidence_min = 0.4f;
    base.combat.melee_target_health = 0.3f;
    base.combat.vulnerable_vitality = 0.2f;
    base.combat.grenade_min_distance = 8.0f;
    base.combat.grenade_max_distance = 20.0f;
    base.combat.grenade_max_height = 5.0f;
    active.combat.disengage_confidence = 0.6f;
    active.retreats = true;

    struct bot_combat_inputs inputs;
    memset(&inputs, 0, sizeof inputs);
    inputs.tick = 0;
    inputs.enabled_mask = BOT_COMBAT_ALL;
    inputs.distance = 2.0f;
    inputs.height_difference = 1.0f;
    inputs.confidence = 0.5f;
    inputs.target_health = 0.5f;
    inputs.target_vitality = 0.1f;
    inputs.target_known = true;
    inputs.target_visible = true;
    inputs.target_meleeable = true;
    inputs.reaction_ready = true;
    inputs.target_vulnerable = true;
    inputs.lunge_path_clear = true;
    inputs.has_grenade = true;
    inputs.grenade_path_clear = true;
    enum bot_combat_action action;
    float scores[BOT_COMBAT_ACTION_COUNT];
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_MELEE);
    assert(scores[BOT_COMBAT_MELEE - 1] == 1.0f);

    inputs.lunge_path_clear = false;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_MELEE);
    assert(scores[BOT_COMBAT_MELEE - 1] == 0.9f);

    inputs.distance = 9.0f;
    inputs.confidence = 0.5f;
    inputs.target_vulnerable = false;
    inputs.target_health = 0.5f;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_GRENADE);
    assert(scores[BOT_COMBAT_GRENADE - 1] == 0.85f);

    inputs.height_difference = 5.5f;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_FIGHT);
    assert(scores[BOT_COMBAT_GRENADE - 1] == 0.0f);

    /* Counter melee wins regardless of confidence. */
    inputs.distance = 2.0f;
    inputs.height_difference = 0.0f;
    inputs.confidence = 0.1f;
    inputs.target_meleeing = true;
    inputs.can_counter = true;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_MELEE);
    assert(scores[BOT_COMBAT_MELEE - 1] == 1.0f);

    /* Retreat / disengage, seek, danger and disabled exclusions. */
    inputs.target_visible = false;
    inputs.retreat_allowed = true;
    inputs.confidence = 0.5f;
    inputs.danger = true;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_AVOID);
    assert(scores[BOT_COMBAT_AVOID - 1] == 0.9f);
    assert(scores[BOT_COMBAT_DISENGAGE - 1] == 0.7f);
    assert(scores[BOT_COMBAT_SEEK - 1] == 0.1f);

    inputs.danger = false;
    inputs.target_visible = true;
    inputs.enabled_mask = BOT_COMBAT_ALL & ~(1u << (BOT_COMBAT_AVOID - 1));
    inputs.playfighting = true;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_FIGHT);
    assert(scores[BOT_COMBAT_FIGHT - 1] == 2.0f);
    assert(scores[BOT_COMBAT_MELEE - 1] == -2.0f);
    assert(scores[BOT_COMBAT_GRENADE - 1] == -2.0f);
    assert(scores[BOT_COMBAT_DISENGAGE - 1] == -2.0f);
    assert(scores[BOT_COMBAT_AVOID - 1] == -2.0f);

    inputs.playfighting = false;
    inputs.seated = true;
    evaluate_both(&base, &active, &reference, &abi, &inputs, &action, scores);
    assert(action == BOT_COMBAT_FIGHT);
    assert(scores[BOT_COMBAT_FIGHT - 1] == 0.5f);
    assert(scores[BOT_COMBAT_MELEE - 1] == 0.0f);
    assert(scores[BOT_COMBAT_GRENADE - 1] == 0.0f);
    assert(scores[BOT_COMBAT_AVOID - 1] == -2.0f);
}

static void test_boundaries_and_slice_guards(void)
{
    struct bot_skill base = bot_skills[BOT_PROFILE_MARINE];
    struct bot_skill active = bot_skills[BOT_PROFILE_MARINE];
    struct bot_combat_state reference;
    struct chupa_halo_bot_combat_state abi;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);
    reset_both(&reference, &abi, 10, 5);
    struct chupa_halo_bot_combat_state preserved = abi;

    chupa_blood_halo_bot_combat_reset(&preserved, 0, 99, 99);
    chupa_blood_halo_bot_combat_observe(&preserved, 0, 99, true, true, 1, 1);
    chupa_blood_halo_bot_combat_retry(&preserved, 0, BOT_COMBAT_MELEE, 99, 1);
    /* Wrapper rejects negative ticks where the C contract asserts. */
    chupa_blood_halo_bot_combat_reset(&preserved, 1, -1, 99);
    chupa_blood_halo_bot_combat_observe(&preserved, 1, -1, true, true, 1, 1);
    chupa_blood_halo_bot_combat_retry(&preserved, 1, BOT_COMBAT_MELEE, -1, 1);
    assert_same_state(&reference, &preserved);

    struct bot_combat_inputs inputs;
    memset(&inputs, 0, sizeof inputs);
    inputs.tick = 10;
    inputs.enabled_mask = BOT_COMBAT_ALL;
    inputs.distance = 1.0f;
    struct chupa_halo_bot_combat_skill base_a = abi_skill(&base);
    struct chupa_halo_bot_combat_skill active_a = abi_skill(&active);
    struct chupa_halo_bot_combat_inputs inputs_a;
    memset(&inputs_a, 0, sizeof inputs_a);
    memcpy(&inputs_a, &inputs, sizeof inputs_a);
    float sentinel[BOT_COMBAT_ACTION_COUNT];
    for (uint32_t index = 0; index < BOT_COMBAT_ACTION_COUNT; ++index) {
        sentinel[index] = 123.0f + (float)index;
    }
    float unchanged[BOT_COMBAT_ACTION_COUNT];
    memcpy(unchanged, sentinel, sizeof unchanged);

    assert(chupa_blood_halo_bot_combat_evaluate(
        NULL, 0, &active_a, 1, &abi, 1, &inputs_a, 1,
        sentinel, BOT_COMBAT_ACTION_COUNT) == BOT_COMBAT_NONE);
    assert(memcmp(unchanged, sentinel, sizeof sentinel) == 0);
    assert(chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, NULL, 0, &abi, 1, &inputs_a, 1,
        sentinel, BOT_COMBAT_ACTION_COUNT) == BOT_COMBAT_NONE);
    assert(memcmp(unchanged, sentinel, sizeof sentinel) == 0);
    assert(chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, &active_a, 1, NULL, 0, &inputs_a, 1,
        sentinel, BOT_COMBAT_ACTION_COUNT) == BOT_COMBAT_NONE);
    assert(memcmp(unchanged, sentinel, sizeof sentinel) == 0);
    assert(chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, &active_a, 1, &abi, 1, NULL, 0,
        sentinel, BOT_COMBAT_ACTION_COUNT) == BOT_COMBAT_NONE);
    assert(memcmp(unchanged, sentinel, sizeof sentinel) == 0);
    assert(chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, &active_a, 1, &abi, 1, &inputs_a, 1,
        sentinel, BOT_COMBAT_ACTION_COUNT - 1) == BOT_COMBAT_NONE);
    assert(memcmp(unchanged, sentinel, sizeof sentinel) == 0);
    assert(chupa_blood_halo_bot_combat_evaluate(
        &base_a, 1, &active_a, 1, &abi, 1, &inputs_a, 1,
        NULL, 0) == BOT_COMBAT_NONE);
}

static int64_t random_tick(uint32_t *random)
{
    uint32_t selector = next_random(random) % 10;
    uint32_t value = next_random(random);
    switch (selector) {
    case 0: return 0;
    case 1: return (int64_t)(value % 64);
    case 2: return (int64_t)(value % 100000);
    case 3: return INT64_MAX - (int64_t)(value % 128);
    case 4: return INT64_MAX;
    default: return (int64_t)(value & UINT32_C(0x7fffffff));
    }
}

static uint32_t random_delay(uint32_t *random)
{
    uint32_t selector = next_random(random);
    switch (selector % 12) {
    case 0: return UINT32_MAX;
    case 1: return 0;
    case 2: return 1;
    default: return selector % 120;
    }
}

static bool random_bool(uint32_t *random)
{
    return (next_random(random) & 1u) != 0;
}

static void random_skill(uint32_t *random, struct bot_skill *skill)
{
    memset(skill, 0, sizeof *skill);
    skill->name = "random";
    struct bot_combat_profile *profile = &skill->combat;
    profile->melee_close_range = random_float(random, 0, 64);
    profile->melee_range = random_float(random, 0, 64);
    profile->melee_action_range = random_float(random, 0, 64);
    profile->melee_hard_max_range = random_float(random, 0, 64);
    profile->melee_lunge_range = random_float(random, 0, 64);
    profile->vulnerable_vitality = random_float(random, -16, 32);
    profile->melee_target_health = random_float(random, -16, 32);
    profile->melee_confidence_min = random_float(random, -16, 32);
    profile->disengage_confidence = random_float(random, -16, 32);
    profile->grenade_min_distance = random_float(random, 0, 64);
    profile->grenade_max_distance = random_float(random, 0, 64);
    profile->grenade_max_height = random_float(random, 0, 64);
    profile->advanced_melee = random_bool(random);
    profile->lunge_vulnerable = random_bool(random);
    skill->throws_grenades = random_bool(random);
    skill->retreats = random_bool(random);
}

static void random_inputs(uint32_t *random, struct bot_combat_inputs *inputs)
{
    memset(inputs, 0, sizeof *inputs);
    uint32_t tick_selector = next_random(random) % 10;
    int64_t tick;
    if (tick_selector == 0) {
        tick = -1;
    } else if (tick_selector == 1) {
        tick = INT64_MAX;
    } else {
        tick = random_tick(random);
    }
    inputs->tick = tick;
    inputs->enabled_mask = next_random(random) == 0 ? 0 : next_random(random);
    if ((next_random(random) % 3) == 0) {
        inputs->enabled_mask = BOT_COMBAT_ALL;
    }
    inputs->distance = random_float(random, 0, 128);
    inputs->height_difference = random_float(random, -128, 128);
    inputs->confidence = random_float(random, -16, 32);
    inputs->target_vitality = random_float(random, -16, 32);
    inputs->target_health = random_float(random, -16, 32);
    inputs->target_known = random_bool(random);
    inputs->target_visible = random_bool(random);
    inputs->target_meleeable = random_bool(random);
    inputs->reaction_ready = random_bool(random);
    inputs->busy = random_bool(random);
    inputs->seated = random_bool(random);
    inputs->passenger_fight = random_bool(random);
    inputs->playfighting = random_bool(random);
    inputs->melee_only = random_bool(random);
    inputs->melee_weapon = random_bool(random);
    inputs->out_of_ammo = random_bool(random);
    inputs->target_meleeing = random_bool(random);
    inputs->can_counter = random_bool(random);
    inputs->target_vulnerable = random_bool(random);
    inputs->lunge_path_clear = random_bool(random);
    inputs->has_grenade = random_bool(random);
    inputs->grenade_path_clear = random_bool(random);
    inputs->retreat_allowed = random_bool(random);
    inputs->danger = random_bool(random);

    uint32_t invalid = next_random(random) % 53;
    if (invalid == 0) {
        inputs->distance = NAN;
    } else if (invalid == 1) {
        inputs->distance = -1.0f;
    } else if (invalid == 2) {
        inputs->confidence = INFINITY;
    } else if (invalid == 3) {
        inputs->height_difference = -INFINITY;
    } else if (invalid == 4) {
        inputs->target_vitality = NAN;
    } else if (invalid == 5) {
        inputs->target_health = INFINITY;
    }
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    struct bot_combat_state reference;
    struct chupa_halo_bot_combat_state abi;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);
    reset_both(&reference, &abi, 0, 0);
    uint32_t evaluations = 0;
    uint32_t observations = 0;
    uint32_t retries = 0;
    uint32_t resets = 0;

    for (uint32_t iteration = 0; iteration < 4096; ++iteration) {
        uint32_t selector = next_random(&random) % 16;
        if (selector == 0) {
            reset_both(&reference, &abi, random_tick(&random),
                random_delay(&random));
            ++resets;
        } else if (selector <= 3) {
            observe_both(&reference, &abi, random_tick(&random),
                random_bool(&random), random_bool(&random),
                random_delay(&random), random_delay(&random));
            ++observations;
        } else if (selector <= 5) {
            enum bot_combat_action action =
                (enum bot_combat_action)(next_random(&random) % 8);
            retry_both(&reference, &abi, action, random_tick(&random),
                random_delay(&random));
            ++retries;
        } else {
            struct bot_skill base;
            struct bot_skill active;
            struct bot_combat_inputs inputs;
            random_skill(&random, &base);
            random_skill(&random, &active);
            random_inputs(&random, &inputs);
            evaluate_both(&base, &active, &reference, &abi, &inputs,
                NULL, NULL);
            ++evaluations;
            if ((iteration % 29) == 0) {
                /* State must not be mutated by read-only evaluation. */
                assert_same_state(&reference, &abi);
            }
        }
    }
    assert(resets > 100 && observations > 500 && retries > 300);
    assert(evaluations > 1800);
}

int main(void)
{
    test_known_vectors();
    test_advanced_melee_and_grenades();
    test_boundaries_and_slice_guards();
    test_random_differential();
    return 0;
}
