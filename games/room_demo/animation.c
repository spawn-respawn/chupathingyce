#include "room3.h"
#include "viewer.h"
#include <stdio.h>

enum { BASE, SHOULDER, ELBOW, JOINTS, ACTORS = 3, DRAWS = ACTORS*2, BOXES = 10 };
#define TRANSLATE(x,y,z) {{1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,z,1}}
#define LOCAL(z,s,c) {{0,0,z},{s,0,0,c},{1,1,1}}

/* Three articulated signal towers share one bind mesh. Pivots are at .4 and 1.6. */
static const struct chupa_joint joints[JOINTS] = {
	{-1, LOCAL(0,0,1), TRANSLATE(0,0,0)},
	{BASE, LOCAL(.4f,0,1), TRANSLATE(0,0,-.4f)},
	{SHOULDER, LOCAL(1.2f,0,1), TRANSLATE(0,0,-1.6f)},
};
static const struct chupa_rig rig = {joints,JOINTS};
static const struct chupa_key swing[] = {
	{0,LOCAL(.4f,0,1)}, {.5f,LOCAL(.4f,.258819f,.965926f)}, {1,LOCAL(.4f,0,1)},
	{1.5f,LOCAL(.4f,-.258819f,.965926f)}, {2,LOCAL(.4f,0,1)},
};
static const struct chupa_key bend[] = {
	{0,LOCAL(1.2f,0,1)}, {.5f,LOCAL(1.2f,-.5f,.8660254f)}, {1,LOCAL(1.2f,0,1)},
	{1.5f,LOCAL(1.2f,.5f,.8660254f)}, {2,LOCAL(1.2f,0,1)},
};
static const struct chupa_track sway_tracks[JOINTS] = {[SHOULDER] = {.keys=swing,.count=5}};
static const struct chupa_track wave_tracks[JOINTS] = {[SHOULDER] = {.keys=swing,.count=5}, [ELBOW] = {.keys=bend,.count=5}};
static const struct chupa_clip sway = {sway_tracks,JOINTS,2}, wave = {wave_tracks,JOINTS,2};

struct part
{
	struct chupa_vec3 low, high;
	uint32_t color;
	uint8_t joint;
};

static struct chupa_renderer3 *upload_tower(struct chupa_host *host, bool smoke)
{
	static const struct part parts[BOXES] = {
		{{-.48f,-.55f,0},{.48f,.55f,.18f},0x304868,BASE},
		{{-.4f,-.42f,.18f},{.4f,.42f,.32f},0x7494b0,BASE},
		{{-.22f,-.20f,.32f},{.22f,.20f,.55f},0xe0e8ef,SHOULDER},
		{{-.13f,-.12f,.5f},{.13f,.12f,1.45f},0x24accb,SHOULDER},
		{{-.15f,-.035f,.62f},{-.13f,.035f,1.33f},0xb3ebfa,SHOULDER},
		{{-.20f,-.18f,1.42f},{.20f,.18f,1.78f},0x38d6e8,ELBOW},
		{{-.11f,-.11f,1.75f},{.11f,.11f,2.53f},0x24accb,ELBOW},
		{{-.13f,-.035f,1.86f},{-.11f,.035f,2.42f},0xb3ebfa,ELBOW},
		{{-.18f,-.18f,2.53f},{.18f,.18f,2.66f},0x7494b0,ELBOW},
		/* The last range is a rigid lamp in socket-local coordinates. */
		{{-.19f,-.19f,-.19f},{.19f,.19f,.19f},0xff9a21,BASE},
	};
	struct chupa_vertex3 vertices[BOXES*CHUPA_BOX_VERTICES];
	struct chupa_influence weights[BOXES*CHUPA_BOX_VERTICES];
	struct chupa_mesh3 mesh = {vertices,0,BOXES*CHUPA_BOX_VERTICES};
	for (size_t i = 0; i < BOXES; i++)
	{
		const struct part *p = &parts[i];
		size_t first = mesh.count;
		if (!chupa_mesh_box(&mesh,p->low,p->high,1,p->color))
			return NULL;
		for (size_t v = first; v < mesh.count; v++)
		{
			weights[v] = (struct chupa_influence){{p->joint},{1}};
			if (i == 5)
			{
				float t = .2f + .6f*(vertices[v].position.z-p->low.z)/(p->high.z-p->low.z);
				weights[v] = (struct chupa_influence){{SHOULDER,ELBOW},{1-t,t}};
			}
		}
	}
	const uint8_t white[] = {255,255,255,255};
	struct chupa_texture3 texture = {white,1,1,1};
	size_t split = mesh.count-CHUPA_BOX_VERTICES;
	struct chupa_primitive3 primitives[] = {
		{0,split,{{-.5f,-.55f,0},{.5f,.55f,2.66f}},{.base_color={1,1,1},.opacity=1}},
		{split,CHUPA_BOX_VERTICES,{{-.19f,-.19f,-.19f},{.19f,.19f,.19f}},{.base_color={1,1,1},.opacity=1}},
	};
	struct chupa_instance3 instances[DRAWS] = {0};
	for (int draw = 0; draw < DRAWS; draw++)
		instances[draw].primitive = draw%2;
	struct chupa_scene3 scene = {mesh,&texture,primitives,instances,1,2,DRAWS,{{0}},false,NULL,0};
	struct chupa_skin_stream skin = {weights,mesh.count,JOINTS};
	return chupa_renderer3_skinned(host,&scene,skin,smoke);
}

