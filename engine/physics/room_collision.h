#ifndef CHUPA_PHYSICS_ROOM_COLLISION_H
#define CHUPA_PHYSICS_ROOM_COLLISION_H

#include "../world/room.h"

/* Sweep a square through a static room, clipping X and then Y (wall sliding).
 * Start inside the room without penetrating solids. Touching is allowed.
 * Inputs must be finite; the square must fit within the room bounds.
 * half_extent must be positive. O(solid_count);
 * no allocation, no motion substeps, and no tunneling along either axis. */
struct chupa_point2 chupa_room_move(const struct chupa_room *room,
	struct chupa_point2 start, struct chupa_point2 delta, float half_extent);

#endif
