#ifndef ROOM_DEMO_ASSET_H
#define ROOM_DEMO_ASSET_H

#include "world/room.h"

/* The demo owns its format and policies. Engine asset storage is untyped. */
enum { ROOM_WALL_COUNT = 3, ROOM_ASSET_BYTES_MAX = 256 };
struct room_geometry
{
	struct chupa_box2 walls[ROOM_WALL_COUNT];
};

int room_geometry_decode(const void *encoded, size_t encoded_bytes, void *decoded, size_t decoded_bytes);

#endif