static bool animate(void *context, struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	float seconds, uint8_t *probe)
{
	(void)context;
	struct chupa_pose poses[ACTORS];
	struct chupa_draw_pose draws[DRAWS] = {0};
	const struct chupa_matrix4 socket = TRANSLATE(0,0,1.25f);
	for (int i = 0; i < ACTORS; i++)
	{
		float phase = seconds + (i-1)*.35f;
		struct chupa_player a = {&sway,phase,true}, b = {&wave,phase,true};
		float blend = .5f + .5f*sinf(phase*1.3f);
		struct chupa_matrix4 world = TRANSLATE(0,(i-1)*3.f,0);
		if (!chupa_pose_sample(rig,a,b,blend,&poses[i]) ||
			!chupa_pose_attachment(&poses[i],ELBOW,&world,&socket,&draws[2*i+1].world))
			return false;
		draws[2*i] = (struct chupa_draw_pose){world,&poses[i],false};
	}
	return chupa_renderer3_draw_poses(renderer,camera,draws,DRAWS,probe);
}

static bool smoke_test(struct chupa_renderer3 *renderer, struct chupa_camera3 camera)
{
	uint8_t pixels[CHUPA_PROBE_WIDTH*4];
	const uint8_t *center = pixels + CHUPA_PROBE_WIDTH*2;
	/* At rest the cyan elbow crosses the center ray. After a quarter cycle it moves away. */
	camera.eye.z = 1.6f;
	if (!animate(NULL,renderer,camera,0,pixels) || center[0] <= center[2] || center[1] < 180 ||
		chupa_renderer3_stats(renderer).draws != DRAWS)
		return false;
	if (!animate(NULL,renderer,camera,.5f,pixels) || center[1] >= 150)
		return false;
	camera.eye.z = 2.85f;
	if (!animate(NULL,renderer,camera,0,pixels) || center[2] < 240 || center[0] > 140)
		return false;
	if (!animate(NULL,renderer,camera,.5f,pixels) || center[2] >= 200)
		return false;
	puts("Animation smoke: three poses, GPU elbow motion and socket lamp passed");
	return true;
}

bool room3_animation(bool smoke)
{
	if (!chupa_clip_valid(rig,&sway) || !chupa_clip_valid(rig,&wave))
		return false;
	struct chupa_host *host = chupa_host_open_3d("Chupa | Animated signals",960,540);
	struct chupa_renderer3 *renderer = host ? upload_tower(host,smoke) : NULL;
	struct chupa_camera3 camera = {{-6,0,1.5f},0,0,.9f,.01f,48};
	bool ok = renderer && (smoke ? smoke_test(renderer,camera) :
		room3_play(host,renderer,NULL,0,camera,animate,NULL));
	if (!ok)
		fprintf(stderr,"Animation render or validation failed: %s\n",chupa_host_error());
	if (renderer) chupa_renderer3_close(renderer);
	if (host) chupa_host_close(host);
	return ok;
}
