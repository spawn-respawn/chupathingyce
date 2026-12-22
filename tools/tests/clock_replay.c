/* Only the replay test redirects game_time.c's end-of-tick call here.
 * Use the actual macOS game's public ABI, file I/O and image validation. */
#include "../../games/halo_chupa/simulation_clock.h"
#include "../../games/halo_chupa/script_frames.h"
#include "../../games/halo_chupa/live_objects.h"
#include "../../games/halo_chupa/map_arrays.h"
#include "../../engine/serialization/crc32.h"
#include <time.h>
#include "../../games/halo/gameplay/devices/device_group_store.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* This macOS probe retains poisoned copies of the relocated arrays. Don't
 * charge that second set to the shipping arena. */
__attribute__((constructor)) static void reserve_relocation_space(void)
{
    static unsigned char storage[18 * 1024 * 1024];
    halo_map_arena = (struct chupa_arena){storage, sizeof(storage), 0};
}

extern void determinism_check_tick_end(void);
extern unsigned char determinism_check_replaying(void);
extern int32_t determinism_check_ticks_done(void);
extern unsigned char main_menu_is_active(void);
extern int game_time_get(void);
extern int32_t datum_new(struct data_array *array);
extern void datum_delete(struct data_array *array, int32_t id);
extern void *datum_get(struct data_array *array, int32_t id);
extern int32_t light_volume_new(int32_t definition);
extern void light_volume_delete(int32_t index);
extern int32_t lightning_new(int32_t definition);
extern void lightning_delete(int32_t index);
extern unsigned char widgets_need_lighting(int32_t index);
extern int32_t object_list_new(void);
extern void object_list_add(int32_t list, int32_t object);
extern int32_t object_list_get_first(int32_t list, int32_t *ref);
extern int32_t object_list_get_next(int32_t list, int32_t *ref);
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

/* Exercise the LP64 glow projection even on a map with no live glows.
 * The following file restore discards these test allocations. */
static void probe_glow(void)
{
    struct chupa_datum_pool pools[HALO_MAP_COUNT] = {0};
    struct data_array *g = halo_map_arrays[HALO_GLOWS].live;
    struct data_array *p = halo_map_arrays[HALO_GLOW_PARTICLES].live;
    int32_t root = datum_new(g), first = datum_new(p), last = datum_new(p);
    if (root == -1 || first == -1 || last == -1) exit(122);
    unsigned char *glow = datum_get(g, root), *a = datum_get(p, first), *b = datum_get(p, last);
    for (int i = HALO_GLOWS; i <= HALO_GLOW_PARTICLES; ++i) {
        struct halo_map_array *binding = &halo_map_arrays[i];
        unsigned char *data = (void *)binding->live;
        pools[i].records = data + HALO_DATUM_HEADER;
        pools[i].stride = binding->stride;
        pools[i].capacity = binding->count;
        memcpy(&pools[i].end, data+HALO_DATUM_COUNTS+2, 2);
        memcpy(&pools[i].live, data+HALO_DATUM_COUNTS+4, 2);
    }
    if (pools[HALO_GLOWS].stride != 616 || pools[HALO_GLOW_PARTICLES].stride != 112) exit(123);
    memcpy(a+4, &first, 4);
    memcpy(b+4, &last, 4);
    memcpy(glow+592, &a, 8);
    memcpy(glow+600, &b, 8);
    memcpy(a+96, &b, 8);
    memcpy(b+104, &a, 8);
    if (!halo_glow_links_valid(pools, 1) || !halo_glow_links_valid(pools, 0)) exit(124);
    memcpy(b+96, glow+592, 8);
    if (halo_glow_links_valid(pools, 0)) exit(125);
    memset(b+96, 0, 8);
    b[106] ^= 1;
    if (halo_glow_links_valid(pools, 0)) exit(126);
    b[106] ^= 1;
    halo_glow_rebind();
    if (memcmp(glow+592, &a, 8) || memcmp(a+96, &b, 8) || memcmp(b+104, &a, 8)) exit(127);
}

/* Build all twelve retail shapes in the emptied arena. These are LP64
 * offsets, independent of the production codec's field declarations. */
