#include "../../source/animation/pose.h"
#include <assert.h>
#include <math.h>

static void near_value(float actual, float expected)
{
	assert(fabsf(actual-expected) < .0001f);
}

int main(void)
{
	const struct chupa_matrix4 identity = {{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
	const struct chupa_local_pose rest = {{0,0,0},{0,0,0,1},{1,1,1}};
	struct chupa_joint joints[] = {{-1,rest,identity},{0,rest,identity}};
	joints[1].rest.translation.x = 2;
	joints[1].inverse_bind.m[12] = -2;
	struct chupa_rig rig = {joints,2};
	struct chupa_key keys[] = {{0,rest},{1,rest},{2,rest}};
	keys[1].local.rotation = (struct chupa_quaternion){0,0,1,0};
	keys[1].local.translation.y = 4;
	struct chupa_track tracks[] = {{.keys=keys,.count=3},{0}};
	struct chupa_clip clip = {tracks,2,2};
	struct chupa_pose pose;
	struct chupa_player bind = {0}, player = {&clip,.5f,true};
	assert(chupa_clip_valid(rig,&clip));
	assert(chupa_pose_sample(rig,bind,bind,0,&pose));
	assert(pose.count == 2);
	for (int k = 0; k < 16; k++)
		near_value(pose.skin[1].m[k],identity.m[k]);

	/* Half a turn interpolated halfway: X maps to Y. Rest translation is
	 * inherited by the socket but cancelled by the palette inverse bind. */
	assert(chupa_pose_sample(rig,player,bind,0,&pose));
	near_value(pose.model[1].m[12],0);
	near_value(pose.model[1].m[13],4);
	near_value(pose.skin[1].m[13],2);
	struct chupa_matrix4 world = identity, offset = identity, socket;
	world.m[12] = 7;
	offset.m[12] = 1;
	assert(chupa_pose_attachment(&pose,1,&world,&offset,&socket));
	near_value(socket.m[12],7);
	near_value(socket.m[13],5);
	assert(!chupa_pose_attachment(&pose,2,&world,&offset,&socket));

	player.seconds = 3;
	assert(chupa_pose_sample(rig,bind,player,.5f,&pose));
	near_value(pose.model[1].m[13],4);
	player.seconds = -.5f;
	assert(chupa_pose_sample(rig,player,bind,0,&pose));
	near_value(pose.model[1].m[13],4);
	player.loop = false;
	assert(chupa_pose_sample(rig,player,bind,0,&pose));
	near_value(pose.model[1].m[12],2);
	player.seconds = 3;
	keys[2].local.scale.x = 3;
	assert(chupa_pose_sample(rig,player,bind,0,&pose));
	near_value(pose.model[1].m[12],6);
	keys[1].local.rotation.w = -1;
	keys[1].local.rotation.z = 0;
	player.seconds = .5f;
	assert(chupa_pose_sample(rig,player,bind,0,&pose));
	near_value(pose.model[1].m[12],2);

	assert(!chupa_pose_sample(rig,bind,player,NAN,&pose));
	keys[1].seconds = 0;
	assert(!chupa_clip_valid(rig,&clip));
	keys[1].seconds = 1;
	joints[0].parent = 1;
	assert(!chupa_clip_valid(rig,&clip));
	assert(!chupa_pose_sample(rig,player,bind,0,&pose));
	rig.count = CHUPA_JOINT_LIMIT+1;
	assert(!chupa_clip_valid(rig,NULL));
	return 0;
}
