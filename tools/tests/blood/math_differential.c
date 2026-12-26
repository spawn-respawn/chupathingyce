#include "../../../source/math/blood_abi.h"
#include "../../../source/math/integer_bits.h"
#include "../../../source/math/matrix4.h"
#include "../../../source/math/random_lcg.h"
#include "../../../source/math/transform3.h"
#include "../../../source/math/sphere_query.h"

#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

typedef char vec3_abi_size_check[sizeof(struct chupa_vec3) == 12 ? 1 : -1];
typedef char vec3_abi_align_check[_Alignof(struct chupa_vec3) == 4 ? 1 : -1];
typedef char mat3_abi_size_check[sizeof(struct chupa_mat3) == 36 ? 1 : -1];
typedef char mat3_abi_align_check[_Alignof(struct chupa_mat3) == 4 ? 1 : -1];
typedef char transform3_abi_size_check[sizeof(struct chupa_transform3) == 52 ? 1 : -1];
typedef char transform3_abi_align_check[_Alignof(struct chupa_transform3) == 4 ? 1 : -1];
typedef char sphere_result_abi_size_check[sizeof(struct chupa_blood_sphere_result) == 8 ? 1 : -1];
typedef char sphere_result_abi_align_check[_Alignof(struct chupa_blood_sphere_result) == 4 ? 1 : -1];
typedef char sphere_result_abi_offset_check[offsetof(struct chupa_blood_sphere_result, ray_t) == 4 ? 1 : -1];

