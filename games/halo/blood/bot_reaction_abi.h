#ifndef CHUPA_HALO_BOT_REACTION_ABI_H
#define CHUPA_HALO_BOT_REACTION_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C view of reaction state, matching `BotReaction` in bot_reaction.blood
 * and `struct bot_reaction` in games/halo/features/bots/bot_reaction.h.
 * Struct slices validate bool bytes on entry; store only 0 or 1. */
struct chupa_halo_bot_reaction {
    int64_t target_id;
    int64_t last_tick;
    int64_t last_known_tick;
    int64_t last_visible_tick;
    int64_t acquire_ready_tick;
    int64_t visible_ready_tick;
    int64_t tracking_since_tick;
    bool initialized;
    bool known;
    bool visible;
    bool seen;
};

struct chupa_halo_bot_reaction_observation {
    int64_t tick;
    int64_t target_id;
    uint32_t acquire_delay_ticks;
    uint32_t visible_delay_ticks;
    uint32_t memory_ticks;
    bool known;
    bool visible;
};

void chupa_blood_halo_bot_reaction_reset(struct chupa_halo_bot_reaction *state,
                                         size_t state_len);
void chupa_blood_halo_bot_reaction_observe(
    struct chupa_halo_bot_reaction *state, size_t state_len,
    const struct chupa_halo_bot_reaction_observation *observation,
    size_t observation_len);
bool chupa_blood_halo_bot_reaction_can_fire(const struct chupa_halo_bot_reaction *state,
                                            size_t state_len, int64_t tick);

#endif
