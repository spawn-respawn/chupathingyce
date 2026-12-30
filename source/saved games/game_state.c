/*
GAME_STATE.C

symbols in this file:
001AF250 0010:
	_dummy (0000)
001AF260 0010:
	_code_001af260 (0000)
001AF270 0010:
	_code_001af270 (0000)
001AF280 0020:
	_code_001af280 (0000)
001AF2A0 0010:
	_game_state_dispose (0000)
001AF2B0 00b0:
	_game_state_initialize_for_new_map (0000)
001AF360 0010:
	_game_state_dispose_from_old_map (0000)
001AF370 0020:
	_game_state_save (0000)
001AF390 0040:
	_game_state_revert (0000)
001AF3D0 0040:
	_game_state_save_to_persistent_storage (0000)
001AF410 0070:
	_game_state_test_persistent_storage (0000)
001AF480 0050:
	_game_state_save_core (0000)
001AF4D0 0020:
	_game_state_reverted (0000)
001AF4F0 0160:
	_game_state_header_valid (0000)
001AF650 0070:
	_game_state_allocation_record (0000)
001AF6C0 0020:
	_code_001af6c0 (0000)
001AF6E0 0110:
	_game_state_malloc (0000)
001AF7F0 0110:
	_game_state_gpu_malloc (0000)
001AF900 0040:
	_game_state_data_new (0000)
001AF940 0040:
	_game_state_memory_pool_new (0000)
001AF980 0050:
	_game_state_lruv_cache_new (0000)
001AF9D0 00f0:
	_game_state_try_and_load_from_persistent_storage (0000)
001AFAC0 00a0:
	_game_state_load_core (0000)
001AFB60 0050:
	_game_state_initialize (0000)
002A7E7C 0013:
	??_C@_0BD@BHHOKLIG@error?5writing?5?8?$CFs?8?$AA@ (0000)
002A7E90 000b:
	??_C@_0L@MGAFKEJL@saved?5?8?$CFs?8?$AA@ (0000)
002A7E9C 0025:
	??_C@_0CF@NHHJOMMA@checksum?5from?5map?5file?5doesn?8t?5m@ (0000)
002A7EC4 0021:
	??_C@_0CB@ELFCALCI@expected?5?$CD?$CFd?5players?5but?5got?5?$CD?$CFd@ (0000)
002A7EE8 001d:
	??_C@_0BN@CGADBPLM@allocation?5checksum?5mismatch?$AA@ (0000)
002A7F08 001b:
	??_C@_0BL@PFDNBAEN@expected?5?$CC?$CFs?$CC?5but?5got?5?$CC?$CFs?$CC?$AA@ (0000)
002A7F24 001f:
	??_C@_0BP@FJPMMOPC@expected?5build?5?$CD?$CFd?5but?5got?5?$CD?$CFd?$AA@ (0000)
002A7F44 0028:
	??_C@_0CI@KECEBGOP@c?3?2halo?2SOURCE?2saved?5games?2game_@ (0000)
002A7F6C 0013:
	??_C@_0BD@JHLLDANP@?$CF?540s?$CF?520s?$CF?510d?$CFs?6?$AA@ (0000)
002A7F80 0011:
	??_C@_0BB@DCECPIDG@d?3?2gamestate?4txt?$AA@ (0000)
002A7F98 0041:
	??_C@_0EB@JIJEJKFB@game_state_globals?4cpu_allocatio@ (0000)
002A7FDC 001b:
	??_C@_0BL@IDCLCKDD@?$CBgame_state_globals?4locked?$AA@ (0000)
002A7FF8 000a:
	??_C@_09KFGLKCMD@?$CB?$CIsize?$CG3?$CJ?$AA@ (0000)
002A8008 0041:
	??_C@_0EB@OBCPKDFA@game_state_globals?4gpu_allocatio@ (0000)
002A804C 000b:
	??_C@_0L@CIHKLGI@data?5array?$AA@ (0000)
002A8058 000b:
	??_C@_0L@HOFDEGMG@lruv?5cache?$AA@ (0000)
002A8064 0013:
	??_C@_0BD@OOCHHAFI@couldn?8t?5open?5?8?$CFs?8?$AA@ (0000)
002A8078 000c:
	??_C@_0M@NNNFMOGK@loaded?5?8?$CFs?8?$AA@ (0000)
00316840 003c:
	_data_00316840 (0000)
004D27B0 0020:
	_bss_004d27b0 (0000)
*/

/* ---------- headers */

#include "cseries.h"
#include "cseries_windows.h" // IWYU pragma: keep
#include "cseries/errors.h"
#include "real_math.h" // IWYU pragma: keep
#include "console.h" // IWYU pragma: keep
#include "game_state.h"
#ifdef CHUPA_SHELL
#include "simulation_clock.h"
#include "live_objects.h"
#include "objects/widgets/lightning.h"
#include "objects/widgets/widgets.h"
#include "state/registry.h"
#include "../devices/device_group_store.h"
#endif
#include "game.h"
#include "cutscene/cinematics.h"
#include "tag_files.h"
#include "cache_files.h"
#include "scenario.h"
#include "scenario_definitions.h"
#include "main.h"
#include "objects.h"
#include "game_sound.h"
#include "sound_manager.h" // IWYU pragma: keep
#include "observer.h"
#include "players.h" // IWYU pragma: keep
#include "player_queues_new.h" // IWYU pragma: keep
#include "rasterizer.h"
#include "recorded_animations.h" // IWYU pragma: keep
#include "ai_debug.h"
#include "structures.h" // IWYU pragma: keep
#include "director.h"
#include "hud_messaging.h" // IWYU pragma: keep
#include "crc.h"
#include "data.h"
#include "lruv_cache.h"
#include "memory_pool.h"
#include "cluster_partitions.h" // IWYU pragma: keep
#include "mcc_cache.h" // IWYU pragma: keep
#include "mcc_checkpoint.h" // IWYU pragma: keep
#include "stubbs_regions.h"
#include "opensauce_bsp_sets.h"
#include "opensauce_scripts.h"
#include "opensauce_transforms.h"
#include "ragdolls.h" /* port: display.ragdolls (port/common/modes/ragdolls/game/ragdolls.c) */
#include "hs.h" /* port: hs_runtime_port_rebase_stacks (game_state_image_accept) */
/* port: object_bounds_cache.c's */
void object_bounds_cache_invalidate(void);
/* port: hs_runtime.c's and hs_globals_external.c's (game_state_image_accept) */
extern struct data_array *hs_global_data;
extern short const hs_external_global_count;

void platform_log(const char *format, ...);

/* ---------- constants */

enum
{
#ifndef HALO_XBOX_CONSOLE
	/* the native builds' larger game state (halo_port_capacity.h) */
	GAME_STATE_CPU_SIZE = HALO_PORT_GAME_STATE_CPU_SIZE,
	GAME_STATE_GPU_SIZE = HALO_PORT_GAME_STATE_GPU_SIZE,
#else
	GAME_STATE_CPU_SIZE = HALO_PORT_GAME_STATE_CPU_SIZE,
	GAME_STATE_GPU_SIZE = HALO_PORT_GAME_STATE_GPU_SIZE,
#endif
	GAME_STATE_SIZE = GAME_STATE_CPU_SIZE+GAME_STATE_GPU_SIZE
};

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

void dummy(
	void);
static boolean game_state_header_valid(
	struct game_state_header *header,
	boolean halt_on_error);
static void game_state_allocation_record(
	const char *name,
	const char *type,
	int32_t size,
	boolean gpu);
static void game_state_set_revert_time(
	void);

/* ---------- globals */

boolean recover_saved_games_hack;

static FILE* bss_004d27b0;

static struct
{
	void *base_address; // 0x0
	int32_t cpu_allocation_size; // 0x4
	int32_t gpu_allocation_size; // 0x8
	int32_t allocation_size_checksum; // 0xC
	boolean locked; // 0x10
	boolean saved_game_valid; // 0x11
	int32_t revert_time; // 0x14
	struct game_state_header *header; // 0x18
} game_state_globals = { 0 };

typedef void (*game_state_before_load_proc)(void);
typedef void (*game_state_after_load_proc)(void);
typedef void (*game_state_before_save_proc)(void);

static game_state_before_save_proc before_save_procs[] =
{
	dummy,
};

static game_state_before_load_proc before_load_procs[] =
{
	game_sound_clear,
	/* port: where the cluster lists' references are, which the game state
	being loaded does not hold */
	cluster_partitions_port_forget,
	/* port: (the objects are put back: object_bounds_cache.c) */
	object_bounds_cache_invalidate, HALO2(/* port: a Halo 2 level's physics props found again: their bodies are not these (ragdolls_props.c) */ ragdolls_props_reset,)
#ifdef HALO_PORT_RAGDOLLS
	/* port: the ragdolls let go: their bodies are not these
	(port/common/modes/ragdolls/game/ragdolls.c) */
	ragdolls_reset,
#endif
};

static game_state_after_load_proc after_load_procs[] =
{
	scenario_reload_structure_bsp_if_necessary,
	sound_stop_all,
	game_sound_restore,
	observer_initialize_for_new_map,
	update_queues_reset_and_fill_with_lies,
	rasterizer_decals_update_function_pointers,
	recorded_animations_clear_debug_storage,
	ai_debug_initialize_for_new_map,
	structure_detail_objects_flush,
	game_state_set_revert_time,
	player_control_fix_for_loaded_game_state,
	director_initialize_for_saved_game,
	scripted_hud_messages_clear,
	/* port: Stubbs mode's region rows start again from the objects put back
	(port/common/modes/stubbs/game/stubbs_regions.c) */
	stubbs_regions_forget,
	/* port: an OpenSauce map's transforms under way end where they stood
	(port/common/modes/opensauce/game/opensauce_transforms.c) */
	opensauce_transforms_game_state_loaded,
	/* port: an OpenSauce map's lightmap and sky sets as they were saved
	(port/common/modes/opensauce/game/opensauce_bsp_sets.c) */
	opensauce_bsp_sets_game_state_loaded,
	/* port: an OpenSauce map's scripts' runtime values as they were saved
	(port/common/modes/opensauce/game/opensauce_scripts.c) */
	opensauce_scripts_game_state_loaded
};

/* ---------- public code */

void dummy(
	void)
{
	return;
}

