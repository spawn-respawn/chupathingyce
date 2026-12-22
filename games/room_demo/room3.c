#include "room3.h"
#ifdef CHUPA_HALO_HOST
#include "../halo/main/preview/controls.h"
#include "../halo/assets/media/bitmap_catalog.h"
#include <SDL3/SDL.h>
#endif
#include "viewer.h"
#include "room_asset.h"
#include "platform/glb.h"
#include "core/fixed_step.h"
#include "physics/room_collision.h"
#include "platform/sdl_host.h"
#include "render/renderer3.h"
#include <stdio.h>
#include <stdlib.h>

enum { HEIGHT = 112, TILE = 32, TEXELS = 16, VERTICES = (ROOM_WALL_COUNT + 4)*CHUPA_BOX_VERTICES + 12 };

static bool build_room(struct chupa_mesh3 *mesh, const struct chupa_room *room)
{
	const uint32_t colors[ROOM_WALL_COUNT] = {0xe58c48, 0x48bcae, 0x9c86e1};
	for (size_t i = 0; i < room->solid_count; i++)
	{
		struct chupa_box2 wall = room->solids[i];
		if (!chupa_mesh_box(mesh, (struct chupa_vec3){wall.left,wall.top,0},
			(struct chupa_vec3){wall.right,wall.bottom,HEIGHT}, TILE, colors[i]))
			return false;
	}
	/* Draw the blue perimeter last: only depth testing keeps nearer walls visible. */
	struct chupa_box2 b = room->bounds;
	struct chupa_box2 edges[] = {
		{b.left-1,b.top,b.left,b.bottom}, {b.right,b.top,b.right+1,b.bottom},
		{b.left,b.top-1,b.right,b.top}, {b.left,b.bottom,b.right,b.bottom+1},
	};
	for (size_t side = 0; side < 4; side++)
	{
		struct chupa_box2 w = edges[side];
		if (!chupa_mesh_box(mesh, (struct chupa_vec3){w.left,w.top,0},
			(struct chupa_vec3){w.right,w.bottom,HEIGHT}, TILE, 0x5480aa))
			return false;
	}
	struct chupa_vec3 x = {b.right-b.left,0,0}, y = {0,b.bottom-b.top,0};
	return chupa_mesh_quad(mesh,(struct chupa_vec3){b.left,b.top,0},x,y,TILE,0x647684) &&
		chupa_mesh_quad(mesh,(struct chupa_vec3){b.left,b.top,HEIGHT},x,y,TILE,0xc9dce0);
}

static struct chupa_renderer3 *upload(struct chupa_host *host, const struct chupa_mesh3 *mesh, bool smoke)
{
	uint8_t pixels[TEXELS][TEXELS][4];
	for (int y = 0; y < TEXELS; y++)
		for (int x = 0; x < TEXELS; x++)
		{
			uint8_t value = (!x || !y) ? 105 : ((x/4 + y/4) % 2 ? 210 : 255);
			uint8_t *p = pixels[y][x];
			p[0] = p[1] = p[2] = value;
			p[3] = 255;
		}
	struct chupa_texture3 texture = {&pixels[0][0][0], TEXELS, TEXELS, 1};
	return chupa_renderer3_open(host, mesh, texture, smoke);
}

static void move_camera(struct chupa_camera3 *camera, const struct chupa_room *room,
	float radius, struct chupa_host_input input)
{
	camera->yaw = remainderf(camera->yaw + input.turn*.035f, 6.2831853f);
	camera->pitch = fminf(1.5f, fmaxf(-1.5f, camera->pitch + input.tilt*.03f));
	if (room)
		camera->eye.z = fminf(HEIGHT-radius, fmaxf(radius, camera->eye.z + input.rise*2.f));
	else
		camera->eye.z += input.rise * camera->far_z / 2000.f;
	float x = cosf(camera->yaw), y = sinf(camera->yaw);
	float speed = room ? 3.f : camera->far_z / 2000.f;
	if (input.x && input.y)
		speed *= .70710678f;
	struct chupa_point2 delta = {(-input.y*x - input.x*y)*speed, (-input.y*y + input.x*x)*speed};
	struct chupa_point2 pos = {camera->eye.x, camera->eye.y};
	if (room)
		pos = chupa_room_move(room, pos, delta, radius);
	else
	{
		pos.x += delta.x;
		pos.y += delta.y;
	}
	camera->eye.x = pos.x;
	camera->eye.y = pos.y;
}

