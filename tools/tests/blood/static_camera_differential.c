#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../games/halo_blood/camera/static_camera_abi.h"
#include "../../../games/halo/camera/static_camera.h"

/* cseries.h replaces assert with match_assert; restore an assertion that
 * aborts in both the direct and adapter harnesses. */
#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

char temporary[256];

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream; (void)format;
    return 0;
}

char *csprintf(char *buffer, char *format, ...)
{
    (void)format;
    if (buffer != NULL) buffer[0] = 0;
    return buffer;
}

/* match_assert and match_vassert from the original C body route through
 * display_assert and system_exit; keep them inert but linkable. The
 * validator predicates are inline in real_math.h and stay exercised. */
void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
    (void)information; (void)file; (void)line; (void)fatal;
}

void system_exit(int32_t code)
{
    (void)code;
}

void *csmemset(void *buffer, int32_t c, uint32_t size)
{
    return memset(buffer, c, (size_t)size);
}

void *csmemcpy(void *destination, const void *source, uint32_t size)
{
    return memcpy(destination, source, (size_t)size);
}

int32_t csmemcmp(const void *p1, const void *p2, uint32_t size)
{
    return memcmp(p1, p2, (size_t)size);
}

static const real_vector3d test_zero_vector = { { 0.0f, 0.0f, 0.0f } };
const real_vector3d *global_zero_vector3d = &test_zero_vector;

typedef char point_size_check[
    sizeof(struct chupa_halo_camera_point3) == sizeof(real_point3d) ? 1 : -1];
typedef char point_align_check[
    _Alignof(struct chupa_halo_camera_point3) ==
    _Alignof(real_point3d) ? 1 : -1];
typedef char point_x_check[
    offsetof(struct chupa_halo_camera_point3, x) ==
    offsetof(real_point3d, x) ? 1 : -1];
typedef char point_y_check[
    offsetof(struct chupa_halo_camera_point3, y) ==
    offsetof(real_point3d, y) ? 1 : -1];
typedef char point_z_check[
    offsetof(struct chupa_halo_camera_point3, z) ==
    offsetof(real_point3d, z) ? 1 : -1];
typedef char vector_size_check[
    sizeof(struct chupa_halo_camera_vector3) ==
    sizeof(real_vector3d) ? 1 : -1];
typedef char vector_align_check[
    _Alignof(struct chupa_halo_camera_vector3) ==
    _Alignof(real_vector3d) ? 1 : -1];
typedef char vector_i_check[
    offsetof(struct chupa_halo_camera_vector3, i) ==
    offsetof(real_vector3d, i) ? 1 : -1];
typedef char vector_j_check[
    offsetof(struct chupa_halo_camera_vector3, j) ==
    offsetof(real_vector3d, j) ? 1 : -1];
typedef char vector_k_check[
    offsetof(struct chupa_halo_camera_vector3, k) ==
    offsetof(real_vector3d, k) ? 1 : -1];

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
typedef char command_align_check[
    _Alignof(struct chupa_halo_camera_command) ==
    _Alignof(struct camera_command) ? 1 : -1];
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

#ifdef STATIC_CAMERA_ADAPTER_DIFFERENTIAL

/* Reference fallback was compiled with renamed entry points so the macro
 * adapter can take the public static_camera_new/update names. */
void ref_static_camera_new(
    struct static_camera *camera, real_point3d const *position,
    int32_t location, real_vector3d const *forward,
    real_vector3d const *up, real field_of_view, int32_t timer,
    int32_t flags);
void ref_static_camera_update(
    struct static_camera *camera, void const *action,
    struct camera_command *result);

/* Camera state through initialized has no padding; compare every field byte. */
#define STATIC_CAMERA_STATE_BYTES \
    (offsetof(struct static_camera, initialized) + \
        sizeof(((struct static_camera *)0)->initialized))

static void assert_same_state_bytes(const struct static_camera *reference,
                                    const struct static_camera *actual,
                                    const char *name)
{
    if (memcmp(reference, actual, STATIC_CAMERA_STATE_BYTES) != 0)
    {
        fprintf(stderr, "static camera state mismatch: %s\n", name);
        abort();
    }
}

static void assert_same_command_bytes(const struct camera_command *reference,
                                      const struct camera_command *actual,
                                      const char *name)
{
    if (memcmp(reference, actual, sizeof(struct camera_command)) != 0)
    {
        fprintf(stderr, "static camera command mismatch: %s\n", name);
        abort();
    }
}

