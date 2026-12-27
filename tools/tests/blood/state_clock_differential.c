#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../../engine/memory/arena.h"
#include "../../../games/halo_blood/state/state_clock_abi.h"
#include "../../../games/halo/state/simulation_clock.h"

struct clock_align_probe { char byte; struct chupa_halo_state_clock value; };
typedef char clock_size_check[sizeof(struct chupa_halo_state_clock) == 24 ? 1 : -1];
typedef char clock_align_check[
    offsetof(struct clock_align_probe, value) == 4 ? 1 : -1];
typedef char clock_reference_size_check[
    sizeof(struct chupa_halo_state_clock) == sizeof(struct chupa_sim_clock) ? 1 : -1];
typedef char clock_local_time_check[
    offsetof(struct chupa_halo_state_clock, local_time) ==
    offsetof(struct chupa_sim_clock, local_time) ? 1 : -1];
typedef char clock_server_time_check[
    offsetof(struct chupa_halo_state_clock, server_time) ==
    offsetof(struct chupa_sim_clock, server_time) ? 1 : -1];
typedef char clock_speed_check[
    offsetof(struct chupa_halo_state_clock, speed) ==
    offsetof(struct chupa_sim_clock, speed) ? 1 : -1];
typedef char clock_leftover_dt_check[
    offsetof(struct chupa_halo_state_clock, leftover_dt) ==
    offsetof(struct chupa_sim_clock, leftover_dt) ? 1 : -1];
typedef char clock_last_elapsed_check[
    offsetof(struct chupa_halo_state_clock, last_local_time_elapsed) ==
    offsetof(struct chupa_sim_clock, last_local_time_elapsed) ? 1 : -1];
typedef char clock_initialized_check[
    offsetof(struct chupa_halo_state_clock, initialized) ==
    offsetof(struct chupa_sim_clock, initialized) ? 1 : -1];
typedef char clock_active_check[
    offsetof(struct chupa_halo_state_clock, active) ==
    offsetof(struct chupa_sim_clock, active) ? 1 : -1];
typedef char clock_paused_check[
    offsetof(struct chupa_halo_state_clock, paused) ==
    offsetof(struct chupa_sim_clock, paused) ? 1 : -1];

static unsigned char arena_storage[256];
static unsigned char reference_slot[CHUPA_CLOCK_BYTES];
static struct chupa_sim_clock *reference_clock;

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

static struct chupa_sim_clock clock_value(int32_t local_time, int32_t server_time,
                                          float speed, float leftover_dt,
                                          int16_t last_local_time_elapsed,
                                          uint8_t initialized, uint8_t active,
                                          uint8_t paused)
{
    struct chupa_sim_clock clock;
    clock.local_time = local_time;
    clock.server_time = server_time;
    clock.speed = speed;
    clock.leftover_dt = leftover_dt;
    clock.last_local_time_elapsed = last_local_time_elapsed;
    clock.initialized = initialized;
    clock.active = active;
    clock.paused = paused;
    return clock;
}

static void reference_set(const struct chupa_sim_clock *clock)
{
    *reference_clock = *clock;
}

static bool abi_valid(const struct chupa_sim_clock *clock)
{
    return chupa_blood_halo_state_clock_valid(
        clock->local_time, clock->server_time, clock->speed, clock->leftover_dt,
        clock->last_local_time_elapsed, clock->initialized, clock->active, clock->paused);
}

static bool abi_encode(const struct chupa_sim_clock *clock,
                       unsigned char *wire, size_t wire_len)
{
    return chupa_blood_halo_state_clock_encode(
        clock->local_time, clock->server_time, clock->speed, clock->leftover_dt,
        clock->last_local_time_elapsed, clock->initialized, clock->active, clock->paused,
        wire, wire_len);
}

