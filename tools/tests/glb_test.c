#include "../../source/platform/glb.h"
#include "../../source/assets/asset_source.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static void test_catalog_range(const char *path)
{
	FILE *file;
	struct chupa_asset_source input;
	assert(chupa_asset_file_open(path,&file,&input));
	size_t bytes = (size_t)input.bytes;
	unsigned char *pack = calloc(1,bytes+16);
	assert(pack && chupa_asset_read(&input,0,pack+7,bytes));
	assert(fclose(file) == 0);
	struct chupa_asset_source source = chupa_asset_memory(pack,bytes+16);
	struct chupa_scene3 scene;
	struct chupa_glb_motion motion;
	assert(chupa_glb_source(&source,UINT64_MAX,bytes,&scene,&motion));
	assert(chupa_glb_source(&source,17,bytes,&scene,&motion));
	assert(chupa_glb_source(&source,7,0,&scene,&motion));
	assert(!scene.instances && !motion.bindings);
	assert(!chupa_glb_source(&source,7,bytes,&scene,&motion));
	free(pack);
	assert(scene.instance_count == 3 && scene.textures[1].rgba[1] == 128);
	chupa_glb_motion_free(&motion);
	chupa_glb_free(&scene);
}

int main(int argc, char **argv)
{
	assert(argc == 2 || argc == 3);
	struct chupa_scene3 scene;
	const char *error = chupa_glb_load(argv[1], &scene);
	if (argc == 3 && !strcmp(argv[2],"reject"))
	{
		assert(error && !scene.instances && !scene.primitives && !scene.mesh.vertices && !scene.indices && !scene.textures);
		chupa_glb_free(&scene);
		return 0;
	}
	assert(!error);
	if (argc == 2) test_catalog_range(argv[1]);
	if (argc == 3 && !strcmp(argv[2],"mixed"))
	{
		const uint32_t mixed[] = {0,1,2,0,2,3, 4,5,6, 7,8,9,7,9,10};
		assert(scene.mesh.count == 11 && scene.index_count == 15);
		assert(!memcmp(scene.indices,mixed,sizeof(mixed)));
		assert(scene.primitive_count == 3 && scene.instance_count == 9);
		assert(scene.primitives[1].first == 6 && scene.primitives[1].count == 3);
		assert(scene.primitives[2].first == 9 && scene.primitives[2].count == 6);
		chupa_glb_free(&scene);
		return 0;
	}
	const uint32_t expected[] = {0,1,2,0,2,3};
	assert(scene.index_count == 6 && !memcmp(scene.indices,expected,sizeof(expected)));
	if (argc == 3)
	{
		assert(scene.primitives[0].material.lightmap == 1);
		assert(scene.primitives[0].material.blend == CHUPA_ALPHA);
		assert(scene.mesh.vertices[1].light_u == 1 && scene.mesh.vertices[1].light_v == 1);
	}
	assert(scene.instance_count == 3 && scene.primitive_count == 1 && scene.mesh.count == 4 && scene.index_count == 6);
	assert(scene.primitives[0].material.texture == 1 && scene.texture_count == 2);
	assert(scene.primitives[0].material.base_color[0] == .5f);
	assert(scene.textures[1].rgba[1] == 128 && scene.mesh.vertices[scene.indices[5]].v == 0);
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