static struct camera_command make_random_command(uint32_t *random)
{
    struct camera_command command;
    command.flags = (int32_t)next_random(random);
    command.position.x = random_float(random);
    command.position.y = random_float(random);
    command.position.z = random_float(random);
    command.offset.i = random_float(random);
    command.offset.j = random_float(random);
    command.offset.k = random_float(random);
    command.depth = random_float(random);
    command.field_of_view = random_float(random);
    command.forward.i = random_float(random);
    command.forward.j = random_float(random);
    command.forward.k = random_float(random);
    command.up.i = random_float(random);
    command.up.j = random_float(random);
    command.up.k = random_float(random);
    command.velocity.i = random_float(random);
    command.velocity.j = random_float(random);
    command.velocity.k = random_float(random);
    command.timer = random_float(random);
    return command;
}

static void test_known_adapter_vectors(void)
{
    struct static_camera reference;
    struct static_camera adapter;
    struct camera_command reference_command;
    struct camera_command adapter_command;
    struct camera_command preseed;
    int32_t dummy_action = 0;
    real_point3d position = { { 1.5f, -2.5f, 3.25f } };
    real_vector3d forward = { { 0.0f, 0.0f, 1.0f } };
    real_vector3d up = { { 0.0f, 1.0f, 0.0f } };

    memset(&reference, 0xA5, sizeof reference);
    memset(&adapter, 0xA5, sizeof adapter);
    ref_static_camera_new(&reference, &position, 7, &forward, &up,
        0.9f, 12, 4);
    static_camera_new(&adapter, &position, 7, &forward, &up, 0.9f, 12, 4);
    assert_same_state_bytes(&reference, &adapter, "new");
    assert(adapter.position.x == 1.5f && adapter.position.y == -2.5f &&
        adapter.position.z == 3.25f);
    assert(adapter.location == 7 && adapter.initialized == 0);
    assert(adapter.forward.k == 1.0f && adapter.up.j == 1.0f);
    assert(adapter.field_of_view == 0.9f && adapter.timer == 12 &&
        adapter.flags == 4);

    uint32_t preseed_random = UINT32_C(0x5a5a5a5a);
    preseed = make_random_command(&preseed_random);
    preseed.depth = 5.0f;
    reference_command = preseed;
    adapter_command = preseed;
    /* A null action is tolerated by the C assert floor and ignored by Blood. */
    ref_static_camera_update(&reference, NULL, &reference_command);
    static_camera_update(&adapter, NULL, &adapter_command);
    assert_same_state_bytes(&reference, &adapter, "first update");
    assert_same_command_bytes(&reference_command, &adapter_command,
        "first update");
    assert(adapter.initialized == 1);
    assert(adapter_command.flags == 5);
    assert(adapter_command.position.x == 1.5f &&
        adapter_command.position.y == -2.5f &&
        adapter_command.position.z == 3.25f);
    assert(adapter_command.forward.k == 1.0f &&
        adapter_command.up.j == 1.0f);
    assert(adapter_command.offset.i == 0.0f &&
        adapter_command.offset.j == 0.0f &&
        adapter_command.offset.k == 0.0f);
    assert(adapter_command.velocity.i == 0.0f &&
        adapter_command.velocity.j == 0.0f &&
        adapter_command.velocity.k == 0.0f);
    assert(adapter_command.field_of_view == 0.9f);
    assert(adapter_command.timer == 12.0f);
    assert(adapter_command.depth == 5.0f);

    /* A second update leaves both the camera and result untouched. */
    memset(&reference_command, 0x33, sizeof reference_command);
    reference_command.depth = 2.0f;
    adapter_command = reference_command;
    struct camera_command unchanged_command = reference_command;
    struct static_camera unchanged_camera = reference;
    ref_static_camera_update(&reference, &dummy_action, &reference_command);
    static_camera_update(&adapter, &dummy_action, &adapter_command);
    assert_same_state_bytes(&reference, &adapter, "second update");
    assert_same_command_bytes(&reference_command, &adapter_command,
        "second update");
    assert(memcmp(&adapter, &unchanged_camera, STATIC_CAMERA_STATE_BYTES) == 0);
    assert(memcmp(&adapter_command, &unchanged_command,
        sizeof unchanged_command) == 0);

    /* An already initialized camera skips its first update too. */
    reference.initialized = 1;
    adapter.initialized = 1;
    reference_command = preseed;
    reference_command.depth = 6.5f;
    adapter_command = reference_command;
    unchanged_command = reference_command;
    ref_static_camera_update(&reference, &dummy_action, &reference_command);
    static_camera_update(&adapter, &dummy_action, &adapter_command);
    assert_same_state_bytes(&reference, &adapter, "initialized skip");
    assert_same_command_bytes(&reference_command, &adapter_command,
        "initialized skip");
    assert(memcmp(&adapter_command, &unchanged_command,
        sizeof unchanged_command) == 0);
}