static void assert_same_clock(const struct chupa_sim_clock *reference,
                              const struct chupa_halo_state_clock *abi)
{
    assert(reference->local_time == abi->local_time);
    assert(reference->server_time == abi->server_time);
    assert(bits_from_float(reference->speed) == bits_from_float(abi->speed));
    assert(bits_from_float(reference->leftover_dt) == bits_from_float(abi->leftover_dt));
    assert(reference->last_local_time_elapsed == abi->last_local_time_elapsed);
    assert(reference->initialized == abi->initialized);
    assert(reference->active == abi->active);
    assert(reference->paused == abi->paused);
}

static void assert_zero_clock(const struct chupa_halo_state_clock *abi)
{
    assert(abi->local_time == 0 && abi->server_time == 0);
    assert(bits_from_float(abi->speed) == 0 && bits_from_float(abi->leftover_dt) == 0);
    assert(abi->last_local_time_elapsed == 0);
    assert(abi->initialized == 0 && abi->active == 0 && abi->paused == 0);
}

static void test_known_vectors(void)
{
    static const unsigned char expected[4][CHUPA_CLOCK_BYTES] = {
        {0x01, 0x01, 0x00, 0x00, 0x43, 0x4c, 0x4b, 0x31,
         0xef, 0xf4, 0xf2, 0x4c, 0xef, 0xff, 0xff, 0xff,
         0xfd, 0xff, 0x00, 0x00, 0x2a, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x20, 0x40, 0x00, 0x00, 0x80, 0x3e},
        {0x00, 0x00, 0x00, 0x00, 0x43, 0x4c, 0x4b, 0x31,
         0xdc, 0xc3, 0x1e, 0xf2, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0x01, 0x00, 0x01, 0x00, 0x43, 0x4c, 0x4b, 0x31,
         0x3b, 0x09, 0x70, 0x13, 0x78, 0x56, 0x34, 0x12,
         0xff, 0x7f, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff,
         0x00, 0x00, 0xc8, 0x42, 0x00, 0x00, 0x7e, 0x42},
        {0x01, 0x01, 0x01, 0x00, 0x43, 0x4c, 0x4b, 0x31,
         0xf9, 0xcf, 0x56, 0x53, 0x00, 0x00, 0x00, 0x80,
         0x00, 0x80, 0x00, 0x00, 0xff, 0xff, 0xff, 0x7f,
         0x00, 0x00, 0x00, 0x3f, 0x00, 0x00, 0xc7, 0x42},
    };
    const struct chupa_sim_clock cases[4] = {
        clock_value(-17, 42, 2.5f, 0.25f, -3, 1, 1, 0),
        clock_value(0, 0, 0.0f, 0.0f, 0, 0, 0, 0),
        clock_value(0x12345678, -1, 100.0f, 63.5f, 32767, 1, 0, 1),
        clock_value(INT32_MIN, INT32_MAX, 0.5f, 99.5f, INT16_MIN, 1, 1, 1),
    };

    for (size_t index = 0; index < 4; ++index)
    {
        unsigned char wire[CHUPA_CLOCK_BYTES];
        unsigned char reference_wire[CHUPA_CLOCK_BYTES];
        struct chupa_halo_state_clock abi_out;
        struct chupa_sim_clock reference_out;

        assert(abi_valid(&cases[index]));
        memset(wire, 0xa5, sizeof wire);
        assert(abi_encode(&cases[index], wire, sizeof wire));
        assert(memcmp(wire, expected[index], sizeof wire) == 0);

        reference_set(&cases[index]);
        memset(reference_wire, 0xa5, sizeof reference_wire);
        assert(chupa_clock_encode(reference_wire) == 1);
        assert(memcmp(reference_wire, expected[index], sizeof reference_wire) == 0);

        memset(&abi_out, 0xa5, sizeof abi_out);
        assert(chupa_blood_halo_state_clock_decode(
            expected[index], sizeof expected[index], &abi_out, 1));
        assert_same_clock(&cases[index], &abi_out);

        memset(&reference_out, 0xa5, sizeof reference_out);
        assert(chupa_clock_decode(expected[index], &reference_out) == 1);
        assert_same_clock(&reference_out, &abi_out);
    }

    unsigned char extended[CHUPA_CLOCK_BYTES + 1] = {0};
    struct chupa_halo_state_clock out;
    memcpy(extended, expected[0], CHUPA_CLOCK_BYTES);
    memset(&out, 0xa5, sizeof out);
    assert(!chupa_blood_halo_state_clock_decode(
        expected[0], CHUPA_CLOCK_BYTES - 1, &out, 1));
    assert(!chupa_blood_halo_state_clock_decode(
        extended, CHUPA_CLOCK_BYTES + 1, &out, 1));
    assert(!chupa_blood_halo_state_clock_decode(
        expected[0], CHUPA_CLOCK_BYTES, &out, 0));
    assert(!abi_encode(&cases[0], extended, CHUPA_CLOCK_BYTES - 1));
    assert(!abi_encode(&cases[0], extended, CHUPA_CLOCK_BYTES + 1));
}

