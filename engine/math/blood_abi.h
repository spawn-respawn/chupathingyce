/* Blood-owned math ABI. Public engine APIs remain in their C headers.
 * Aggregate inputs are borrowed pointers valid for the synchronous call; Blood
 * does not retain them. Aggregate results use the verified C by-value ABI. */
#ifndef CHUPA_MATH_BLOOD_ABI_H
#define CHUPA_MATH_BLOOD_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "transform3_types.h"

#ifdef __cplusplus // NOLINT(no-reserved-identifiers): standard C++ linkage macro
extern "C" {
#endif

uint32_t chupa_blood_math_lcg32_advance(uint32_t state);
uint64_t chupa_blood_math_lcg32_next_u16_packed(uint32_t state);
uint32_t chupa_blood_math_floor_log2_u32(uint32_t value);
uint32_t chupa_blood_math_ceil_log2_u32(uint32_t value);
uint32_t chupa_blood_math_isqrt_nearest_u32(uint32_t value);
float chupa_blood_math_mat3_determinant(const struct chupa_mat3 *matrix);
struct chupa_vec3 chupa_blood_math_mat3_apply(const struct chupa_mat3 *matrix, const struct chupa_vec3 *vector);
struct chupa_mat3 chupa_blood_math_mat3_transpose(const struct chupa_mat3 *matrix);
struct chupa_mat3 chupa_blood_math_mat3_inverse(const struct chupa_mat3 *matrix, float determinant);
struct chupa_vec3 chupa_blood_math_transform3_vector(const struct chupa_transform3 *transform, const struct chupa_vec3 *vector);
struct chupa_vec3 chupa_blood_math_transform3_point(const struct chupa_transform3 *transform, const struct chupa_vec3 *point);
struct chupa_vec3 chupa_blood_math_transform3_inverse_vector(const struct chupa_transform3 *transform, const struct chupa_vec3 *vector);
struct chupa_vec3 chupa_blood_math_transform3_inverse_point(const struct chupa_transform3 *transform, const struct chupa_vec3 *point);
struct chupa_blood_sphere_result { bool hit; float ray_t; };
struct chupa_blood_sphere_result chupa_blood_math_sphere_query(
    const struct chupa_vec3 *offset, const struct chupa_vec3 *direction,
    float radius, bool return_parameter);
struct chupa_transform3 chupa_blood_math_transform3_inverse(const struct chupa_transform3 *transform);
struct chupa_transform3 chupa_blood_math_transform3_compose(const struct chupa_transform3 *a, const struct chupa_transform3 *b);
void chupa_blood_math_matrix4_product(const float *a, size_t a_len, const float *b, size_t b_len,
    float *output, size_t output_len);

#ifdef __cplusplus // NOLINT(no-reserved-identifiers): standard C++ linkage macro
}
#endif

#endif