static void test_adapter_boundary_values(void)
{
    static const int32_t flags_values[] = {
        0, 1, -1, INT32_MAX, INT32_MIN,
    };
    static const int32_t timer_values[] = {
        INT32_MIN, -1, 0, 1, 3600, INT32_MAX,
    };
    static const float fov_values[] = {
        -0.0f, 0.001f, 0.5f, 1.5707963f, 1.5707964f,
    };
    static const real_vector3d vectors[] = {
        { { 0.0f, 0.0f, 1.0f } },
        { { 0.0f, 1.0f, 0.0f } },
        { { 1.0f, 0.0f, 0.0f } },
        { { -1.0f, 0.0f, 0.0f } },
        { { 0.5f, 0.5f, 0.5f } },
        { { -5000.0f, 5000.0f, -0.0f } },
        { { 0.0f, 0.0f, 0.0f } },
    };
    static const real_point3d positions[] = {
        { { 0.0f, 0.0f, 0.0f } },
        { { -5000.0f, 5000.0f, 0.0f } },
        { { 5000.0f, -5000.0f, -0.0f } },
    };
    size_t vector_count = sizeof vectors / sizeof vectors[0];
    size_t position_count = sizeof positions / sizeof positions[0];
    for (size_t p = 0; p < position_count; ++p)
    {
        for (size_t f = 0; f < vector_count; ++f)
        {
            for (size_t u = 0; u < vector_count; ++u)
            {
                for (size_t fl = 0;
                     fl < sizeof flags_values / sizeof flags_values[0]; ++fl)
                {
                    for (size_t ti = 0;
                         ti < sizeof timer_values / sizeof timer_values[0];
                         ++ti)
                    {
                        for (size_t fo = 0;
                             fo < sizeof fov_values / sizeof fov_values[0];
                             ++fo)
                        {
                            struct static_camera reference;
                            struct static_camera adapter;
                            struct camera_command reference_command;
                            struct camera_command adapter_command;
                            memset(&reference, 0x5A, sizeof reference);
                            memset(&adapter, 0x5A, sizeof adapter);
                            ref_static_camera_new(&reference, &positions[p],
                                (int32_t)(p * 17 + f),
                                &vectors[f], &vectors[u],
                                fov_values[fo], timer_values[ti],
                                flags_values[fl]);
                            static_camera_new(&adapter, &positions[p],
                                (int32_t)(p * 17 + f),
                                &vectors[f], &vectors[u],
                                fov_values[fo], timer_values[ti],
                                flags_values[fl]);
                            assert_same_state_bytes(&reference, &adapter,
                                "boundary new");
                            memset(&reference_command, 0x55,
                                sizeof reference_command);
                            memset(&adapter_command, 0x55,
                                sizeof adapter_command);
                            ref_static_camera_update(&reference, NULL,
                                &reference_command);
                            static_camera_update(&adapter, NULL,
                                &adapter_command);
                            assert_same_state_bytes(&reference, &adapter,
                                "boundary first update");
                            assert_same_command_bytes(&reference_command,
                                &adapter_command, "boundary first update");
                            assert(adapter_command.flags ==
                                (flags_values[fl] | 1));
                            assert(adapter_command.timer ==
                                (float)timer_values[ti]);
                            memset(&reference_command, 0x2A,
                                sizeof reference_command);
                            memset(&adapter_command, 0x2A,
                                sizeof adapter_command);
                            ref_static_camera_update(&reference, NULL,
                                &reference_command);
                            static_camera_update(&adapter, NULL,
                                &adapter_command);
                            assert_same_state_bytes(&reference, &adapter,
                                "boundary second update");
                            assert_same_command_bytes(&reference_command,
                                &adapter_command, "boundary second update");
                        }
                    }
                }
            }
        }
    }
}

