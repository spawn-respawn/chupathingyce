#ifndef CHUPA_RENDER_FRUSTUM_H
#define CHUPA_RENDER_FRUSTUM_H

#include "view_geometry.h"

struct chupa_view_crop { float left, bottom, right, top; };

enum chupa_frustum_side
{
	CHUPA_FRUSTUM_LEFT, CHUPA_FRUSTUM_RIGHT, CHUPA_FRUSTUM_BOTTOM,
	CHUPA_FRUSTUM_TOP, CHUPA_FRUSTUM_NEAR, CHUPA_FRUSTUM_FAR,
};

enum { CHUPA_FRUSTUM_VERTICES = 5 };

struct chupa_frustum
{
	struct chupa_view_plane planes[CHUPA_VIEW_PLANES];
	/* Four far corners (bottom left/right, top left/right), then eye.
	 * The bounds enclose this pyramid, including the portion before near. */
	struct chupa_vec3 vertices[CHUPA_FRUSTUM_VERTICES];
	struct chupa_vec3 midpoint;
	struct chupa_view_box bounds;
};

/* Crop is in normalized coordinates, with +Y up and [-1,1] the full view.
 * Width includes pixel aspect adjustment; half_fov_tangent is tan(fov_y/2).
 * Returns false without changing out for invalid or unrepresentable input. */
bool chupa_perspective_from_crop(float width, float height, float half_fov_tangent,
	struct chupa_view_crop crop, struct chupa_perspective_xy *out);

/* Column-major perspective matrix: clip W = -view Z; depth is 0 on
 * near_plane and 1 at far_depth on the axis for an untilted near plane.
 * An oblique plane may be used for mirror/portal clipping. Returns false
 * without writing out if the plane is parallel to the view axis, the
 * axis intercept reaches far_depth, or the matrix is not representable. */
bool chupa_perspective_matrix(struct chupa_perspective_xy lens, struct chupa_view_plane near_plane,
	float far_depth, float out[4][4]);

/* Build a -Z frustum from a perspective lens and an orthonormal, unit-scale
 * view-to-world pose. Near may be zero; far must be greater than near.
 * Returns false without changing out for invalid lens/depth or nonfinite results. */
bool chupa_frustum_build(struct chupa_perspective_xy lens, float near_depth, float far_depth,
	struct chupa_transform3 pose, struct chupa_frustum *out);

#endif