static bool gpu_smoke(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_room *room, float radius)
{
	uint8_t pixels[CHUPA_PROBE_WIDTH*4];
	camera.yaw = camera.pitch = 0;
	/* Center the probe on a tile boundary even on high-DPI displays. */
	camera.eye.y = room->solids[0].top + 3*TILE;
	camera.eye.z = 44;
	/* Look directly at the orange wall, then turn around to face the blue perimeter. */
	for (int frame = 0; frame < 2; frame++)
	{
		if (!chupa_renderer3_draw(renderer, camera, pixels))
			return false;
		int lo = 255, hi = 0;
		for (int i = 0; i < CHUPA_PROBE_WIDTH; i++)
		{
			int blue = pixels[i*4], red = pixels[i*4+2];
			if (frame == 0 ? red <= blue : blue <= red)
			{
				fprintf(stderr, "frame %d pixel %d: unexpected red=%d blue=%d\n", frame, i, red, blue);
				return false;
			}
			int value = frame == 0 ? red : blue;
			if (value < lo) lo = value;
			if (value > hi) hi = value;
		}
		if (hi - lo < 10)
		{
			fprintf(stderr, "frame %d: insufficient texture contrast %d..%d\n", frame, lo, hi);
			return false;
		}
		camera.yaw = 3.14159265f;
	}
	camera.yaw = 0;
	camera.eye.y = 160;
	for (int i = 0; i < 32; i++)
		move_camera(&camera, room, radius, (struct chupa_host_input){.y = -1});
	if (camera.eye.x != room->solids[0].left-radius || camera.eye.y != 160)
		return false;
	puts("GPU smoke: textured wall, occlusion, camera reversal and collision passed");
	return true;
}

bool room3_play(struct chupa_host *host, struct chupa_renderer3 *renderer, const struct chupa_room *room,
	float radius, struct chupa_camera3 camera, room3_frame animate, void *context)
{
#ifdef CHUPA_HALO_HOST
	controls_load();
	if (!SDL_SetWindowRelativeMouseMode(chupa_host_window(host),true)) return false;
	bool closed = false;
#endif
	uint64_t simulation_ticks = 0;
	struct chupa_fixed_step timer = {0};
	uint64_t previous = chupa_host_now_ns(), start = previous;
	unsigned frames = 0;
	for (;;)
	{
#ifdef CHUPA_HALO_HOST
		double facing = -camera.yaw, pitch = camera.pitch;
		struct chupa_host_input input = controls_poll(&facing,&pitch,&closed);
		camera.yaw = (float)-facing;
		camera.pitch = (float)pitch;
#else
		struct chupa_host_input input = chupa_host_poll();
#endif
		if (input.quit)
			return true;
		uint64_t now = chupa_host_now_ns();
		uint32_t ticks = chupa_fixed_step_ticks(&timer, now-previous, 16666667u, 4);
		previous = now;
		for (uint32_t i = 0; i < ticks; i++)
			move_camera(&camera, room, radius, input);
		simulation_ticks += ticks;
		bool rendered = animate ? animate(context,renderer,camera,(float)(simulation_ticks/60.0),NULL) :
			chupa_renderer3_draw(renderer,camera,NULL);
		if (!rendered)
			return false;
		frames++;
		uint64_t elapsed = chupa_host_now_ns() - start;
		if (elapsed >= 1000000000)
		{
			char title[128];
			struct chupa_render_stats stats = chupa_renderer3_stats(renderer);
			snprintf(title, sizeof(title), "Chupa | 3D | %.1f FPS | %.2f ms/frame | %zu draws | %zu triangles",
				frames*1e9/elapsed, elapsed/1e6/frames, stats.draws, stats.triangles);
			if (!chupa_host_title(host, title))
				return false;
			frames = 0;
			start += elapsed;
		}
	}
}

struct glb_player
{
	struct chupa_glb_motion motion;
	struct chupa_pose pose;
	struct chupa_draw_pose *draws;
	unsigned clip;
};

static bool draw_glb(void *context, struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	float seconds, uint8_t *probe)
{
	struct glb_player *player = context;
	return chupa_glb_sample(&player->motion,player->clip,seconds,&player->pose,player->draws) &&
		chupa_renderer3_draw_poses(renderer,camera,player->draws,player->motion.binding_count,probe);
}

/* Compute first-frame bounds once. Joint palettes already contain the
 * armature transform; the unskinned mesh node bounds can be far away. */