static void test_validation_boundaries(void)
{
    struct chupa_sim_clock cases[17];
    size_t count = 0;

    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 0, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 1, 1, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 0, 1, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 2, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 1, 2, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 0.0f, 0, 1, 0, 2);
    cases[count++] = clock_value(1, 2, 100.0f, 0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 100.0000076f, 0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, -1.0f, 0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, float_from_bits(0x7f800000u), 0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, float_from_bits(0x7fc00000u), 0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, 100.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, -0.001f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, float_from_bits(0x7f800000u), 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, float_from_bits(0x7fc00000u), 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, -0.0f, -0.0f, 0, 1, 0, 0);
    cases[count++] = clock_value(1, 2, 1.0f, float_from_bits(0x42c7ffffu), 0, 1, 0, 0);

    for (size_t index = 0; index < count; ++index)
    {
        unsigned char reference_wire[CHUPA_CLOCK_BYTES];
        unsigned char wire[CHUPA_CLOCK_BYTES];
        reference_set(&cases[index]);
        memset(reference_wire, 0xa5, sizeof reference_wire);
        int reference_ok = chupa_clock_encode(reference_wire);
        bool abi_ok = abi_valid(&cases[index]);

        assert(abi_ok == (reference_ok != 0));
        memset(wire, 0xa5, sizeof wire);
        assert(abi_encode(&cases[index], wire, sizeof wire) == abi_ok);
        if (abi_ok)
            assert(memcmp(wire, reference_wire, sizeof wire) == 0);
    }
}

static void test_decode_headers_and_corruption(void)
{
    unsigned char zero[CHUPA_CLOCK_BYTES] = {0};
    unsigned char legacy[CHUPA_CLOCK_BYTES] = {0};
    unsigned char corrupted[CHUPA_CLOCK_BYTES];
    struct chupa_halo_state_clock abi_out;
    struct chupa_sim_clock reference_out;

    memset(&abi_out, 0xa5, sizeof abi_out);
    assert(chupa_blood_halo_state_clock_decode(zero, sizeof zero, &abi_out, 1));
    assert_zero_clock(&abi_out);
    memset(&reference_out, 0xa5, sizeof reference_out);
    assert(chupa_clock_decode(zero, &reference_out) == 1);
    assert_same_clock(&reference_out, &abi_out);

    /* Zero header still decodes the historical payload fields. */
    legacy[0] = 1;
    legacy[12] = 42;
    legacy[26] = 0x80;
    legacy[27] = 0x3f;
    memset(&abi_out, 0xa5, sizeof abi_out);
    assert(chupa_blood_halo_state_clock_decode(legacy, sizeof legacy, &abi_out, 1));
    memset(&reference_out, 0xa5, sizeof reference_out);
    assert(chupa_clock_decode(legacy, &reference_out) == 1);
    assert_same_clock(&reference_out, &abi_out);

    const struct chupa_sim_clock sample = clock_value(-17, 42, 2.5f, 0.25f, -3, 1, 1, 0);
    unsigned char base[CHUPA_CLOCK_BYTES];
    reference_set(&sample);
    assert(chupa_clock_encode(base) == 1);

    memcpy(corrupted, base, sizeof corrupted);
    corrupted[4] ^= 1;
    assert(!chupa_blood_halo_state_clock_decode(corrupted, sizeof corrupted, &abi_out, 1));
    assert(chupa_clock_decode(corrupted, &reference_out) == 0);

    memcpy(corrupted, base, sizeof corrupted);
    corrupted[8] ^= 1;
    assert(!chupa_blood_halo_state_clock_decode(corrupted, sizeof corrupted, &abi_out, 1));
    assert(chupa_clock_decode(corrupted, &reference_out) == 0);

    memcpy(corrupted, base, sizeof corrupted);
    memset(corrupted + 4, 0, 8);
    memset(&abi_out, 0xa5, sizeof abi_out);
    assert(chupa_blood_halo_state_clock_decode(corrupted, sizeof corrupted, &abi_out, 1));
    memset(&reference_out, 0xa5, sizeof reference_out);
    assert(chupa_clock_decode(corrupted, &reference_out) == 1);
    assert_same_clock(&sample, &abi_out);
    assert_same_clock(&reference_out, &abi_out);
}

