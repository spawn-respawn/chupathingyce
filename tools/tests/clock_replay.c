/* Only the replay test redirects game_time.c's end-of-tick call here.
 * Use the actual macOS game's public ABI, file I/O and image validation. */
#include "../../games/halo_chupa/simulation_clock.h"
#include "../../games/halo_chupa/live_objects.h"
#include "../../games/halo_chupa/map_arrays.h"
#include "../../engine/serialization/crc32.h"
#include <time.h>
#include "../../games/halo/gameplay/devices/device_group_store.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

extern void determinism_check_tick_end(void);
extern unsigned char determinism_check_replaying(void);
extern int game_time_get(void);
extern int32_t datum_new(struct data_array *array);
extern void datum_delete(struct data_array *array, int32_t id);
extern void *datum_get(struct data_array *array, int32_t id);
extern int32_t light_volume_new(int32_t definition);
extern void light_volume_delete(int32_t index);
extern int32_t lightning_new(int32_t definition);
extern void lightning_delete(int32_t index);
extern unsigned char widgets_need_lighting(int32_t index);
extern void game_state_save(void);
extern unsigned char game_state_port_saved_game_valid(void);
extern unsigned char game_state_read_from_file(void);

/* Standalone chain: leave the live object's root untouched. */
static uint32_t attach(struct chupa_datum_pool *pool, uint16_t type, uint32_t child, uint32_t next)
{
    uint32_t handle = chupa_datum_new(pool);
    unsigned char *row = chupa_datum_get(pool, handle);
    if (!row || pool->stride != 12) exit(108);
    memcpy(row+2, &type, 2);
    memcpy(row+4, &child, 4);
    memcpy(row+8, &next, 4);
    return handle;
}

/* Hash every active header and payload in physical order. Exclude cached
 * host pointers; verify those independently against the new backing. */
static uint32_t object_digest(void)
{
    struct halo_object_store *s = &chupa_objects.store;
    struct chupa_block_pool *p = &s->blocks;
    uint32_t counts[] = {s->headers.cursor, s->headers.end, s->headers.live, s->headers.next,
                         p->end, p->free_bytes, p->first, p->last};
    uint32_t crc = chupa_crc32_update(chupa_crc32_begin(), counts, sizeof(counts));
    unsigned seen = 0;
    for (uint16_t i = p->first; i != UINT16_MAX; i = p->slots[i].next) {
        if (i >= p->count || ++seen > s->headers.live) exit(111);
        struct chupa_block *b = p->slots+i;
        struct object_header_datum *h = chupa_datum_get(&s->headers, b->owner);
        if (h != halo_live_rows(&chupa_objects)+i || h->data_size <= 0 ||
            (unsigned char *)h->datum != p->bytes + b->offset + chupa_objects.prefix) exit(112);
        crc = chupa_crc32_update(crc, b, sizeof(*b));
        crc = chupa_crc32_update(crc, h, offsetof(struct object_header_datum, datum));
        crc = chupa_crc32_update(crc, h->datum, h->data_size);
    }
    if (!seen || seen != s->headers.live) exit(113);
    return crc;
}

static void relocate_objects(void)
{
    struct halo_object_store *s = &chupa_objects.store;
    uint16_t count = s->headers.capacity;
    uint32_t capacity = s->blocks.capacity;
    struct object_header_datum *rows = calloc(count, sizeof(*rows));
    struct chupa_block *slots = calloc(count, sizeof(*slots));
    void *bytes = malloc(capacity);
    if (!rows || !slots || !bytes) exit(114);
    memset(s->headers.records, 0xa5, (size_t)count*s->headers.stride);
    memset(s->blocks.bytes, 0xa5, s->blocks.end);
    memset(s->blocks.slots, 0xa5, (size_t)count*sizeof(*slots));
    if (!halo_live_init(&chupa_objects, rows, slots, count, bytes, capacity, chupa_objects.prefix, 1)) exit(115);
}

/* Check the same ABI as the legacy image fixture. Ignore vacant payloads. */
static uint32_t map_digest(void)
{
    uint32_t crc = chupa_crc32_begin();
    for (unsigned i = 0; i < HALO_MAP_COUNT; ++i) {
        struct halo_map_array *binding = &halo_map_arrays[i];
        unsigned char *live = (void *)binding->live;
        if (!halo_map_owns(live) || halo_map_owns(binding->image)) exit(120);
        crc = chupa_crc32_update(crc, live+HALO_DATUM_COUNTS, 8);
        for (unsigned j = 0; j < binding->count; ++j) {
            unsigned char *row = live+HALO_DATUM_HEADER+j*binding->stride;
            if (row[0] || row[1]) crc = chupa_crc32_update(crc, row, binding->stride);
        }
    }
    return crc;
}

