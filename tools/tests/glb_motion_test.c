#include "../../engine/platform/glb.h"
#include <assert.h>
#include <math.h>

int main(int argc, char **argv)
{
	assert(argc == 2 || argc == 3);
	struct chupa_scene3 scene;
	struct chupa_glb_motion motion;
	const char *error = chupa_glb_load_motion(argv[1],&scene,&motion);
	if (argc == 3)
	{
		assert(error && !scene.instances && !scene.mesh.vertices && !scene.indices && !scene.textures);
		assert(!motion.clips && !motion.weights && !motion.bindings);
		chupa_glb_motion_free(&motion);
		return 0;
	}
	assert(!error && motion.clip_count == 2 && motion.joint_count == 3);
	assert(scene.mesh.count == 4 && scene.index_count == 6 && motion.binding_count == 1);
	assert(motion.weights[3].joint[0] == 2 && motion.weights[3].weight[0] == 1);
	assert(motion.joints[2].parent == 1 && motion.joints[1].parent == 0);
	chupa_glb_free(&scene);
	struct chupa_pose pose;
	struct chupa_draw_pose draw;
	assert(chupa_glb_sample(&motion,0,.5f,&pose,&draw));
	assert(draw.pose == &pose && draw.world.m[1] == 1 && draw.world.m[13] == 0);
	assert(fabsf(pose.model[2].m[12]-5.5f) < .0001f);
	assert(fabsf(pose.skin[2].m[12]-4.5f) < .0001f);
	assert(chupa_glb_sample(&motion,0,2,&pose,&draw));
	assert(pose.skin[2].m[12] == 3);
	/* Clip 1: translation holds until the next key while rotation advances
	 * along a half turn on its own timeline. At t=.5 the angle is 45 degrees. */
	assert(chupa_glb_sample(&motion,1,.5f,&pose,&draw));
	assert(pose.model[2].m[12] == 4);
	assert(fabsf(pose.model[2].m[0]-.70710678f) < .0001f);
	assert(chupa_glb_sample(&motion,1,1,&pose,&draw));
	assert(pose.model[2].m[12] == 7);
	assert(!chupa_glb_sample(&motion,2,0,&pose,&draw));
	chupa_glb_motion_free(&motion);
	return 0;
}
