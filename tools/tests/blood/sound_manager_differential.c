/* Include the untouched implementation to exercise its private channel API. */
#include "../../../games/halo/sound/sound_manager.c"
#include "../../../games/halo_blood/sound/sound_manager_abi.h"
#include <stdlib.h>
#undef memcpy
#undef fprintf /* The port redirects stdio to the game logger. */

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "sound_manager:%d: %s\n", __LINE__, #expr); abort(); \
} } while (0)

enum { target = 1, capacity = 2, max_events = 16 };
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
    CHECK(!block && load == reference);
    record_call(load ? 'A' : 'L', sample);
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

static void compare_calls(struct trace expected)
{
    CHECK(calls.count == expected.count);
    for (int i = 0; i < expected.count; ++i) {
        CHECK(calls.events[i].operation == expected.events[i].operation);
        CHECK(calls.events[i].sample == expected.events[i].sample);
    }
}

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
    compare_calls(expected);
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

/* Small sparse pools. Each definition has one range with one sample. */
enum { slots = 3 };
static struct sound_datum pool[slots];
static struct sound_definition tags[slots];
static struct sound_pitch_range pitches[slots];
static struct sound_class_definition policies[slots];
static struct chupa_halo_sound_manager_sound_snapshot voices[slots];
static struct chupa_halo_sound_manager_definition definitions[slots];
static struct chupa_halo_sound_manager_voice_range ranges[slots];
static int references[slots];

int halo_linux_sprintf(char *buffer, const char *format, ...)
{
    buffer[0] = 0;
    return 0;
}

uint32_t system_milliseconds(void) { return 0; }
char *tag_get_name(int32_t index) { return "fixture"; }
void error(short priority, const char *format, ...) {}

void *datum_get(struct data_array *data, int32_t index)
{
    CHECK(data == sound_data && index >= 0 && index < slots && pool[index].identifier);
    return &pool[index];
}

void *datum_try_and_get(struct data_array *data, int32_t index)
{
    CHECK(data == looping_sound_data);
    return NULL;
}

void datum_delete(struct data_array *data, int32_t index)
{
    struct sound_datum *sound = datum_get(data, index);
    sound->identifier = 0;
}

int32_t data_next_index(struct data_array *data, int32_t index)
{
    CHECK(data == sound_data);
    for (++index; index < slots; ++index) {
        if (pool[index].identifier) return index;
    }
    return NONE;
}

void *tag_get(int32_t group, int32_t index)
{
    CHECK(group == SOUND_DEFINITION_TAG && index >= 0 && index < slots);
    return &tags[index];
}

struct sound_class_definition *sound_class_get(short index)
{
    CHECK(index >= 0 && index < slots);
    return &policies[index];
}

void *tag_block_get_element_with_size(const struct tag_block *block, int32_t index, int32_t size)
{
    CHECK(index == 0);
    for (int i = 0; i < slots; ++i) {
        if (block == &tags[i].pitch_ranges) return &pitches[i];
        if (block == &pitches[i].permutations) return &samples[i];
    }
    abort();
}

static void spawn_voice(int index, short tag, float distance)
{
    CHECK(!pool[index].identifier && voices[index].definition_index == NONE);
    pool[index] = (struct sound_datum){
        .identifier = 1, .definition_index = tag, .source_identifier = 42,
        .playing_channel_index = NONE,
    };
    voices[index] = (struct chupa_halo_sound_manager_sound_snapshot){
        .definition_index = tag, .source_identifier = 42,
        .playing_channel_index = NONE, .pitch_range_index = tag,
    };
    pool[index].source.spatialization_mode = voices[index].source.spatialization_mode =
        _sound_spatialization_mode_relative;
    pool[index].source.location.position.x = voices[index].source.location.position.x = distance;
    tags[tag].scripting_sound_index = definitions[tag].scripting_sound_index = index;
}

