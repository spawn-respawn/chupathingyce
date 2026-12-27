/* Include the untouched implementation to exercise its private channel API. */
#include "../../../games/halo/sound/sound_manager.c"
#include "../../../games/halo_blood/sound/sound_manager_abi.h"
#include <stdlib.h>
#undef fprintf /* The port redirects stdio to the game logger. */

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "playback:%d: %s\n", __LINE__, #expr); abort(); \
} } while (0)

enum { target = 1, capacity = 2, max_events = 4 };
struct event {
    char operation;
    struct sound_permutation *sample;
};
struct trace {
    int count;
    struct event events[max_events];
};
static struct trace calls;
static struct sound_permutation samples[3];
static short device_state;
static boolean cache_hit;

static void record_call(char operation, struct sound_permutation *sample)
{
    CHECK(calls.count < max_events);
    calls.events[calls.count++] = (struct event){operation, sample};
}

static void queue_sample(short index, struct sound_permutation *sample)
{
    CHECK(index == target);
    record_call('Q', sample);
}

static void stop_sample(short index)
{
    CHECK(index == target);
    record_call('S', NULL);
}

static short poll_device(short index)
{
    CHECK(index == target);
    record_call('P', NULL);
    return device_state;
}

void sound_cache_sound_finished(struct sound_permutation *sample)
{
    CHECK(sample != NULL);
    record_call('F', sample);
}

boolean _sound_cache_sound_request(struct sound_permutation *sample,
    boolean block, boolean load, boolean reference)
{
    CHECK(!block && !load && !reference);
    record_call('L', sample);
    return cache_hit;
}

static struct sound_platform_definition reference_platform = {
    .queue_sound_to_channel = queue_sample,
    .stop_channel = stop_sample,
    .get_channel_state = poll_device,
};
static const struct chupa_halo_sound_playback_platform platform = {
    .queue_sound_to_channel = queue_sample,
    .stop_channel = stop_sample,
    .get_channel_state = poll_device,
};
static struct chupa_halo_sound_manager_channel_datum channels[capacity];

static void compare_step(char operation, struct sound_permutation *sample)
{
    const uint64_t host = (uintptr_t)&platform;
    short expected_state = -1;
    calls.count = 0;
    switch (operation) {
    case 'Q': channel_queue_sound(target, sample); break;
    case 'S': channel_stop(target); break;
    case 'P': expected_state = channel_get_state(target); break;
    default: abort();
    }
    const struct trace expected = calls;
    calls.count = 0;
    switch (operation) {
    case 'Q':
        CHECK(chupa_blood_halo_sound_manager_playback_queue(
            host, channels, capacity, target, (uintptr_t)sample));
        break;
    case 'S':
        CHECK(chupa_blood_halo_sound_manager_playback_stop(host, channels, capacity, target));
        break;
    case 'P':
        CHECK(chupa_blood_halo_sound_manager_playback_poll(host, channels, capacity,
            target, sound_manager_globals.ticks_elapsed) == expected_state);
        break;
    default: abort();
    }
    CHECK(calls.count == expected.count);
    for (int i = 0; i < expected.count; ++i) {
        CHECK(calls.events[i].operation == expected.events[i].operation);
        CHECK(calls.events[i].sample == expected.events[i].sample);
    }
    const struct sound_channel_datum *ref = &sound_channels[target];
    CHECK(channels[target].playing_permutation == (uintptr_t)ref->playing_permutation);
    CHECK(channels[target].queued_permutation == (uintptr_t)ref->queued_permutation);
    CHECK(channels[target].estimated_tick_time == ref->estimated_tick_time);
    CHECK(channels[target].pitch == ref->pitch);
    CHECK(channels[target].sound_index == ref->sound_index);
    CHECK(channels[0].estimated_tick_time == 99.f);
}

static void check_playback(void)
{
    sound_manager_globals.channel_count = capacity;
    sound_manager_globals.platform_definition = &reference_platform;
    sound_manager_globals.ticks_elapsed = 0.25f;
    channels[0].estimated_tick_time = 99.f;
    channels[target].pitch = sound_channels[target].pitch = 1.5f;
    channels[target].sound_index = sound_channels[target].sound_index = 42;
    for (short state = 0; state < NUMBER_OF_SOUND_CHANNEL_STATES; ++state) {
        device_state = state;
        for (int hit = 0; hit <= 1; ++hit) {
            cache_hit = hit;
            for (int depth = 0; depth <= 3; ++depth) {
                for (int i = 0; i < depth; ++i) {
                    compare_step('Q', &samples[i]);
                }
                compare_step('P', NULL);
                compare_step('P', NULL);
                compare_step('S', NULL);
            }
        }
    }
    /* Both references must be released even when the two handles are equal. */
    compare_step('Q', &samples[0]);
    compare_step('Q', &samples[0]);
    compare_step('S', NULL);

    calls.count = 0;
    const uint64_t host = (uintptr_t)&platform;
    CHECK(!chupa_blood_halo_sound_manager_playback_queue(
        host, channels, capacity, -1, (uintptr_t)samples));
    CHECK(!chupa_blood_halo_sound_manager_playback_queue(host, channels, capacity, target, 0));
    CHECK(!chupa_blood_halo_sound_manager_playback_stop(host, channels, capacity, capacity));
    CHECK(chupa_blood_halo_sound_manager_playback_poll(host, channels, 0, 0, 1.f) == -1);
    CHECK(calls.count == 0);
}

int main(void)
{
    check_playback();
    for (short flags = 0; flags < 16; ++flags) {
        for (short rate = -1; rate <= 2; ++rate) {
            for (short mode = 0; mode < NUMBER_OF_SOUND_SPATIALIZATION_MODES; ++mode) {
                for (short encoding = 0; encoding < NUMBER_OF_SOUND_ENCODINGS; ++encoding) {
                    for (short codec = 0; codec < NUMBER_OF_SOUND_COMPRESSION_TYPES; ++codec) {
                        CHECK(chupa_blood_halo_sound_manager_valid_for_channel(
                            codec, encoding, rate, mode, flags, false, false, false) ==
                            sound_valid_for_channel(codec, encoding, rate, mode, flags));
                    }
                }
            }
        }
    }
    return 0;
}
