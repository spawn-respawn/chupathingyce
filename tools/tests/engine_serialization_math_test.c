#include "../../engine/audio/resample.h"
#include "../../engine/math/transform3.h"
#include "../../engine/physics/bsp2d_query.h"
#include "../../engine/serialization/byte_swap.h"
#include "../../engine/serialization/crc32.h"

#include <assert.h>
#include <string.h>

static void test_crc(void)
{
	const char input[] = "123456789";
	uint32_t crc = chupa_crc32_begin();
	assert(chupa_crc32_update(crc, NULL, 0) == UINT32_MAX);
	crc = chupa_crc32_update(crc, input, 4);
	crc = chupa_crc32_update(crc, input + 4, 5);
	assert(crc == chupa_crc32_update(chupa_crc32_begin(), input, 9));
	assert(crc == UINT32_C(0x340bc6d9));
	assert((crc ^ UINT32_MAX) == UINT32_C(0xcbf43926));
}

static void test_byte_swap(void)
{
	for (size_t width = 2; width <= 8; width *= 2)
	{
		const unsigned char original[] = {99, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 99};
		uint64_t aligned_storage[3];
		unsigned char *bytes = (unsigned char *)&aligned_storage;
		memcpy(bytes, original, sizeof(original));
		assert(chupa_byte_swap_elements(bytes + 1, 2, width));
		for (size_t i = 0; i < width; ++i)
		{
			assert(bytes[1 + i] == original[width - i]);
			assert(bytes[1 + width + i] == original[2 * width - i]);
		}
		assert(bytes[0] == original[0]);
		assert(memcmp(bytes + 1 + 2 * width, original + 1 + 2 * width, sizeof(original) - 1 - 2 * width) == 0);
		assert(chupa_byte_swap_elements(bytes + 1, 2, width));
		assert(!chupa_byte_swap_elements(bytes, 1, 3));
		assert(!chupa_byte_swap_elements(bytes, SIZE_MAX / width + 1, width));
		assert(memcmp(bytes, original, sizeof(original)) == 0);
		assert(!chupa_byte_swap_elements(NULL, 1, width));
		assert(chupa_byte_swap_elements(NULL, 0, width));
	}
}

static void assert_vector(struct chupa_vec3 actual, float x, float y, float z)
{
	assert(actual.x == x && actual.y == y && actual.z == z);
}

static void test_transform(void)
{
	const struct chupa_transform3 a = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}, {10, 20, 30}, 2};
	const struct chupa_transform3 b = {{{1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {3, 2, 1}, -3};
	const struct chupa_vec3 point = {1, 2, 3};
	assert_vector(chupa_mat3_apply(a.basis, point), -2, 1, 3);
	assert_vector(chupa_transform3_vector(a, point), -4, 2, 6);
	assert_vector(chupa_transform3_point(a, point), 6, 22, 36);
	assert(chupa_mat3_determinant(a.basis) == 1.0f);
	assert(chupa_mat3_determinant(b.basis) == -1.0f);
	assert(chupa_mat3_determinant((struct chupa_mat3){0}) == 0.0f);
	const struct chupa_transform3 product = chupa_transform3_compose(a, b);
	assert(product.scale == -6.0f);
	assert_vector(chupa_transform3_point(product, point), 24, 20, 20);
	assert_vector(chupa_transform3_point(chupa_transform3_compose(b, a), point), -15, -106, -65);

	struct chupa_vec3 world_point = chupa_transform3_point(a, point);
	assert_vector(chupa_transform3_inverse_point(a, world_point), 1, 2, 3);
	assert_vector(chupa_transform3_point(chupa_transform3_inverse(a), world_point), 1, 2, 3);
	assert_vector(chupa_transform3_inverse_vector(b, chupa_transform3_vector(b, point)), 1, 2, 3);

	const struct chupa_mat3 general = {{1, 2, 3}, {2, 5, 7}, {0, 4, 5}};
	float determinant = chupa_mat3_determinant(general);
	assert(determinant == 1.0f);
	assert_vector(chupa_mat3_apply(chupa_mat3_inverse(general, determinant),
		chupa_mat3_apply(general, point)), 1, 2, 3);
}

static bool read_node(const void *context, size_t index, struct chupa_bsp2d_node *out)
{
	const struct chupa_bsp2d_node *nodes = context;
	*out = nodes[index];
	return true;
}

static void test_bsp(void)
{
	const struct chupa_bsp2d_node nodes[] = {
		{1, 0, 1, {{CHUPA_BSP2D_EMPTY, 0}, {CHUPA_BSP2D_NODE, 1}}},
		{0, 1, 0, {{CHUPA_BSP2D_NODE, 0}, {CHUPA_BSP2D_LEAF, 17}}},
	};
	const struct chupa_bsp2d_ref root = {CHUPA_BSP2D_NODE, 0};
	struct chupa_bsp2d_ref result = chupa_bsp2d_query(root, 2, 2, 1, 0, read_node, nodes);
	assert(result.kind == CHUPA_BSP2D_LEAF && result.index == 17);
	assert(chupa_bsp2d_query(root, 2, 1, 0, 1, read_node, nodes).kind == CHUPA_BSP2D_EMPTY);
	assert(chupa_bsp2d_query(root, 2, 1, 1, 1, read_node, nodes).kind == CHUPA_BSP2D_INVALID);
	assert(chupa_bsp2d_query(root, 2, 128, 1, -1, read_node, nodes).kind == CHUPA_BSP2D_INVALID);
	assert(chupa_bsp2d_query(root, 1, 2, 1, 1, read_node, nodes).kind == CHUPA_BSP2D_INVALID);
}

static void test_resample(void)
{
	assert(chupa_audio_lerp(-1, 1, 0.25f) == -0.5f);
	assert(chupa_audio_sinc_weight(0, 4, 1, 8.3) == 1.0f);
	assert(chupa_audio_sinc_weight(5, 4, 1, 8.3) == 0.0f);
	float weight = chupa_audio_sinc_weight(0.5, 4, 1, 8.3);
	assert(fabsf(weight - 0.599f) < 0.002f);
	assert(weight == chupa_audio_sinc_weight(-0.5, 4, 1, 8.3));
}

int main(void)
{
	test_crc();
	test_byte_swap();
	test_transform();
	test_bsp();
	test_resample();
	return 0;
}