static uint32_t next_dataset(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static void test_matrix4(void)
{
    uint32_t random = UINT32_C(0x913d7211);
    for (uint32_t iteration = 0; iteration < 1024; ++iteration)
    {
        float a[16], b[16], c_output[16], blood_output[16];
        for (size_t index = 0; index < 16; ++index)
        {
            a[index] = (float)(next_dataset(&random) % 128) - 64.0f;
            b[index] = (float)(next_dataset(&random) % 128) - 64.0f;
        }
        chupa_matrix_product(a, b, c_output);
        chupa_blood_math_matrix4_product(a, 16, b, 16, blood_output, 16);
        assert(memcmp(c_output, blood_output, sizeof c_output) == 0);
    }
}

static void test_sphere_query(void)
{
    const struct chupa_vec3 zero = {0.0f, 0.0f, 0.0f};
    const struct chupa_vec3 start = {-3.0f, 0.0f, 0.0f};
    const struct chupa_vec3 tangent = {-3.0f, 1.0f, 0.0f};
    const struct chupa_vec3 cases[][2] = {
        {start, {4.0f, 0.0f, 0.0f}},
        {start, {2.0f, 0.0f, 0.0f}},
        {tangent, {4.0f, 0.0f, 0.0f}},
        {{-1.0f, 0.0f, 0.0f}, zero},
        {zero, zero},
        {{-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
        {start, {-4.0f, 0.0f, 0.0f}},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; ++index)
    {
        float c_t = -9.0f, blood_t = -9.0f;
        bool c_hit = chupa_sphere_query(cases[index][0], cases[index][1], 1.0f, &c_t);
        struct chupa_blood_sphere_result blood = chupa_blood_math_sphere_query(
            &cases[index][0], &cases[index][1], 1.0f, true);
        assert(c_hit == blood.hit);
        if (c_hit)
            assert(memcmp(&c_t, &blood.ray_t, sizeof c_t) == 0);
        c_hit = chupa_sphere_query(cases[index][0], cases[index][1], 1.0f, NULL);
        blood = chupa_blood_math_sphere_query(&cases[index][0], &cases[index][1], 1.0f, false);
        assert(c_hit == blood.hit);
    }
}

static void test_transform3(void)
{
    const struct chupa_mat3 matrix = {{1.0f, 2.0f, -1.0f}, {0.5f, -2.0f, 3.0f}, {4.0f, 1.5f, 2.0f}};
    const struct chupa_vec3 vector = {2.25f, -3.5f, 0.75f};
    assert(chupa_mat3_determinant(matrix) == chupa_blood_math_mat3_determinant(&matrix));
    struct chupa_vec3 c_vector = chupa_mat3_apply(matrix, vector);
    struct chupa_vec3 blood_vector = chupa_blood_math_mat3_apply(&matrix, &vector);
    assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
    struct chupa_mat3 c_matrix = chupa_mat3_transpose(matrix);
    struct chupa_mat3 blood_matrix = chupa_blood_math_mat3_transpose(&matrix);
    assert(memcmp(&c_matrix, &blood_matrix, sizeof c_matrix) == 0);
    float determinant = chupa_mat3_determinant(matrix);
    c_matrix = chupa_mat3_inverse(matrix, determinant);
    blood_matrix = chupa_blood_math_mat3_inverse(&matrix, determinant);
    assert(memcmp(&c_matrix, &blood_matrix, sizeof c_matrix) == 0);

    const struct chupa_transform3 transform = {matrix, {9.0f, -4.0f, 7.25f}, 1.5f};
    c_vector = chupa_transform3_vector(transform, vector);
    blood_vector = chupa_blood_math_transform3_vector(&transform, &vector);
    assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
    c_vector = chupa_transform3_point(transform, vector);
    blood_vector = chupa_blood_math_transform3_point(&transform, &vector);
    assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
    c_vector = chupa_transform3_inverse_vector(transform, vector);
    blood_vector = chupa_blood_math_transform3_inverse_vector(&transform, &vector);
    assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
    c_vector = chupa_transform3_inverse_point(transform, vector);
    blood_vector = chupa_blood_math_transform3_inverse_point(&transform, &vector);
    assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
    struct chupa_transform3 c_transform = chupa_transform3_inverse(transform);
    struct chupa_transform3 blood_transform = chupa_blood_math_transform3_inverse(&transform);
    assert(memcmp(&c_transform, &blood_transform, sizeof c_transform) == 0);
    const struct chupa_transform3 other = {matrix, {-2.0f, 0.25f, 3.0f}, 0.75f};
    c_transform = chupa_transform3_compose(transform, other);
    blood_transform = chupa_blood_math_transform3_compose(&transform, &other);
    assert(memcmp(&c_transform, &blood_transform, sizeof c_transform) == 0);

    uint32_t random = UINT32_C(0x6d2b79f5);
    for (uint32_t iteration = 0; iteration < 2048; ++iteration)
    {
        struct chupa_mat3 sample = {
            {(float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f},
            {(float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f},
            {(float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f},
        };
        struct chupa_vec3 sample_vector = {
            (float)(next_dataset(&random) % 128) - 64.0f,
            (float)(next_dataset(&random) % 128) - 64.0f,
            (float)(next_dataset(&random) % 128) - 64.0f,
        };
        c_vector = chupa_mat3_apply(sample, sample_vector);
        blood_vector = chupa_blood_math_mat3_apply(&sample, &sample_vector);
        assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
        c_matrix = chupa_mat3_transpose(sample);
        blood_matrix = chupa_blood_math_mat3_transpose(&sample);
        assert(memcmp(&c_matrix, &blood_matrix, sizeof c_matrix) == 0);
        determinant = chupa_mat3_determinant(sample);
        assert(determinant == chupa_blood_math_mat3_determinant(&sample));
        if (determinant != 0.0f)
        {
            c_matrix = chupa_mat3_inverse(sample, determinant);
            blood_matrix = chupa_blood_math_mat3_inverse(&sample, determinant);
            assert(memcmp(&c_matrix, &blood_matrix, sizeof c_matrix) == 0);
        }
        struct chupa_transform3 sampled = {
            sample,
            {(float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f,
             (float)(next_dataset(&random) % 128) - 64.0f},
            (float)(next_dataset(&random) % 32 + 1) / 8.0f,
        };
        c_vector = chupa_transform3_point(sampled, sample_vector);
        blood_vector = chupa_blood_math_transform3_point(&sampled, &sample_vector);
        assert(memcmp(&c_vector, &blood_vector, sizeof c_vector) == 0);
        c_transform = chupa_transform3_inverse(sampled);
        blood_transform = chupa_blood_math_transform3_inverse(&sampled);
        assert(memcmp(&c_transform, &blood_transform, sizeof c_transform) == 0);
        c_transform = chupa_transform3_compose(sampled, transform);
        blood_transform = chupa_blood_math_transform3_compose(&sampled, &transform);
        assert(memcmp(&c_transform, &blood_transform, sizeof c_transform) == 0);
    }
}

int main(void)
{
    test_transform3();
    test_matrix4();
    test_sphere_query();
    uint32_t state = 0;
    for (uint32_t value = 0; value < 1000000; ++value)
    {
        assert(chupa_floor_log2_u32(value) == chupa_blood_math_floor_log2_u32(value));
        assert(chupa_ceil_log2_u32(value) == chupa_blood_math_ceil_log2_u32(value));
        assert(chupa_isqrt_nearest_u32(value) == chupa_blood_math_isqrt_nearest_u32(value));
    }
    const uint32_t edges[] = {0, 1, 2, UINT32_MAX, UINT32_MAX - 1, UINT32_C(0x80000000),
                              UINT32_C(0x7fffffff), UINT32_C(0x55555555), UINT32_C(0xaaaaaaaa)};
    for (size_t edge_index = 0; edge_index < sizeof edges / sizeof edges[0]; ++edge_index)
    {
        assert(chupa_lcg32_advance(edges[edge_index]) == chupa_blood_math_lcg32_advance(edges[edge_index]));
        assert(chupa_floor_log2_u32(edges[edge_index]) == chupa_blood_math_floor_log2_u32(edges[edge_index]));
        assert(chupa_ceil_log2_u32(edges[edge_index]) == chupa_blood_math_ceil_log2_u32(edges[edge_index]));
        assert(chupa_isqrt_nearest_u32(edges[edge_index]) == chupa_blood_math_isqrt_nearest_u32(edges[edge_index]));
    }
    for (uint32_t step = 0; step < 10000000; ++step)
    {
        uint32_t c_state = next_dataset(&state);
        uint32_t blood_state = c_state;
        uint16_t c_sample = chupa_lcg32_next_u16(&c_state);
        uint64_t packed = chupa_blood_math_lcg32_next_u16_packed(blood_state);
        assert(c_state == (uint32_t)(packed >> 32));
        assert(c_sample == (uint16_t)packed);
    }
    return 0;
}
