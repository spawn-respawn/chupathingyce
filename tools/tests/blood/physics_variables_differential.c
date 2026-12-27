#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "cseries.h"
#include "../../../games/halo_blood/physics/physics_variables_abi.h"
#include "../../../games/halo/physics/physics_variables.h"

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

typedef char speed_parameters_size_check[
    sizeof(struct chupa_halo_physics_variable_speed_parameters) ==
    sizeof(struct physics_variable_speed_parameters) ? 1 : -1];
typedef char speed_parameters_align_check[
    _Alignof(struct chupa_halo_physics_variable_speed_parameters) ==
    _Alignof(struct physics_variable_speed_parameters) ? 1 : -1];
typedef char speed_parameters_positive_check[
    offsetof(struct chupa_halo_physics_variable_speed_parameters, positive_scale) ==
    offsetof(struct physics_variable_speed_parameters, positive_scale) ? 1 : -1];

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static float random_float(uint32_t *random)
{
    int32_t value = (int32_t)(next_random(random) % 8001) - 4000;
    return (float)value / 64.0f;
}

static void assert_same_float(float reference, float abi, const char *label)
{
    (void)label;
    assert(reference == abi);
}

static void test_known_vectors(void)
{
    struct physics_variable_speed_parameters parameters =
        { 10.0f, 10.0f, 2.0f, 4.0f };
    struct chupa_halo_physics_variable_speed_parameters abi_parameters =
        { 10.0f, 10.0f, 2.0f, 4.0f };
    float c_speed = 0.0f;
    float a_speed = 0.0f;
    physics_variable_speed_update(&c_speed, &parameters, 1.0f);
    chupa_blood_halo_physics_variable_speed_update(&a_speed, 1,
        &abi_parameters, 1, 1.0f);
    assert_same_float(c_speed, a_speed, "speed-up");

    bool c_seek = physics_variable_speed_update_seek(&c_speed, &parameters,
        1.0f, 1.0f);
    uint8_t a_seek = chupa_blood_halo_physics_variable_speed_update_seek(
        &a_speed, 1, &abi_parameters, 1, 1.0f, 1.0f);
    assert(c_seek == a_seek);
    assert_same_float(c_speed, a_speed, "speed-seek");

    float c_position = 5.0f;
    float a_position = 5.0f;
    float limits[2] = { 10.0f, 0.0f };
    physics_variable_position_update(&c_position, limits, 0, 7.0f);
    chupa_blood_halo_physics_variable_position_update(&a_position, 1,
        limits, 2, 0, 7.0f);
    assert_same_float(c_position, a_position, "position");
    c_position = 5.0f;
    a_position = 5.0f;
    physics_variable_position_update(&c_position, limits, 1, 7.0f);
    chupa_blood_halo_physics_variable_position_update(&a_position, 1,
        limits, 2, 1, 7.0f);
    assert_same_float(c_position, a_position, "position-wrap");

    c_position = 5.0f;
    a_position = 5.0f;
    c_seek = physics_variable_position_update_seek(&c_position, limits, 1,
        1.0f, 3.0f);
    a_seek = chupa_blood_halo_physics_variable_position_update_seek(
        &a_position, 1, limits, 2, 1, 1.0f, 3.0f);
    assert(c_seek == a_seek);
    assert_same_float(c_position, a_position, "position-seek");

    float c_velocity[6] = { 10.0f, 0.0f, 20.0f, 20.0f, 2.0f, 4.0f };
    c_position = 5.0f;
    a_position = 5.0f;
    float c_range = 1.0f;
    float a_range = 1.0f;
    physics_variable_update(&c_position, &c_range, c_velocity, 0, 1.0f);
    chupa_blood_halo_physics_variable_update(&a_position, 1, &a_range, 1,
        c_velocity, 6, 0, 1.0f);
    assert_same_float(c_position, a_position, "update-position");
    assert_same_float(c_range, a_range, "update-range");
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eed0f11);
    for (uint32_t iteration = 0; iteration < 4096; ++iteration)
    {
        struct physics_variable_speed_parameters parameters;
        parameters.positive_scale = random_float(&random);
        parameters.negative_scale = random_float(&random);
        parameters.acceleration = random_float(&random);
        parameters.deceleration = random_float(&random);
        struct chupa_halo_physics_variable_speed_parameters abi_parameters = {
            parameters.positive_scale, parameters.negative_scale,
            parameters.acceleration, parameters.deceleration,
        };
        float c_speed = random_float(&random);
        float a_speed = c_speed;
        float delta = random_float(&random);
        physics_variable_speed_update(&c_speed, &parameters, delta);
        chupa_blood_halo_physics_variable_speed_update(&a_speed, 1,
            &abi_parameters, 1, delta);
        assert_same_float(c_speed, a_speed, "random-speed");

        float c_speed2 = random_float(&random);
        float a_speed2 = c_speed2;
        float target_speed = random_float(&random);
        delta = random_float(&random);
        bool c_seek = physics_variable_speed_update_seek(&c_speed2,
            &parameters, target_speed, delta);
        uint8_t a_seek = chupa_blood_halo_physics_variable_speed_update_seek(
            &a_speed2, 1, &abi_parameters, 1, target_speed, delta);
        assert(c_seek == a_seek);
        assert_same_float(c_speed2, a_speed2, "random-speed-seek");

        float limits[2] = { random_float(&random),
            random_float(&random) };
        uint8_t wrap = (uint8_t)(next_random(&random) & 1);
        float position = random_float(&random);
        float c_position = position;
        float a_position = position;
        delta = random_float(&random);
        physics_variable_position_update(&c_position, limits, wrap, delta);
        chupa_blood_halo_physics_variable_position_update(&a_position, 1,
            limits, 2, wrap, delta);
        assert_same_float(c_position, a_position, "random-position");

        float seek_target = random_float(&random);
        c_position = position;
        a_position = position;
        delta = random_float(&random);
        c_seek = physics_variable_position_update_seek(&c_position, limits,
            wrap, seek_target, delta);
        a_seek = chupa_blood_halo_physics_variable_position_update_seek(
            &a_position, 1, limits, 2, wrap, seek_target, delta);
        assert(c_seek == a_seek);
        assert_same_float(c_position, a_position, "random-position-seek");

        float velocity[6];
        for (uint32_t index = 0; index < 6; ++index)
            velocity[index] = random_float(&random);
        if ((next_random(&random) % 7) == 0)
        {
            velocity[0] = limits[0];
            velocity[1] = limits[1];
        }
        float c_position2 = random_float(&random);
        float a_position2 = c_position2;
        float c_range = random_float(&random);
        float a_range = c_range;
        uint8_t update_velocity = wrap;
        delta = random_float(&random);
        physics_variable_update(&c_position2, &c_range, velocity,
            update_velocity, delta);
        chupa_blood_halo_physics_variable_update(&a_position2, 1, &a_range, 1,
            velocity, 6, update_velocity, delta);
        assert_same_float(c_position2, a_position2, "random-update-position");
        assert_same_float(c_range, a_range, "random-update-range");

        float c_position3 = random_float(&random);
        float a_position3 = c_position3;
        float c_range3 = random_float(&random);
        float a_range3 = c_range3;
        float update_target = random_float(&random);
        delta = random_float(&random);
        c_seek = physics_variable_update_seek(&c_position3, &c_range3,
            velocity, update_velocity, update_target, delta);
        a_seek = chupa_blood_halo_physics_variable_update_seek(&a_position3, 1,
            &a_range3, 1, velocity, 6, update_velocity, update_target, delta);
        assert(c_seek == a_seek);
        assert_same_float(c_position3, a_position3, "random-update-seek-position");
        assert_same_float(c_range3, a_range3, "random-update-seek-range");
    }
}

int main(void)
{
    test_known_vectors();
    test_random_differential();
    return 0;
}
