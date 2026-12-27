#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../../../games/halo_blood/features/bots/bot_reaction_abi.h"
#include "../../../games/halo/features/bots/bot_reaction.h"

typedef char reaction_size_check[
    sizeof(struct chupa_halo_bot_reaction) == sizeof(struct bot_reaction) ? 1 : -1];
typedef char reaction_align_check[
    _Alignof(struct chupa_halo_bot_reaction) == _Alignof(struct bot_reaction) ? 1 : -1];
typedef char reaction_target_id_check[
    offsetof(struct chupa_halo_bot_reaction, target_id) ==
    offsetof(struct bot_reaction, target_id) ? 1 : -1];
typedef char reaction_last_tick_check[
    offsetof(struct chupa_halo_bot_reaction, last_tick) ==
    offsetof(struct bot_reaction, last_tick) ? 1 : -1];
typedef char reaction_last_known_check[
    offsetof(struct chupa_halo_bot_reaction, last_known_tick) ==
    offsetof(struct bot_reaction, last_known_tick) ? 1 : -1];
typedef char reaction_last_visible_check[
    offsetof(struct chupa_halo_bot_reaction, last_visible_tick) ==
    offsetof(struct bot_reaction, last_visible_tick) ? 1 : -1];
typedef char reaction_acquire_check[
    offsetof(struct chupa_halo_bot_reaction, acquire_ready_tick) ==
    offsetof(struct bot_reaction, acquire_ready_tick) ? 1 : -1];
typedef char reaction_visible_check[
    offsetof(struct chupa_halo_bot_reaction, visible_ready_tick) ==
    offsetof(struct bot_reaction, visible_ready_tick) ? 1 : -1];
typedef char reaction_tracking_check[
    offsetof(struct chupa_halo_bot_reaction, tracking_since_tick) ==
    offsetof(struct bot_reaction, tracking_since_tick) ? 1 : -1];
typedef char reaction_initialized_check[
    offsetof(struct chupa_halo_bot_reaction, initialized) ==
    offsetof(struct bot_reaction, initialized) ? 1 : -1];
typedef char reaction_known_check[
    offsetof(struct chupa_halo_bot_reaction, known) ==
    offsetof(struct bot_reaction, known) ? 1 : -1];
typedef char reaction_visible_flag_check[
    offsetof(struct chupa_halo_bot_reaction, visible) ==
    offsetof(struct bot_reaction, visible) ? 1 : -1];
typedef char reaction_seen_check[
    offsetof(struct chupa_halo_bot_reaction, seen) ==
    offsetof(struct bot_reaction, seen) ? 1 : -1];

typedef char observation_size_check[
    sizeof(struct chupa_halo_bot_reaction_observation) ==
    sizeof(struct bot_reaction_observation) ? 1 : -1];
typedef char observation_align_check[
    _Alignof(struct chupa_halo_bot_reaction_observation) ==
    _Alignof(struct bot_reaction_observation) ? 1 : -1];
typedef char observation_tick_check[
    offsetof(struct chupa_halo_bot_reaction_observation, tick) ==
    offsetof(struct bot_reaction_observation, tick) ? 1 : -1];
typedef char observation_target_check[
    offsetof(struct chupa_halo_bot_reaction_observation, target_id) ==
    offsetof(struct bot_reaction_observation, target_id) ? 1 : -1];
typedef char observation_acquire_check[
    offsetof(struct chupa_halo_bot_reaction_observation, acquire_delay_ticks) ==
    offsetof(struct bot_reaction_observation, acquire_delay_ticks) ? 1 : -1];
typedef char observation_visible_check[
    offsetof(struct chupa_halo_bot_reaction_observation, visible_delay_ticks) ==
    offsetof(struct bot_reaction_observation, visible_delay_ticks) ? 1 : -1];
typedef char observation_memory_check[
    offsetof(struct chupa_halo_bot_reaction_observation, memory_ticks) ==
    offsetof(struct bot_reaction_observation, memory_ticks) ? 1 : -1];