static void game_state_call_before_save_procs(
	void)
{
	game_state_before_save_proc *proc = before_save_procs;
	int32_t i;

	for (i =NUMBEROF(before_save_procs); i>0; i--, proc++)
	{
		(*proc)();
	}

	return;
}

static void game_state_call_before_load_procs(
	void)
{
	game_state_before_load_proc *proc = before_load_procs;
	int32_t i;

	for (i =NUMBEROF(before_load_procs); i>0; i--, proc++)
	{
		(*proc)();
	}

	return;
}

static void game_state_call_after_load_procs(
	void)
{
	game_state_after_load_proc *proc = after_load_procs;
	int32_t i;

	for (i =NUMBEROF(after_load_procs); i>0; i--, proc++)
	{
		(*proc)();
	}
	HALO2({ void h3_spec_game_state_loaded(void); /* port: the Halo 3 spec rules' own tables forgotten at a load (h3_spec_rules.c) */ h3_spec_game_state_loaded(); })
	HALO2({ void h2_vehicle_physics_game_state_loaded(void); /* port: the vehicle force model's state put back with its checkpoint (h2_vehicle_physics.c) */ h2_vehicle_physics_game_state_loaded(); })

	return;
}

void game_state_dispose(
	void)
{
#ifndef HALO_XBOX_CONSOLE
	/* port: the saved game's block (game_state_xbox.c) */
	game_state_image_buffer_release();
#endif
	game_state_free_buffer();
	game_state_close_file();

	return;
}

/* port: what last rewrote the game state, and when (game time), for
game_state_check_data_arrays' report */
static char const *game_state_last_event = "startup";
/* port: checkpoints saved (game_state_port_checkpoints_saved) */
static uint32_t game_state_checkpoints_saved = 0;
static int32_t game_state_last_event_time = NONE;

static void game_state_note_event(
	char const *event)
{
	game_state_last_event = event;
	game_state_last_event_time = game_time_initialized() ? game_time_get() : NONE;
}

static void game_state_data_arrays_new_map(void);

/* port: where the game state lay when it was saved, in the header's unused
longs (0 in a saved game from before this: taken as where it lies now).
Script stacks hold addresses in it (hs_runtime_port_rebase_stacks) */
typedef char game_state_header_base_fits[
	sizeof(void *) <= sizeof(((struct game_state_header *)0)->unused) ? 1 : -1];

static void game_state_header_set_base(
	struct game_state_header *header,
	void const *base)
{
	csmemcpy(header->unused, &base, sizeof(base));
}

static void const *game_state_header_get_base(
	struct game_state_header const *header)
{
	void const *base;

	csmemcpy(&base, header->unused, sizeof(base));

	return base;
}

void game_state_initialize_for_new_map(
	void)
{
	const char *name;

	/* port: (the objects are put back: object_bounds_cache.c) */
	object_bounds_cache_invalidate();
	game_state_note_event("map start");
	game_state_data_arrays_new_map();

	game_state_globals.locked = TRUE;
	game_state_globals.saved_game_valid = FALSE;
	game_state_globals.revert_time = NONE;
#ifndef HALO_XBOX_CONSOLE
	/* port: a map that is not a campaign's reverts to no checkpoint and
	takes no saved game: the block one is read into is let go for its heap
	(game_state_xbox.c) */
	if (global_scenario_get()->type != _scenario_type_solo)
		game_state_image_buffer_release();
#endif

	memset(game_state_globals.header, 0, sizeof(*game_state_globals.header));

	name = tag_get_name(global_scenario_index);
	/* port: no longer than the header has room for (a map's scenario's
	name is the map's) */
	strncpy(game_state_globals.header->map_name, name, sizeof(game_state_globals.header->map_name) - 1);
	strcpy(game_state_globals.header->build_number, "01.01.14.2342");

	game_state_globals.header->player_count = player_spawn_count;
	game_state_globals.header->difficulty = game_difficulty_level_get();
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
	game_state_header_set_base(game_state_globals.header, game_state_globals.base_address);

	return;
}

void game_state_dispose_from_old_map(
	void)
{
	return;
}

#ifdef CHUPA_SHELL
/* The legacy image supplies the region spans. Keep the guest header and
 * address validation in this adapter, never in the standalone registry. */
static struct chupa_sim_clock staged_clock;
static unsigned char staged_groups[DEVICE_GROUP_CAPACITY * 8];
static unsigned char staged_volumes[HALO_PORT_MAXIMUM_LIGHT_VOLUMES * 8];
static unsigned char staged_lightnings[MAXIMUM_LIGHTNINGS * 8];
static unsigned char staged_widgets[HALO_PORT_MAXIMUM_WIDGETS * sizeof(struct widget_datum)];
static struct halo_pool_region pools[HALO_POOL_COUNT];
static struct data_array *pool_slots[HALO_POOL_COUNT];

/* Each slot is a legacy projection, never the backing for a live pool. */
static int simulation_pools_bind(void)
{
	static const struct {
		unsigned char *rows;
		size_t bytes;
		const struct chupa_datum_codec *codec;
	} storage[HALO_POOL_COUNT] = {
		{staged_groups, sizeof(staged_groups), &halo_group_codec},
		{staged_volumes, sizeof(staged_volumes), &halo_volume_codec},
		{staged_lightnings, sizeof(staged_lightnings), &halo_lightning_codec},
		{staged_widgets, sizeof(staged_widgets), &halo_widget_codec}
	};
	pools[HALO_GROUPS].live = &chupa_device_groups()->pool;
	pools[HALO_VOLUMES].live = chupa_light_volumes();
	pools[HALO_LIGHTNINGS].live = chupa_lightnings();
	pools[HALO_WIDGETS].live = chupa_widgets();
	pool_slots[HALO_GROUPS] = chupa_device_group_slot();
	pool_slots[HALO_VOLUMES] = chupa_light_volume_slot();
	pool_slots[HALO_LIGHTNINGS] = chupa_lightning_slot();
	pool_slots[HALO_WIDGETS] = widget_data;
	for (int i = 0; i < HALO_POOL_COUNT; ++i)
	{
		struct halo_pool_region *r = &pools[i];
		r->codec = storage[i].codec;
		if (!pool_slots[i] || !pool_slots[i]->valid || !r->live->records ||
			r->live->stride != r->codec->stride ||
			storage[i].bytes != (size_t)r->live->capacity * r->live->stride) return 0;
		if (!r->candidate.records && !chupa_datum_init(&r->candidate, storage[i].rows,
			storage[i].bytes, r->live->capacity, r->live->stride, 1)) return 0;
	}
	return 1;
}

static size_t pool_image_size(int index)
{
	const struct chupa_datum_pool *pool = pools[index].live;
	return HALO_DATUM_HEADER + (size_t)pool->capacity * pool->stride;
}

size_t halo_simulation_pools_save(unsigned char *out, size_t capacity)
{
	struct chupa_state state;
	struct chupa_region regions[HALO_POOL_COUNT];
	if (!simulation_pools_bind() || !halo_pool_regions(&state, regions, pools)) return 0;
	return chupa_state_save(&state, out, capacity);
}

static int simulation_links_valid(const void *context)
{
	struct chupa_datum_pool live[HALO_MAP_COUNT] = {0};
	for (int i = HALO_FLAGS; i <= HALO_GLOWS; ++i)
	{
		struct data_array *array = halo_map_arrays[i].live;
		if (!array || !array->valid) continue;
		live[i] = (struct chupa_datum_pool){(byte *)(array + 1), array->size, array->maximum_count,
			array->first_free_absolute_index, array->count, array->actual_count, array->next_identifier};
	}
	return halo_pool_links_valid(context) && halo_widget_children_valid(&pools[HALO_WIDGETS].candidate, live);
}

int halo_simulation_pools_restore(const unsigned char *in, size_t bytes)
{
	struct chupa_state state;
	struct chupa_region regions[HALO_POOL_COUNT];
	if (!simulation_pools_bind() || !halo_pool_regions(&state, regions, pools)) return 0;
	state.validate = simulation_links_valid;
	return chupa_state_restore(&state, in, bytes);
}

static int clock_stage(void *context, const unsigned char *in, size_t bytes)
{
	return bytes == CHUPA_CLOCK_BYTES && chupa_clock_decode(in, context);
}

static void clock_publish(void *context)
{
	chupa_clock_commit(context);
}

static size_t clock_save(void *context, unsigned char *out, size_t capacity)
{
	(void)context;
	return capacity >= CHUPA_CLOCK_BYTES && chupa_clock_encode(out) ? CHUPA_CLOCK_BYTES : 0;
}

static int logical_clock_stage(void *context, const unsigned char *in, size_t bytes)
{
	/* Unlike the image importer, CST1 must never accept an unversioned clock. */
	return bytes == CHUPA_CLOCK_BYTES && !memcmp(in+4, "CLK1", 4) && clock_stage(context, in, bytes);
}

#include "script_frames.h"
#include "ai/actors.h"
static byte staged_threads[256][HS_ROW];

/* A native map array has a game-side descriptor, not just a datum pool.
 * Bind a temporary view and publish its allocator counters with its rows. */
struct map_region
{
	struct data_array *array;
	struct chupa_datum_pool live, candidate;
	const struct chupa_datum_codec *codec;
};

static size_t map_save(void *context, byte *out, size_t capacity)
{
	struct map_region *r = context;
	return chupa_datum_save(&r->live, r->codec, out, capacity);
}

static int map_stage(void *context, const byte *in, size_t bytes)
{
	struct map_region *r = context;
	return chupa_datum_stage(&r->candidate, r->codec, in, bytes);
}

static void map_publish(void *context)
{
	struct map_region *r = context;
	struct data_array *array = r->array;
	const struct chupa_datum_pool *pool = &r->candidate;
	memcpy(array+1, pool->records, (size_t)pool->capacity*pool->stride);
	array->first_free_absolute_index = pool->cursor;
	array->count = pool->end;
	array->actual_count = pool->live;
	array->next_identifier = pool->next;
}

static int map_view(struct map_region *r, enum halo_map_id id, unsigned stride, byte *scratch, size_t bytes)
{
	const struct halo_map_array *binding = &halo_map_arrays[id];
	struct data_array *a = binding->live;
	if (!a || !a->valid || a->size != stride || a->maximum_count != binding->count ||
		!chupa_datum_init(&r->candidate, scratch, bytes, binding->count, stride, 1)) return 0;
	r->array = a;
	r->live = (struct chupa_datum_pool){(byte *)(a+1), a->size, a->maximum_count,
		a->first_free_absolute_index, a->count, a->actual_count, a->next_identifier};
	return 1;
}

