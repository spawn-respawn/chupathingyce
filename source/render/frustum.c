#ifdef CHUPA_BLOOD_RENDER
#include "frustum.h"
#include "blood_abi.h"
#include <math.h>

bool chupa_perspective_from_crop(float width, float height, float half_fov_tangent,
	struct chupa_view_crop crop, struct chupa_perspective_xy *out)
{
	if (!out) return false;
	struct chupa_blood_lens_result result =
		chupa_blood_render_perspective_from_crop(width, height, half_fov_tangent, &crop);
	if (!result.ok) return false;
	*out = (struct chupa_perspective_xy){result.xx, result.xz, result.yy, result.yz};
	return true;
}

bool chupa_perspective_matrix(struct chupa_perspective_xy lens, struct chupa_view_plane near_plane,
	float far_depth, float out[4][4])
{
	if (!out) return false;
	return chupa_blood_render_perspective_matrix(&lens, &near_plane, far_depth,
		&out[0][0], 16);
}

bool chupa_frustum_build(struct chupa_perspective_xy lens, float near_depth, float far_depth,
	struct chupa_transform3 pose, struct chupa_frustum *out)
{
	if (!out) return false;
	return chupa_blood_render_frustum_build(&lens, near_depth, far_depth, &pose,
		(unsigned char *)out, sizeof(*out));
}

#else
#include "frustum.h"

#include <math.h>