static struct chupa_bounds3 initial_bounds(const struct chupa_scene3 *scene, size_t index,
	const struct glb_player *player)
{
	const struct chupa_instance3 *instance = &scene->instances[index];
	const struct chupa_primitive3 *p = &scene->primitives[instance->primitive];
	if (!player->draws) return chupa_world_bounds(p->bounds,instance->world);
	const struct chupa_draw_pose *draw = &player->draws[index];
	if (!draw->pose) return chupa_world_bounds(p->bounds,draw->world.m);
	struct chupa_bounds3 box = {0};
	for (size_t i = 0; i < p->count; i++)
	{
		size_t vertex = scene->indices[p->first+i];
		const struct chupa_influence *v = &player->motion.weights[vertex];
		struct chupa_vec3 point = scene->mesh.vertices[vertex].position;
		for (int axis = 0; axis < 3; axis++)
		{
			float value = 0;
			for (int k = 0; k < 4; k++)
			{
				const float *m = draw->pose->skin[v->joint[k]].m + axis;
				value += v->weight[k]*(m[0]*point.x + m[4]*point.y + m[8]*point.z + m[12]);
			}
			if (!i || value < box.min[axis]) box.min[axis] = value;
			if (!i || value > box.max[axis]) box.max[axis] = value;
		}
	}
	return chupa_world_bounds(box,draw->world.m);
}

/* Imported scenes use world bounds for the initial view, not room collision coordinates. */
static bool frame_scene(const struct chupa_scene3 *scene, const struct glb_player *player, struct chupa_camera3 *camera)
{
	struct chupa_bounds3 bounds = {0};
	bool first = true;
	for (size_t i = 0; i < scene->instance_count; i++)
	{
		if (scene->primitives[scene->instances[i].primitive].material.surface.sky)
			continue;
		struct chupa_bounds3 box = initial_bounds(scene,i,player);
		for (int axis = 0; axis < 3; axis++)
		{
			if (!isfinite(box.min[axis]) || !isfinite(box.max[axis]))
				return false;
			if (first || box.min[axis] < bounds.min[axis]) bounds.min[axis] = box.min[axis];
			if (first || box.max[axis] > bounds.max[axis]) bounds.max[axis] = box.max[axis];
		}
		first = false;
	}
	float size = 0, center[3];
	for (int k = 0; k < 3; k++)
	{
		size = fmaxf(size,bounds.max[k]-bounds.min[k]);
		center[k] = bounds.min[k] + (bounds.max[k]-bounds.min[k])*.5f;
	}
	if (!(size > 0 && isfinite(size*16.f)))
		return false;
	*camera = (struct chupa_camera3){{center[0]-1.5f*size, center[1], center[2]}, 0, 0, 1.15f,
		size*.001f, size*16.f};
	return true;
}

static bool probe_scene(struct chupa_renderer3 *renderer, struct chupa_camera3 camera)
{
	uint8_t pixels[CHUPA_PROBE_WIDTH*4];
	if (!chupa_renderer3_draw(renderer,camera,pixels))
		return false;
	struct chupa_render_stats stats = chupa_renderer3_stats(renderer);
	uint8_t *center = pixels + CHUPA_PROBE_WIDTH*2;
	printf("GLB: %zu draws, %zu triangles, center RGB %u %u %u\n", stats.draws, stats.triangles,
		center[2], center[1], center[0]);
	if (!(center[0] || center[1] || center[2]))
	{
		unsigned visible = 0;
		for (size_t i = 0; i < CHUPA_PROBE_WIDTH; i++)
			visible += pixels[4*i] || pixels[4*i+1] || pixels[4*i+2];
		printf("GLB: %u nonblack samples on the center row\n", visible);
	}
	camera.yaw = 3.14159265f;
	return stats.draws && chupa_renderer3_draw(renderer,camera,pixels) &&
		chupa_renderer3_stats(renderer).draws == 0;
}

static bool probe_motion(struct glb_player *player, struct chupa_renderer3 *renderer, struct chupa_camera3 camera)
{
	uint8_t pixels[CHUPA_PROBE_WIDTH*4];
	const struct chupa_glb_motion *motion = &player->motion;
	float duration = motion->clip_count ? motion->clips[player->clip].duration : 0;
	for (int i = 0; i < 2; i++)
	{
		if (!draw_glb(player,renderer,camera,duration*.5f*i,pixels)) return false;
		const uint8_t *center = pixels + CHUPA_PROBE_WIDTH*2;
		struct chupa_render_stats stats = chupa_renderer3_stats(renderer);
		if (!stats.draws) return false;
		printf("GLB clip %u frame %d: %zu draws, center RGB %u %u %u\n",
			player->clip,i,stats.draws,center[2],center[1],center[0]);
	}
	return true;
}