static int map_bind(struct chupa_region *region, struct map_region *r, enum halo_map_id id,
	const struct chupa_datum_codec *codec, byte *scratch, size_t bytes)
{
	if (!map_view(r, id, codec->stride, scratch, bytes)) return 0;
	r->codec = codec;
	*region = (struct chupa_region){codec->schema, 1, r, map_save, map_stage, map_publish};
	return 1;
}

enum { REGION_CLOCK = HALO_POOL_COUNT, REGION_GLOBALS, REGION_LISTS, REGION_REFS, REGION_THREADS,
	REGION_ACTORS, REGION_SWARMS, REGION_COMPONENTS, REGION_EFFECTS, REGION_LOCATIONS,
	REGION_PARTICLES, REGION_TRAILS, REGION_POINTS, REGION_EXTRA,
	REGION_OBJECTS = REGION_EXTRA + HALO_CST_ARRAY_COUNT - HALO_PARTICLE_SYSTEMS, REGION_COUNT };

struct simulation_checkpoint
{
	struct chupa_state state;
	struct chupa_region regions[REGION_COUNT];
	struct map_region lists, refs, threads;
	struct map_region extra[HALO_CST_ARRAY_COUNT - HALO_PARTICLE_SYSTEMS];
	struct map_region actors, swarms, components, effects, locations, particles, trails, points;
	struct chupa_datum_pool globals;
	struct halo_pool_region global_region;
	struct chupa_sim_clock clock;
	struct halo_object_candidate objects;
};

static size_t threads_save(void *context, byte *out, size_t capacity)
{
	struct simulation_checkpoint *c = context;
	return halo_threads_save(&c->threads.live, &c->globals, out, capacity);
}

static int threads_stage(void *context, const byte *in, size_t bytes)
{
	struct simulation_checkpoint *c = context;
	/* Global slots are fixed and validated before threads. Rebind to the
	 * final live addresses, never to the staged global values. */
	return halo_threads_stage(&c->threads.live, &c->globals, &c->threads.candidate, in, bytes);
}

static void threads_publish(void *context)
{
	struct simulation_checkpoint *c = context;
	map_publish(&c->threads);
}

/* These seven providers are consecutive in the map ID table. The save
 * path uses the glow scratch as a handle projection, never mutating live
 * pointers. The restore path decodes into the same exclusive scratch. */
static int checkpoint_extra_bind(struct simulation_checkpoint *c)
{
	static union { double align; byte rows[HALO_PORT_MAXIMUM_PARTICLE_SYSTEMS * 344]; } systems;
	static union { double align; byte rows[HALO_PORT_MAXIMUM_SYSTEM_PARTICLES * 128]; } particles;
	static union { double align; byte rows[2048 * 56]; } decals;
	static union { double align; byte rows[2 * 5820]; } flags;
	static union { double align; byte rows[12 * 700]; } antennas;
	static union { double align; byte rows[8 * 616]; } glows;
	static union { double align; byte rows[512 * 112]; } sparks;
#define BIND_EXTRA(id, codec, buffer) \
	if (!map_bind(&c->regions[REGION_EXTRA + (id) - HALO_PARTICLE_SYSTEMS], \
		&c->extra[(id) - HALO_PARTICLE_SYSTEMS], id, &halo_##codec##_codec, \
		buffer.rows, sizeof(buffer.rows))) return 0
	BIND_EXTRA(HALO_PARTICLE_SYSTEMS, particle_system, systems);
	BIND_EXTRA(HALO_SYSTEM_PARTICLES, ps_particle, particles);
	BIND_EXTRA(HALO_DECALS, decal, decals);
	BIND_EXTRA(HALO_FLAGS, flag, flags);
	BIND_EXTRA(HALO_ANTENNAS, antenna, antennas);
	BIND_EXTRA(HALO_GLOWS, glow, glows);
	BIND_EXTRA(HALO_GLOW_PARTICLES, glow_particle, sparks);
#undef BIND_EXTRA
	return 1;
}

static int checkpoint_maps_valid(const struct simulation_checkpoint *c, int staged)
{
	struct chupa_datum_pool view[HALO_MAP_COUNT] = {0};
	view[HALO_ACTORS] = staged ? c->actors.candidate : c->actors.live;
	view[HALO_SWARMS] = staged ? c->swarms.candidate : c->swarms.live;
	view[HALO_COMPONENTS] = staged ? c->components.candidate : c->components.live;
	view[HALO_EFFECTS] = staged ? c->effects.candidate : c->effects.live;
	view[HALO_LOCATIONS] = staged ? c->locations.candidate : c->locations.live;
	for (unsigned id = HALO_PARTICLE_SYSTEMS; id < HALO_CST_ARRAY_COUNT; ++id)
	{
		const struct map_region *r = &c->extra[id - HALO_PARTICLE_SYSTEMS];
		view[id] = staged ? r->candidate : r->live;
	}
	return halo_widget_children_valid(staged ? &pools[HALO_WIDGETS].candidate : pools[HALO_WIDGETS].live, view) &&
		halo_systems_valid(&view[HALO_PARTICLE_SYSTEMS], &view[HALO_SYSTEM_PARTICLES]) &&
		halo_flags_valid(&view[HALO_FLAGS]) && halo_antennas_valid(&view[HALO_ANTENNAS]) &&
		halo_glow_links_valid(view, !staged) && halo_glows_valid(view) &&
		halo_decals_valid(&view[HALO_DECALS], staged) &&
		halo_actor_links_valid(view) && halo_effect_links_valid(view) &&
		halo_effect_definitions_valid(&view[HALO_EFFECTS]) &&
		halo_particles_valid(staged ? &c->particles.candidate : &c->particles.live) &&
		halo_contrails_valid(staged ? &c->trails.candidate : &c->trails.live,
			staged ? &c->points.candidate : &c->points.live);
}

static int checkpoint_links_valid(const void *context)
{
	const struct simulation_checkpoint *checkpoint = context;
	return halo_pool_links_valid(pools) && checkpoint_maps_valid(checkpoint, 1) &&
		halo_list_links_valid(&checkpoint->lists.candidate, &checkpoint->refs.candidate);
}

static int simulation_bind(struct simulation_checkpoint *checkpoint)
{
	static byte staged_lists[HALO_PORT_MAXIMUM_OBJECT_LISTS_PER_MAP * 12];
	static byte staged_refs[HALO_PORT_MAXIMUM_LISTED_OBJECTS_PER_MAP * 12];
	static byte staged_globals[1024 * 8];
	static union { double align; byte rows[HALO_PORT_MAXIMUM_EFFECTS * HALO_EFFECT_STRIDE]; } staged_effects;
	static union { int align; byte rows[HALO_PORT_MAXIMUM_EFFECT_LOCATIONS * HALO_LOCATION_STRIDE]; } staged_locations;
	static union { int align; byte rows[HALO_PORT_MAXIMUM_PARTICLES * 112]; } staged_particles;
	static union { int align; byte rows[HALO_PORT_MAXIMUM_CONTRAILS * 68]; } staged_trails;
	static union { int align; byte rows[HALO_PORT_MAXIMUM_CONTRAIL_POINTS * 56]; } staged_points;
	static struct actor_datum staged_actors[MAXIMUM_ACTORS];
	static struct swarm_datum staged_swarms[MAXIMUM_SWARMS];
	static struct swarm_component_datum staged_components[MAXIMUM_SWARM_COMPONENTS];
	struct chupa_region *regions = checkpoint->regions;
	struct data_array *a = halo_map_arrays[HALO_GLOBALS].live;
	if (!a || a != hs_global_data || !a->valid || a->maximum_count != 1024 || a->size != 8) return 0;
	checkpoint->globals = (struct chupa_datum_pool){(byte *)(a+1), a->size, a->maximum_count,
		a->first_free_absolute_index, a->count, a->actual_count, a->next_identifier};
	if (!chupa_clock_slot() || !simulation_pools_bind() ||
		!halo_pool_regions(&checkpoint->state, regions, pools)) return 0;
	regions[REGION_CLOCK] = (struct chupa_region){0x314b4c43, 1, &checkpoint->clock,
		clock_save, logical_clock_stage, clock_publish};
	if (!halo_globals_region(&regions[REGION_GLOBALS], &checkpoint->global_region,
		&checkpoint->globals, staged_globals, sizeof(staged_globals))) return 0;
	if (!map_bind(&regions[REGION_LISTS], &checkpoint->lists, HALO_LISTS,
			&halo_list_codec, staged_lists, sizeof(staged_lists)) ||
		!map_bind(&regions[REGION_REFS], &checkpoint->refs, HALO_REFERENCES,
			&halo_reference_codec, staged_refs, sizeof(staged_refs))) return 0;
	if (!map_view(&checkpoint->threads, HALO_THREADS, HS_ROW, staged_threads[0], sizeof(staged_threads)) ||
		!halo_threads_idle(checkpoint->threads.array)) return 0;
	regions[REGION_THREADS] = (struct chupa_region){HALO_THREADS_REGION, 1, checkpoint,
		threads_save, threads_stage, threads_publish};
	if (!map_bind(&regions[REGION_ACTORS], &checkpoint->actors, HALO_ACTORS,
			&halo_actor_codec, (byte *)staged_actors, sizeof(staged_actors)) ||
		!map_bind(&regions[REGION_SWARMS], &checkpoint->swarms, HALO_SWARMS,
			&halo_swarm_codec, (byte *)staged_swarms, sizeof(staged_swarms)) ||
		!map_bind(&regions[REGION_COMPONENTS], &checkpoint->components, HALO_COMPONENTS,
			&halo_component_codec, (byte *)staged_components, sizeof(staged_components))) return 0;
	if (!map_bind(&regions[REGION_EFFECTS], &checkpoint->effects, HALO_EFFECTS,
			&halo_effect_codec, staged_effects.rows, sizeof(staged_effects.rows)) ||
		!map_bind(&regions[REGION_LOCATIONS], &checkpoint->locations, HALO_LOCATIONS,
			&halo_location_codec, staged_locations.rows, sizeof(staged_locations.rows))) return 0;
	if (!map_bind(&regions[REGION_PARTICLES], &checkpoint->particles, HALO_PARTICLES,
			&halo_particle_codec, staged_particles.rows, sizeof(staged_particles.rows)) ||
		!map_bind(&regions[REGION_TRAILS], &checkpoint->trails, HALO_CONTRAILS,
			&halo_contrail_codec, staged_trails.rows, sizeof(staged_trails.rows)) ||
		!map_bind(&regions[REGION_POINTS], &checkpoint->points, HALO_CONTRAIL_POINTS,
			&halo_contrail_point_codec, staged_points.rows, sizeof(staged_points.rows))) return 0;
	if (!checkpoint_extra_bind(checkpoint)) return 0;
	checkpoint->objects.actors = &checkpoint->actors.candidate;
	checkpoint->objects.swarms = &checkpoint->swarms.candidate;
	checkpoint->objects.live_effects = &checkpoint->effects.live;
	checkpoint->objects.effects = &checkpoint->effects.candidate;
	/* Registry stages in registration order even for reordered wire records.
	 * Object roots must resolve against the incoming widgets, never live ones. */
	checkpoint->objects.widgets = &pools[HALO_WIDGETS].candidate;
	halo_objects_region(&regions[REGION_OBJECTS], &checkpoint->objects);
	if (!chupa_state_init(&checkpoint->state, regions, NUMBEROF(checkpoint->regions))) return 0;
	checkpoint->state.validate = checkpoint_links_valid;
	checkpoint->state.validation_context = checkpoint;
	return 1;
}

