#include "../../engine/platform/glb.h"
#include <assert.h>
#include <string.h>

int main(int argc, char **argv)
{
	assert(argc == 2 || argc == 3);
	struct chupa_scene3 scene;
	const char *error = chupa_glb_load(argv[1], &scene);
	if (argc == 3 && !strcmp(argv[2],"reject"))
	{
		assert(error && !scene.instances && !scene.primitives && !scene.mesh.vertices && !scene.textures);
		chupa_glb_free(&scene);
		return 0;
	}
	assert(!error);
	if (argc == 3)
	{
		assert(scene.primitives[0].material.lightmap == 1);
		assert(scene.primitives[0].material.blend == CHUPA_ALPHA);
		assert(scene.mesh.vertices[1].light_u == 1 && scene.mesh.vertices[1].light_v == 1);
	}
	assert(scene.instance_count == 3 && scene.primitive_count == 1 && scene.mesh.count == 6);
	assert(scene.primitives[0].material.texture == 1 && scene.texture_count == 2);
	assert(scene.primitives[0].material.base_color[0] == .5f);
	assert(scene.textures[1].rgba[1] == 128 && scene.mesh.vertices[5].v == 0);
	assert(scene.instances[1].world[13] == -2 && scene.instances[2].world[13] == 8);
	struct chupa_bounds3 box = scene.primitives[0].bounds;
	struct chupa_bounds3 world = chupa_world_bounds(box,scene.instances[0].world);
	assert(world.min[0] == 1 && world.min[1] == 1 && world.max[1] == 5 && world.max[2] == 3);
	struct chupa_camera3 camera = {{-2,3,2},0,0,1.15f,1,9};
	float view[16], clip[16];
	assert(chupa_camera_matrix(camera,1,view));
	for (size_t i = 0; i < scene.instance_count; i++)
	{
		chupa_matrix_product(view, scene.instances[i].world, clip);
		assert(chupa_bounds_visible(box,clip) == (i == 0));
	}
	camera.near_z = 4;
	assert(chupa_camera_matrix(camera,1,view));
	chupa_matrix_product(view,scene.instances[0].world,clip);
	assert(!chupa_bounds_visible(box,clip));
	chupa_glb_free(&scene);
	return 0;
}