typedef char observation_known_check[
    offsetof(struct chupa_halo_bot_reaction_observation, known) ==
    offsetof(struct bot_reaction_observation, known) ? 1 : -1];
typedef char observation_visible_flag_check[
    offsetof(struct chupa_halo_bot_reaction_observation, visible) ==
    offsetof(struct bot_reaction_observation, visible) ? 1 : -1];

static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static struct bot_reaction_observation c_observation(
    int64_t tick, int64_t target, uint32_t acquire, uint32_t visible_delay,
    uint32_t memory, bool known, bool visible)
{
    struct bot_reaction_observation value;
    value.tick = tick;
    value.target_id = target;
    value.acquire_delay_ticks = acquire;
    value.visible_delay_ticks = visible_delay;
    value.memory_ticks = memory;
    value.known = known;
    value.visible = visible;
    return value;
}

static struct chupa_halo_bot_reaction_observation abi_observation(
    int64_t tick, int64_t target, uint32_t acquire, uint32_t visible_delay,
    uint32_t memory, bool known, bool visible)
{
    struct chupa_halo_bot_reaction_observation value;
    value.tick = tick;
    value.target_id = target;
    value.acquire_delay_ticks = acquire;
    value.visible_delay_ticks = visible_delay;
    value.memory_ticks = memory;
    value.known = known;
    value.visible = visible;
    return value;
}

static void assert_same_state(const struct bot_reaction *reference,
                              const struct chupa_halo_bot_reaction *abi)
{
    assert(reference->target_id == abi->target_id);
    assert(reference->last_tick == abi->last_tick);
    assert(reference->last_known_tick == abi->last_known_tick);
    assert(reference->last_visible_tick == abi->last_visible_tick);
    assert(reference->acquire_ready_tick == abi->acquire_ready_tick);
    assert(reference->visible_ready_tick == abi->visible_ready_tick);
    assert(reference->tracking_since_tick == abi->tracking_since_tick);
    assert(reference->initialized == abi->initialized);
    assert(reference->known == abi->known);
    assert(reference->visible == abi->visible);
    assert(reference->seen == abi->seen);
}

static void reset_both(struct bot_reaction *reference,
                       struct chupa_halo_bot_reaction *abi)
{
    bot_reaction_reset(reference);
    chupa_blood_halo_bot_reaction_reset(abi, 1);
    assert_same_state(reference, abi);
}

static void observe_both(struct bot_reaction *reference,
                         struct chupa_halo_bot_reaction *abi,
                         int64_t tick, int64_t target, uint32_t acquire,
                         uint32_t visible_delay, uint32_t memory,
                         bool known, bool visible)
{
    struct bot_reaction_observation c_value =
        c_observation(tick, target, acquire, visible_delay, memory, known, visible);
    struct chupa_halo_bot_reaction_observation abi_value =
        abi_observation(tick, target, acquire, visible_delay, memory, known, visible);
    bot_reaction_observe(reference, &c_value);
    chupa_blood_halo_bot_reaction_observe(abi, 1, &abi_value, 1);
    assert_same_state(reference, abi);
}

static bool can_fire_both(const struct bot_reaction *reference,
                          const struct chupa_halo_bot_reaction *abi, int64_t tick)
{
    bool c_value = bot_reaction_can_fire(reference, tick);
    bool abi_value = chupa_blood_halo_bot_reaction_can_fire(abi, 1, tick);
    assert(c_value == abi_value);
    return abi_value;
}