static void frame(int32_t now, short winner)
{
    struct chupa_halo_sound_class_definition classes[slots];
    CHECK(sizeof(classes) == sizeof(policies));
    memcpy(classes, policies, sizeof(classes));
    uint64_t handles[slots];
    for (int i = 0; i < slots; ++i) handles[i] = (uintptr_t)&samples[i];
    sound_manager_globals.render_time = now;
    calls.count = 0;
    prioritize_sounds();
    struct trace expected = calls;
    calls.count = 0;
    chupa_blood_halo_sound_manager_prioritize((uintptr_t)&platform, now,
        channels, capacity, voices, slots, definitions, slots, classes, slots,
        NULL, 0, ranges, slots, handles, slots, NULL, 0, false, false, false, false);
    compare_calls(expected);
    for (int i = 0; i < calls.count; ++i) {
        struct event event = calls.events[i];
        if (event.operation == 'S') continue;
        int *balance = &references[event.sample - samples];
        if (event.operation == 'A' && cache_hit) ++*balance;
        if (event.operation == 'F') CHECK(--*balance >= 0);
    }
    CHECK(channels[0].sound_index == NONE && sound_channels[0].sound_index == NONE);
    CHECK(channels[target].sound_index == winner && sound_channels[target].sound_index == winner);
    CHECK(channels[target].playing_permutation == (uintptr_t)sound_channels[target].playing_permutation);
    for (int i = 0; i < slots; ++i) {
        CHECK((voices[i].definition_index != NONE) == !!pool[i].identifier);
        CHECK(tags[i].scripting_sound_index == definitions[i].scripting_sound_index);
        CHECK(pitches[i].forced_permutation_index == ranges[i].policy.forced_permutation_index);
        CHECK(references[i] == (winner != NONE && pool[winner].definition_index == i));
        if (!pool[i].identifier) continue;
        CHECK(voices[i].start_time == pool[i].start_time);
        CHECK(voices[i].flags == pool[i].flags);
        CHECK(voices[i].playing_channel_index == pool[i].playing_channel_index);
        CHECK(voices[i].source.spatialization_mode == pool[i].source.spatialization_mode);
    }
    /* Model only the handoff to playback, not the full channel update. */
    if (winner != NONE && pool[winner].playing_channel_index == NONE) {
        compare_step('Q', &samples[pool[winner].definition_index]);
        pool[winner].playing_channel_index = voices[winner].playing_channel_index = target;
    }
}

static void check_prioritization(void)
{
    for (int i = 0; i < slots; ++i) {
        voices[i].definition_index = NONE;
        tags[i].sound_class = definitions[i].sound_class = i;
        pitches[i].forced_permutation_index = ranges[i].policy.forced_permutation_index = NONE;
        ranges[i].policy.permutation_count = 1;
        ranges[i].first_permutation = i;
        policies[i] = (struct sound_class_definition){
            .priority = i, .maximum_number_per_definition = 2,
            .maximum_number_per_object = 1, .preemption_time = 10,
        };
    }
    for (int i = 0; i < capacity; ++i) {
        channels[i].sound_index = sound_channels[i].sound_index = NONE;
    }
    channels[target].type_flags = sound_channels[target].type_flags = 1;
    cache_hit = false;
    policies[1].cache_miss_mode = _sound_cache_miss_mode_postpone;
    spawn_voice(0, 0, 1);
    spawn_voice(2, 1, 4);
    frame(10, NONE);
    cache_hit = true;
    frame(20, 2);
    spawn_voice(0, 1, 2);
    frame(29, 2); /* too young */
    spawn_voice(0, 1, 2);
    spawn_voice(1, 2, 8);
    frame(30, 1); /* evict playing voice then steal its replacement's reservation */
    frame(31, 1);
    policies[2].speech = policies[0].speech = true;
    spawn_voice(0, 0, 9);
    pool[0].source.spatialization_mode = voices[0].source.spatialization_mode = 0;
    frame(32, 0); /* same speaker inherits relative positioning despite lower priority */
    CHECK(voices[0].source.spatialization_mode == _sound_spatialization_mode_relative);
    compare_step('S', NULL);
    CHECK(calls.count == 2 && calls.events[0].operation == 'F');
    CHECK(calls.events[0].sample == &samples[0] && --references[0] == 0);
}

int main(void)
{
    check_playback();
    check_prioritization();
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
