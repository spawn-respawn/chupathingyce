#include "../../source/core/sort.h"
#include "../../source/math/integer_bits.h"
#include "../../source/math/random_lcg.h"
#include "../../source/math/sphere_query.h"
#include "../../source/memory/fixed_array.h"

#include <assert.h>

static void test_random(void)
{
	uint32_t state = 0;
	const uint32_t expected[] = {0x3c6ef35f, 0x47502932, 0xd1ccf6e9, 0xaaf95334};
	for (size_t index = 0; index < sizeof expected / sizeof expected[0]; ++index)
	{
		uint16_t sample = chupa_lcg32_next_u16(&state);
		assert(state == expected[index]);
		assert(sample == expected[index] >> 16);
	}
	assert(chupa_lcg32_advance(UINT32_MAX) == UINT32_C(1012239698));
}

static void test_sphere(void)
{
	const struct chupa_vec3 start = {-3, 0, 0};
	const struct chupa_vec3 direction = {4, 0, 0};
	float t = -1;

	assert(chupa_sphere_query(start, direction, 1, &t) && t == 0.5f);
	assert(chupa_sphere_query(start, direction, 1, NULL));
	assert(!chupa_sphere_query(start, (struct chupa_vec3){2, 0, 0}, 1, NULL));
	assert(chupa_sphere_query(start, (struct chupa_vec3){2, 0, 0}, 1, &t) && t == 1);
	assert(chupa_sphere_query(start, (struct chupa_vec3){1, 0, 0}, 1, &t) && t == 2);
	assert(!chupa_sphere_query((struct chupa_vec3){-3, 1, 0}, direction, 1, &t) && t == 2);
	assert(!chupa_sphere_query(start, (struct chupa_vec3){-4, 0, 0}, 1, &t) && t == 2);
	assert(chupa_sphere_query((struct chupa_vec3){-1, 0, 0}, direction, 1, &t) && t == 0);
	assert(chupa_sphere_query((struct chupa_vec3){0, 0, 0}, (struct chupa_vec3){0, 0, 0}, 1, &t) && t == 0);
	assert(!chupa_sphere_query(start, (struct chupa_vec3){0, 0, 0}, 1, &t));
}

static void test_fixed_array(void)
{
	uint16_t storage[] = {0xffff, 0xffff, 0xffff, 0xffff};
	struct chupa_fixed_array array = {storage, 3, sizeof storage[0], 0, 0xff};

	assert(chupa_fixed_array_resize(&array, 2));
	assert(array.count == 2 && !storage[0] && !storage[1] && storage[2] == 0xffff);
	storage[0] = 7;
	storage[1] = 9;
	assert(chupa_fixed_array_resize(&array, 3));
	storage[2] = 11;
	assert(!chupa_fixed_array_resize(&array, 4));
	assert(!chupa_fixed_array_erase(&array, 3));
	assert(array.count == 3 && storage[0] == 7 && storage[1] == 9 && storage[2] == 11);

	assert(chupa_fixed_array_erase(&array, 1));
	assert(array.count == 2 && storage[0] == 7 && storage[1] == 11 && storage[2] == 0xffff);
	assert(chupa_fixed_array_erase(&array, 1));
	assert(array.count == 1 && storage[0] == 7 && storage[1] == 0xffff);
	assert(chupa_fixed_array_resize(&array, 0));
	assert(array.count == 0 && storage[0] == 0xffff && storage[3] == 0xffff);
	assert(!chupa_fixed_array_erase(&array, 0));
	assert(!chupa_fixed_array_resize(&(struct chupa_fixed_array){storage, SIZE_MAX, 2, 0, 0}, 1));
	assert(!chupa_fixed_array_resize(&(struct chupa_fixed_array){storage, 3, 0, 0, 0}, 1));
	assert(storage[0] == 0xffff);
}

static void test_integer_bits(void)
{
	assert(chupa_floor_log2_u32(0) == 0 && chupa_ceil_log2_u32(0) == 0);
	assert(chupa_floor_log2_u32(1) == 0 && chupa_ceil_log2_u32(1) == 0);
	for (unsigned bit = 1; bit < 32; ++bit)
	{
		uint32_t power = UINT32_C(1) << bit;
		assert(chupa_floor_log2_u32(power - 1) == bit - 1);
		assert(chupa_floor_log2_u32(power) == bit);
		assert(chupa_ceil_log2_u32(power) == bit);
		assert(chupa_ceil_log2_u32(power + 1) == bit + 1);
	}
	assert(chupa_ceil_log2_u32(UINT32_MAX) == 32);
	for (uint32_t root = 0; root <= UINT16_MAX; ++root)
	{
		uint32_t square = root * root;
		assert(chupa_isqrt_nearest_u32(square) == root);
		assert(chupa_isqrt_nearest_u32(square + root) == root);
		assert(chupa_isqrt_nearest_u32(square + root + 1) == root + 1);
	}
	assert(chupa_isqrt_nearest_u32(UINT32_MAX) == 65536);
}

struct sort_record
{
	int key;
	unsigned id;
};

static bool record_after(const void *left, const void *right, void *context)
{
	const struct sort_record *a = left, *b = right;
	return *(const bool *)context ? a->key < b->key : a->key > b->key;
}

static void test_sort(void)
{
	bool reverse = false;
	struct sort_record records[11];
	const unsigned legacy_equal[] = {1, 2, 3, 9, 10, 6, 7, 8, 4, 0, 5};
	assert(chupa_sort(NULL, 0, sizeof records[0], record_after, &reverse));
	assert(!chupa_sort(records, SIZE_MAX, sizeof records[0], record_after, &reverse));
	assert(!chupa_sort(records, 11, 0, record_after, &reverse));
	for (unsigned index = 0; index < 11; ++index)
		records[index] = (struct sort_record){0, index};
	assert(chupa_sort(records, 11, sizeof records[0], record_after, &reverse));
	for (unsigned index = 0; index < 11; ++index)
		assert(records[index].id == legacy_equal[index]);

	for (unsigned index = 0; index < 11; ++index)
		records[index] = (struct sort_record){(int)(index % 5) - 2, index};
	reverse = true;
	assert(chupa_sort(records, 11, sizeof records[0], record_after, &reverse));
	unsigned seen = 0;
	for (unsigned index = 0; index < 11; ++index)
	{
		assert(records[index].id < 11);
		assert(records[index].key == (int)(records[index].id % 5) - 2);
		assert(index == 0 || records[index - 1].key >= records[index].key);
		seen |= 1u << records[index].id;
	}
	assert(seen == (1u << 11) - 1);
}

int main(void)
{
	test_integer_bits();
	test_sort();
	test_random();
	test_sphere();
	test_fixed_array();
	return 0;
}
