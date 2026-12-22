#include "assets/asset_cache.h"
#include "core/fixed_step.h"
#include "memory/arena.h"
#include "room_asset.h"
#include "physics/room_collision.h"
#include "platform/sdl_host.h"

#if defined(CHUPA_METAL) || defined(CHUPA_VULKAN)
#include "room3.h"
#ifdef CHUPA_HALO_HOST
#include "../halo/main/preview/world.h"
#endif
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WINDOW_WIDTH = 800, WINDOW_HEIGHT = 480, PLAYER_HALF = 12, SMOKE_FRAMES = 32 };
static const struct chupa_box2 room_bounds = {32, 32, 768, 448};

static bool load_geometry(const char *path, struct room_geometry *geometry)
{
	struct chupa_asset_source source;
	struct chupa_asset_cache cache;
	struct chupa_asset_entry entry;
	struct chupa_asset_view view;
	unsigned char workspace[sizeof(*geometry) + ROOM_ASSET_BYTES_MAX];
	struct chupa_arena arena = {workspace, sizeof(workspace), 0};
	FILE *file;
	enum chupa_asset_status status;
	bool ok = false;

	if (!chupa_asset_file_open(path, &file, &source))
	{
		fprintf(stderr, "room demo: cannot open %s\n", path);
		return false;
	}
	if (source.bytes > 0 && source.bytes <= ROOM_ASSET_BYTES_MAX)
	{
		size_t scratch_bytes = (size_t)source.bytes;
		void *storage = chupa_arena_allocate(&arena, sizeof(*geometry), 1);
		void *scratch = chupa_arena_allocate(&arena, scratch_bytes, 1);
		entry = (struct chupa_asset_entry){0, scratch_bytes, sizeof(*geometry), room_geometry_decode};
		if (storage && scratch)
		{
			status = chupa_asset_cache_init(&cache, source, &entry, 1, storage, sizeof(*geometry), 1,
				scratch, scratch_bytes);
			if (status == CHUPA_ASSET_OK)
				status = chupa_asset_acquire(&cache, 0, &view);
			if (status == CHUPA_ASSET_OK)
			{
				memcpy(geometry, view.data, view.bytes);
				ok = chupa_asset_release(&cache, 0);
			}
		}
	}
	if (fclose(file) != 0)
		ok = false;
	if (!ok)
		fprintf(stderr, "room demo: cannot load room geometry from %s\n", path);
	return ok;
}

static bool draw(struct chupa_host *host, const struct chupa_room *room, struct chupa_point2 player)
{
	const struct chupa_box2 body = {player.x - PLAYER_HALF, player.y - PLAYER_HALF,
		player.x + PLAYER_HALF, player.y + PLAYER_HALF};
	size_t i;

	if (!chupa_host_clear(host, 0x16202a) || !chupa_host_box(host, room->bounds, 0x2f4558))
		return false;
	for (i = 0; i < room->solid_count; i++)
		if (!chupa_host_box(host, room->solids[i], 0x151e27))
			return false;
	return chupa_host_box(host, body, 0x81e7c1) && chupa_host_present(host);
}

static bool run(struct chupa_host *host, const struct chupa_room *room, bool smoke)
{
	struct chupa_fixed_step timer = {0};
	struct chupa_point2 player = {220, 160};
	uint64_t previous = chupa_host_now_ns();
	unsigned frame = 0;

	for (;;)
	{
		struct chupa_host_input input = chupa_host_poll();
		uint64_t now = chupa_host_now_ns();
		uint32_t ticks = chupa_fixed_step_ticks(&timer, now - previous, 16666667u, 4);
		previous = now;
		if (smoke)
		{
			/* Exercise a repeatable sweep into the first wall. */
			input.x = 1;
			input.y = 0;
			ticks = 1;
		}
		else if (input.quit)
			return true;
		while (ticks > 0)
		{
			struct chupa_point2 delta = {input.x * 3.f, input.y * 3.f};
			player = chupa_room_move(room, player, delta, PLAYER_HALF);
			--ticks;
		}
		if (!draw(host, room, player))
		{
			fprintf(stderr, "room demo render: %s\n", chupa_host_error());
			return false;
		}
		if (smoke && ++frame == SMOKE_FRAMES)
		{
			if (player.x != room->solids[0].left - PLAYER_HALF || player.y != 160.f)
			{
				fprintf(stderr, "room demo collision: expected wall contact, got (%g, %g)\n", player.x, player.y);
				return false;
			}
			puts("room demo smoke: rendered 32 frames and stopped at the wall");
			return true;
		}
		if (!smoke)
			chupa_host_yield();
	}
}

int main(int argc, char **argv)
{
	const bool smoke = argc == 2 && strcmp(argv[1], "--smoke") == 0;
	struct chupa_host *host;
	struct room_geometry geometry;
	const struct chupa_room room = {room_bounds, geometry.walls, ROOM_WALL_COUNT};
	bool ok;

#if defined(CHUPA_METAL) || defined(CHUPA_VULKAN)
#ifdef CHUPA_HALO_HOST
	if (argc == 4 && (!strcmp(argv[1],"--world") || !strcmp(argv[1],"--world-smoke")))
		return room_world(argv[2], argv[3], !strcmp(argv[1],"--world-smoke"), &((bool){false})) ? 0 : 1;
#endif
	if (argc == 2 && (!strcmp(argv[1],"--animation") || !strcmp(argv[1],"--animation-smoke")))
		return room3_animation(!strcmp(argv[1],"--animation-smoke")) ? 0 : 1;
	if ((argc == 3 || argc == 5) && (!strcmp(argv[1],"--glb") || !strcmp(argv[1],"--glb-smoke")))
	{
		unsigned long clip = 0;
		if (argc == 5)
		{
			char *end;
			clip = strtoul(argv[4],&end,10);
			if (strcmp(argv[3],"--clip") || argv[4][0] < '0' || argv[4][0] > '9' || *end || clip > 255)
			{
				fprintf(stderr,"expected --clip INDEX (0..255)\n");
				return 2;
			}
		}
		return room3_glb(argv[2], !strcmp(argv[1],"--glb-smoke"), (unsigned)clip) ? 0 : 1;
	}
	const bool gpu_smoke = argc == 2 && (!strcmp(argv[1], "--gpu-smoke") ||
		!strcmp(argv[1], "--metal-smoke"));
	if (argc != 1 && !smoke && !gpu_smoke)
	{
		fprintf(stderr, "usage: %s [--smoke | --gpu-smoke | --world DIR ID | --world-smoke DIR ID | --glb FILE [--clip N] | --glb-smoke FILE [--clip N] | --animation | --animation-smoke]\n", argv[0]);
		return 2;
	}
#else
	if (argc != 1 && !smoke)
	{
		fprintf(stderr, "usage: %s [--smoke]\n", argv[0]);
		return 2;
	}
#endif
	if (!load_geometry("games/room_demo/assets/room.txt", &geometry))
		return 1;
#if defined(CHUPA_METAL) || defined(CHUPA_VULKAN)
	if (!smoke)
		return room3_run(&room, PLAYER_HALF, gpu_smoke) ? 0 : 1;
#endif
	host = chupa_host_open("Chupa Room | WASD / Arrows", WINDOW_WIDTH, WINDOW_HEIGHT, smoke);
	if (!host)
	{
		fprintf(stderr, "room demo init: %s\n", chupa_host_error());
		return 1;
	}
	ok = run(host, &room, smoke);
	chupa_host_close(host);
	return ok ? 0 : 1;
}