static void probe_object_shapes(unsigned char *wire, size_t capacity)
{
    static const uint16_t fixed[] = {1152,1148,636,500,500,552,424,472,460,476,508,424};
    static const uint16_t field[] = {1060,1060,476,420,476,476,420,452,452,452,0,0};
    uint32_t ids[12];
    for (unsigned i = 0; i < 12; ++i) {
        unsigned count = i+1, matrices = count*52, orientations = i < 5 ? count*32 : 0;
        unsigned size = fixed[i]+matrices+2*orientations;
        ids[i] = halo_live_new(&chupa_objects, 0xabc00000u + 31-i, size);
        struct object_header_datum *row = chupa_datum_get(&chupa_objects.store.headers, ids[i]);
        if (!row) exit(134);
        unsigned char *data = (void *)row->datum;
        row->type = data[100] = i;
        data[field[i]] = 0x50+i;
        memset(data+196, 255, 12);
        memset(data+284, 255, 4);
        if (i < 2) memset(data+420, 255, 16);
        uint16_t refs[] = {orientations, orientations ? fixed[i]+matrices+orientations : 0,
                           orientations, orientations ? fixed[i]+matrices : 0, matrices, fixed[i]};
        memcpy(data+408, refs, sizeof(refs));
        memset(data+fixed[i], i+1, size-fixed[i]);
        if (i == 4) {
            uint32_t hole = halo_live_new(&chupa_objects, UINT32_MAX, 73);
            if (hole == UINT32_MAX) exit(135);
            /* Keep this block until the next allocation so deletion leaves a hole. */
            if (halo_live_new(&chupa_objects, 0xabc00040, 73) == UINT32_MAX ||
                !halo_live_delete(&chupa_objects, hole)) exit(136);
        }
    }
    if (!halo_live_delete(&chupa_objects, 0xabc00040)) exit(137);
    struct object_header_datum *rows = halo_live_rows(&chupa_objects);
    unsigned char *parent = (void *)rows[31].datum, *child = (void *)rows[30].datum;
    memcpy(parent+200, &ids[1], 4);
    if (halo_objects_save(wire, capacity)) exit(138); /* missing backlink */
    memcpy(child+204, &ids[0], 4);
    memcpy(child+200, &ids[0], 4);
    memcpy(parent+204, &ids[1], 4);
    if (halo_objects_save(wire, capacity)) exit(139); /* two-node parent cycle */
    memset(child+200, 255, 4);
    memset(parent+204, 255, 4);
    uint32_t before = object_digest();
    size_t bytes = halo_objects_save(wire, capacity);
    if (!bytes || !halo_objects_restore(wire, bytes) || object_digest() != before) exit(140);

    /* Cross-region tests use isolated candidate actor rows. Do not perturb
     * the gameplay allocator or assume Blood Gulch contains campaign AI. */
    struct chupa_datum_pool actors;
    unsigned char actor[2048];
    if (!chupa_datum_init(&actors, actor, sizeof(actor), 1, halo_map_arrays[HALO_ACTORS].stride, 7)) exit(142);
    uint32_t owner = chupa_datum_new(&actors);
    memcpy(actor+24, &ids[0], 4);
    memcpy(parent+420, &owner, 4);
    struct data_array *headers = chupa_objects.image_headers;
    struct memory_pool *blocks = chupa_objects.image_blocks;
    if (!halo_objects_capture_image() || !halo_objects_validate_image(headers, blocks, chupa_widgets(), &actors)) exit(143);
    actor[26] ^= 1;
    if (halo_objects_validate_image(headers, blocks, chupa_widgets(), &actors)) exit(144);
    actor[6] = 1;
    actor[30] = 2;
    memset(actor+24, 255, 4);
    memcpy(actor+36, &ids[0], 4);
    memset(parent+420, 255, 4);
    memcpy(parent+424, &owner, 4);
    memcpy(parent+428, &ids[1], 4);
    memcpy(child+424, &owner, 4);
    memcpy(child+432, &ids[0], 4);
    if (!halo_objects_capture_image() || !halo_objects_validate_image(headers, blocks, chupa_widgets(), &actors)) exit(145);
    actor[30] = 1;
    if (halo_objects_validate_image(headers, blocks, chupa_widgets(), &actors)) exit(146);
    actor[30] = 2;
    child[434] ^= 1;
    if (!halo_objects_capture_image() || halo_objects_validate_image(headers, blocks, chupa_widgets(), &actors)) exit(147);
}