size_t halo_simulation_save(unsigned char *out, size_t capacity)
{
	struct simulation_checkpoint checkpoint;
	if (!simulation_bind(&checkpoint)) return 0;
	for (unsigned id = HALO_GLOWS; id <= HALO_GLOW_PARTICLES; ++id)
	{
		struct map_region *r = &checkpoint.extra[id - HALO_PARTICLE_SYSTEMS];
		memcpy(r->candidate.records, r->live.records, (size_t)r->live.capacity * r->live.stride);
		r->live.records = r->candidate.records;
	}
	if (!checkpoint_maps_valid(&checkpoint, 0) ||
		!halo_list_links_valid(&checkpoint.lists.live, &checkpoint.refs.live)) return 0;
	return chupa_state_save(&checkpoint.state, out, capacity);
}

int halo_simulation_restore(const unsigned char *in, size_t bytes)
{
	struct simulation_checkpoint checkpoint;
	if (!simulation_bind(&checkpoint) || !chupa_state_restore(&checkpoint.state, in, bytes)) return 0;
	halo_decals_publish();
	halo_glow_rebind();
	return 1;
}

static int image_pool_stage(void *context, const unsigned char *in, size_t bytes)
{
	struct halo_pool_region *pool = context;
	return halo_pool_stage(&pool->candidate, pool->codec, in, bytes);
}

/* The legacy container supplies the candidate rows until publication.
 * Keep guest addresses in its descriptors and native rows inline in Chupa.
 * Only the occupied records and allocator state belong to this snapshot. */
static int script_rows(struct data_array const *source, unsigned globals_count, int save)
{
	struct halo_map_array const *threads = &halo_map_arrays[HALO_THREADS];
	struct halo_map_array const *globals = &halo_map_arrays[HALO_GLOBALS];
	if (threads->stride != HS_ROW || threads->count > NUMBEROF(staged_threads)) return 0;
	if (!source->valid) return 1;
	for (int i = 0; i < source->count; ++i)
	{
		size_t offset = (size_t)i * HS_ROW;
		byte const *row = (byte const *)(source + 1) + offset;
		struct halo_script_bases bases = {
			(uintptr_t)(threads->live + 1) + offset, (uintptr_t)(globals->live + 1),
			(uintptr_t)(threads->image + 1) + offset, (uintptr_t)(globals->image + 1), globals_count
		};
		byte *out = save ? (byte *)(threads->image + 1) + offset : staged_threads[i];
		if ((row[0] || row[1]) && !halo_script_frames(out, row, &bases, save)) return 0;
	}
	return 1;
}

static int map_array_valid(struct halo_map_array const *binding, struct data_array const *data)
{
	if (data->maximum_count != binding->count || data->size != binding->stride) return 0;
	if (!data->valid) return !binding->live->valid;
	return halo_map_rows_valid(data + 1, binding->count, binding->stride,
		data->first_free_absolute_index, data->count, data->actual_count, data->next_identifier);
}

static void map_array_copy(struct data_array *to, struct data_array const *from)
{
	to->valid = from->valid;
	to->identifier_zero_invalid = from->identifier_zero_invalid;
	to->first_free_absolute_index = from->first_free_absolute_index;
	to->count = from->count;
	to->actual_count = from->actual_count;
	to->next_identifier = from->next_identifier;
	memset(to + 1, 0, (size_t)to->maximum_count * to->size);
	if (!from->valid) return;
	for (int i = 0; i < from->count; ++i)
	{
		size_t offset = (size_t)i * from->size;
		byte const *row = (byte const *)(from + 1) + offset;
		if (!row[0] && !row[1]) continue;
		if (to == halo_map_arrays[HALO_THREADS].image) continue;
		if (to == halo_map_arrays[HALO_THREADS].live) row = staged_threads[i];
		memcpy((byte *)(to + 1) + offset, row, from->size);
	}
}

/* Plain allocations retain same-build image slots, not live mirrors. */
static struct {
	void *live, *image;
	int32_t bytes;
} plain[HALO_PLAIN_COUNT];

void *game_state_owned_malloc(enum halo_plain_id id, const char *name, const char *type,
	int32_t bytes)
{
	if ((unsigned)id >= HALO_PLAIN_COUNT || plain[id].live || bytes <= 0)
		system_exit(-1);
	void *image = game_state_malloc(name, type, bytes);
	void *live = chupa_arena_allocate(&halo_map_arena, bytes, 8);
	if (!live || !image)
		system_exit(-1);
	memcpy(live, image, bytes);
	plain[id].live = live;
	plain[id].image = image;
	plain[id].bytes = bytes;
	return live;
}

static boolean game_state_capture_native(void)
{
	for (int capture_span = 0; capture_span < HALO_PLAIN_COUNT; ++capture_span)
	{
		if (!plain[capture_span].live) return FALSE;
		memcpy(plain[capture_span].image, plain[capture_span].live, plain[capture_span].bytes);
	}
	struct chupa_datum_pool captured[HALO_MAP_COUNT] = {0};
	if (!simulation_pools_bind() || !chupa_clock_capture() || !halo_objects_capture_image()) return FALSE;
	for (int id = 0; id < HALO_MAP_COUNT; ++id)
	{
		struct halo_map_array *binding = &halo_map_arrays[id];
		if (!binding->live || !map_array_valid(binding, binding->live)) return FALSE;
		map_array_copy(binding->image, binding->live);
		struct data_array *array = binding->image;
		if (array->valid)
			captured[id] = (struct chupa_datum_pool){(byte *)(array + 1), array->size, array->maximum_count,
				array->first_free_absolute_index, array->count, array->actual_count, array->next_identifier};
	}
	if (!halo_widget_children_valid(pools[HALO_WIDGETS].live, captured) ||
		!halo_effect_links_valid(captured) || !halo_glow_links_valid(captured, 1)) return FALSE;
	if (!script_rows(halo_map_arrays[HALO_THREADS].live, hs_global_data->count, 1)) return FALSE;
	for (int i = 0; i < HALO_POOL_COUNT; ++i)
		if (!halo_pool_capture(pools[i].live, pools[i].codec, pool_slots[i], pool_image_size(i)))
			return FALSE;
	return TRUE;
}
#endif

void game_state_save(
	void)
{
	game_state_call_before_save_procs();
	HALO2({ void h2_vehicle_physics_game_state_saved(void); /* port: the vehicle force model's state kept with the checkpoint (h2_vehicle_physics.c) */ h2_vehicle_physics_game_state_saved(); })
#ifdef CHUPA_SHELL
	if (!game_state_capture_native())
	{
		game_state_globals.saved_game_valid = FALSE;
		return;
	}
#endif
	/* MCC extra slots occupy only proven-unused CPU bytes in this image. */
	if (mcc_cache_tags_loaded() && !mcc_checkpoint_capture(game_state_globals.base_address,
		GAME_STATE_SIZE, game_state_globals.cpu_allocation_size, GAME_STATE_CPU_SIZE))
	{
		game_state_globals.saved_game_valid = FALSE;
		return;
	}

	main_stop_time();
	game_state_globals.saved_game_valid = (game_state_write_to_file()!=FALSE);
	main_start_time();
	game_state_note_event("checkpoint saved");
	game_state_checkpoints_saved++; HALO2(if (halo2_checkpoint_to_profile(TRUE)) { game_state_write_to_persistent_storage(game_state_globals.base_address, &game_state_globals.header->checksum, sizeof(*game_state_globals.header), GAME_STATE_SIZE); halo2_checkpoint_to_profile(FALSE); })

	return;
}

/* port: how many checkpoints have saved since the game started (Lua
scripts tell a new checkpoint by it changing: lua_twiddlings.c) */
uint32_t game_state_port_checkpoints_saved(
	void)
{
	return game_state_checkpoints_saved;
}

/* port: whether game_state_revert has a saved state to go back to */
boolean game_state_port_saved_game_valid(
	void)
{
	return game_state_globals.saved_game_valid;
}

/* port: stamps the revert at the current game time again, after a network
co-op host moved its clock on past the revert (game_state_reverted
compares the two) */
void game_state_port_restamp_revert_time(
	void)
{
	game_state_globals.revert_time = game_time_get();
}

/* port: the reverts so far, for player_control.c: a cinematic skip's press
makes one revert, not one for each tick it is held */
static uint32_t game_state_revert_count;

uint32_t game_state_port_revert_count(
	void)
{
	return game_state_revert_count;
}

