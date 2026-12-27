#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#include "../../../games/halo/blood/static_camera_abi.h"
#include "../../../games/halo/camera/static_camera.h"

#undef memset
void *csmemset(void *buffer, int32_t c, uint32_t size)
{
    return memset(buffer, c, (size_t)size);
}

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;

typedef char static_camera_size_check[
    sizeof(struct chupa_halo_static_camera) == sizeof(struct static_camera) ? 1 : -1];
typedef char static_camera_align_check[
    _Alignof(struct chupa_halo_static_camera) == _Alignof(struct static_camera) ? 1 : -1];
typedef char static_position_check[
    offsetof(struct chupa_halo_static_camera, position) ==
    offsetof(struct static_camera, position) ? 1 : -1];
typedef char static_location_check[
    offsetof(struct chupa_halo_static_camera, location) ==
    offsetof(struct static_camera, location) ? 1 : -1];
typedef char static_forward_check[
    offsetof(struct chupa_halo_static_camera, forward) ==
    offsetof(struct static_camera, forward) ? 1 : -1];
typedef char static_up_check[
    offsetof(struct chupa_halo_static_camera, up) ==
    offsetof(struct static_camera, up) ? 1 : -1];
typedef char static_fov_check[
    offsetof(struct chupa_halo_static_camera, field_of_view) ==
    offsetof(struct static_camera, field_of_view) ? 1 : -1];
typedef char static_timer_check[
    offsetof(struct chupa_halo_static_camera, timer) ==
    offsetof(struct static_camera, timer) ? 1 : -1];
typedef char static_flags_check[
    offsetof(struct chupa_halo_static_camera, flags) ==
    offsetof(struct static_camera, flags) ? 1 : -1];
typedef char static_initialized_check[
    offsetof(struct chupa_halo_static_camera, initialized) ==
    offsetof(struct static_camera, initialized) ? 1 : -1];
typedef char command_size_check[
    sizeof(struct chupa_halo_camera_command) ==
    sizeof(struct camera_command) ? 1 : -1];
typedef char command_flags_check[
    offsetof(struct chupa_halo_camera_command, flags) ==
    offsetof(struct camera_command, flags) ? 1 : -1];
typedef char command_position_check[
    offsetof(struct chupa_halo_camera_command, position) ==
    offsetof(struct camera_command, position) ? 1 : -1];
typedef char command_offset_check[
    offsetof(struct chupa_halo_camera_command, offset) ==
    offsetof(struct camera_command, offset) ? 1 : -1];
typedef char command_depth_check[
    offsetof(struct chupa_halo_camera_command, depth) ==
    offsetof(struct camera_command, depth) ? 1 : -1];
typedef char command_fov_check[
    offsetof(struct chupa_halo_camera_command, field_of_view) ==
    offsetof(struct camera_command, field_of_view) ? 1 : -1];
typedef char command_forward_check[
    offsetof(struct chupa_halo_camera_command, forward) ==
    offsetof(struct camera_command, forward) ? 1 : -1];
typedef char command_up_check[
    offsetof(struct chupa_halo_camera_command, up) ==
    offsetof(struct camera_command, up) ? 1 : -1];
typedef char command_velocity_check[
    offsetof(struct chupa_halo_camera_command, velocity) ==
    offsetof(struct camera_command, velocity) ? 1 : -1];
typedef char command_timer_check[
    offsetof(struct chupa_halo_camera_command, timer) ==
    offsetof(struct camera_command, timer) ? 1 : -1];

static void assert_same_state(const struct static_camera *reference,
                              const struct chupa_halo_static_camera *abi)
{
    assert(reference->position.x == abi->position.x);
    assert(reference->position.y == abi->position.y);
    assert(reference->position.z == abi->position.z);
    assert(reference->location == abi->location);
    assert(reference->forward.i == abi->forward.i);
    assert(reference->forward.j == abi->forward.j);
    assert(reference->forward.k == abi->forward.k);
    assert(reference->up.i == abi->up.i);
    assert(reference->up.j == abi->up.j);
    assert(reference->up.k == abi->up.k);
    assert(reference->field_of_view == abi->field_of_view);
    assert(reference->timer == abi->timer);
    assert(reference->flags == abi->flags);
    assert(reference->initialized == abi->initialized);
}

static void assert_same_command(const struct camera_command *reference,
                                const struct chupa_halo_camera_command *abi)
{
    assert(reference->flags == abi->flags);
    assert(reference->position.x == abi->position.x);
    assert(reference->position.y == abi->position.y);
    assert(reference->position.z == abi->position.z);
    assert(reference->offset.i == abi->offset.i);
    assert(reference->offset.j == abi->offset.j);
    assert(reference->offset.k == abi->offset.k);
    assert(reference->depth == abi->depth);
    assert(reference->field_of_view == abi->field_of_view);
    assert(reference->forward.i == abi->forward.i);
    assert(reference->forward.j == abi->forward.j);
    assert(reference->forward.k == abi->forward.k);
    assert(reference->up.i == abi->up.i);
    assert(reference->up.j == abi->up.j);
    assert(reference->up.k == abi->up.k);
    assert(reference->velocity.i == abi->velocity.i);
    assert(reference->velocity.j == abi->velocity.j);
    assert(reference->velocity.k == abi->velocity.k);
    assert(reference->timer == abi->timer);
}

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
    int32_t value = (int32_t)(next_random(random) % 20001) - 10000;
    return (float)value / 64.0f;
}