static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static void test_random_differential(void)
{
    static const uint32_t speed_bits[] = {
        0x00000000u, 0x80000000u, 0x3f800000u, 0x42c80000u,
        0x42c80001u, 0x42c7ffffu, 0xbf800000u, 0x7f800000u,
        0xff800000u, 0x7fc00000u, 0x40200000u, 0x00000001u,
        0x3dcccccdU,
    };
    static const uint32_t leftover_bits[] = {
        0x00000000u, 0x80000000u, 0x42c80000u, 0x42c7ffffu,
        0xc2c80000u, 0x7f800000u, 0xff800000u, 0x7fc00000u,
        0x3e800000u, 0x42c60000u, 0x00000001u,
    };
    uint32_t random = UINT32_C(0x1b873593);
    uint32_t accepted = 0;

    for (uint32_t iteration = 0; iteration < 512; ++iteration)
    {
        uint32_t selector = next_random(&random);
        struct chupa_sim_clock sample = clock_value(
            (int32_t)next_random(&random), (int32_t)next_random(&random),
            float_from_bits(speed_bits[selector % (sizeof speed_bits / sizeof speed_bits[0])]),
            float_from_bits(leftover_bits[(selector >> 8) %
                (sizeof leftover_bits / sizeof leftover_bits[0])]),
            (int16_t)next_random(&random),
            (uint8_t)((selector % 17) == 0 ? 2 : ((selector >> 16) & 1)),
            (uint8_t)((selector % 19) == 0 ? 2 : ((selector >> 17) & 1)),
            (uint8_t)((selector % 23) == 0 ? 2 : ((selector >> 18) & 1)));
        unsigned char reference_wire[CHUPA_CLOCK_BYTES];
        unsigned char wire[CHUPA_CLOCK_BYTES];
        unsigned char mutated[CHUPA_CLOCK_BYTES];

        reference_set(&sample);
        memset(reference_wire, 0xa5, sizeof reference_wire);
        int reference_ok = chupa_clock_encode(reference_wire);
        bool abi_ok = abi_valid(&sample);
        assert(abi_ok == (reference_ok != 0));
        memset(wire, 0xa5, sizeof wire);
        assert(abi_encode(&sample, wire, sizeof wire) == abi_ok);

        if (!reference_ok)
            continue;
        ++accepted;
        assert(memcmp(wire, reference_wire, sizeof wire) == 0);

        struct chupa_halo_state_clock abi_out;
        struct chupa_sim_clock reference_out;
        memset(&abi_out, 0xa5, sizeof abi_out);
        assert(chupa_blood_halo_state_clock_decode(
            reference_wire, sizeof reference_wire, &abi_out, 1));
        memset(&reference_out, 0xa5, sizeof reference_out);
        assert(chupa_clock_decode(reference_wire, &reference_out) == 1);
        assert_same_clock(&reference_out, &abi_out);
        assert_same_clock(&sample, &abi_out);

        if ((iteration % 8) != 0)
            continue;
        for (size_t byte = 0; byte < sizeof mutated; ++byte)
        {
            memcpy(mutated, reference_wire, sizeof mutated);
            mutated[byte] ^= 1;
            memset(&abi_out, 0xa5, sizeof abi_out);
            bool abi_decoded = chupa_blood_halo_state_clock_decode(
                mutated, sizeof mutated, &abi_out, 1);
            memset(&reference_out, 0xa5, sizeof reference_out);
            int reference_decoded = chupa_clock_decode(mutated, &reference_out);
            assert(abi_decoded == (reference_decoded != 0));
            if (reference_decoded)
                assert_same_clock(&reference_out, &abi_out);
        }
    }
    assert(accepted > 0);

    for (uint32_t iteration = 0; iteration < 256; ++iteration)
    {
        unsigned char wire[CHUPA_CLOCK_BYTES];
        for (size_t byte = 0; byte < sizeof wire; byte += 4)
        {
            uint32_t value = next_random(&random);
            memcpy(wire + byte, &value, sizeof value);
        }
        if ((iteration % 4) == 0)
            memset(wire + 4, 0, 8);
        struct chupa_halo_state_clock abi_out;
        struct chupa_sim_clock reference_out;
        memset(&abi_out, 0xa5, sizeof abi_out);
        bool abi_decoded = chupa_blood_halo_state_clock_decode(
            wire, sizeof wire, &abi_out, 1);
        memset(&reference_out, 0xa5, sizeof reference_out);
        int reference_decoded = chupa_clock_decode(wire, &reference_out);
        assert(abi_decoded == (reference_decoded != 0));
        if (reference_decoded)
            assert_same_clock(&reference_out, &abi_out);
    }
}

