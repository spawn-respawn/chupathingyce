#include "../../engine/render/submission3.h"
#include <assert.h>
#include <math.h>
#include <string.h>

int main(void)
{
	struct chupa_vertex3 vertices[4] = {0};
	uint32_t indices[] = {0,1,2,0,2,3};
	const uint8_t white[] = {255,255,255,255};
	struct chupa_texture3 texture = {white,1,1,1};
	struct chupa_primitive3 primitives[] = {
		{.count=3, .material.blend=CHUPA_ALPHA},
		{.first=3, .count=3},
		{.count=6, .material.surface.sky=1},
	};
	struct chupa_instance3 instances[4] = {0};
	for (size_t i = 0; i < 4; i++)
	{
		instances[i].primitive = i == 3 ? 1 : i;
		float *world = instances[i].world;
		world[0] = world[5] = world[10] = world[15] = 1;
		world[12] = i == 3 ? -5 : 5;
	}
	float plane[6] = {0};
	struct chupa_scene3 scene = {
		.mesh={vertices,4,4}, .indices=indices, .index_count=6,
		.textures=&texture, .texture_count=1, .primitives=primitives, .primitive_count=3,
		.instances=instances, .instance_count=4, .streams[CHUPA_PLANES]={plane,1},
	};
	texture.levels = 2;
	assert(!chupa_submission3_create(&scene,NULL));
	texture.levels = 1;
	instances[0].world[15] = INFINITY;
	assert(!chupa_submission3_create(&scene,NULL));
	instances[0].world[15] = 1;
	indices[5] = 4;
	assert(!chupa_submission3_create(&scene,NULL));
	indices[5] = 3;
	primitives[1].first = SIZE_MAX;
	assert(!chupa_submission3_create(&scene,NULL));
	primitives[1].first = 3;
	struct chupa_influence weights[4] = {0};
	for (size_t i = 0; i < 4; i++) weights[i].weight[0] = 1;
	struct chupa_skin_stream skin = {weights,4,1};
	struct chupa_submission3 *submission = chupa_submission3_create(&scene,&skin);
	assert(submission);
	/* Mutating the upload must not change subsequent packets. */
	instances[1].world[12] = -5;
	primitives[1].first = 0;

	struct chupa_frame3 frame;
	struct chupa_packet3 packet;
	struct chupa_camera3 camera = {{1,0,0},0,0,1,0.1f,10};
	assert(!chupa_frame3_begin(&frame,submission,camera,1,0,NULL,1));
	assert(chupa_frame3_begin(&frame,submission,camera,1,0,NULL,0));
	/* Both opaque objects cast shadows, including the one behind the eye. */
	assert(chupa_frame3_shadow(&frame,&packet) && packet.primitive->first == 3);
	assert(chupa_frame3_shadow(&frame,&packet) && packet.pass == CHUPA_PASS_SHADOW);
	assert(!chupa_frame3_shadow(&frame,&packet));
	assert(chupa_frame3_color(&frame,&packet) && packet.pass == CHUPA_PASS_SKY);
	assert(packet.relative[12] == 0);
	assert(chupa_frame3_color(&frame,&packet) && packet.pass == CHUPA_PASS_OPAQUE);
	assert(packet.primitive->first == 3 && packet.relative[12] == 4);
	assert(chupa_frame3_color(&frame,&packet) && packet.pass == CHUPA_PASS_BLEND);
	assert(!chupa_frame3_color(&frame,&packet));
	assert(frame.stats.draws == 2 && frame.stats.triangles == 2);
	/* Move the previously culled instance into view without another upload. */
	struct chupa_draw_pose overrides[4] = {0};
	for (size_t i = 0; i < 4; i++) overrides[i].hidden = true;
	struct chupa_draw_pose *moving = &overrides[3];
	moving->hidden = false;
	memcpy(moving->world.m,instances[3].world,sizeof(moving->world.m));
	moving->world.m[12] = NAN;
	assert(!chupa_frame3_begin(&frame,submission,camera,1,1,overrides,4));
	moving->world.m[12] = 7;
	assert(chupa_frame3_begin(&frame,submission,camera,1,1,overrides,4));
	float shadow[16];
	chupa_matrix_product(frame.light.shadow,moving->world.m,shadow);
	assert(chupa_frame3_shadow(&frame,&packet));
	for (size_t i = 0; i < 16; i++) assert(packet.clip[i] == shadow[i]);
	assert(!chupa_frame3_shadow(&frame,&packet));
	assert(chupa_frame3_color(&frame,&packet) && packet.pass == CHUPA_PASS_OPAQUE);
	assert(packet.relative[12] == 6);
	assert(!chupa_frame3_color(&frame,&packet));
	assert(frame.stats.draws == 1 && frame.stats.triangles == 1);

	/* Both passes borrow the same joint palette; rigid peers stay hidden. */
	struct chupa_pose pose = {.count=1};
	pose.skin[0].m[0] = pose.skin[0].m[5] = pose.skin[0].m[10] = pose.skin[0].m[15] = 1;
	pose.skin[0].m[14] = 0.5f;
	moving->pose = &pose;
	assert(chupa_frame3_begin(&frame,submission,camera,1,1.5f,overrides,4));
	assert(chupa_frame3_shadow(&frame,&packet) && packet.pose == &pose);
	assert(!chupa_frame3_shadow(&frame,&packet));
	assert(chupa_frame3_color(&frame,&packet) && packet.pose == &pose);
	assert(!chupa_frame3_color(&frame,&packet));
	assert(frame.stats.skinned_draws == 1);

	/* A disappeared slot contributes neither a shadow nor a color draw. */
	moving->hidden = true;
	moving->world.m[12] = NAN;
	assert(chupa_frame3_begin(&frame,submission,camera,1,2,overrides,4));
	assert(!chupa_frame3_shadow(&frame,&packet));
	assert(!chupa_frame3_color(&frame,&packet));
	assert(frame.stats.draws == 0);
	chupa_submission3_destroy(submission);

	/* Multi-record zone lookup must scale by the 32-byte record stride. */
	float zone_plane[6] = {1, 0, 0, 0, 0, -3};
	float zone_data[16] = {
		9,9,9, 0,0,0, 1,0,
		.25f,.5f,.75f, 10, 100, 1, 0,0,
	};
	scene.streams[CHUPA_PLANES] = (struct chupa_stream_data3){zone_plane, 1};
	scene.streams[CHUPA_ZONES] = (struct chupa_stream_data3){zone_data, 2};
	submission = chupa_submission3_create(&scene, NULL);
	assert(submission);
	camera = (struct chupa_camera3){{1,0,0},0,0,1,0.1f,10};
	assert(chupa_frame3_begin(&frame, submission, camera, 1, 0, NULL, 0));
	assert(fabsf(frame.clear[0] - .25f) < 1e-6f);
	assert(fabsf(frame.clear[1] - .5f) < 1e-6f);
	assert(fabsf(frame.clear[2] - .75f) < 1e-6f);
	chupa_submission3_destroy(submission);
	return 0;
}