static void stamp(unsigned char *data, size_t size)
{
    uint32_t crc = ~chupa_crc32_update(chupa_crc32_begin(), data, size-4);
    memcpy(data+size-4, &crc, 4);
}

static unsigned char *find_region(unsigned char *data, size_t size, uint32_t schema, size_t *bytes)
{
    for (size_t at = 4; at+16 <= size;) {
        uint32_t id, length;
        memcpy(&id, data+at, 4);
        memcpy(&length, data+at+8, 4);
        if (length > size-at-16) exit(148);
        if (id == schema) {
            *bytes = length;
            return data+at+12;
        }
        at += 12+length;
    }
    exit(149);
}

/* Invalidate one generation without changing row order or occupancy.
 * Recalculate both CRCs to reach cross-region validation. */
static void stale_handle(unsigned char *data, size_t size, const struct chupa_datum_codec *codec, uint32_t handle)
{
    size_t length;
    unsigned char *region = find_region(data, size, codec->schema, &length);
    for (size_t i = 20; i+8+codec->bytes <= length; i += 4+codec->bytes) {
        if (memcmp(region+i, &handle, 4)) continue;
        region[i+2] ^= 1;
        stamp(region, length);
        stamp(data, size);
        return;
    }
    exit(159);
}

/* Real EFX1/ELC1 rows on a50. DPM1 starts with a 20-byte header, then
 * full handles and projected fields. Change an unrelated live accumulator
 * to catch partial publication even when the rest of the state matches. */
static void probe_effects(const unsigned char *wire, unsigned char *check, size_t bytes)
{
    size_t length;
    memcpy(check, wire, bytes);
    unsigned char *effect = find_region(check, bytes, halo_effect_codec.schema, &length);
    if (length < 28 + halo_effect_codec.bytes || halo_effect_codec.bytes != 236) exit(186);
    uint32_t id;
    memcpy(&id, effect+20, 4);
    unsigned char *row = datum_get(halo_map_arrays[HALO_EFFECTS].live, id);
    if (!row || halo_effect_codec.stride != HALO_EFFECT_STRIDE) exit(187);
    /* Native LP64 user_data lives at byte 48. Never emit it. */
    void *opaque = row;
    memcpy(row+48, &opaque, sizeof(opaque));
    if (halo_simulation_save(check, bytes)) exit(188);
    memset(row+48, 0, sizeof(opaque));
    unsigned char *last = row + HALO_EFFECT_STRIDE - 1;
    unsigned char saved = *last;
    *last ^= 1;
    for (unsigned i = 0; i < 7; ++i) {
        memcpy(check, wire, bytes);
        const struct chupa_datum_codec *codec = (i == 2 || i == 3 || i == 6) ? &halo_location_codec : &halo_effect_codec;
        unsigned char *region = find_region(check, bytes, codec->schema, &length);
        if (length < 28 + codec->bytes) exit(189);
        unsigned char *fields = region+24;
        if (i == 0) fields[4] ^= 1;              /* definition generation */
        if (i == 1) memset(fields+62, 255, 2);   /* event -1 */
        if (i == 2) region[22] ^= 1;             /* stale location */
        if (i == 3) memcpy(fields+2, region+20, 4); /* self cycle */
        if (i == 4) {
            /* Stale generations for all attachment roots, without changing
             * a single object or breaking the effect/location chains. */
            for (size_t at = 20; at+8+codec->bytes <= length; at += 4+codec->bytes)
                region[at+2] ^= 1;
        }
        if (i == 5) memset(fields+60, 127, 2);  /* invalid local player */
        if (i == 6) { fields[0] = 64; fields[1] = 128; } /* first-person node past array */
        stamp(region, length);
        stamp(check, bytes);
        if (halo_simulation_restore(check, bytes) || *last != (saved ^ 1)) exit(190+i);
    }
    *last = saved;
    if (halo_simulation_save(check, bytes) != bytes || memcmp(check, wire, bytes)) exit(197);
}

/* Move the map arrays within the owned arena. Only map descriptors
 * survive; the checkpoint must supply counters, generations and live rows. */
