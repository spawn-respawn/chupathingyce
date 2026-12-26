#include "../../source/render/scene3.h"
#include <assert.h>

int main(void)
{
	struct chupa_camera3 camera = {{10,20,30}, 0, 0, 1.57079633f, 1, 101};
	float m[16];
	assert(!chupa_camera_matrix(camera, 0, m));
	assert(chupa_camera_matrix(camera, 2, m));
	/* At yaw zero, +X is forward, +Y right and +Z up. */
	assert(fabsf(m[4] - .5f) < .0001f && fabsf(m[9] - 1) < .0001f);
	assert(m[3] == 1 && m[15] == -10);
	assert(fabsf(11*m[2] + m[14]) < .0001f);
	assert(fabsf(111*m[2] + m[14] - 101) < .0001f);
	camera.yaw = 1.57079633f;
	camera.pitch = .78539816f;
	assert(chupa_camera_matrix(camera, 1, m));
	assert(fabsf(m[7] - .707107f) < .0001f && fabsf(m[11] - .707107f) < .0001f);
	camera.near_z = camera.far_z;
	assert(!chupa_camera_matrix(camera, 1, m));

	struct chupa_vertex3 vertices[CHUPA_BOX_VERTICES];
	struct chupa_mesh3 mesh = {vertices, 0, CHUPA_BOX_VERTICES-1};
	struct chupa_vec3 a = {0}, b = {2,4,6};
	assert(!chupa_mesh_box(&mesh, a, b, 2, 0));
	assert(mesh.count == 0);
	mesh.capacity++;
	assert(!chupa_mesh_box(&mesh, a, b, 0, 0));
	assert(chupa_mesh_box(&mesh, a, b, 2, 0xff1122));
	assert(mesh.count == CHUPA_BOX_VERTICES);
	assert(vertices[2].u == 2 && vertices[2].v == 1);
	assert(vertices[2].rgb == 0xff1122);
	assert(!chupa_mesh_quad(&mesh, a, b, b, 1, 0));
	return 0;
}
