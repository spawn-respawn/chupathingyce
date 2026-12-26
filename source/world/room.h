#ifndef CHUPA_WORLD_ROOM_H
#define CHUPA_WORLD_ROOM_H

#include <stddef.h>

struct chupa_point2 { float x, y; };
struct chupa_box2 { float left, top, right, bottom; };

/* A finite rectangular play area with immutable, axis-aligned solids.
 * X increases right and Y down. Boxes have positive area. Solids must
 * remain alive while in use. */
struct chupa_room
{
	struct chupa_box2 bounds;
	const struct chupa_box2 *solids;
	size_t solid_count;
};

#endif