void game_state_revert(
	void)
{
#if !defined(HALO_XBOX_CONSOLE) && !defined(HALO_CONSOLE_NO_NETWORK_TEST)
	void determinism_campaign_revert(void);

	determinism_campaign_revert();
#endif
	game_state_revert_count++;
	if (!game_state_globals.saved_game_valid && !recover_saved_games_hack)
	{
		main_reset_map();

		return;
	}

	game_state_note_event("checkpoint revert");
	game_state_call_before_load_procs();
	/* port: a file that is not a saved game of this build is not taken, and
	the map starts over */
	if (!game_state_read_from_file())
	{
		game_state_globals.saved_game_valid = FALSE;
		main_reset_map();
	}
	game_state_call_after_load_procs();
	HALO2(if (HALO2_MODE()) { /* port: a Halo 2 level's scripts' state kept outside the game state (its cutscene animations and camera, hidden objects, kill volumes) let go: the objects it names are the checkpoint's now (h2_scripts.c) */ void h2_scripts_game_state_reverted(void); h2_scripts_game_state_reverted(); })
	/* port: a skippable cutscene's checkpoint back (cinematics.c) */
	cinematic_port_skip_note_loaded();

	return;
}

void game_state_save_to_persistent_storage(
	void)
{
	if (player_spawn_count==1)
	{
		game_state_note_event("save and quit");
		game_state_revert();
#ifdef CHUPA_SHELL
		if (!game_state_globals.saved_game_valid || !game_state_capture_native()) return;
#endif
		game_state_write_to_persistent_storage(
			game_state_globals.base_address,
			&game_state_globals.header->checksum,
			sizeof(*game_state_globals.header),
#ifndef HALO_XBOX_CONSOLE
			/* the whole of the native builds' larger game state */
			GAME_STATE_SIZE);
#else
			0x345000);
#endif
	}

	return;
}

boolean game_state_test_persistent_storage(
	char *map_name,
	short *difficulty,
	boolean *corrupted)
{
	struct game_state_header header;
	boolean success;

	/* port: a file never saved to (its checksum zero) holds no saved game,
	and on the native builds neither does no file or one never written
	whole: said without reading it all, as retail's checksum would have
	said after its read (and without its "checksum failed") */
	if (corrupted)
		*corrupted = FALSE;
#ifndef HALO_XBOX_CONSOLE
	if (!game_state_read_persistent_storage_header(&header, sizeof(header)) || !header.checksum)
#else
	if (game_state_read_persistent_storage_header(&header, sizeof(header)) && !header.checksum)
#endif
	{
		*difficulty = _game_difficulty_level_normal;
		strcpy(map_name, "");

		return FALSE;
	}
	if (game_state_read_header_from_persistent_storage(
		&header,
		&header.checksum,
		sizeof(*game_state_globals.header),
#ifndef HALO_XBOX_CONSOLE
		/* the whole of the native builds' larger game state */
		GAME_STATE_SIZE,
#else
		0x345000,
#endif
		corrupted))
	{
		*difficulty = header.difficulty;
		csstrncpy(map_name, header.map_name, sizeof(header.map_name));
		map_name[sizeof(header.map_name) - 1] = 0;

		success = TRUE;
	}
	else
	{
		*difficulty = _game_difficulty_level_normal;
		strcpy(map_name, "");

		success = FALSE;
	}

	return success;
}

void game_state_save_core(
	const char *name)
{
#ifdef CHUPA_SHELL
	if (!game_state_capture_native()) return;
#endif
	if (mcc_cache_tags_loaded() && !mcc_checkpoint_capture(game_state_globals.base_address,
		GAME_STATE_SIZE, game_state_globals.cpu_allocation_size, GAME_STATE_CPU_SIZE))
		return;
#ifndef HALO_XBOX_CONSOLE
	/* the whole of the native builds' larger game state */
	if (game_state_write_core(name, game_state_globals.base_address, GAME_STATE_SIZE))
#else
	if (game_state_write_core(name, game_state_globals.base_address, 0x345000))
#endif
	{
		console_printf(FALSE, "saved '%s'", name);
	}
	else
	{
		console_printf(FALSE, "error writing '%s'", name);
	}

	return;
}

boolean game_state_reverted(
	void)
{
	return (game_state_globals.revert_time==game_time_get());
}

static boolean game_state_header_valid(
	struct game_state_header *header,
	boolean halt_on_error)
{
	boolean valid = FALSE;

#ifdef HALO_XBOX_CONSOLE
	/* (the native builds take a game state whatever build wrote it; the map,
	allocation checksum and player count below still have to match) */
	if (csstrcmp(header->build_number, "01.01.14.2342"))
	{
		if (halt_on_error)
		{
			// Original bug: %d formats two string pointers. A non-matching bug-fix
			// build should use %s for both values instead.
			match_vassert(
				"c:\\halo\\SOURCE\\saved games\\game_state.c",
				405,
				FALSE,
				csprintf(temporary, "expected build #%d but got #%d", "01.01.14.2342", header->build_number));
		}
	}
	else
#endif
	if (csstrcmp(header->map_name, tag_get_name(global_scenario_index)))
	{
		if (halt_on_error)
		{
			match_vassert(
				"c:\\halo\\SOURCE\\saved games\\game_state.c",
				409,
				FALSE,
				csprintf(temporary, "expected \"%s\" but got \"%s\"", tag_get_name(global_scenario_index), header->map_name));
		}
	}
	else if (header->allocation_size_checksum != game_state_globals.allocation_size_checksum)
	{
		if (halt_on_error)
		{
			match_vassert(
				"c:\\halo\\SOURCE\\saved games\\game_state.c",
				413,
				FALSE,
				csprintf(temporary, "allocation checksum mismatch"));
		}
	}
	else if (header->player_count != player_spawn_count)
	{
		if (halt_on_error)
		{
			match_vassert(
				"c:\\halo\\SOURCE\\saved games\\game_state.c",
				417,
				FALSE,
				csprintf(temporary, "expected #%d players but got #%d", player_spawn_count, header->player_count));
		}
	}
	else if (header->cache_file_checksum != cache_files_get_checksum())
	{
		if (halt_on_error)
		{
			match_vassert(
				"c:\\halo\\SOURCE\\saved games\\game_state.c",
				422,
				FALSE,
				csprintf(temporary, "checksum from map file doesn't match"));
		}
	}
	else
	{
		valid = TRUE;
	}
	/* port: why a saved game is not loaded, for the log */
	if (!valid)
	{
		error(_error_silent, "the saved game is not taken: its header is of map '%s' (this is '%s'), allocations %08x (%08x), %d players (%d), map checksum %08x (%08x)",
			header->map_name, tag_get_name(global_scenario_index),
			(uint32_t)header->allocation_size_checksum, (uint32_t)game_state_globals.allocation_size_checksum,
			header->player_count, player_spawn_count,
			(uint32_t)header->cache_file_checksum, (uint32_t)cache_files_get_checksum());
	}

	return valid;
}

static void game_state_allocation_record(
	const char *name,
	const char *type,
	int32_t size,
	boolean gpu)
{
	// The January compiler inlines this logger into both arena allocators while
	// retaining one out-of-line copy under its private address-derived name.
	FILE *file = bss_004d27b0;

	/* port: a developer's list of the allocations, which a console builds
	only with its developer tools (each line a write and a flush, and the
	file kept open) */
#ifndef HALO_CONSOLE_NO_DEBUG_TOOLS
	if (!file)
	{
		file = fopen("d:\\gamestate.txt", "w");
		bss_004d27b0 = file;
	}
#endif

	if (file)
	{
		fprintf(file, "% 40s% 20s% 10d%s\n", name, type, size, gpu ? "*" : "");
		fflush(bss_004d27b0);
	}

	return;
}

static void game_state_set_revert_time(
	void)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(FALSE);

	return;
}

/* port: read-only arena bounds for MCC-owned state; no allocator changes. */
void *game_state_port_cpu_region(uint32_t *used, uint32_t *capacity)
{
	*used=game_state_globals.cpu_allocation_size;
	*capacity=GAME_STATE_CPU_SIZE;
	return game_state_globals.base_address;
}

void *game_state_malloc(
	const char *name,
	const char *type,
	int32_t size)
{
	byte *pointer;

	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 153, !(size&3));
	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 156, !game_state_globals.locked);
#ifdef HALO_XBOX_CONSOLE
	/* port: what did not fit the console's game state, to the debug output */
	if (game_state_globals.cpu_allocation_size+size>GAME_STATE_CPU_SIZE)
	{
		extern uint32_t __cdecl DbgPrint(char const *format, ...);

		DbgPrint("halo: game state full: %s (%s) of %d bytes, %d of %d used\n", name, type, size,
			game_state_globals.cpu_allocation_size, (int32_t)GAME_STATE_CPU_SIZE);
	}
#endif
	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 159, game_state_globals.cpu_allocation_size+size<=GAME_STATE_CPU_SIZE);

	game_state_allocation_record(name, type, size, FALSE);

	pointer = (byte *)game_state_globals.base_address+game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size+= size;

	crc_checksum_buffer((uint32_t *)&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return pointer;
}

#ifdef HALO_XBOX_CONSOLE
/* port: the console's game state is the Xbox's size in every build
(port/xbox/src/xbox_memory.c counts it so) */
typedef char game_state_xbox_size_assert[GAME_STATE_SIZE == 0x345000 ? 1 : -1];

/* port: the CPU part's use, for the console's memory log
(port/xbox/src/xbox_memory.c) */
void game_state_cpu_usage(
	int32_t *used,
	int32_t *size)
{
	*used = game_state_globals.cpu_allocation_size;
	*size = GAME_STATE_CPU_SIZE;
}
#endif

void *game_state_gpu_malloc(
	const char *name,
	const char *type,
	int32_t size)
{
	byte *pointer;

	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 182, !(size&3));
	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 185, !game_state_globals.locked);
	match_assert("c:\\halo\\SOURCE\\saved games\\game_state.c", 188, game_state_globals.gpu_allocation_size+size<=GAME_STATE_GPU_SIZE);

	game_state_allocation_record(name, type, size, TRUE);

	game_state_globals.gpu_allocation_size+= size;
	pointer = (byte *)game_state_globals.base_address-game_state_globals.gpu_allocation_size+GAME_STATE_SIZE;

	crc_checksum_buffer((uint32_t *)&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return pointer;
}


/* ---------- port: the image of a saved game

A saved game (a checkpoint's savegame.bin, a core) is the game state's
memory as it was, read back over it: with the data arrays' pointers to
their elements, the objects' memory pool's blocks and their references, and
the caches' procedures in it. The file is anyone's, so before an image is
taken, what the game state has of those is checked against what was made
at startup (the same in every run of this build: the header's allocation
checksum says so), and the procedures are put back. An image that fails is
not taken. */