static void test_commit(void)
{
    const struct chupa_sim_clock valid = clock_value(-17, 42, 2.5f, 0.25f, -3, 1, 1, 0);
    const struct chupa_sim_clock replacement = clock_value(9, -9, 1.0f, 0.5f, 7, 1, 0, 0);
    const struct chupa_sim_clock invalid = clock_value(1, 2, 101.0f, 0.0f, 0, 1, 0, 0);
    struct chupa_halo_state_clock state;

    memset(&state, 0xa5, sizeof state);
    assert(chupa_blood_halo_state_clock_commit(
        &state, 1, valid.local_time, valid.server_time, valid.speed, valid.leftover_dt,
        valid.last_local_time_elapsed, valid.initialized, valid.active, valid.paused));
    assert_same_clock(&valid, &state);

    assert(!chupa_blood_halo_state_clock_commit(
        &state, 0, replacement.local_time, replacement.server_time, replacement.speed,
        replacement.leftover_dt, replacement.last_local_time_elapsed,
        replacement.initialized, replacement.active, replacement.paused));
    assert_same_clock(&valid, &state);

    assert(!chupa_blood_halo_state_clock_commit(
        &state, 1, invalid.local_time, invalid.server_time, invalid.speed, invalid.leftover_dt,
        invalid.last_local_time_elapsed, invalid.initialized, invalid.active, invalid.paused));
    assert_same_clock(&valid, &state);

    struct chupa_sim_clock staged = valid;
    reference_set(&replacement);
    chupa_clock_commit(&staged);
    assert_same_clock(reference_clock, &state);
}

int main(void)
{
    struct chupa_arena arena = {arena_storage, sizeof arena_storage, 0};
    reference_clock = chupa_clock_open(&arena, reference_slot);
    assert(reference_clock != NULL);

    test_known_vectors();
    test_validation_boundaries();
    test_decode_headers_and_corruption();
    test_random_differential();
    test_commit();
    return 0;
}