static void test_known_vectors(void)
{
    struct bot_reaction reference = {0};
    struct chupa_halo_bot_reaction abi = {0};

    reset_both(&reference, &abi);
    assert(reference.target_id == -1 && abi.target_id == -1);
    assert(!reference.initialized && !reference.known && !reference.visible &&
           !reference.seen);
    assert(!can_fire_both(&reference, &abi, 0));

    observe_both(&reference, &abi, 0, 100, 10, 15, 30, true, true);
    assert(!can_fire_both(&reference, &abi, 14));
    assert(can_fire_both(&reference, &abi, 15));
    observe_both(&reference, &abi, 5, 100, 10, 15, 30, true, false);
    assert(!can_fire_both(&reference, &abi, 16));
    observe_both(&reference, &abi, 6, 100, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == 10 && abi.visible_ready_tick == 15);
    assert(!can_fire_both(&reference, &abi, 14));
    assert(can_fire_both(&reference, &abi, 15));
    observe_both(&reference, &abi, 16, 100, 10, 15, 30, true, false);
    observe_both(&reference, &abi, 17, 100, 10, 15, 30, true, true);
    assert(can_fire_both(&reference, &abi, 17));
    assert(abi.tracking_since_tick == 17);
    observe_both(&reference, &abi, 18, 100, 10, 15, 30, true, false);
    observe_both(&reference, &abi, 47, 100, 10, 15, 30, true, true);
    assert(!can_fire_both(&reference, &abi, 47));
    assert(abi.visible_ready_tick == 62);

    reset_both(&reference, &abi);
    observe_both(&reference, &abi, 10, 100, 10, 15, 30, true, false);
    observe_both(&reference, &abi, 30, 100, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == 20 && abi.visible_ready_tick == 45);
    assert(!can_fire_both(&reference, &abi, 30));
    observe_both(&reference, &abi, 45, 100, 10, 15, 30, true, true);
    assert(can_fire_both(&reference, &abi, 45));
    observe_both(&reference, &abi, 46, 101, 10, 15, 30, true, true);
    assert(!can_fire_both(&reference, &abi, 46));
    assert(abi.acquire_ready_tick == 56 && abi.visible_ready_tick == 61);
    observe_both(&reference, &abi, 47, -1, 10, 15, 30, false, false);
    observe_both(&reference, &abi, 48, 101, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == 56 && abi.visible_ready_tick == 61);
    observe_both(&reference, &abi, 49, -1, 10, 15, 30, false, true);
    assert(!can_fire_both(&reference, &abi, 100));
    observe_both(&reference, &abi, 90, 101, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == 100 && abi.visible_ready_tick == 105);
    observe_both(&reference, &abi, 91, 100, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == 101);

    reset_both(&reference, &abi);
    observe_both(&reference, &abi, 100, 10, 10, 15, 0, true, true);
    observe_both(&reference, &abi, 101, 10, 10, 15, 0, true, false);
    observe_both(&reference, &abi, 102, 10, 10, 15, 0, true, true);
    assert(abi.visible_ready_tick == 117);
    observe_both(&reference, &abi, 0, 10, 10, 15, 0, true, true);
    assert(abi.acquire_ready_tick == 10 && abi.visible_ready_tick == 15);
    assert(!can_fire_both(&reference, &abi, -1));
    observe_both(&reference, &abi, INT64_MAX - 1, 11, 10, 15, 30, true, true);
    assert(abi.acquire_ready_tick == INT64_MAX &&
           abi.visible_ready_tick == INT64_MAX);
    assert(can_fire_both(&reference, &abi, INT64_MAX));
    reset_both(&reference, &abi);
    assert(!can_fire_both(&reference, &abi, INT64_MAX));
    observe_both(&reference, &abi, 0, 12, 0, 0, 0, true, true);
    assert(can_fire_both(&reference, &abi, 0));
}