static void relocate_array(enum halo_map_id id, struct data_array **provider)
{
    struct halo_map_array *binding = &halo_map_arrays[id];
    size_t size = HALO_DATUM_HEADER + (size_t)binding->stride * binding->count;
    unsigned char *fresh = chupa_arena_allocate(&halo_map_arena, size, 8);
    if (!fresh || *provider != binding->live) {
        fprintf(stderr, "relocation failed: id=%u used=%zu request=%zu\n",
                (unsigned)id, halo_map_arena.used, size);
        exit(184);
    }
    memcpy(fresh, binding->live, HALO_DATUM_HEADER);
    memset(fresh+HALO_DATUM_COUNTS, 0, 8);
    memset(fresh+HALO_DATUM_HEADER, 0, size-HALO_DATUM_HEADER);
    /* Leave an observable poison pattern for stale readers. */
    volatile unsigned char *old = (void *)binding->live;
    for (size_t i = 0; i < size; ++i) old[i] = 0xa5;
    *provider = binding->live = (void *)fresh;
}

void campaign_checkpoint(int tick)
{
    size_t capacity = 2 * chupa_objects.store.blocks.capacity;
    unsigned char *wire = malloc(capacity), *check = malloc(capacity);
    if (!wire || !check) exit(180);
    size_t bytes = halo_simulation_save(wire, capacity);
    if (!bytes) exit(181);
    extern struct data_array *actor_data, *swarm_data, *swarm_component_data;
    extern struct data_array *effect_data, *effect_location_data;
    extern struct data_array *particle_data, *contrail_data, *contrail_point_data;
    extern struct data_array *particle_systems, *system_particles, *global_decal_data, *flag_data, *antenna_data;
    extern struct { struct data_array *glow_data, *glow_particle_data; } glow_globals;
    uint16_t effects, locations;
    memcpy(&effects, (unsigned char *)effect_data+HALO_DATUM_COUNTS+4, 2);
    memcpy(&locations, (unsigned char *)effect_location_data+HALO_DATUM_COUNTS+4, 2);
    if (getenv("CHUPA_NIGHT_APPROACH")) probe_effects(wire, check, bytes);
    relocate_array(HALO_ACTORS, &actor_data);
    relocate_array(HALO_SWARMS, &swarm_data);
    relocate_array(HALO_COMPONENTS, &swarm_component_data);
    relocate_array(HALO_EFFECTS, &effect_data);
    relocate_array(HALO_LOCATIONS, &effect_location_data);
    relocate_array(HALO_PARTICLES, &particle_data);
    relocate_array(HALO_CONTRAILS, &contrail_data);
    relocate_array(HALO_CONTRAIL_POINTS, &contrail_point_data);
    relocate_array(HALO_PARTICLE_SYSTEMS, &particle_systems);
    relocate_array(HALO_SYSTEM_PARTICLES, &system_particles);
    relocate_array(HALO_DECALS, &global_decal_data);
    relocate_array(HALO_FLAGS, &flag_data);
    relocate_array(HALO_ANTENNAS, &antenna_data);
    relocate_array(HALO_GLOWS, &glow_globals.glow_data);
    relocate_array(HALO_GLOW_PARTICLES, &glow_globals.glow_particle_data);
    relocate_objects();
    if (!halo_simulation_restore(wire, bytes)) exit(182);
    if (halo_simulation_save(check, capacity) != bytes || memcmp(wire, check, bytes)) exit(183);
    fprintf(stderr, "campaign CST1 restored %d %zu effects=%u locations=%u\n", tick, bytes, effects, locations);
    free(check);
    free(wire);
}

/* Use loaded tag identities, never guessed generations. Cache entries are
 * eight 32-bit words on disk and in this converted tag provider. */
static int32_t checkpoint_tag(uint32_t group)
{
    extern void *cache_files_tag_instances(int32_t *);
    int32_t count;
    const unsigned char *tags = cache_files_tag_instances(&count);
    for (int32_t i = 0; tags && i < count; ++i) {
        int32_t id;
        memcpy(&id, tags + 32*i + 12, 4);
        if (halo_checkpoint_tag_valid(id, group)) return id;
    }
    exit(201);
}

