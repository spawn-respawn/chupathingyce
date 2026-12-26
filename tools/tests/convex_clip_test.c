#include "../../source/math/convex_clip.h"

#include <assert.h>
#include <string.h>

static const float square[4][3] = {{-1, -1, 2}, {1, -1, 2}, {1, 1, 2}, {-1, 1, 2}};
static const struct chupa_clip_plane3 right = {1, 0, 0, 0};

static void test_crossing(void)
{
	const float expected[4][3] = {{0, -1, 2}, {1, -1, 2}, {1, 1, 2}, {0, 1, 2}};
	unsigned char unaligned[sizeof(expected) + 1];
	float in_place[4][3];
	bool clipped;

	assert(chupa_convex_clip3(square, 4, right, unaligned + 1, 4, 0.001f, false, &clipped) == 4);
	assert(clipped && memcmp(unaligned + 1, expected, sizeof(expected)) == 0);
	memcpy(in_place, square, sizeof(square));
	assert(chupa_convex_clip3(in_place, 4, right, in_place, 4, 0.001f, false, NULL) == 4);
	assert(memcmp(in_place, expected, sizeof(expected)) == 0);
}

static void test_classification_and_merge(void)
{
	const struct chupa_clip_plane3 coplanar = {0, 0, 1, 2};
	const struct chupa_clip_plane3 behind = {0, 0, 1, 3};
	const struct chupa_clip_plane3 front = {0, 0, 1, 1};
	const float touches[4][3] = {{-1, -1, 0}, {0, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
	float output[4][3];
	bool clipped = true;

	assert(chupa_convex_clip3(square, 4, coplanar, output, 4, 0.001f, false, &clipped) == 0);
	assert(!clipped);
	assert(chupa_convex_clip3(square, 4, coplanar, output, 4, 0.001f, true, NULL) == 4);
	assert(memcmp(output, square, sizeof(square)) == 0);
	assert(chupa_convex_clip3(square, 4, behind, output, 4, 0.001f, true, NULL) == 0);
	assert(chupa_convex_clip3(square, 4, front, output, 4, 0.001f, false, NULL) == 4);
	assert(memcmp(output, square, sizeof(square)) == 0);
	assert(chupa_convex_clip3(touches, 4, right, output, 4, 0.001f, false, &clipped) == 3);
	assert(clipped && output[0][0] == 0.f && output[1][0] == 1.f && output[2][0] == 0.f);
}

static void test_capacity(void)
{
	const float triangle[3][3] = {{-1, 0, 0}, {1, -1, 0}, {1, 1, 0}};
	float output[4][3] = {{0}, {0}, {0}, {9, 9, 9}};
	bool clipped;

	/* The clipped triangle needs four vertices. On exhaustion restore the
	 * input, provided there is room for that, without touching the guard. */
	assert(chupa_convex_clip3(triangle, 3, right, output, 3, 0.001f, false, &clipped) == CHUPA_CLIP_NO_SPACE);
	assert(clipped && memcmp(output, triangle, sizeof(triangle)) == 0);
	assert(chupa_convex_clip3(square, 4, right, output, 3, 0.001f, false, NULL) == CHUPA_CLIP_NO_SPACE);
	assert(output[3][0] == 9.f);
	assert(chupa_convex_clip3(square, 2, right, output, 4, 0.001f, false, NULL) == CHUPA_CLIP_NO_SPACE);
	assert(chupa_convex_clip3(square, CHUPA_CLIP_VERTICES_MAX + 1, right, output, 4, 0.001f, false, NULL)
		== CHUPA_CLIP_NO_SPACE);
}

int main(void)
{
	test_crossing();
	test_classification_and_merge();
	test_capacity();
	return 0;
}