static bool finite_vector(struct chupa_vec3 v)
{
	return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

bool chupa_perspective_from_crop(float width, float height, float half_fov_tangent,
	struct chupa_view_crop crop, struct chupa_perspective_xy *out)
{
	if (!out || !isfinite(width) || !isfinite(height) || !isfinite(half_fov_tangent) ||
		!(width > 0 && height > 0 && half_fov_tangent > 0) ||
		!(crop.right > crop.left && crop.top > crop.bottom))
		return false;

	float half_width = (crop.right - crop.left) * 0.5f;
	float half_height = (crop.top - crop.bottom) * 0.5f;
	if (!(half_width > 0 && half_height > 0))
		return false;
	struct chupa_perspective_xy lens = {
		1.0f / (half_width / height * width * half_fov_tangent),
		-((crop.left + crop.right) / half_width * -0.5f),
		1.0f / (half_fov_tangent * half_height),
		-((crop.bottom + crop.top) / half_height * -0.5f),
	};
	if (!isfinite(lens.xx) || !isfinite(lens.xz) || !isfinite(lens.yy) || !isfinite(lens.yz) ||
		!(lens.xx > 0 && lens.yy > 0))
		return false;
	*out = lens;
	return true;
}

bool chupa_perspective_matrix(struct chupa_perspective_xy lens, struct chupa_view_plane near_plane,
	float far_depth, float out[4][4])
{
	if (!out || !isfinite(lens.xx) || !isfinite(lens.yy) || !isfinite(lens.xz) || !isfinite(lens.yz) ||
		!(lens.xx > 0 && lens.yy > 0) || !isfinite(far_depth) || !(far_depth > 0) ||
		!finite_vector(near_plane.normal) || !isfinite(near_plane.distance) || near_plane.normal.z == 0)
		return false;

	float inv_z = 1.0f / near_plane.normal.z;
	float offset = -(near_plane.distance * inv_z);
	if (!isfinite(offset) || !(offset < far_depth))
		return false;

	float scale = (float)(far_depth / ((far_depth - offset) *
		(fabs(inv_z * near_plane.normal.x) + fabs(inv_z * near_plane.normal.y) + 1.0)));
	float x = near_plane.normal.x * (inv_z * scale);
	float y = near_plane.normal.y * (inv_z * scale);
	float w = -(scale * offset);
	if (!(scale > 0) || !isfinite(scale) || !isfinite(x) || !isfinite(y) || !isfinite(w))
		return false;
	if (w > 0)
	{
		x = -x;
		y = -y;
		scale = -scale;
		w = -w;
	}

	const float matrix[4][4] = {
		{lens.xx, 0, -x, 0}, {0, lens.yy, -y, 0},
		{lens.xz, lens.yz, -scale, -1}, {0, 0, w, 0},
	};
	for (size_t column = 0; column < 4; ++column)
		for (size_t row = 0; row < 4; ++row)
			out[column][row] = matrix[column][row];
	return true;
}

bool chupa_frustum_build(struct chupa_perspective_xy lens, float near_depth, float far_depth,
	struct chupa_transform3 pose, struct chupa_frustum *out)
{
	if (!out || pose.scale != 1.0f || !isfinite(near_depth) || !isfinite(far_depth) ||
		!(near_depth >= 0 && far_depth > near_depth) ||
		!isfinite(lens.xx) || !isfinite(lens.yy) || !isfinite(lens.xz) || !isfinite(lens.yz) ||
		!(lens.xx > 0 && lens.yy > 0))
		return false;

	struct chupa_frustum f = {0};
	float left_z = 1.0f - lens.xz, bottom_z = 1.0f - lens.yz;
	const struct chupa_view_plane view_planes[CHUPA_VIEW_PLANES] = {
		[CHUPA_FRUSTUM_LEFT] = {{-lens.xx, 0, left_z}, 0},
		[CHUPA_FRUSTUM_RIGHT] = {{lens.xx, 0, 1.0f + lens.xz}, 0},
		[CHUPA_FRUSTUM_BOTTOM] = {{0, -lens.yy, bottom_z}, 0},
		[CHUPA_FRUSTUM_TOP] = {{0, lens.yy, 1.0f + lens.yz}, 0},
		[CHUPA_FRUSTUM_NEAR] = {{0, 0, 1}, -near_depth},
		[CHUPA_FRUSTUM_FAR] = {{0, 0, -1}, far_depth},
	};
	for (size_t i = 0; i < CHUPA_VIEW_PLANES; ++i)
	{
		struct chupa_vec3 n = view_planes[i].normal;
		if (i < CHUPA_FRUSTUM_NEAR)
		{
			float length = sqrtf(n.x*n.x + n.y*n.y + n.z*n.z);
			if (!(length > 0) || !isfinite(length))
				return false;
			float inverse = 1.0f / length;
			n = (struct chupa_vec3){n.x * inverse, n.y * inverse, n.z * inverse};
		}
		n = chupa_mat3_apply(pose.basis, n);
		float distance = view_planes[i].distance +
			(pose.translation.x*n.x + pose.translation.y*n.y + pose.translation.z*n.z);
		if (!finite_vector(n) || !isfinite(distance))
			return false;
		f.planes[i] = (struct chupa_view_plane){n, distance};
	}

	float inv_x = 1.0f / lens.xx, inv_y = 1.0f / lens.yy;
	float width = -(inv_x * far_depth), height = -(inv_y * far_depth);
	float left = left_z * width, right = (-lens.xz - 1.0f) * width;
	float bottom = bottom_z * height, top = (-lens.yz - 1.0f) * height;
	const struct chupa_vec3 far_corners[] = {
		{left, bottom, -far_depth}, {right, bottom, -far_depth},
		{left, top, -far_depth}, {right, top, -far_depth},
	};
	float half_z = (far_depth + near_depth) * 0.5f;
	f.midpoint = chupa_transform3_point(pose, (struct chupa_vec3){
		-(inv_x * half_z * -lens.xz), -(inv_y * half_z * -lens.yz), -half_z,
	});
	if (!finite_vector(f.midpoint) || !finite_vector(pose.translation))
		return false;

	f.vertices[4] = pose.translation;
	for (size_t corner = 0; corner < 4; ++corner)
		f.vertices[corner] = chupa_transform3_point(pose, far_corners[corner]);
	f.bounds.min = f.bounds.max = f.vertices[0];
	for (size_t vertex = 0; vertex < CHUPA_FRUSTUM_VERTICES; ++vertex)
	{
		struct chupa_vec3 v = f.vertices[vertex];
		if (!finite_vector(v))
			return false;
		if (v.x < f.bounds.min.x) f.bounds.min.x = v.x;
		if (v.y < f.bounds.min.y) f.bounds.min.y = v.y;
		if (v.z < f.bounds.min.z) f.bounds.min.z = v.z;
		if (v.x > f.bounds.max.x) f.bounds.max.x = v.x;
		if (v.y > f.bounds.max.y) f.bounds.max.y = v.y;
		if (v.z > f.bounds.max.z) f.bounds.max.z = v.z;
	}
	*out = f;
	return true;
}
#endif