static int32_t seed_trail(void)
{
    struct data_array *particles = halo_map_arrays[HALO_PARTICLES].live;
    struct data_array *trails = halo_map_arrays[HALO_CONTRAILS].live;
    struct data_array *points = halo_map_arrays[HALO_CONTRAIL_POINTS].live;
    int32_t p = datum_new(particles), t = datum_new(trails), id = datum_new(points);
    if (p == -1 || t == -1 || id == -1) exit(202);
    unsigned char *particle = datum_get(particles, p), *trail = datum_get(trails, t);
    unsigned char *point = datum_get(points, id);
    int32_t part = checkpoint_tag(0x70617274), cont = checkpoint_tag(0x636f6e74);
    memcpy(particle+4, &part, 4);
    memset(particle+8, 255, 4);
    particle[14] = 4; /* final sequence selected */
    memcpy(trail+4, &cont, 4);
    memset(trail+8, 255, 4);
    trail[44] = 1;
    memset(trail+52, 255, 16);
    memcpy(trail+52, &id, 4);
    point[3] = 255; /* no state yet */
    memset(point+52, 255, 4);
    return id;
}

/* Fill every projected byte, including the tails of nested arrays. Decode
 * to separate, poisoned storage. Only generation and named fields survive.
 * These are wire fixtures, not gameplay rows with valid references. */
static void probe_extra_codecs(const unsigned char *base, size_t bytes, unsigned char *bad,
    unsigned char *check, size_t capacity)
{
    const struct chupa_datum_codec *codecs[] = {
        &halo_particle_system_codec, &halo_ps_particle_codec, &halo_decal_codec,
        &halo_flag_codec, &halo_antenna_codec, &halo_glow_codec, &halo_glow_particle_codec
    };
    const unsigned widths[] = {333,126,52,5817,654,585,98};
    unsigned char before[5820], after[5820], wire[5900], again[5900];
    for (unsigned i = 0; i < sizeof(codecs)/sizeof(*codecs); ++i) {
        const struct chupa_datum_codec *codec = codecs[i];
        struct chupa_datum_pool live, staged;
        if (codec->bytes != widths[i] || codec->stride != halo_map_arrays[HALO_PARTICLE_SYSTEMS+i].stride ||
            !chupa_datum_init(&live, before, sizeof(before), 1, codec->stride, 7) ||
            !chupa_datum_init(&staged, after, sizeof(after), 1, codec->stride, 8)) exit(210+i);
        uint32_t handle = chupa_datum_new(&live);
        memset(before+2, 0x5a, codec->stride-2);
        size_t row_bytes = chupa_datum_save(&live, codec, wire, sizeof(wire));
        memset(after, 0xa5, sizeof(after));
        if (!row_bytes || !chupa_datum_stage(&staged, codec, wire, row_bytes) ||
            chupa_datum_get(&staged, handle) != after ||
            chupa_datum_save(&staged, codec, again, sizeof(again)) != row_bytes || memcmp(wire, again, row_bytes)) exit(217+i);
        unsigned projected = 0;
        for (unsigned j = 2; j < codec->stride; ++j) {
            if (after[j] == 0x5a) ++projected;
            else if (after[j]) exit(224+i);
        }
        if (projected != widths[i]) exit(231+i);

        /* Substitute a well-formed DPM1 with an invalid tag, missing owner
         * or disconnected chain. Both CRCs are valid. A different live
         * clock makes even partial publication observable. */
        memcpy(bad, base, bytes);
        size_t old;
        unsigned char *region = find_region(bad, bytes, codec->schema, &old);
        uint16_t count = halo_map_arrays[HALO_PARTICLE_SYSTEMS+i].count;
        size_t storage = (size_t)count*codec->stride;
        unsigned char *rows = malloc(storage);
        if (!rows || !chupa_datum_init(&live, rows, storage, count, codec->stride, 7) ||
            chupa_datum_new(&live) == UINT32_MAX) exit(238);
        uint32_t length = (uint32_t)chupa_datum_save(&live, codec, wire, sizeof(wire));
        free(rows);
        size_t changed = bytes - old + length;
        if (!length || changed > capacity) exit(239);
        memmove(region+length, region+old, bytes-(size_t)(region-bad)-old);
        memcpy(region-4, &length, 4);
        memcpy(region, wire, length);
        stamp(bad, changed);
        chupa_clock_commit(&(struct chupa_sim_clock){.initialized=1, .local_time=17, .server_time=18});
        if (halo_simulation_restore(bad, changed) || game_time_get() != 17) exit(240+i);
        if (!halo_simulation_restore(base, bytes) || halo_simulation_save(check, capacity) != bytes ||
            memcmp(check, base, bytes)) exit(247);

    }
}

