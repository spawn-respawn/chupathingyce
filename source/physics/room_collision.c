#ifdef CHUPA_BLOOD_PHYSICS
#include "room_collision.h"
#include "blood_abi.h"
#include <assert.h>

struct chupa_point2 chupa_room_move(const struct chupa_room *room,
    struct chupa_point2 start, struct chupa_point2 delta, float half_extent)
{
    assert(room && (room->solids || !room->solid_count));
    assert(half_extent > 0.f);
    return chupa_blood_physics_room_move(&room->bounds, room->solids, room->solid_count,
        &start, &delta, half_extent);
}

#else
#include "room_collision.h"

#include <assert.h>

static float sweep_axis(const struct chupa_room *room, float start, float across,
	float delta, float half, int horizontal)
{
	const struct chupa_box2 *bounds = &room->bounds;
	float lower = (horizontal ? bounds->left : bounds->top) + half;
	float upper = (horizontal ? bounds->right : bounds->bottom) - half;
	float end = start + delta;
	size_t i;

	if (end < lower) end = lower;
	if (end > upper) end = upper;
	for (i = 0; i < room->solid_count; i++)
	{
		const struct chupa_box2 *solid = &room->solids[i];
		float across_min = (horizontal ? solid->top : solid->left) - half;
		float across_max = (horizontal ? solid->bottom : solid->right) + half;
		float near = (horizontal ? solid->left : solid->top) - half;
		float far = (horizontal ? solid->right : solid->bottom) + half;

		if (across <= across_min || across >= across_max) continue;
		if (start <= near && end > near) end = near;
		else if (start >= far && end < far) end = far;
	}
	return end;
}

struct chupa_point2 chupa_room_move(const struct chupa_room *room,
	struct chupa_point2 start, struct chupa_point2 delta, float half_extent)
{
	assert(room && (room->solids || !room->solid_count));
	assert(half_extent > 0.f);
	start.x = sweep_axis(room, start.x, start.y, delta.x, half_extent, 1);
	start.y = sweep_axis(room, start.y, start.x, delta.y, half_extent, 0);
	return start;
}
#endif
