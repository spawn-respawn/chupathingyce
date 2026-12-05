#include "../../engine/render/frustum.h"

#include <assert.h>
#include <math.h>

static void test_project(void)
{
	const struct chupa_viewport viewport = {10, 20, 800, 400};
	const struct chupa_perspective_xy centered = {2, 0, 1, 0};
	const struct chupa_perspective_xy shifted = {2, -0.5f, 1, 0.5f};
	struct chupa_render_point2 out = {99, 99};

	assert(chupa_view_project(centered, viewport, (struct chupa_vec3){0, 0, 0}, &out) == CHUPA_BEHIND_EYE);
	assert(out.x == 99 && out.y == 99);
	assert(chupa_view_project(centered, viewport, (struct chupa_vec3){0, 0, 1}, &out) == CHUPA_BEHIND_EYE);
	assert(out.x == 99 && out.y == 99);
	assert(chupa_view_project(centered, viewport, (struct chupa_vec3){0, 0, -2}, &out) == CHUPA_ONSCREEN);
	assert(out.x == 410 && out.y == 220);
	assert(chupa_view_project(centered, viewport, (struct chupa_vec3){-1, 2, -2}, &out) == CHUPA_ONSCREEN);
	assert(out.x == 10 && out.y == 20);
	assert(chupa_view_project(centered, viewport, (struct chupa_vec3){2, -4, -2}, &out) == CHUPA_OFFSCREEN);
	assert(out.x == 2 && out.y == 2);
	assert(chupa_view_project(shifted, viewport, (struct chupa_vec3){0, 0, -2}, &out) == CHUPA_ONSCREEN);
	assert(out.x == 610 && out.y == 320);
}

static void test_culling(void)
{
	const struct chupa_view_box box = {{-2, -2, -2}, {2, 2, 2}};
	const struct chupa_view_plane planes[CHUPA_VIEW_PLANES] = {
		{{-1, 0, 0}, 2}, {{1, 0, 0}, 2}, {{0, -1, 0}, 2}, {{0, 1, 0}, 2},
		{{0, 0, -1}, 2}, {{0, 0, 1}, 2},
	};
	const unsigned reject_only = 1u << 4;
	assert(chupa_view_box_overlaps_sphere(box, (struct chupa_vec3){3, 0, 0}, 1));
	assert(!chupa_view_box_overlaps_sphere(box, (struct chupa_vec3){3.25f, 0, 0}, 1));
	assert(chupa_view_classify_sphere(planes, 0, (struct chupa_vec3){0, 0, 0}, 1) == CHUPA_INSIDE);
	assert(chupa_view_classify_sphere(planes, 0, (struct chupa_vec3){1, 0, 0}, 1) == CHUPA_INTERSECTING);
	assert(chupa_view_classify_sphere(planes, 0, (struct chupa_vec3){3, 0, 0}, 1) == CHUPA_INTERSECTING);
	assert(chupa_view_classify_sphere(planes, 0, (struct chupa_vec3){3.25f, 0, 0}, 1) == CHUPA_CULLED);
	assert(chupa_view_classify_sphere(planes, 0, (struct chupa_vec3){0, 0, -2}, 1) == CHUPA_INTERSECTING);
	assert(chupa_view_classify_sphere(planes, reject_only, (struct chupa_vec3){0, 0, -2}, 1) == CHUPA_INSIDE);
	assert(chupa_view_classify_sphere(planes, reject_only, (struct chupa_vec3){0, 0, -4}, 1) == CHUPA_CULLED);
}

static void test_build(void)
{
	const struct chupa_view_crop crop = {0, -1, 1, 1};
	struct chupa_perspective_xy lens = {0};
	assert(chupa_perspective_from_crop(800, 400, 1, crop, &lens));
	assert(lens.xx == 1 && lens.xz == 1 && lens.yy == 1 && lens.yz == 0);
	assert(!chupa_perspective_from_crop(0, 400, 1, crop, &lens));
	assert(!chupa_perspective_from_crop(800, 400, 1, (struct chupa_view_crop){0}, &lens));
	assert(!chupa_perspective_from_crop(800, 400, NAN, crop, &lens));
	assert(lens.xx == 1 && lens.xz == 1);

	/* Rotate the camera around Z and translate it. Its crop spans
	 * view-space x=0..20 and y=-10..10 at the far plane. */
	const struct chupa_transform3 pose = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}, {3, 4, 5}, 1};
	struct chupa_frustum f;
	assert(chupa_frustum_build(lens, 2, 10, pose, &f));
	assert(f.vertices[0].x == 13 && f.vertices[0].y == 4 && f.vertices[0].z == -5);
	assert(f.vertices[3].x == -7 && f.vertices[3].y == 24 && f.vertices[3].z == -5);
	assert(f.vertices[4].x == 3 && f.vertices[4].y == 4 && f.vertices[4].z == 5);
	assert(f.bounds.min.x == -7 && f.bounds.min.y == 4 && f.bounds.min.z == -5);
	assert(f.bounds.max.x == 13 && f.bounds.max.y == 24 && f.bounds.max.z == 5);
	assert(f.midpoint.x == 3 && f.midpoint.y == 10 && f.midpoint.z == -1);
	assert(chupa_view_classify_sphere(f.planes, 0, f.midpoint, 0.5f) == CHUPA_INSIDE);
	assert(chupa_view_classify_sphere(f.planes, 0, pose.translation, 0.5f) == CHUPA_CULLED);
	assert(chupa_view_classify_sphere(f.planes, 0, (struct chupa_vec3){3, 10, -6}, 0.5f) == CHUPA_CULLED);
	assert(!chupa_frustum_build(lens, 10, 2, pose, &f));
	assert(f.midpoint.z == -1);
	assert(chupa_frustum_build(lens, 0, 10, pose, &f));
	assert(chupa_view_classify_sphere(f.planes, 0, pose.translation, 0) == CHUPA_INTERSECTING);
}

static void test_projection_matrix(void)
{
	const struct chupa_perspective_xy lens = {2, 0.5f, 3, -0.25f};
	float matrix[4][4];
	assert(chupa_perspective_matrix(lens, (struct chupa_view_plane){{0, 0, 1}, -2}, 10, matrix));
	assert(matrix[0][0] == 2 && matrix[1][1] == 3);
	assert(matrix[2][0] == 0.5f && matrix[2][1] == -0.25f && matrix[2][3] == -1);
	assert(-2 * matrix[2][2] + matrix[3][2] == 0);
	assert(-10 * matrix[2][2] + matrix[3][2] == 10);

	/* The tilted plane x/2 + z = -2 maps to clip depth zero. */
	assert(chupa_perspective_matrix(lens, (struct chupa_view_plane){{0.5f, 0, 1}, -2}, 10, matrix));
	assert(fabsf(2 * matrix[0][2] - 3 * matrix[2][2] + matrix[3][2]) < 1e-6f);
	assert(2 * matrix[0][2] - 2 * matrix[2][2] + matrix[3][2] < 0);
	assert(!chupa_perspective_matrix(lens, (struct chupa_view_plane){{1, 0, 0}, -2}, 10, matrix));
	assert(!chupa_perspective_matrix(lens, (struct chupa_view_plane){{0, 0, 1}, -10}, 10, matrix));
	assert(matrix[0][2] < 0);
	assert(chupa_perspective_matrix(lens, (struct chupa_view_plane){{0, 0, 1}, 1}, 10, matrix));
	assert(matrix[2][2] > 0 && matrix[3][2] < 0);
}

int main(void)
{
	test_project();
	test_culling();
	test_build();
	test_projection_matrix();
	return 0;
}