enum
{
	_game_state_allocation_data,
	_game_state_allocation_memory_pool,
	_game_state_allocation_lruv_cache,

	MAXIMUM_GAME_STATE_ALLOCATIONS = 256,
};

struct game_state_allocation
{
#ifdef CHUPA_SHELL
	struct halo_map_array *owned;
#endif
	short kind;
	short maximum_count;
	short element_size;
	void *address;
	int32_t size;
	int32_t page_count;
	int32_t page_size_bits;
	lruv_delete_block_proc delete_block_proc;
	lruv_locked_block_proc locked_block_proc;
	/* a data array's last tick in order this map (NONE: not yet), and
	whether it was reported since (game_state_check_data_arrays) */
	int32_t good_time;
	boolean reported;
};

static struct game_state_allocation game_state_allocations[MAXIMUM_GAME_STATE_ALLOCATIONS];
static int32_t game_state_allocation_count;

static struct game_state_allocation *game_state_allocation_new(
	short kind,
	void *address)
{
	struct game_state_allocation *allocation;

	match_assert("game_state.c", 0, game_state_allocation_count < MAXIMUM_GAME_STATE_ALLOCATIONS);
	if (game_state_allocation_count >= MAXIMUM_GAME_STATE_ALLOCATIONS)
		return NULL;
	allocation = &game_state_allocations[game_state_allocation_count++];
	csmemset(allocation, 0, sizeof(*allocation));
	allocation->kind = kind;
	allocation->address = address;

	return allocation;
}

/* whether [address, address+size) lies in the game state */
static boolean game_state_image_contains(
	void const *address,
	int32_t size)
{
	byte const *base = game_state_globals.base_address;
	byte const *pointer = address;

	return size >= 0 && pointer >= base && pointer <= base + GAME_STATE_SIZE &&
		size <= (base + GAME_STATE_SIZE) - pointer;
}

/* where the image holds what the game state has at address */
static void *game_state_image_pointer(
	byte *image,
	void const *address)
{
	return image + ((byte const *)address - (byte const *)game_state_globals.base_address);
}

static boolean game_state_image_refuse(
	char const *name,
	char const *reason)
{
	error(2, "the saved game is not taken: %s %s", name, reason);

	return FALSE;
}

/* a data array as it was made (its pointer to its elements, its capacity)
with counts that fit */
static boolean game_state_image_data_valid(
	byte *image,
	struct data_array *live,
	short maximum_count,
	short element_size)
{
	struct data_array *data = game_state_image_pointer(image, live);
	char const *name;

	data->name[NUMBEROF(data->name) - 1] = 0;
	name = data->name;
	if (data->signature != 'd@t@')
		return game_state_image_refuse(name, "is a data array of another signature");
	if (data->maximum_count != maximum_count || data->size != element_size)
		return game_state_image_refuse(name, "is a data array of another capacity");
	if (data->data != DATA_ARRAY_OWN_ELEMENTS(live))
		return game_state_image_refuse(name, "is a data array whose elements are elsewhere");
	if (data->count < 0 || data->count > data->maximum_count ||
		data->first_free_absolute_index < 0 || data->first_free_absolute_index > data->maximum_count ||
		data->actual_count < 0 || data->actual_count > data->count)
	{
		return game_state_image_refuse(name, "is a data array with counts past its capacity");
	}
	data->valid = data->valid != FALSE;
	data->identifier_zero_invalid = data->identifier_zero_invalid != FALSE;
	/* (one made for the map has its identifiers seeded, and the game's is
	made for this map too: data_make_valid) */
	if (data->valid && !data->next_identifier)
		return game_state_image_refuse(name, "is a data array with no identifier to give out");
	if (!data->valid && live->valid)
		return game_state_image_refuse(name, "is a data array not made for the map");

	return TRUE;
}

/* whether the reference of a block (the pointer to it that the pool keeps
up to date) is in a data array's elements */
static boolean game_state_image_reference_valid(
	void **reference)
{
	int32_t index;

	if (!game_state_image_contains(reference, sizeof(*reference)) || (POINTER_BITS(reference) & 3))
		return FALSE;
	for (index = 0; index < game_state_allocation_count; index++)
	{
		struct game_state_allocation const *allocation = &game_state_allocations[index];

		if (allocation->kind == _game_state_allocation_data)
		{
			byte const *first = (byte const *)((struct data_array *)allocation->address + 1);
			byte const *last = first + (int32_t)allocation->maximum_count * allocation->element_size;

			if ((byte const *)reference >= first && (byte const *)(reference + 1) <= last)
				return TRUE;
		}
	}

	return FALSE;
}

/* a memory pool as it was made, whose blocks lie in it in order, each
referenced from a data array's element that holds the block's address */
static boolean game_state_image_memory_pool_valid(
	byte *image,
	struct memory_pool *live,
	int32_t size)
{
	struct memory_pool *pool = game_state_image_pointer(image, live);
	byte const *first = (byte const *)(live + 1);
	byte const *last = first + size;
	struct memory_pool_block *block_live = pool->first_block;
	struct memory_pool_block *previous_live = NULL;
	int32_t used = 0;
	int32_t count = 0;
	char const *name;

	pool->name[NUMBEROF(pool->name) - 1] = 0;
	name = pool->name;
	if (pool->signature != 'pool')
		return game_state_image_refuse(name, "is a memory pool of another signature");
	if (pool->base_address != live + 1 || pool->size != size)
		return game_state_image_refuse(name, "is a memory pool of another size or place");
	while (block_live)
	{
		struct memory_pool_block *block;

		if ((byte const *)block_live < first || (byte const *)block_live > last - sizeof(*block) ||
			(POINTER_BITS(block_live) & 3) || ++count > size / (int32_t)sizeof(*block))
		{
			return game_state_image_refuse(name, "is a memory pool with a block outside it");
		}
		block = game_state_image_pointer(image, block_live);
		if (block->header_signature != 'head' || block->trailer_signature != 'tail')
			return game_state_image_refuse(name, "is a memory pool with a block of another signature");
		if (block->size < (int32_t)sizeof(*block) || (block->size & 3) || block->size > last - (byte const *)block_live)
			return game_state_image_refuse(name, "is a memory pool with a block of a bad size");
		if (block->previous_block != previous_live)
			return game_state_image_refuse(name, "is a memory pool with blocks out of order");
		if (block->next_block && (byte const *)block->next_block < (byte const *)block_live + block->size)
			return game_state_image_refuse(name, "is a memory pool with blocks that overlap");
		if (!game_state_image_reference_valid(block->reference) ||
			*(void **)game_state_image_pointer(image, block->reference) != block_live + 1)
		{
			return game_state_image_refuse(name, "is a memory pool with a block referenced from elsewhere");
		}
		used += block->size;
		previous_live = block_live;
		block_live = block->next_block;
	}
	if (pool->last_block != previous_live || pool->free_size != size - used)
		return game_state_image_refuse(name, "is a memory pool whose last block or free size is wrong");

	return TRUE;
}

/* an lruv cache as it was made, with its procedures put back */
static boolean game_state_image_lruv_cache_valid(
	byte *image,
	struct lruv_cache *live,
	struct game_state_allocation const *allocation)
{
	struct lruv_cache *cache = game_state_image_pointer(image, live);
	struct data_array *blocks_live = (struct data_array *)(live + 1);
	char const *name;

	cache->name[NUMBEROF(cache->name) - 1] = 0;
	name = cache->name;
	if (cache->signature != 'weee')
		return game_state_image_refuse(name, "is a cache of another signature");
	if (cache->blocks != blocks_live || cache->page_count != allocation->page_count ||
		cache->page_size_bits != allocation->page_size_bits)
	{
		return game_state_image_refuse(name, "is a cache of another size or place");
	}
	cache->delete_block_proc = allocation->delete_block_proc;
	cache->locked_block_proc = allocation->locked_block_proc;

	return game_state_image_data_valid(image, blocks_live, allocation->maximum_count, sizeof(struct lruv_cache_block));
}

/* whether a saved game's "hs globals" array (its count: one past the last
datum) is laid out as this build lays it out for the map: the game's own
globals first (hs_external_global_count of them, which differs from build to
build: the desktop builds have the Custom Edition's 14 more than the Xbox's,
and a build may add more), then the map's (hs_runtime_initialize_for_new_map).
An image of another build's layout passes every other check, and its scripts
would read the map's globals at the wrong places, or past the last one (a
crash in hs_global_evaluate) */
static boolean game_state_image_hs_globals_valid(
	int32_t image_count,
	int32_t external_count,
	int32_t scenario_count)
{
	return image_count == external_count + scenario_count;
}

/* port: an address the image holds that was in the game state where it lay
when it was saved, where it lies now (others as they are) */
static void *game_state_image_rebase_pointer(
	void *pointer,
	byte const *old_base)
{
	__UINTPTR_TYPE__ address = POINTER_BITS(pointer);
	__UINTPTR_TYPE__ old_first = POINTER_BITS(old_base);

	if (!pointer || address < old_first || address - old_first >= (__UINTPTR_TYPE__)GAME_STATE_SIZE)
		return pointer;

	return (byte *)game_state_globals.base_address + (address - old_first);
}