static void logical_checkpoint(void)
{
    const size_t capacity = chupa_objects.store.blocks.capacity + 65536;
    unsigned char *base = malloc(capacity), *snapshot = malloc(capacity), *check = malloc(capacity);
    if (!base || !snapshot || !check) exit(150);
    unsigned char slot[CHUPA_CLOCK_BYTES];
    memcpy(slot, chupa_clock_slot(), sizeof(slot));
    uint32_t digest = object_digest(), external = map_digest();
    size_t baseline = halo_simulation_save(base, capacity);
    if (!baseline || halo_simulation_save(check, baseline-1)) exit(151);

    probe_extra_codecs(base, baseline, snapshot, check, capacity);

    /* Attach a real volume to an existing object. Preserve the old chain. */
    unsigned first = chupa_objects.store.blocks.first;
    unsigned char *root = (unsigned char *)halo_live_rows(&chupa_objects)[first].datum+284;
    uint32_t previous;
    memcpy(&previous, root, 4);
    int32_t volume = light_volume_new(0x12340007);
    if (volume == -1) exit(152);
    uint32_t head = attach(chupa_widgets(), HALO_WIDGET_VOLUME, volume, previous);
    memcpy(root, &head, 4);
    chupa_clock_commit(&(struct chupa_sim_clock){.initialized=1, .local_time=17, .server_time=18});
    if (chupa_datum_new(&chupa_device_groups()->pool) == UINT32_MAX) exit(153);
    unsigned char *global = datum_get(halo_map_arrays[HALO_GLOBALS].live, (int32_t)0xaced0000u);
    if (!global) exit(158);
    unsigned char initial = global[4];
    global[4] ^= 1;
    int32_t list = object_list_new(), ref;
    int32_t object = chupa_objects.store.blocks.slots[first].owner;
    if (list == -1) exit(160);
    object_list_add(list, object);
    object_list_add(list, 0x12340009); /* a historical object, not a strong link */
    if (object_list_get_first(list, &ref) != 0x12340009 || ref == -1) exit(161);
    /* Suspend a two-frame call in the actual thread array. Its result
     * targets a global, so neither address may refer to staging storage. */
    struct data_array *threads = halo_map_arrays[HALO_THREADS].live;
    int32_t thread_id = datum_new(threads);
    if (thread_id == -1) exit(164);
    unsigned char *thread = datum_get(threads, thread_id);
    unsigned char *frame = thread+HS_STACK, *leaf = frame+HS_FRAME;
    unsigned char *result = global+4;
    memcpy(thread+HS_TOP, &leaf, sizeof(leaf));
    memcpy(frame+HS_DEST, &result, sizeof(result));
    memcpy(leaf+HS_PREVIOUS, &frame, sizeof(frame));
    leaf[HS_SIZE] = 4;
    memcpy(leaf+HS_DATA, &list, 4);
    /* Blood Gulch has no campaign AI. Give a synthetic one-node biped
     * a swarm owner and cache; the baseline has none of these handles. */
    struct data_array *actors = halo_map_arrays[HALO_ACTORS].live;
    struct data_array *swarms = halo_map_arrays[HALO_SWARMS].live;
    struct data_array *components = halo_map_arrays[HALO_COMPONENTS].live;
    int32_t owner = datum_new(actors), cache = datum_new(swarms), component = datum_new(components);
    uint32_t unit = halo_live_new(&chupa_objects, UINT32_MAX, 1152+52+64);
    if (owner == -1 || cache == -1 || component == -1 || unit == UINT32_MAX) exit(168);
    struct object_header_datum *header = chupa_datum_get(&chupa_objects.store.headers, unit);
    unsigned char *body = (void *)header->datum;
    header->type = body[100] = 0;
    memset(body+196, 255, 12);
    memset(body+284, 255, 4);
    uint16_t nodes[] = {32,1236,32,1204,52,1152};
    memcpy(body+408, nodes, sizeof(nodes));
    memset(body+420, 255, 16);
    memcpy(body+424, &owner, 4);
    unsigned char *actor = datum_get(actors, owner), *swarm = datum_get(swarms, cache);
    unsigned char *part = datum_get(components, component);
    actor[6] = actor[30] = swarm[2] = 1;
    memset(actor+24, 255, 4);
    memcpy(actor+36, &unit, 4);
    memcpy(actor+40, &cache, 4);
    memcpy(swarm+4, &owner, 4);
    memcpy(swarm+24, &unit, 4);
    memcpy(swarm+88, &component, 4);
    actor[108] = 255; /* invalid action dispatch index */
    if (halo_simulation_save(snapshot, capacity)) exit(174);
    actor[108] = 11; /* obey */
    actor[156] = 0x34;
    actor[1827] = 0x3f;
    part[63] = 0x42;
    swarm[26] ^= 1;
    if (halo_simulation_save(snapshot, capacity)) exit(169);
    swarm[26] ^= 1;
    int32_t point_id = seed_trail();
    size_t bytes = halo_simulation_save(snapshot, capacity);
    if (!bytes || !halo_simulation_restore(base, baseline) || game_time_get() != 120 ||
        global[4] != initial || chupa_datum_get(chupa_widgets(), head)) exit(154);

    /* A result offset inside the frame header is not a writable value. */
    size_t length;
    unsigned char *region = find_region(snapshot, bytes, HALO_THREADS_REGION, &length);
    if (length < 46) exit(165);
    uint32_t destination, invalid = HS_STACK;
    memcpy(&destination, region+36, 4);
    memcpy(region+36, &invalid, 4);
    stamp(snapshot, bytes);
    if (halo_simulation_restore(snapshot, bytes) || halo_simulation_save(check, capacity) != baseline ||
        memcmp(check, base, baseline)) exit(166);
    memcpy(region+36, &destination, 4);
    stamp(snapshot, bytes);
    const struct chupa_datum_codec *ai[] = {&halo_actor_codec, &halo_swarm_codec, &halo_component_codec};
    uint32_t handles[] = {owner, cache, component};
    for (unsigned i = 0; i < 3; ++i) {
        stale_handle(snapshot, bytes, ai[i], handles[i]);
        if (halo_simulation_restore(snapshot, bytes) || halo_simulation_save(check, capacity) != baseline ||
            memcmp(check, base, baseline)) exit(170+i);
        stale_handle(snapshot, bytes, ai[i], handles[i] ^ 0x10000u);
    }
    /* The head still refers to the original point generation. */
    stale_handle(snapshot, bytes, &halo_contrail_point_codec, point_id);
    if (halo_simulation_restore(snapshot, bytes) || halo_simulation_save(check, capacity) != baseline ||
        memcmp(check, base, baseline)) exit(203);
    stale_handle(snapshot, bytes, &halo_contrail_point_codec, point_id ^ 0x10000u);
    stale_handle(snapshot, bytes, &halo_reference_codec, ref);
    if (halo_simulation_restore(snapshot, bytes) || halo_simulation_save(check, capacity) != baseline ||
        memcmp(check, base, baseline)) exit(162);
    stale_handle(snapshot, bytes, &halo_reference_codec, ref ^ 0x10000u);
    stale_handle(snapshot, bytes, &halo_widget_codec, head);
    if (halo_simulation_restore(snapshot, bytes) || object_digest() != digest ||
        halo_simulation_save(check, capacity) != baseline || memcmp(check, base, baseline)) exit(155);
    stale_handle(snapshot, bytes, &halo_widget_codec, head ^ 0x10000u);
    relocate_objects();
    if (!halo_simulation_restore(snapshot, bytes) || game_time_get() != 17 || global[4] == initial ||
        !chupa_datum_get(chupa_widgets(), head) || !chupa_datum_get(chupa_light_volumes(), volume) ||
        halo_simulation_save(check, capacity) != bytes || memcmp(snapshot, check, bytes)) exit(156);
    if (actor[1827] != 0x3f || part[63] != 0x42 || memcmp(swarm+24, &unit, 4)) exit(173);
    if (datum_get(threads, thread_id) != thread || memcmp(thread+HS_TOP, &leaf, sizeof(leaf)) ||
        memcmp(frame+HS_DEST, &result, sizeof(result)) || memcmp(leaf+HS_PREVIOUS, &frame, sizeof(frame)) ||
        memcmp(leaf+HS_DATA, &list, 4)) exit(167);
    if (object_list_get_first(list, &ref) != 0x12340009 ||
        object_list_get_next(list, &ref) != object || ref != -1) exit(163);
    if (!halo_simulation_restore(base, baseline) || object_digest() != digest || map_digest() != external ||
        game_time_get() != 120 || halo_simulation_save(check, capacity) != baseline ||
        memcmp(check, base, baseline) || memcmp(slot, chupa_clock_slot(), sizeof(slot))) exit(157);
    fprintf(stderr, "Chupa CST1: restored at tick 120, %zu bytes, no file checkpoint\n", baseline);
    free(check);
    free(snapshot);
    free(base);
}

