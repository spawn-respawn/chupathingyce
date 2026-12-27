#ifndef CHUPA_HALO_BOT_COMBAT_ABI_H
#define CHUPA_HALO_BOT_COMBAT_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for combat utility and observed-action cooldown policy. Struct
 * layouts match bot_combat.blood and bot_combat.h / bot_profile.h. Struct
 * slices validate bool bytes on entry; store only 0 or 1. */
enum {
    CHUPA_HALO_BOT_COMBAT_NONE = 0,
    CHUPA_HALO_BOT_COMBAT_FIGHT = 1,
    CHUPA_HALO_BOT_COMBAT_MELEE = 2,
    CHUPA_HALO_BOT_COMBAT_GRENADE = 3,
    CHUPA_HALO_BOT_COMBAT_DISENGAGE = 4,
    CHUPA_HALO_BOT_COMBAT_SEEK = 5,
    CHUPA_HALO_BOT_COMBAT_AVOID = 6,
    CHUPA_HALO_BOT_COMBAT_ACTION_COUNT = 6,
    CHUPA_HALO_BOT_COMBAT_ALL = 63,
};

struct chupa_halo_bot_delay_range {
    float minimum_seconds;
    float maximum_seconds;
};

struct chupa_halo_bot_combat_profile {
    struct chupa_halo_bot_delay_range melee_cooldown;
    struct chupa_halo_bot_delay_range grenade_cooldown;
    float melee_close_range;
    float melee_range;
    float melee_action_range;
    float melee_hard_max_range;
    float melee_lunge_range;
    float vulnerable_vitality;
    float melee_target_health;
    float melee_confidence_min;
    float disengage_confidence;
    float grenade_min_distance;
    float grenade_max_distance;
    float grenade_max_height;
    bool advanced_melee;
    bool lunge_vulnerable;
};

/* Subset of struct bot_skill read by the combat policy. */
struct chupa_halo_bot_combat_skill {
    struct chupa_halo_bot_combat_profile combat;
    bool throws_grenades;
    bool retreats;
};

struct chupa_halo_bot_combat_state {
    int64_t last_tick;
    int64_t melee_ready_tick;
    int64_t grenade_ready_tick;
    int64_t melee_retry_tick;
    int64_t grenade_retry_tick;
    bool initialized;
    bool was_melee;
    bool was_grenade;
};

struct chupa_halo_bot_combat_inputs {
    int64_t tick;
    uint32_t enabled_mask;
    float distance;
    float height_difference;
    float confidence;
    float target_vitality;
    float target_health;
    bool target_known;
    bool target_visible;
    bool target_meleeable;
    bool reaction_ready;
    bool busy;
    bool seated;
    bool passenger_fight;
    bool playfighting;
    bool melee_only;
    bool melee_weapon;
    bool out_of_ammo;
    bool target_meleeing;
    bool can_counter;
    bool target_vulnerable;
    bool lunge_path_clear;
    bool has_grenade;
    bool grenade_path_clear;
    bool retreat_allowed;
    bool danger;
};

void chupa_blood_halo_bot_combat_reset(struct chupa_halo_bot_combat_state *state,
                                       size_t state_len, int64_t tick,
                                       uint32_t initial_grenade_delay);
void chupa_blood_halo_bot_combat_observe(struct chupa_halo_bot_combat_state *state,
                                         size_t state_len, int64_t tick,
                                         bool melee_active, bool grenade_active,
                                         uint32_t melee_delay, uint32_t grenade_delay);
void chupa_blood_halo_bot_combat_retry(struct chupa_halo_bot_combat_state *state,
                                       size_t state_len, uint32_t action,
                                       int64_t tick, uint32_t delay);
uint32_t chupa_blood_halo_bot_combat_evaluate(
    const struct chupa_halo_bot_combat_skill *base, size_t base_len,
    const struct chupa_halo_bot_combat_skill *active, size_t active_len,
    const struct chupa_halo_bot_combat_state *state, size_t state_len,
    const struct chupa_halo_bot_combat_inputs *inputs, size_t inputs_len,
    float *scores, size_t scores_len);

#endif