/* port: a saved game's memory pools and caches, written where the game state
lay then (the Xbox 360's window can lie elsewhere in a later boot, as iOS's
and Android's): their real addresses (each pool's place and blocks, each
block's neighbours and the element pointing at it, each cache's blocks) moved
to where it lies now, before they are checked. The script stacks move once
it is copied (hs_runtime_port_rebase_stacks) */
static void game_state_image_rebase(
	byte *image,
	byte const *old_base)
{
	int32_t index;

	for (index = 0; index < game_state_allocation_count; index++)
	{
		struct game_state_allocation const *allocation = &game_state_allocations[index];

		if (allocation->kind == _game_state_allocation_memory_pool)
		{
			struct memory_pool *pool = game_state_image_pointer(image, allocation->address);
			struct memory_pool_block *block_live;
			int32_t count = 0;

			pool->base_address = game_state_image_rebase_pointer(pool->base_address, old_base);
			pool->first_block = game_state_image_rebase_pointer(pool->first_block, old_base);
			pool->last_block = game_state_image_rebase_pointer(pool->last_block, old_base);
			/* (a block outside the game state ends the walk: the check says so) */
			for (block_live = pool->first_block;
				block_live && game_state_image_contains(block_live, sizeof(*block_live)) &&
					count < allocation->size / (int32_t)sizeof(*block_live);
				count++)
			{
				struct memory_pool_block *block = game_state_image_pointer(image, block_live);

				block->reference = game_state_image_rebase_pointer(block->reference, old_base);
				block->next_block = game_state_image_rebase_pointer(block->next_block, old_base);
				block->previous_block = game_state_image_rebase_pointer(block->previous_block, old_base);
				if (game_state_image_contains(block->reference, sizeof(*block->reference)))
				{
					void **element = game_state_image_pointer(image, block->reference);

					*element = game_state_image_rebase_pointer(*element, old_base);
				}
				block_live = block->next_block;
			}
		}
		else if (allocation->kind == _game_state_allocation_lruv_cache)
		{
			struct lruv_cache *cache = game_state_image_pointer(image, allocation->address);

			cache->blocks = game_state_image_rebase_pointer(cache->blocks, old_base);
		}
	}
	error(_error_silent, "the saved game was saved with the game state elsewhere (%d KB away): "
		"its memory pools and caches moved with it",
		(int32_t)(((byte const *)game_state_globals.base_address - old_base) / 1024));
}

boolean game_state_image_accept(
	void *image,
	int32_t size)
{
	int32_t index;

	if (size != GAME_STATE_SIZE)
		return game_state_image_refuse("the image", "is of another size");
	void const *saved_base = game_state_header_get_base(game_state_image_pointer(image, game_state_globals.header));

	if (saved_base && saved_base != game_state_globals.base_address)
		game_state_image_rebase(image, saved_base);
#ifdef CHUPA_SHELL
	struct chupa_state native;
	struct chupa_region native_regions[HALO_POOL_COUNT + 1] = {
		{1, 1, &staged_clock, NULL, clock_stage, clock_publish}
	};
	const void *slot = chupa_clock_slot();
	boolean registered[HALO_POOL_COUNT] = {0};
	struct chupa_datum_pool incoming_pools[HALO_MAP_COUNT] = {0};
	int owned_count = 0;
	boolean headers_registered = FALSE, blocks_registered = FALSE;
	for (int validate_span = 0; validate_span < HALO_PLAIN_COUNT; ++validate_span)
		if (!plain[validate_span].live || !game_state_image_contains(plain[validate_span].image, plain[validate_span].bytes))
			return game_state_image_refuse("native state", "invalid gameplay span");
	if (!image || !slot || !game_state_image_contains(slot, CHUPA_CLOCK_BYTES) || !simulation_pools_bind())
		return game_state_image_refuse("native state", "has invalid slots");
	for (int i = 0; i < HALO_POOL_COUNT; ++i)
		if (!game_state_image_contains(pool_slots[i], pool_image_size(i)))
			return game_state_image_refuse("native state", "has invalid pool span");
#endif
	for (index = 0; index < game_state_allocation_count; index++)
	{
		struct game_state_allocation const *allocation = &game_state_allocations[index];
		boolean valid;

		switch (allocation->kind)
		{
		case _game_state_allocation_data:
#ifdef CHUPA_SHELL
			if (allocation->address == chupa_objects.image_headers)
				headers_registered = allocation->maximum_count == chupa_objects.store.headers.capacity &&
					allocation->element_size == sizeof(struct object_header_datum);
			for (int i = 0; i < HALO_POOL_COUNT; ++i)
			{
				if (allocation->address != pool_slots[i]) continue;
				if (registered[i] || allocation->maximum_count != pools[i].live->capacity ||
					allocation->element_size != pools[i].live->stride)
					return game_state_image_refuse("native state", "has invalid registration");
				registered[i] = TRUE;
			}
#endif
			valid = game_state_image_data_valid(image, allocation->address, allocation->maximum_count,
				allocation->element_size);
#ifdef CHUPA_SHELL
			if (valid && allocation->owned)
			{
				struct halo_map_array *binding = allocation->owned;
				struct data_array *incoming = game_state_image_pointer(image, binding->image);
				if (binding->image != allocation->address || !map_array_valid(binding, incoming))
					return game_state_image_refuse("native array", "invalid allocation state");
				incoming_pools[binding - halo_map_arrays] = (struct chupa_datum_pool){
					(byte *)(incoming + 1), binding->stride, binding->count, incoming->first_free_absolute_index,
					incoming->valid ? incoming->count : 0, incoming->actual_count, incoming->next_identifier
				};
				++owned_count;
			}
#endif
			break;
		case _game_state_allocation_memory_pool:
#ifdef CHUPA_SHELL
			if (allocation->address == chupa_objects.image_blocks)
				blocks_registered = allocation->size == chupa_objects.store.blocks.capacity;
#endif
			valid = game_state_image_memory_pool_valid(image, allocation->address, allocation->size);
			break;
		case _game_state_allocation_lruv_cache:
			valid = game_state_image_lruv_cache_valid(image, allocation->address, allocation);
			break;
		default:
			valid = FALSE;
			break;
		}
		if (!valid)
			return FALSE;
	}
#ifdef CHUPA_SHELL
	{
		struct chupa_region_view views[HALO_POOL_COUNT + 1] = {
			{1, 1, game_state_image_pointer(image, slot), CHUPA_CLOCK_BYTES}
		};
		for (int i = 0; i < HALO_POOL_COUNT; ++i)
		{
			if (!registered[i]) return game_state_image_refuse("native state", "missing pool");
			uint32_t id = i + 2;
			native_regions[i+1] = (struct chupa_region){id, 1, &pools[i], NULL, image_pool_stage, halo_pool_publish};
			views[i+1] = (struct chupa_region_view){id, 1,
				game_state_image_pointer(image, pool_slots[i]), pool_image_size(i)};
		}
		if (!chupa_state_init(&native, native_regions, NUMBEROF(native_regions)))
			return game_state_image_refuse("native state", "invalid regions");
		native.validate = halo_pool_links_valid;
		native.validation_context = pools;
		if (owned_count != HALO_MAP_COUNT || !halo_actor_links_valid(incoming_pools) ||
			!halo_list_links_valid(&incoming_pools[HALO_LISTS], &incoming_pools[HALO_REFERENCES]) || !halo_effect_links_valid(incoming_pools) ||
			!halo_glow_links_valid(incoming_pools, 0) ||
			!script_rows(game_state_image_pointer(image, halo_map_arrays[HALO_THREADS].image),
				incoming_pools[HALO_GLOBALS].end, 0) ||
			!headers_registered || !blocks_registered ||
			!chupa_state_stage(&native, views, NUMBEROF(views)) ||
			!halo_widget_children_valid(&pools[HALO_WIDGETS].candidate, incoming_pools) ||
			!halo_objects_validate_image(game_state_image_pointer(image, chupa_objects.image_headers),
				game_state_image_pointer(image, chupa_objects.image_blocks), &pools[HALO_WIDGETS].candidate,
				&incoming_pools[HALO_ACTORS]))
			return game_state_image_refuse("native state", "failed validation");
	}
#endif
	if (global_scenario_index != NONE && hs_global_data && hs_global_data->valid)
	{
#ifdef CHUPA_SHELL
		struct data_array const *globals = game_state_image_pointer(image, halo_map_arrays[HALO_GLOBALS].image);
#else
		struct data_array const *globals = game_state_image_pointer(image, hs_global_data);
#endif
		/* (and OpenSauce's after the map's, on an OpenSauce map:
		port/common/modes/opensauce/game/opensauce_scripts.c) */
		long scenario_count = global_scenario_get()->hs_globals.count + opensauce_script_global_count(); HALO2({ boolean halo2_hs_threads_on_demand(void); if (halo2_hs_threads_on_demand()) scenario_count = 0x400 - hs_external_global_count; })

		if (!game_state_image_hs_globals_valid(globals->count, hs_external_global_count, scenario_count))
		{
			error(2, "the saved game is not taken: it was saved by a different build (its script globals "
				"take %d places, this build's %d: %d of the game's and %d of the map's)",
				globals->count, hs_external_global_count + scenario_count, hs_external_global_count,
				scenario_count);

			return FALSE;
		}
	}
	if (mcc_cache_tags_loaded() && !mcc_checkpoint_validate(image, size,
		game_state_globals.cpu_allocation_size, GAME_STATE_CPU_SIZE, game_state_globals.base_address))
		return FALSE;
	/* (the console reads straight into the game state: nothing to copy) */
	if (image != game_state_globals.base_address)
		csmemcpy(game_state_globals.base_address, image, size);
	/* port: a game state saved where it lies elsewhere now (the Xbox 360's
	memory window can lie elsewhere in a later boot): the script stacks'
	addresses move with it */
	{
		if (saved_base && saved_base != game_state_globals.base_address)
			hs_runtime_port_rebase_stacks(saved_base, game_state_globals.base_address, size);
		/* (and the next save says where it lies now, an older saved game's
		too) */
		game_state_header_set_base(game_state_globals.header, game_state_globals.base_address);
	}
	if (mcc_cache_tags_loaded() && !mcc_checkpoint_restore(game_state_globals.base_address, size,
		game_state_globals.cpu_allocation_size, GAME_STATE_CPU_SIZE))
		return FALSE;
#ifdef CHUPA_SHELL
	if (!chupa_state_publish(&native)) return FALSE;
	for (int restore_span = 0; restore_span < HALO_PLAIN_COUNT; ++restore_span)
		memcpy(plain[restore_span].live, plain[restore_span].image, plain[restore_span].bytes);
	halo_objects_publish_image();
	for (int id = 0; id < HALO_MAP_COUNT; ++id)
		map_array_copy(halo_map_arrays[id].live, halo_map_arrays[id].image);
	halo_glow_rebind();
#endif
	error(_error_silent, "the saved game is taken");

	return TRUE;
}

struct data_array *game_state_data_new(
	const char *name,
	short maximum_count,
	short size)
{
	struct data_array *data;
	struct game_state_allocation *allocation;

	data = game_state_malloc(name, "data array", data_allocation_size(maximum_count, size));
	data_initialize(data, name, maximum_count, size);
	allocation = game_state_allocation_new(_game_state_allocation_data, data);
	if (allocation)
	{
		allocation->maximum_count = maximum_count;
		allocation->element_size = size;
		allocation->good_time = NONE;
	}

	return data;
}

