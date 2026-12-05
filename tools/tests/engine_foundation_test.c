#include "../../engine/core/fixed_step.h"
#include "../../engine/memory/arena.h"
#include "../../engine/memory/byte_queue.h"
#include "../../engine/memory/hash_probe.h"
#include "../../engine/physics/room_collision.h"

#include <assert.h>
#include <string.h>

static void test_arena(void)
{
	unsigned char storage[65];
	struct chupa_arena arena = {storage + 1, 64, 0};
	assert(chupa_arena_allocate(&arena, 1, 1) == storage + 1);
	const size_t mark = arena.used;
	unsigned char *second = chupa_arena_allocate(&arena, 12, 16);
	assert(second != NULL && ((uintptr_t)second & 15) == 0);

	const size_t used = arena.used;
	assert(!chupa_arena_allocate(&arena, SIZE_MAX, 16));
	assert(!chupa_arena_allocate(&arena, 0, 1));
	assert(!chupa_arena_allocate(&arena, 1, 3));
	assert(!chupa_arena_allocate(&arena, 1, 0));
	assert(!chupa_arena_rewind(&arena, used + 1));
	assert(arena.used == used);
	assert(chupa_arena_rewind(&arena, mark));
	assert(chupa_arena_allocate(&arena, 12, 16) == second);

	assert(chupa_arena_rewind(&arena, 0));
	assert(chupa_arena_allocate(&arena, 64, 1) == storage + 1);
	assert(arena.used == arena.capacity);
	assert(!chupa_arena_allocate(&arena, 1, 1));
}

static enum chupa_hash_slot test_hash_inspect(void *context, size_t index)
{
	const enum chupa_hash_slot *slots = context;
	return slots[index];
}

static void test_hash_probe(void)
{
	enum chupa_hash_slot slots[] = {
		CHUPA_HASH_MATCH, CHUPA_HASH_OCCUPIED, CHUPA_HASH_EMPTY, CHUPA_HASH_OCCUPIED,
	};
	size_t index = 99;
	assert(chupa_hash_probe(4, 3, test_hash_inspect, slots, &index) == CHUPA_HASH_FOUND && index == 0);
	slots[0] = CHUPA_HASH_OCCUPIED;
	assert(chupa_hash_probe(4, 3, test_hash_inspect, slots, &index) == CHUPA_HASH_VACANT && index == 2);
	slots[2] = CHUPA_HASH_OCCUPIED;
	index = 99;
	assert(chupa_hash_probe(4, 3, test_hash_inspect, slots, &index) == CHUPA_HASH_FULL && index == 99);
	assert(chupa_hash_probe(0, 3, test_hash_inspect, slots, &index) == CHUPA_HASH_FULL);
	assert(chupa_hash_probe(3, 3, test_hash_inspect, slots, &index) == CHUPA_HASH_FULL);
	assert(chupa_hash_should_backshift(3, 3, 1, 0));
	assert(chupa_hash_should_backshift(3, 3, 1, 3));
	assert(!chupa_hash_should_backshift(3, 0, 1, 3));
	assert(!chupa_hash_should_backshift(3, 1, 1, 3));
}

static void test_queue(void)
{
	unsigned char storage[6];
	struct chupa_byte_queue queue = {storage, sizeof(storage), 0, 0};
	char out[5] = {0};

	assert(chupa_byte_queue_free(&queue) == sizeof(out));
	assert(chupa_byte_queue_write(&queue, "abcd", 4));
	assert(!chupa_byte_queue_write(&queue, "xy", 2));
	assert(chupa_byte_queue_read(&queue, out, 3, true));
	assert(!memcmp(out, "abc", 3));
	assert(chupa_byte_queue_write(&queue, "efgh", 4));
	assert(chupa_byte_queue_free(&queue) == 0);
	assert(chupa_byte_queue_read(&queue, out, sizeof(out), false));
	assert(chupa_byte_queue_size(&queue) == sizeof(out));
	assert(!memcmp(out, "defgh", sizeof(out)));
	assert(chupa_byte_queue_read(&queue, out, sizeof(out), true));
	assert(chupa_byte_queue_size(&queue) == 0);
	assert(!chupa_byte_queue_read(&queue, out, 1, true));
	assert(!memcmp(out, "defgh", sizeof(out)));
	assert(chupa_byte_queue_read(&queue, NULL, 0, true));
}

static void test_clock(void)
{
	struct chupa_fixed_step clock = {0};
	assert(chupa_fixed_step_ticks(&clock, 9, 10, 4) == 0);
	assert(chupa_fixed_step_ticks(&clock, 1, 10, 4) == 1);
	assert(chupa_fixed_step_ticks(&clock, 105, 10, 4) == 4);
	assert(clock.remainder_ns == 5);
	assert(chupa_fixed_step_ticks(&clock, 5, 10, 4) == 1);
	assert(chupa_fixed_step_ticks(&clock, UINT64_MAX, 1, 4) == 4);
}

static void test_collision(void)
{
	const struct chupa_box2 solids[] = {{40, 10, 45, 35}, {75, 10, 80, 35}};
	const struct chupa_room room = {{0, 0, 100, 100}, solids, 2};
	struct chupa_point2 p;

	/* Large moves stop at the nearest blocker in either direction. */
	p = chupa_room_move(&room, (struct chupa_point2){10, 20}, (struct chupa_point2){200, 0}, 2);
	assert(p.x == 38 && p.y == 20);
	p = chupa_room_move(&room, (struct chupa_point2){90, 20}, (struct chupa_point2){-200, 0}, 2);
	assert(p.x == 82 && p.y == 20);
	/* X hits the solid, Y slides along it. */
	p = chupa_room_move(&room, (struct chupa_point2){38, 20}, (struct chupa_point2){5, 30}, 2);
	assert(p.x == 38 && p.y == 50);
	p = chupa_room_move(&room, p, (struct chupa_point2){200, -200}, 2);
	assert(p.x == 98 && p.y == 2);
}

int main(void)
{
	test_arena();
	test_hash_probe();
	test_queue();
	test_clock();
	test_collision();
	return 0;
}
