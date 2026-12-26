#ifndef CHUPA_RENDER_SCENE3_H
#define CHUPA_RENDER_SCENE3_H

#include "../math/transform3.h"
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Z up. Yaw turns from +X towards +Y; positive pitch looks up (radians). */
struct chupa_camera3
{
	struct chupa_vec3 eye;
	float yaw, pitch, vertical_fov, near_z, far_z;
};

/* Column-major world to clip, depth in [0, w]. */
static inline bool chupa_camera_matrix(struct chupa_camera3 c, float aspect, float out[16])
{
	if (!(aspect > 0 && c.vertical_fov > 0 && c.vertical_fov < 3.14159265f &&
		c.near_z > 0 && c.far_z > c.near_z))
		return false;
	float x = cosf(c.yaw), y = sinf(c.yaw), p = sinf(c.pitch), h = cosf(c.pitch);
	float scale = 1.f / tanf(c.vertical_fov * .5f);
	float depth = c.far_z / (c.far_z - c.near_z);
	struct chupa_mat3 view = {{-y, -p*x, h*x}, {x, -p*y, h*y}, {0, h, p}};
	struct chupa_vec3 eye = chupa_mat3_apply(view, c.eye);
	const struct chupa_vec3 columns[] = {view.x_axis, view.y_axis, view.z_axis, {-eye.x, -eye.y, -eye.z}};
	for (size_t i = 0; i < 4; i++)
	{
		out[4*i] = columns[i].x * scale / aspect;
		out[4*i+1] = columns[i].y * scale;
		out[4*i+2] = depth * (columns[i].z - (i == 3 ? c.near_z : 0));
		out[4*i+3] = columns[i].z;
	}
	return true;
}

struct chupa_vertex3 { struct chupa_vec3 position; float u, v; uint32_t rgb; float light_u, light_v; float normal[3]; uint8_t incident[4]; };
struct chupa_mesh3 { struct chupa_vertex3 *vertices; size_t count, capacity; };
enum { CHUPA_QUAD_VERTICES = 6, CHUPA_BOX_VERTICES = 36 };

/* Axis-aligned faces, with UVs measured in world units per tile. */
static inline bool chupa_mesh_quad(struct chupa_mesh3 *mesh, struct chupa_vec3 origin,
	struct chupa_vec3 across, struct chupa_vec3 up, float tile, uint32_t rgb)
{
	if (!(tile > 0) || mesh->count > mesh->capacity || mesh->capacity - mesh->count < CHUPA_QUAD_VERTICES)
		return false;
	const unsigned corners[] = {0, 1, 3, 0, 3, 2};
	float width = sqrtf(across.x*across.x + across.y*across.y + across.z*across.z);
	float height = sqrtf(up.x*up.x + up.y*up.y + up.z*up.z);
	for (size_t i = 0; i < CHUPA_QUAD_VERTICES; i++)
	{
		float u = corners[i] & 1, v = corners[i] >> 1;
		struct chupa_vec3 point = {origin.x + across.x*u + up.x*v,
			origin.y + across.y*u + up.y*v, origin.z + across.z*u + up.z*v};
		mesh->vertices[mesh->count++] = (struct chupa_vertex3){point, u*width/tile, v*height/tile, rgb, 0, 0, {0}, {0}};
	}
	return true;
}

static inline bool chupa_mesh_box(struct chupa_mesh3 *mesh, struct chupa_vec3 a,
	struct chupa_vec3 b, float tile, uint32_t rgb)
{
	if (mesh->count > mesh->capacity || mesh->capacity - mesh->count < CHUPA_BOX_VERTICES ||
		!(a.x < b.x && a.y < b.y && a.z < b.z && tile > 0))
		return false;
	struct chupa_vec3 x = {b.x-a.x,0,0}, y = {0,b.y-a.y,0}, z = {0,0,b.z-a.z};
	struct chupa_vec3 nx = {-x.x,0,0}, ny = {0,-y.y,0}, nz = {0,0,-z.z};
	return chupa_mesh_quad(mesh,a,y,x,tile,rgb) && chupa_mesh_quad(mesh,b,nx,ny,tile,rgb) &&
		chupa_mesh_quad(mesh,a,x,z,tile,rgb) && chupa_mesh_quad(mesh,b,nz,nx,tile,rgb) &&
		chupa_mesh_quad(mesh,a,z,y,tile,rgb) && chupa_mesh_quad(mesh,b,ny,nz,tile,rgb);
}

#endif
