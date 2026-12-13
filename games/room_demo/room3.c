#include "room3.h"
#include "room_asset.h"
#include "platform/glb.h"
#include "core/fixed_step.h"
#include "physics/room_collision.h"
#include "platform/sdl_host.h"
#include "render/renderer3.h"
#include <stdio.h>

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
	struct chupa_texture3 texture = {&pixels[0][0][0], TEXELS, TEXELS};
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

static bool metal_smoke(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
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
	puts("Metal smoke: textured wall, occlusion, camera reversal and collision passed");
	return true;
}

static bool play(struct chupa_host *host, struct chupa_renderer3 *renderer, const struct chupa_room *room,
	float radius, struct chupa_camera3 camera)
{
	struct chupa_fixed_step timer = {0};
	uint64_t previous = chupa_host_now_ns(), start = previous;
	unsigned frames = 0;
	for (;;)
	{
		struct chupa_host_input input = chupa_host_poll();
		if (input.quit)
			return true;
		uint64_t now = chupa_host_now_ns();
		uint32_t ticks = chupa_fixed_step_ticks(&timer, now-previous, 16666667u, 4);
		previous = now;
		for (uint32_t i = 0; i < ticks; i++)
			move_camera(&camera, room, radius, input);
		if (!chupa_renderer3_draw(renderer, camera, NULL))
			return false;
		frames++;
		uint64_t elapsed = chupa_host_now_ns() - start;
		if (elapsed >= 1000000000)
		{
			char title[128];
			struct chupa_render_stats stats = chupa_renderer3_stats(renderer);
			snprintf(title, sizeof(title), "Chupa | Metal | %.1f FPS | %.2f ms/frame | %zu draws | %zu triangles",
				frames*1e9/elapsed, elapsed/1e6/frames, stats.draws, stats.triangles);
			if (!chupa_host_title(host, title))
				return false;
			frames = 0;
			start += elapsed;
		}
	}
}

/* Imported scenes use world bounds for the initial view, not room collision coordinates. */
static bool frame_scene(const struct chupa_scene3 *scene, struct chupa_camera3 *camera)
{
	struct chupa_bounds3 bounds = {0};
	for (size_t i = 0; i < scene->instance_count; i++)
	{
		const struct chupa_instance3 *instance = &scene->instances[i];
		struct chupa_bounds3 box = chupa_world_bounds(scene->primitives[instance->primitive].bounds, instance->world);
		for (int axis = 0; axis < 3; axis++)
		{
			if (!isfinite(box.min[axis]) || !isfinite(box.max[axis]))
				return false;
			if (!i || box.min[axis] < bounds.min[axis]) bounds.min[axis] = box.min[axis];
			if (!i || box.max[axis] > bounds.max[axis]) bounds.max[axis] = box.max[axis];
		}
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
	camera.yaw = 3.14159265f;
	return stats.draws && chupa_renderer3_draw(renderer,camera,pixels) &&
		chupa_renderer3_stats(renderer).draws == 0;
}

bool room3_glb(const char *path, bool smoke)
{
	struct chupa_scene3 scene;
	struct chupa_camera3 camera;
	const char *error = chupa_glb_load(path,&scene);
	if (error || !frame_scene(&scene,&camera))
	{
		fprintf(stderr,"GLB %s: %s\n",path,error ? error : "invalid scene bounds");
		chupa_glb_free(&scene);
		return false;
	}
	struct chupa_host *host = chupa_host_open_3d("Chupa GLB | WASD move, IJKL look, Q/E height",960,540);
	struct chupa_renderer3 *renderer = host ? chupa_renderer3_scene(host,&scene,smoke) : NULL;
	chupa_glb_free(&scene);
	bool ok = renderer && (smoke ? probe_scene(renderer,camera) : play(host,renderer,NULL,0,camera));
	if (!ok)
		fprintf(stderr,"GLB render or culling failed: %s\n",chupa_host_error());
	if (renderer)
		chupa_renderer3_close(renderer);
	if (host)
		chupa_host_close(host);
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
	struct chupa_host *host = chupa_host_open_3d("Chupa Room | WASD move, IJKL look, Q/E height", 960, 540);
	struct chupa_renderer3 *renderer = host ? upload(host, &mesh, smoke) : NULL;
	struct chupa_camera3 camera = {{220,160,48}, 1.28f, -.14f, 1.15f, 1.f, 1200.f};
	bool ok = renderer && (smoke ? metal_smoke(renderer, camera, room, radius) :
		play(host, renderer, room, radius, camera));
	if (!ok)
		fprintf(stderr, "room demo: Metal render or validation failed: %s\n", chupa_host_error());
	if (renderer)
		chupa_renderer3_close(renderer);
	if (host)
		chupa_host_close(host);
	return ok;
}