void clock_replay_tick(void)
{
    static int tested;
    /* The menu runs its own clock and can reach 120 during a slow load.
     * Match the determinism recorder's started/non-menu gate. */
    if (!tested && determinism_check_replaying() && determinism_check_ticks_done() >= 0 &&
        !main_menu_is_active() && game_time_get() == 120) {
        if (getenv("CHUPA_LOGICAL_ONLY")) {
            tested = 1;
            logical_checkpoint();
            determinism_check_tick_end();
            return;
        }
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
        if (!halo_objects_validate_image(array, pool, nodes, NULL)) exit(118);
        saved[last].data_size = 0;
        if (halo_objects_validate_image(array, pool, nodes, NULL) || object_digest() != digest) exit(119);
        saved[last].data_size = size;
        /* Restore directly from the logical region, before touching the file.
         * Recompute checksums so malformed shapes reach semantic validation. */
        size_t capacity = chupa_objects.store.blocks.capacity;
        unsigned char *wire = malloc(capacity), *again = malloc(capacity);
        if (!wire || !again) exit(128);
        size_t size_wire = halo_objects_save(wire, capacity);
        if (size_wire < 32 || halo_objects_save(again, size_wire-1)) exit(129);
        fprintf(stderr, "Chupa objects: logical=%zu bytes\n", size_wire);
        for (unsigned n = 0; n < 3; ++n) {
            memcpy(again, wire, size_wire);
            if (n == 0) memset(again+24, 0, 2); /* no matrices */
            if (n == 1) again[21] = 255; /* invalid type */
            if (n == 2) again[16] |= 1; /* misaligned physical offset */
            uint32_t crc = ~chupa_crc32_update(chupa_crc32_begin(), again, size_wire-4);
            memcpy(again+size_wire-4, &crc, 4);
            if (halo_objects_restore(again, size_wire) || object_digest() != digest) exit(130);
        }
        relocate_objects();
        probe_object_shapes(again, capacity);
        if (!halo_objects_restore(wire, size_wire)) exit(131);
        if (object_digest() != digest) exit(132);
        if (halo_objects_save(again, capacity) != size_wire || memcmp(wire, again, size_wire)) exit(133);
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
        probe_glow();
        /* New providers must actually own live rows, not just register slots.
         * Disturb the allocator and plain state independently of the file. */
        extern struct data_array *player_data, *team_data;
        extern struct players_globals *players_globals;
        extern struct squad_datum *squad_array;
        extern struct platoon_datum *platoon_array;
        extern struct ai_globals *ai_globals;
        extern struct dialogue_event_status *global_dialogue_events, *global_reply_events;
        void *globals[] = {players_globals, squad_array, platoon_array, ai_globals,
                           global_dialogue_events, global_reply_events};
        unsigned char saved_values[sizeof(globals) / sizeof(globals[0])];
        for (unsigned i = 0; i < sizeof(saved_values); ++i) {
            if (!halo_map_owns(globals[i])) exit(201);
            unsigned char *value = globals[i];
            saved_values[i] = *value;
            *value ^= 1;
        }
        if (player_data != halo_map_arrays[HALO_PLAYERS].live ||
            team_data != halo_map_arrays[HALO_TEAMS].live) exit(202);
        int32_t next_team = datum_new(team_data);
        if (next_team == -1 || !halo_map_owns(datum_get(team_data, next_team))) exit(203);
        relocate_array(HALO_PLAYERS, &player_data);
        relocate_array(HALO_TEAMS, &team_data);
        relocate_objects();
        if (!game_state_read_from_file()) exit(93);
        if (object_digest() != digest || map_digest() != map_crc) exit(117);
        for (unsigned i = 0; i < sizeof(saved_values); ++i)
            if (*(unsigned char *)globals[i] != saved_values[i]) exit(204);
        if (datum_new(team_data) != next_team) exit(205);
        /* Restore allocator counters too before continuing replay. */
        if (!game_state_read_from_file() || map_digest() != map_crc) exit(206);
        /* Continue the actual replay from HOB1, not the file's payload. */
        relocate_objects();
        if (!halo_objects_restore(wire, size_wire) || object_digest() != digest) exit(141);
        free(again);
        free(wire);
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
