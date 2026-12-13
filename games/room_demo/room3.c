#include "room3.h"
#include "room_asset.h"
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
	camera->eye.z = fminf(HEIGHT-radius, fmaxf(radius, camera->eye.z + input.rise*2.f));
	float x = cosf(camera->yaw), y = sinf(camera->yaw);
	float speed = input.x && input.y ? 2.12132f : 3.f;
	struct chupa_point2 delta = {(-input.y*x - input.x*y)*speed, (-input.y*y + input.x*x)*speed};
	struct chupa_point2 pos = {camera->eye.x, camera->eye.y};
	pos = chupa_room_move(room, pos, delta, radius);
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
	float radius, size_t triangles, bool smoke)
{
	struct chupa_camera3 camera = {{220,160,48}, 1.28f, -.14f, 1.15f, 1.f, 1200.f};
	if (smoke)
		return metal_smoke(renderer, camera, room, radius);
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
			snprintf(title, sizeof(title), "Chupa Room | Metal | %.1f FPS | %.2f ms/frame | %zu triangles",
				frames*1e9/elapsed, elapsed/1e6/frames, triangles);
			if (!chupa_host_title(host, title))
				return false;
			frames = 0;
			start += elapsed;
		}
	}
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
	bool ok = renderer && play(host, renderer, room, radius, mesh.count/3, smoke);
	if (!ok)
		fprintf(stderr, "room demo: Metal render or validation failed: %s\n", chupa_host_error());
	if (renderer)
		chupa_renderer3_close(renderer);
	if (host)
		chupa_host_close(host);
	return ok;
}