static void test_boundaries_and_slice_guards(void)
{
    struct bot_reaction reference = {0};
    struct chupa_halo_bot_reaction abi = {0};

    reset_both(&reference, &abi);
    observe_both(&reference, &abi, 0, 1, UINT32_MAX, UINT32_MAX, UINT32_MAX,
                 true, true);
    assert(abi.acquire_ready_tick == UINT32_MAX &&
           abi.visible_ready_tick == UINT32_MAX);
    assert(!can_fire_both(&reference, &abi, 0));
    assert(can_fire_both(&reference, &abi, UINT32_MAX));
    assert(can_fire_both(&reference, &abi, INT64_MAX));

    reset_both(&reference, &abi);
    observe_both(&reference, &abi, INT64_MAX, 7, 1, 1, 30, true, true);
    assert(abi.acquire_ready_tick == INT64_MAX &&
           abi.visible_ready_tick == INT64_MAX);
    assert(can_fire_both(&reference, &abi, INT64_MAX));
    observe_both(&reference, &abi, INT64_MAX, 7, 0, 0, 30, true, true);
    assert(can_fire_both(&reference, &abi, INT64_MAX));

    struct chupa_halo_bot_reaction untouched = abi;
    struct chupa_halo_bot_reaction_observation observation =
        abi_observation(5, 99, 10, 15, 30, true, true);
    chupa_blood_halo_bot_reaction_reset(&untouched, 0);
    assert_same_state(&reference, &untouched);
    struct chupa_halo_bot_reaction preserved = abi;
    chupa_blood_halo_bot_reaction_observe(&preserved, 0, &observation, 1);
    chupa_blood_halo_bot_reaction_observe(&preserved, 1, &observation, 0);
    assert_same_state(&reference, &preserved);
    assert(!chupa_blood_halo_bot_reaction_can_fire(&preserved, 0, INT64_MAX));

    /* Negative observation ticks are outside the C reference contract
     * (asserted there); the Blood wrapper rejects them without resetting. */
    struct chupa_halo_bot_reaction negative = abi;
    struct chupa_halo_bot_reaction_observation bad_tick =
        abi_observation(-1, 99, 10, 15, 30, true, true);
    chupa_blood_halo_bot_reaction_observe(&negative, 1, &bad_tick, 1);
    assert_same_state(&reference, &negative);
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eed1234);
    struct bot_reaction reference = {0};
    struct chupa_halo_bot_reaction abi = {0};
    reset_both(&reference, &abi);
    uint32_t observed = 0;

    for (uint32_t iteration = 0; iteration < 1024; ++iteration)
    {
        uint32_t selector = next_random(&random);
        uint32_t tick_bits = next_random(&random);
        int64_t tick;
        switch (selector % 8) {
        case 0: tick = 0; break;
        case 1: tick = (int64_t)(tick_bits % 64); break;
        case 2: tick = (int64_t)(tick_bits % 100000); break;
        case 3: tick = INT64_MAX - (int64_t)(tick_bits % 128); break;
        case 4: tick = INT64_MAX; break;
        default: tick = (int64_t)(tick_bits & UINT32_C(0x7fffffff)); break;
        }
        int64_t target_selector = (int64_t)(next_random(&random) % 12);
        int64_t target = target_selector == 0 ? -1 :
            (target_selector <= 6 ? target_selector * 100 : (int64_t)next_random(&random));
        uint32_t delay_selector = next_random(&random);
        uint32_t acquire = delay_selector % 16 == 0 ? UINT32_MAX :
            (delay_selector % 16 == 1 ? 0 : delay_selector % 50);
        uint32_t visible_selector = next_random(&random);
        uint32_t visible_delay = visible_selector % 16 == 0 ? UINT32_MAX :
            (visible_selector % 16 == 1 ? 0 : visible_selector % 50);
        uint32_t memory_selector = next_random(&random);
        uint32_t memory = memory_selector % 16 == 0 ? UINT32_MAX :
            (memory_selector % 16 == 1 ? 0 : memory_selector % 80);
        bool known = (next_random(&random) % 4) != 0;
        bool visible = (next_random(&random) % 3) != 0;
        if ((selector & 7) == 0) visible = false;
        if ((selector & 15) == 1) known = false;

        if ((selector % 97) == 0) {
            reset_both(&reference, &abi);
        } else {
            observe_both(&reference, &abi, tick, target, acquire, visible_delay,
                         memory, known, visible);
            ++observed;
        }
        if ((iteration % 7) == 0) {
            int64_t probes[] = {-1, 0, tick, tick + 1, tick + 45, INT64_MAX};
            for (size_t probe = 0;
                 probe < sizeof probes / sizeof probes[0]; ++probe)
                (void)can_fire_both(&reference, &abi, probes[probe]);
        }
    }
    assert(observed > 900);
}

int main(void)
{
    test_known_vectors();
    test_boundaries_and_slice_guards();
    test_random_differential();
    return 0;
}