static void test_known_vectors(void)
{
    struct static_camera reference;
    struct chupa_halo_static_camera abi;
    struct camera_command ref_command;
    struct chupa_halo_camera_command abi_command;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);
    memset(&ref_command, 0, sizeof ref_command);
    memset(&abi_command, 0, sizeof abi_command);
    real_point3d position = { { 1.5f, -2.5f, 3.25f } };
    real_vector3d forward = { { 0.0f, 0.0f, 1.0f } };
    real_vector3d up = { { 0.0f, 1.0f, 0.0f } };
    struct chupa_halo_camera_point3 a_position = { 1.5f, -2.5f, 3.25f };
    struct chupa_halo_camera_vector3 a_forward = { 0.0f, 0.0f, 1.0f };
    struct chupa_halo_camera_vector3 a_up = { 0.0f, 1.0f, 0.0f };
    static_camera_new(&reference, &position, 7, &forward, &up, 0.9f, 12, 4);
    chupa_blood_halo_static_camera_new(&abi, 1, &a_position, 1, 7,
        &a_forward, 1, &a_up, 1, 0.9f, 12, 4);
    assert_same_state(&reference, &abi);

    static_camera_update(&reference, NULL, &ref_command);
    chupa_blood_halo_static_camera_update(&abi, 1, &abi_command, 1, 0);
    assert_same_state(&reference, &abi);
    assert_same_command(&ref_command, &abi_command);
    assert(abi.initialized == 1 && abi_command.flags == 5);

    real_point3d alt_position = { { 9.0f, 8.0f, 7.0f } };
    memset(&ref_command, 0, sizeof ref_command);
    memset(&abi_command, 0, sizeof abi_command);
    static_camera_update(&reference, NULL, &ref_command);
    chupa_blood_halo_static_camera_update(&abi, 1, &abi_command, 1, 0);
    assert_same_state(&reference, &abi);
    assert_same_command(&ref_command, &abi_command);
    assert(ref_command.position.x != alt_position.x);

    struct chupa_halo_static_camera untouched = abi;
    chupa_blood_halo_static_camera_new(NULL, 0, &a_position, 1, 7,
        &a_forward, 1, &a_up, 1, 0.9f, 12, 4);
    chupa_blood_halo_static_camera_new(&untouched, 0, &a_position, 1, 7,
        &a_forward, 1, &a_up, 1, 0.9f, 12, 4);
    chupa_blood_halo_static_camera_update(&untouched, 0, &abi_command, 1, 0);
    assert(memcmp(&untouched, &abi, sizeof abi) == 0);
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    struct static_camera reference;
    struct chupa_halo_static_camera abi;
    memset(&reference, 0, sizeof reference);
    memset(&abi, 0, sizeof abi);
    for (uint32_t iteration = 0; iteration < 2048; ++iteration)
    {
        real_point3d position = { { random_float(&random), random_float(&random),
            random_float(&random) } };
        real_vector3d forward = { { random_float(&random), random_float(&random),
            random_float(&random) } };
        real_vector3d up = { { random_float(&random), random_float(&random),
            random_float(&random) } };
        struct chupa_halo_camera_point3 a_position = { position.x, position.y, position.z };
        struct chupa_halo_camera_vector3 a_forward = { forward.i, forward.j, forward.k };
        struct chupa_halo_camera_vector3 a_up = { up.i, up.j, up.k };
        int32_t location = (int32_t)(next_random(&random) & 0x7fffffff);
        float fov = random_float(&random);
        int32_t timer = (int32_t)(next_random(&random) % 10000);
        int32_t flags = (int32_t)(next_random(&random) & 0x7fffffff);
        static_camera_new(&reference, &position, location, &forward, &up,
            fov, timer, flags);
        chupa_blood_halo_static_camera_new(&abi, 1, &a_position, 1, location,
            &a_forward, 1, &a_up, 1, fov, timer, flags);
        assert_same_state(&reference, &abi);
        if ((next_random(&random) % 3) == 0)
        {
            reference.initialized = (boolean)(next_random(&random) & 1);
            abi.initialized = reference.initialized;
        }
        struct camera_command ref_command;
        struct chupa_halo_camera_command abi_command;
        memset(&ref_command, 0, sizeof ref_command);
        memset(&abi_command, 0, sizeof abi_command);
        static_camera_update(&reference, NULL, &ref_command);
        chupa_blood_halo_static_camera_update(&abi, 1, &abi_command, 1, 0);
        assert_same_state(&reference, &abi);
        assert_same_command(&ref_command, &abi_command);
    }
}

int main(void)
{
    test_known_vectors();
    test_random_differential();
    return 0;
}