bool room3_glb(const char *path, bool smoke, unsigned clip)
{
	struct chupa_scene3 scene;
	struct chupa_camera3 camera;
	struct glb_player player = {.clip=clip};
	struct chupa_glb_motion *motion = &player.motion;
#ifdef CHUPA_HALO_HOST
	const char *error = chupa_glb_load_images(path,&scene,motion,halo_texture_ktx2);
#else
	const char *error = chupa_glb_load_motion(path,&scene,motion);
#endif
	bool animated = motion->joint_count != 0;
	if (!error && clip && clip >= motion->clip_count) error = "clip index out of range";
	if (!error && animated)
	{
		player.draws = calloc(scene.instance_count,sizeof(*player.draws));
		if (!player.draws || !chupa_glb_sample(motion,clip,0,&player.pose,player.draws))
			error = "cannot sample first pose";
		else
			printf("GLB: %u rig nodes, %zu clips, playing %u\n",motion->joint_count,motion->clip_count,clip);
	}
	if (!error && !frame_scene(&scene,&player,&camera)) error = "invalid scene bounds";
	if (error) fprintf(stderr,"GLB %s: %s\n",path,error);
	struct chupa_host *host = error ? NULL : chupa_host_open_3d("Chupa GLB | Mouse look, Q/E height",960,540);
	struct chupa_renderer3 *renderer = NULL;
	if (host && animated)
	{
		struct chupa_skin_stream skin = {motion->weights,scene.mesh.count,motion->joint_count};
		renderer = chupa_renderer3_skinned(host,&scene,skin,smoke);
	}
	else if (host)
		renderer = chupa_renderer3_scene(host,&scene,smoke);
	chupa_glb_free(&scene);
	free(motion->weights);
	motion->weights = NULL;
	bool ok = false;
	const char *capture = smoke ? getenv("CHUPA_CAPTURE") : NULL;
	if (renderer && capture)
	{
		const char *pose = getenv("CHUPA_CAMERA");
		if (!animated && pose && sscanf(pose,"%f %f %f %f %f %f",&camera.eye.x,&camera.eye.y,
			&camera.eye.z,&camera.yaw,&camera.pitch,&camera.vertical_fov)==6)
		{
			camera.near_z = .03f;
			camera.far_z = 3121.f;
			ok = chupa_renderer3_capture(renderer,camera,capture);
		}
		else fprintf(stderr,"Capture requires a static GLB and CHUPA_CAMERA: x y z yaw pitch vfov\n");
	}
	else if (renderer && smoke)
		ok = animated ? probe_motion(&player,renderer,camera) : probe_scene(renderer,camera);
	else if (renderer)
		ok = room3_play(host,renderer,NULL,0,camera,animated ? draw_glb : NULL,&player);
	if (!error && !ok) fprintf(stderr,"GLB render failed: %s\n",chupa_host_error());
	if (renderer) chupa_renderer3_close(renderer);
	if (host) chupa_host_close(host);
	free(player.draws);
	chupa_glb_motion_free(motion);
	return ok;
}

bool room3_run(const struct chupa_room *room, float radius, bool smoke)
{
	struct chupa_vertex3 vertices[VERTICES];
	struct chupa_mesh3 mesh = {vertices, 0, VERTICES};
	if (room->solid_count != ROOM_WALL_COUNT || !build_room(&mesh, room))
	{
		fprintf(stderr, "room demo: invalid geometry\n");
		return false;
	}
	struct chupa_host *host = chupa_host_open_3d("Chupa Room | Mouse look, Q/E height", 960, 540);
	struct chupa_renderer3 *renderer = host ? upload(host, &mesh, smoke) : NULL;
	struct chupa_camera3 camera = {{220,160,48}, 1.28f, -.14f, 1.15f, 1.f, 1200.f};
	bool ok = renderer && (smoke ? gpu_smoke(renderer, camera, room, radius) :
		room3_play(host, renderer, room, radius, camera,NULL,NULL));
	if (!ok)
		fprintf(stderr, "room demo: GPU render or validation failed: %s\n", chupa_host_error());
	if (renderer)
		chupa_renderer3_close(renderer);
	if (host)
		chupa_host_close(host);
	return ok;
}