void clock_replay_tick(void)
{
    static int tested;
    if (!tested && determinism_check_replaying() && game_time_get() == 120) {
        unsigned char expected[CHUPA_CLOCK_BYTES];
        struct device_group_store *groups = chupa_device_groups();
        unsigned char expected_groups[DEVICE_GROUP_IMAGE] = {0};
        unsigned char restored_groups[DEVICE_GROUP_IMAGE] = {0};
        struct chupa_datum_pool *volumes = chupa_light_volumes();
        static unsigned char original[65536], snapshot[65536], restored[65536];
        size_t baseline = halo_simulation_pools_save(original, sizeof(original));
        if (!baseline) exit(98);
        /* Exercise actual widget lifetime even on maps without light volumes.
         * The synthetic definition is never submitted to the renderer. */
        int32_t first = light_volume_new(0x12340007);
        int32_t second = light_volume_new(0x12340008);
        if (first == -1 || second == -1) exit(99);
        light_volume_delete(first);
        int32_t bolt = lightning_new(0x1234000a);
        if (bolt == -1) exit(105);
        struct chupa_datum_pool *nodes = chupa_widgets();
        uint32_t tail = attach(nodes, HALO_WIDGET_LIGHTNING, bolt, UINT32_MAX);
        uint32_t head = attach(nodes, HALO_WIDGET_VOLUME, second, tail);
        if (widgets_need_lighting((int32_t)head)) exit(109);
        size_t bytes = halo_simulation_pools_save(snapshot, sizeof(snapshot));
        if (!bytes) exit(100);
        tested = 1;
        if (!device_group_capture(groups, expected_groups, sizeof(expected_groups))) exit(95);
        uint32_t digest = object_digest(), map_crc = map_digest();
        fprintf(stderr, "Chupa arrays: %zu native bytes, %u pools\n", halo_map_arena.used, HALO_MAP_COUNT);
        clock_t start = clock();
        for (int i = 0; i < 100; ++i) if (!halo_objects_capture_image()) exit(116);
        fprintf(stderr, "Chupa objects: live=%u end=%u prefix=%u capture=%.1f us CPU\n",
                chupa_objects.store.headers.live, chupa_objects.store.blocks.end, chupa_objects.prefix,
                1e4*(clock()-start)/CLOCKS_PER_SEC);
        /* Damage a late owner size in the projection, not native memory. */
        struct data_array *array = chupa_objects.image_headers;
        struct memory_pool *pool = chupa_objects.image_blocks;
        struct object_header_datum *saved = (void *)((unsigned char *)array + HALO_DATUM_HEADER);
        uint16_t last = chupa_objects.store.blocks.last;
        int16_t size = saved[last].data_size;
        if (!halo_objects_validate_image(array, pool, nodes)) exit(118);
        saved[last].data_size = 0;
        if (halo_objects_validate_image(array, pool, nodes) || object_digest() != digest) exit(119);
        saved[last].data_size = size;
        game_state_save();
        if (!game_state_port_saved_game_valid()) exit(91);
        memcpy(expected,chupa_clock_slot(),sizeof(expected));
        chupa_clock_commit(&(struct chupa_sim_clock){.initialized=1,.local_time=17,.server_time=18});
        if (game_time_get() != 17 || !chupa_clock_capture()) exit(92);
        /* Even a map without placed groups must recover its allocator. */
        chupa_datum_reset(&groups->pool, 7);
        if (chupa_datum_new(&groups->pool) == UINT32_MAX) exit(96);
        groups->rows[0].actual_value = 0.375f;
        if (!chupa_datum_delete(nodes, head) || !chupa_datum_delete(nodes, tail)) exit(110);
        light_volume_delete(second);
        lightning_delete(bolt);
        /* Even with no campaign AI on this map, allocate through the actual
         * actor descriptor, leave a hole and require the file to undo it. */
        struct data_array *actors = halo_map_arrays[HALO_ACTORS].live;
        int32_t old = datum_new(actors), other = datum_new(actors);
        if (old == -1 || other == -1 || !halo_map_owns(datum_get(actors, other))) exit(121);
        datum_delete(actors, old);
        relocate_objects();
        if (!game_state_read_from_file()) exit(93);
        if (object_digest() != digest || map_digest() != map_crc) exit(117);
        fprintf(stderr, "Chupa objects: restored at new addresses\n");
        if (halo_simulation_pools_save(restored, sizeof(restored)) != bytes ||
            memcmp(snapshot, restored, bytes)) exit(101);
        if (!chupa_datum_get(chupa_lightnings(), bolt) || widgets_need_lighting((int32_t)head)) exit(106);
        chupa_datum_reset(nodes, 1);
        lightning_delete(bolt);
        int32_t next_bolt = lightning_new(0x1234000b);
        if (next_bolt == -1 || next_bolt == bolt || (uint16_t)next_bolt != (uint16_t)bolt) exit(107);
        int32_t next = light_volume_new(0x12340009);
        if (next == -1 || next == first || (uint16_t)next != (uint16_t)first ||
            chupa_datum_get(volumes, first)) exit(102);
        /* Relocate only the live native rows. Leave the guest image slot fixed
         * and poison the old rows to expose any cached host addresses. */
        size_t row_bytes = (size_t)volumes->capacity * volumes->stride;
        unsigned char *moved = malloc(row_bytes);
        if (!moved || moved == volumes->records) exit(104);
        memset(volumes->records, 0xa5, row_bytes);
        volumes->records = moved;
        chupa_datum_reset(volumes, 1);
        if (!halo_simulation_pools_restore(snapshot, bytes) ||
            volumes->records != moved ||
            chupa_datum_get(volumes, second) != moved + (uint16_t)second * volumes->stride ||
            halo_simulation_pools_save(restored, sizeof(restored)) != bytes ||
            memcmp(snapshot, restored, bytes) ||
            !chupa_datum_get(chupa_lightnings(), bolt) ||
            !chupa_datum_get(nodes, tail) || widgets_need_lighting((int32_t)head) ||
            light_volume_new(0x12340009) != next ||
            !halo_simulation_pools_restore(original, baseline)) exit(103);
        if (!device_group_capture(groups, restored_groups, sizeof(restored_groups)) ||
            memcmp(expected_groups, restored_groups, sizeof(expected_groups))) exit(97);
        if (game_time_get() != 120 || !chupa_clock_capture() ||
            memcmp(expected,chupa_clock_slot(),sizeof(expected))) exit(94);
        fprintf(stderr,"Chupa clock: checkpoint restored at tick 120\n");
    }
    determinism_check_tick_end();
}