static void test_adapter_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eedc0de);
    for (uint32_t iteration = 0; iteration < 2048; ++iteration)
    {
        struct static_camera reference;
        struct static_camera adapter;
        real_point3d position = {
            { random_float(&random), random_float(&random),
              random_float(&random) } };
        real_vector3d forward = {
            { random_float(&random), random_float(&random),
              random_float(&random) } };
        real_vector3d up = {
            { random_float(&random), random_float(&random),
              random_float(&random) } };
        int32_t location = (int32_t)next_random(&random);
        float field_of_view = random_float(&random);
        int32_t timer = (int32_t)next_random(&random);
        int32_t flags = (int32_t)next_random(&random);
        int32_t dummy_action = 0;

        memset(&reference, 0xA5, sizeof reference);
        memset(&adapter, 0xA5, sizeof adapter);
        if ((next_random(&random) & 1) != 0)
        {
            reference.initialized = 1;
            adapter.initialized = 1;
        }
        ref_static_camera_new(&reference, &position, location, &forward,
            &up, field_of_view, timer, flags);
        static_camera_new(&adapter, &position, location, &forward, &up,
            field_of_view, timer, flags);
        assert_same_state_bytes(&reference, &adapter, "random new");
        assert(adapter.initialized == 0);
        assert(adapter.location == location && adapter.flags == flags);
        assert(adapter.timer == timer &&
            adapter.field_of_view == field_of_view);

        uint8_t start_initialized =
            (uint8_t)(next_random(&random) & 0x80000001);
        if (start_initialized != 0) start_initialized = 1;
        reference.initialized = start_initialized;
        adapter.initialized = start_initialized;

        struct camera_command preseed = make_random_command(&random);
        struct camera_command reference_command = preseed;
        struct camera_command adapter_command = preseed;
        ref_static_camera_update(&reference, &dummy_action,
            &reference_command);
        static_camera_update(&adapter, &dummy_action, &adapter_command);
        assert_same_state_bytes(&reference, &adapter, "random first update");
        assert_same_command_bytes(&reference_command, &adapter_command,
            "random first update");
        if (start_initialized == 0)
        {
            assert(adapter.initialized == 1);
            assert(adapter_command.flags == (flags | 1));
            assert(adapter_command.position.x == position.x &&
                adapter_command.position.y == position.y &&
                adapter_command.position.z == position.z);
            assert(adapter_command.forward.i == forward.i &&
                adapter_command.forward.j == forward.j &&
                adapter_command.forward.k == forward.k);
            assert(adapter_command.up.i == up.i &&
                adapter_command.up.j == up.j &&
                adapter_command.up.k == up.k);
            assert(adapter_command.field_of_view == field_of_view);
            assert(adapter_command.timer == (float)timer);
            assert(adapter_command.offset.i == 0.0f &&
                adapter_command.offset.j == 0.0f &&
                adapter_command.offset.k == 0.0f);
            assert(adapter_command.velocity.i == 0.0f &&
                adapter_command.velocity.j == 0.0f &&
                adapter_command.velocity.k == 0.0f);
            assert(adapter_command.depth == preseed.depth);
        }
        else
        {
            assert(adapter.initialized == 1);
            assert(memcmp(&adapter_command, &preseed,
                sizeof preseed) == 0);
        }

        struct camera_command second_preseed =
            make_random_command(&random);
        reference_command = second_preseed;
        adapter_command = second_preseed;
        struct camera_command unchanged_command = second_preseed;
        ref_static_camera_update(&reference, &dummy_action,
            &reference_command);
        static_camera_update(&adapter, &dummy_action, &adapter_command);
        assert_same_state_bytes(&reference, &adapter, "random second update");
        assert_same_command_bytes(&reference_command, &adapter_command,
            "random second update");
        assert(memcmp(&adapter_command, &unchanged_command,
            sizeof unchanged_command) == 0);
    }
}

int main(void)
{
    test_known_adapter_vectors();
    test_adapter_boundary_values();
    test_adapter_random_differential();
    puts("static_camera adapter differential ok");
    return 0;
}

#else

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
    puts("static_camera differential ok");
    return 0;
}

#endif