#ifdef CHUPA_SHELL
struct data_array *game_state_owned_data_new(enum halo_map_id id, const char *name, short count, short stride)
{
	struct halo_map_array *binding;
	struct data_array *slot, *live;
	int32_t index = game_state_allocation_count;
	if ((unsigned)id >= HALO_MAP_COUNT || count <= 0 || stride < 2 || halo_map_arrays[id].live)
		system_exit(-1);
	slot = game_state_data_new(name, count, stride);
	live = chupa_arena_allocate(&halo_map_arena, data_allocation_size(count, stride), 8);
	if (!slot || !live || game_state_allocation_count != index + 1)
	{
		error(_error_immediate, "native array allocation failed: %s", name);
		system_exit(-1);
	}
	*live = *slot;
	live->data = 0;
	binding = &halo_map_arrays[id];
	*binding = (struct halo_map_array){live, slot, count, stride};
	game_state_allocations[index].owned = binding;
	return live;
}
#endif

/* port: a data array in order: an array (its signature, its own elements)
made valid for the map, with an identifier to give out and counts that fit
(data.c's data_usable) */
static boolean game_state_data_array_good(
	struct data_array const *data)
{
	boolean inline_data =
#ifdef CHUPA_SHELL
		halo_map_owns(data) ? !data->data :
#endif
		data->data == DATA_ARRAY_OWN_ELEMENTS(data);
	return data->signature == 'd@t@' && inline_data && data->valid && data->next_identifier &&
		data->count >= 0 && data->count <= data->maximum_count &&
		data->actual_count >= 0 && data->actual_count <= data->count &&
		data->first_free_absolute_index >= 0 && data->first_free_absolute_index <= data->maximum_count;
}

static void game_state_data_arrays_new_map(
	void)
{
	int32_t index;

	for (index = 0; index < game_state_allocation_count; index++)
	{
		game_state_allocations[index].good_time = NONE;
		game_state_allocations[index].reported = FALSE;
	}
}

/* port: each tick, every data array that was in order this map and no
longer is, reported once a map to halo.log (which a crash report carries):
when it went wrong (between its last tick in order and this one), how, and
what last rewrote the game state. A lights array found made for no map
(Sentry NATIVE-7) was the first sign of it; data.c now gives out no datum
from such an array, so this says where it came from. */
void game_state_check_data_arrays(
	void)
{
	int32_t now = game_time_get();
	int32_t index;

	for (index = 0; index < game_state_allocation_count; index++)
	{
		struct game_state_allocation *allocation = &game_state_allocations[index];
		struct data_array const *data = allocation->address;

		if (allocation->kind != _game_state_allocation_data)
			continue;
#ifdef CHUPA_SHELL
		if (allocation->owned) data = allocation->owned->live;
#endif
		if (game_state_data_array_good(data))
		{
			allocation->good_time = now;
			continue;
		}
		if (allocation->good_time == NONE || allocation->reported)
			continue;
		allocation->reported = TRUE;
		platform_log("game state: %.31s went wrong between ticks %d and %d of %.255s: signature %08x, %s, "
			"next identifier %04x, count %d (%d used, first free %d) of %d; last rewritten by %s at tick %d",
			data->name, allocation->good_time, now, game_state_globals.header->map_name,
			(uint32_t)data->signature, data->valid ? "valid" : "not valid",
			(unsigned short)data->next_identifier, data->count, data->actual_count,
			data->first_free_absolute_index, data->maximum_count, game_state_last_event,
			game_state_last_event_time);
		error(_error_silent, "game state: %.31s went wrong between ticks %d and %d (last rewritten by %s at tick %d)",
			data->name, allocation->good_time, now, game_state_last_event, game_state_last_event_time);
	}
}

struct memory_pool *game_state_memory_pool_new(
	const char *name,
	int32_t size)
{
	struct memory_pool *pool;

	pool = game_state_malloc(name, "memory pool", memory_pool_allocation_size(size));
	memory_pool_initialize(pool, name, size);
	{
		struct game_state_allocation *allocation = game_state_allocation_new(_game_state_allocation_memory_pool, pool);

		if (allocation)
			allocation->size = size;
	}

	return pool;
}

struct lruv_cache *game_state_lruv_cache_new(
	const char *name,
	int32_t page_count,
	int32_t page_size_bits,
	int32_t maximum_block_count,
	void (*delete_block_proc)(int32_t),
	boolean (*locked_block_proc)(int32_t))
{
	struct lruv_cache *cache;

	cache = game_state_malloc(name, "lruv cache", lruv_allocation_size(maximum_block_count));
	lruv_initialize(cache, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc);
	{
		struct game_state_allocation *allocation = game_state_allocation_new(_game_state_allocation_lruv_cache, cache);

		if (allocation)
		{
			allocation->maximum_count = (short)maximum_block_count;
			allocation->page_count = page_count;
			allocation->page_size_bits = page_size_bits;
			allocation->delete_block_proc = delete_block_proc;
			allocation->locked_block_proc = locked_block_proc;
		}
	}

	return cache;
}

void game_state_try_and_load_from_persistent_storage(
	void)
{
	struct game_state_header header;
#ifndef HALO_XBOX_CONSOLE
	/* port: the header first, and the rest only for a saved game that can
	be taken. Retail read and checksummed the whole file (16 MB here) at
	every start of a campaign map, then read it all again to take it: a
	stall of seconds on a console's SD card, for a file that was often
	never written (its checksum zero), or of another map or difficulty.
	The file is read once now, and taken from that read. What is taken is
	the same as before; the original Xbox keeps retail's reads. */
	void *image = NULL;

	/* (a checksum of zero is a file never saved to: no saved game, and
	nothing to say about it) */
	if (game_state_read_persistent_storage_header(&header, sizeof(header))
		&& header.checksum
		&& game_state_header_valid(&header, FALSE)
		&& (main_get_difficulty() == header.difficulty ||
			(error(_error_silent, "the saved game is not taken: it is of difficulty %d, this game of %d",
				header.difficulty, main_get_difficulty()), FALSE))
		&& (image = game_state_read_persistent_storage_image(
			(int32_t)((char *)&header.checksum - (char *)&header), GAME_STATE_SIZE)) != NULL)
	{
		game_state_note_event("saved game loaded");
		game_state_call_before_load_procs();
		game_state_take_persistent_storage_image(image, GAME_STATE_SIZE);
		game_difficulty_level_set(main_get_difficulty());
		game_state_call_after_load_procs();
		game_state_save();
	}
#ifndef HALO_CONSOLE_NO_NETWORK_TEST
	{
		void determinism_campaign_loaded(boolean loaded);

		determinism_campaign_loaded(image != NULL);
	}
#endif
#else
	/* port: a file never saved to (its stored checksum zero: the zeroes it
	was made with) holds no saved game. Retail read all of it to find its
	checksum wrong, and said "checksum failed on persistent storage" at
	every map's start; that is skipped. A file that is not there yet is
	still made by retail's read below. */
	if (game_state_read_persistent_storage_header(&header, sizeof(header)) && !header.checksum)
		return;
	if (game_state_read_header_from_persistent_storage(
			&header,
			&header.checksum,
			sizeof(header),
			GAME_STATE_SIZE,
			NULL)
		&& game_state_header_valid(&header, FALSE)
		&& (main_get_difficulty() == header.difficulty ||
			(error(_error_silent, "the saved game is not taken: it is of difficulty %d, this game of %d",
				header.difficulty, main_get_difficulty()), FALSE)))
	{
		game_state_note_event("saved game loaded");
		game_state_call_before_load_procs();
		game_state_read_from_persistent_storage(
			game_state_globals.base_address,
			GAME_STATE_SIZE);
		game_difficulty_level_set(main_get_difficulty());
		game_state_call_after_load_procs();
		game_state_save();
	}
#endif

	return;
}

boolean game_state_core_loadable(
	const char *name)
{
	struct game_state_header header;

	return game_state_read_core_header(name, &header, sizeof(header)) &&
		game_state_header_valid(&header, FALSE);
}

void game_state_load_core(
	const char *name)
{
	struct game_state_header header;

	if (game_state_read_core_header(name, &header, sizeof(header))
		&& game_state_header_valid(&header, TRUE))
	{
		game_state_note_event("core loaded");
		game_state_call_before_load_procs();
		game_state_read_core(
			name,
			game_state_globals.base_address,
			GAME_STATE_SIZE);
		console_printf(FALSE, "loaded '%s'", name);
		game_state_call_after_load_procs();
		cinematic_port_skip_note_loaded();
	}
	else
	{
		console_printf(FALSE, "couldn't open '%s'", name);
	}

	return;
}

void game_state_initialize(
	void)
{
#ifdef CHUPA_SHELL
	halo_map_arena.used = 0;
	memset(plain, 0, sizeof(plain));
	memset(halo_map_arrays, 0, sizeof(halo_map_arrays));
	game_state_allocation_count = 0;
#endif
	crc_new(&game_state_globals.allocation_size_checksum);
#ifndef HALO_XBOX_CONSOLE
	/* the native builds place their larger game state above the tag cache
	(halo_port_capacity.h, cache/physical_memory_map.c) */
#ifdef HALO_MAP_LIST
	/* port: (the Shadowrun prototype's higher: stubbs_mode.c) */
	{
		extern uint32_t stubbs_mode_game_state_base(uint32_t halo_base);

		game_state_globals.base_address = game_state_allocate_buffer(
			stubbs_mode_game_state_base(HALO_PORT_GAME_STATE_BASE_ADDRESS), GAME_STATE_CPU_SIZE, GAME_STATE_GPU_SIZE);
	}
#else
	game_state_globals.base_address = game_state_allocate_buffer(HALO_PORT_GAME_STATE_BASE_ADDRESS, GAME_STATE_CPU_SIZE, GAME_STATE_GPU_SIZE);
#endif
#else
	game_state_globals.base_address = game_state_allocate_buffer(HALO_PORT_GAME_STATE_BASE_ADDRESS, GAME_STATE_CPU_SIZE, GAME_STATE_GPU_SIZE);
#endif
	game_state_create_or_open_file();
	game_state_globals.header = game_state_malloc("header", NULL, sizeof(*game_state_globals.header));

	return;
}

/* ---------- private code */
