/* Blood adapter for effects/decals.c. Decal policy (lifetime, flags, list
 * plans, storage validation, base orientation, projection/clipping geometry,
 * wrap projection, texture quantization and quad packing) lives in
 * games/halo_blood/effects/decals.blood. This translation unit keeps theme
 * tag/bitmap/BSP lookups, datum pools, rasterizer vertex cache, collision
 * queries and render-debug side effects. */
#include "cseries/cseries.h"
#include "effects/decals.h"

#include "cseries/errors.h"
#include "game/game.h"
#include "math/geometry.h"
#include "memory/data.h"
#include "rasterizer/rasterizer.h"
#include "structures/structures.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "effects/decal_definitions.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved games/game_state.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_files.h"
#include "../../effects/decals_abi.h"

/* ---------- constants */

enum
{
	NUMBER_OF_DECAL_LAYERS = 5,
	MAXIMUM_DECALS_PER_MAP = 2048,
	MAXIMUM_DECAL_VERTICES = 1024,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024,
	MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER = 512
};

enum
{
	_decal_locked_bit = 0,
	_decal_permanent_bit = 1
};

enum
{
	_bitmap_group_type_sprites = 3
};

enum
{
	_collision_surface_two_sided_bit = 0,
	_collision_surface_invisible_bit = 1,
	_collision_surface_climbable_bit = 2,
	_collision_surface_breakable_bit = 3
};

/* ---------- macros */

#define DECAL_GET(index) ((struct decal_datum *)datum_get(global_decal_data, (index)))

/* ---------- structures */

struct decal_editor_geometry;

struct decal_shader_definition
{
	struct shader shader;
	word flags;
	short type;
	short framebuffer_blend_function;
	word pad02E;
	int32_t unused030[5];
	struct tag_reference map;
	int32_t unused054[5];
};

struct decal_definition
{
	word flags;
	short type;
	short layer;
	word pad006;
	struct tag_reference next_decal_in_chain;
	real radius_lower_bound;
	real radius_upper_bound;
	int32_t unused020[3];
	real intensity_lower_bound;
	real intensity_upper_bound;
	real_rgb_color color_lower_bound;
	real_rgb_color color_upper_bound;
	int32_t unused04C[3];
	short animation_loop_frame_index;
	short animation_speed;
	int32_t unused05C[7];
	real lifetime_lower_bound;
	real lifetime_upper_bound;
	real decay_time_lower_bound;
	real decay_time_upper_bound;
	int32_t unused088[3];
	struct decal_shader_definition shader;
	real runtime_maximum_sprite_extent;
	word runtime_incremental_counter;
	word pad102;
	int32_t unused104[2];
};

typedef char decal_definition_size_check[
	sizeof(struct decal_definition) == 0x10C ? 1 : -1];

struct decal_vertex
{
	real_point3d position;
	real_point2d texcoord;
	boolean clipped;
	byte pad015[3];
};

struct decal_geometry
{
	struct decal_vertex decal_vertices[MAXIMUM_DECAL_VERTICES];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short decal_surface_count;
	int32_t decal_surface_indices[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
};

typedef char decal_geometry_size_check[
	sizeof(struct decal_geometry) == 0x7804 ? 1 : -1];

struct decal_projection
{
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_plane3d plane;
	short projection;
	boolean sign;
	byte pad057;
	real_point2d decal_points2d[4];
	real_vector2d texture_u_axis;
	real_vector2d texture_v_axis;
	real texture_scale;
};

typedef char decal_projection_size_check[
	sizeof(struct decal_projection) == 0x8C ? 1 : -1];

struct decal_render_vertex
{
	real_point3d position;
	short texcoord[2];
};

struct decal_quad
{
	struct decal_render_vertex vertices[4];
};

struct decal_datum
{
	short identifier;
	word flags;
	short cluster_index;
	short layer;
	real_point3d position;
	int32_t creation_time;
	byte sequence_index;
	byte unused_was_frames_remaining;
	byte sprite_index;
	byte bitmap_index;
	real lifetime;
	real decay_time;
	pixel32 color;
	byte intensity;
	byte unused;
	short quad_count;
	int32_t definition_index;
	int32_t previous_decal_index;
	int32_t next_decal_index;
};

typedef char decal_datum_size_check[
	sizeof(struct decal_datum) == 0x38 ? 1 : -1];

struct decal_globals
{
	int32_t first_decal_indices[NUMBER_OF_DECAL_LAYERS][MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER];
	int32_t first_disconnected_decal_index;
	int32_t locked_count;
	int32_t permanent_count;
};

typedef char decal_globals_size_check[
	sizeof(struct decal_globals) ==
		sizeof(struct chupa_halo_decal_globals) ? 1 : -1];

/* ---------- prototypes ---------- */

static void decal_check(
	int32_t decal_index,
	boolean layer_check);
static void decal_update(
	int32_t decal_index);
static void decal_set_first_decal_index(
	short cluster_index,
	short layer,
	int32_t decal_index);
static void decal_reinsert(
	int32_t decal_index,
	short cluster_index,
	short layer);
static void decal_projection_create(
	real_matrix4x3 const *basis,
	real_rectangle2d const *extent,
	struct decal_projection *projection);
static void decal_clip_to_surface(
	struct decal_geometry *geometry,
	struct decal_projection const *projection,
	int32_t surface_index,
	boolean update_surface_queue,
	real radius,
	short type,
	int32_t *surface_queue,
	short *surface_queue_write_index,
	int32_t *deviant_surface_list,
	short *deviant_surface_count);
static int32_t decal_insert(
	int32_t cache_index,
	short cluster_index,
	short layer,
	int32_t next_decal_index,
	boolean permanent);
static boolean decal_collision_edge_vertices_valid(
	struct collision_bsp const *collision_bsp,
	int32_t edge_index);

/* ---------- globals ---------- */

extern struct data_array *global_decal_data;

boolean decals_enabled = TRUE;
static struct decal_globals *decal_globals;
static struct decal_geometry decal_geometry = {0};
static boolean decal_locked_count_reported = FALSE;
static boolean decal_insert_locked_count_reported = FALSE;
static boolean decals_unlock_locked_count_reported = FALSE;
static boolean decals_unlock_permanent_count_reported = FALSE;
static boolean decal_delete_locked_reported = FALSE;
static boolean decal_delete_permanent_reported = FALSE;
static boolean decal_collision_edge_vertices_reported = FALSE;

boolean debug_decals;

/* ---------- ABI helpers ---------- */

static struct chupa_halo_decal_globals *decal_globals_abi(void)
{
	return (struct chupa_halo_decal_globals *)decal_globals;
}

static struct chupa_halo_decal_geometry *decal_geometry_abi(void)
{
	return (struct chupa_halo_decal_geometry *)&decal_geometry;
}

static void decal_geometry_reset(void)
{
	chupa_blood_halo_decals_geometry_reset(decal_geometry_abi(), 1);
}

static void decal_globals_reset(void)
{
	chupa_blood_halo_decals_globals_reset(decal_globals_abi(), 1);
}

static int32_t decal_globals_first(short cluster_index, short layer)
{
	return chupa_blood_halo_decal_get_first_decal_index(
		decal_globals_abi(), 1, (int16_t)cluster_index, (int16_t)layer);
}

static void decal_get_wrap_parameters(short type,
	struct chupa_halo_decal_wrap_parameters *parameters)
{
	chupa_blood_halo_decal_wrap_parameters((int16_t)type, parameters, 1);
}

/* ---------- private code ---------- */

static void decal_set_first_decal_index(
	short cluster_index,
	short layer,
	int32_t decal_index)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 216,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 217,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	chupa_blood_halo_decal_set_first_decal_index(decal_globals_abi(), 1,
		(int16_t)cluster_index, (int16_t)layer, decal_index);
}

static void decal_reinsert(
	int32_t decal_index,
	short cluster_index,
	short layer)
{
	int32_t first_decal_index = decal_globals_first(cluster_index, layer);
	struct chupa_halo_decal_reinsert_plan plan;
	struct decal_datum *decal = DECAL_GET(decal_index);

	chupa_blood_halo_decal_reinsert_plan(first_decal_index,
		(int16_t)cluster_index, (int16_t)layer, decal_index, &plan, 1);
	decal->previous_decal_index = plan.previous_decal_index;
	decal->next_decal_index = plan.next_decal_index;
	decal->cluster_index = plan.cluster_index;
	decal->layer = plan.layer;
	if (plan.neighbor_previous_index != NONE)
		DECAL_GET(plan.neighbor_previous_index)->previous_decal_index =
			decal_index;
	decal_set_first_decal_index(cluster_index, layer, decal_index);
}

static void decal_check(
	int32_t decal_index,
	boolean layer_check)
{
	struct decal_datum *decal = DECAL_GET(decal_index);

	if (decal->previous_decal_index != NONE)
	{
		short cluster_index = DECAL_GET(decal->previous_decal_index)->cluster_index;
		short layer = DECAL_GET(decal->previous_decal_index)->layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 194, cluster_index==decal->cluster_index);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 195, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = DECAL_GET(decal->next_decal_index)->cluster_index;
		short layer = DECAL_GET(decal->next_decal_index)->layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 203, cluster_index==decal->cluster_index);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 204, !layer_check || layer==decal->layer);
	}
}

static boolean decal_collision_edge_vertices_valid(
	struct collision_bsp const *collision_bsp,
	int32_t edge_index)
{
	struct collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(
		&collision_bsp->edges,
		edge_index,
		struct collision_edge);

	if (VALID_INDEX(edge->vertex_indices[0], collision_bsp->vertices.count) &&
		VALID_INDEX(edge->vertex_indices[1], collision_bsp->vertices.count))
	{
		return TRUE;
	}

	if (!decal_collision_edge_vertices_reported)
	{
		error(_error_silent, "collision edge #%d's vertices are not the bsp's", edge_index);
		decal_collision_edge_vertices_reported = TRUE;
	}

	return FALSE;
}

static void decal_update(
	int32_t decal_index)
{
	struct decal_datum *decal = DECAL_GET(decal_index);
	int32_t game_time = game_time_get();
	uint32_t outcome_flags;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 307,
		decal->definition_index!=NONE);

	decal_definition_get(decal->definition_index);

	outcome_flags = chupa_blood_halo_decal_update_datum(
		(struct chupa_halo_decal_datum *)decal, 1, game_time);

	if ((outcome_flags & CHUPA_HALO_DECAL_UPDATE_FLAG_UNLOCKED) != 0)
	{
		decal_globals->locked_count -= 1;
		if (decal_globals->locked_count < 0 &&
			!decal_locked_count_reported)
		{
			error(
				_error_silent,
				"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
				decal_globals->locked_count);
			decal_locked_count_reported = TRUE;
		}
	}

	if ((outcome_flags & CHUPA_HALO_DECAL_UPDATE_FLAG_DELETE_VERTICES) != 0)
		rasterizer_decal_vertices_delete(decal_index);
}

static void decal_projection_create(
	real_matrix4x3 const *basis,
	real_rectangle2d const *extent,
	struct decal_projection *projection)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x410, basis);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x411, projection);

	chupa_blood_halo_decal_projection_create(
		(struct chupa_halo_camera_matrix4x3 const *)basis, 1,
		(struct chupa_halo_decal_bounds2d const *)extent, 1,
		(struct chupa_halo_decal_projection *)projection, 1);
}

static void decal_clip_to_surface(
	struct decal_geometry *geometry,
	struct decal_projection const *projection,
	int32_t surface_index,
	boolean update_surface_queue,
	real radius,
	short type,
	int32_t *surface_queue,
	short *surface_queue_write_index,
	int32_t *deviant_surface_list,
	short *deviant_surface_count)
{
	struct collision_bsp *collision_bsp = global_collision_bsp_get();
	struct collision_surface *surface;
	real_plane3d surface_plane;
	struct chupa_halo_decal_clip_input input;
	int32_t first_edge_index;
	int32_t edge_index;
	short edge_iteration = 0;
	boolean ring_closed = TRUE;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1147,
		type>=0 && type<NUMBER_OF_DECAL_TYPES);

	if (surface_index == NONE ||
		!collision_bsp_valid_surface_index(collision_bsp, surface_index))
	{
		return;
	}

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1160, projection);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1161, geometry);

	surface = TAG_BLOCK_GET_ELEMENT(
		&collision_bsp->surfaces,
		surface_index,
		struct collision_surface);
	bsp3d_get_plane_from_designator(
		&collision_bsp->bsp3d,
		surface->plane_designator,
		&surface_plane);

	memset(&input, 0, sizeof(input));
	memcpy(&input.projection, projection, sizeof(input.projection));
	input.surface_plane.normal.i = surface_plane.n.i;
	input.surface_plane.normal.j = surface_plane.n.j;
	input.surface_plane.normal.k = surface_plane.n.k;
	input.surface_plane.distance = surface_plane.d;
	input.surface_flags = (uint32_t)surface->flags;
	input.radius = radius;
	input.zoffset = rasterizer_debug_options.zoffset;
	input.surface_index = surface_index;
	input.surface_valid = TRUE;
	input.update_surface_queue = update_surface_queue ? TRUE : FALSE;
	input.decal_type = (int16_t)type;
	if (update_surface_queue)
	{
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1165, surface_queue);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1166,
			surface_queue_write_index &&
				*surface_queue_write_index>=0 &&
				*surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1167, deviant_surface_list);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1168,
			deviant_surface_count &&
				*deviant_surface_count>=0 &&
				*deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
		input.surface_queue_write_index = *surface_queue_write_index;
		input.deviant_surface_count = *deviant_surface_count;
	}

	first_edge_index = surface->first_edge_index;
	edge_index = first_edge_index;
	for (;;)
	{
		struct collision_edge *edge;
		boolean surface_on_right;
		struct collision_vertex *edge_start;
		struct collision_vertex *edge_end;
		struct chupa_halo_decal_ring_edge *ring_edge;

		if (!collision_surface_edge_ring_continues(
				collision_bsp, edge_index, edge_iteration) ||
			!decal_collision_edge_vertices_valid(collision_bsp, edge_index))
		{
			ring_closed = FALSE;
			break;
		}
		if (input.ring_edge_count >= CHUPA_HALO_DECAL_MAX_RING_EDGES)
		{
			ring_closed = FALSE;
			break;
		}
		edge = TAG_BLOCK_GET_ELEMENT(
			&collision_bsp->edges,
			edge_index,
			struct collision_edge);
		surface_on_right = edge->surface_indices[1] == surface_index;
		edge_start = TAG_BLOCK_GET_ELEMENT(
			&collision_bsp->vertices,
			edge->vertex_indices[!surface_on_right],
			struct collision_vertex);
		edge_end = TAG_BLOCK_GET_ELEMENT(
			&collision_bsp->vertices,
			edge->vertex_indices[surface_on_right],
			struct collision_vertex);
		ring_edge = &input.ring_edges[input.ring_edge_count++];
		ring_edge->start.x = edge_start->point.x;
		ring_edge->start.y = edge_start->point.y;
		ring_edge->start.z = edge_start->point.z;
		ring_edge->end.x = edge_end->point.x;
		ring_edge->end.y = edge_end->point.y;
		ring_edge->end.z = edge_end->point.z;
		ring_edge->adjacent_surface_index =
			edge->surface_indices[!surface_on_right];
		edge_index = edge->edge_indices[surface_on_right];
		edge_iteration++;
		if (edge_index == first_edge_index)
			break;
	}
	input.ring_closed = ring_closed ? TRUE : FALSE;

	chupa_blood_halo_decal_clip_to_surface(
		decal_geometry_abi(), 1,
		&input, 1,
		surface_queue, surface_queue ?
			CHUPA_HALO_DECAL_MAX_SURFACE_QUEUE : 0,
		deviant_surface_list, deviant_surface_list ?
			CHUPA_HALO_DECAL_MAX_SURFACE_QUEUE : 0);

	if (update_surface_queue)
	{
		*surface_queue_write_index =
			(short)input.surface_queue_write_index;
		*deviant_surface_count =
			(short)input.deviant_surface_count;
	}
}

static int32_t decal_insert(
	int32_t cache_index,
	short cluster_index,
	short layer,
	int32_t next_decal_index,
	boolean permanent)
{
	struct data_iterator iterator;
	int32_t decal_index = datum_new_at_index(global_decal_data, cache_index);

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 479,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 480,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	if (decal_index != NONE)
	{
		struct decal_datum *new_decal = DECAL_GET(decal_index);
		uint32_t *seed_address = get_global_local_random_seed_address();
		uint32_t seed_state = *seed_address;
		uint16_t insert_flags = chupa_blood_halo_decal_insert_roll(
			permanent != FALSE, &seed_state, 1);
		*seed_address = seed_state;

		if ((insert_flags & CHUPA_HALO_DECAL_FLAG_PERMANENT) != 0)
		{
			new_decal->flags = FLAG(_decal_permanent_bit);
			decal_globals->permanent_count++;
		}
		else if ((insert_flags & CHUPA_HALO_DECAL_FLAG_LOCKED) != 0)
		{
			new_decal->flags = FLAG(_decal_locked_bit);
			decal_globals->locked_count++;

			if (decal_globals->locked_count > 512)
			{
				short restart_count = 0;

				data_iterator_new(&iterator, global_decal_data);
				while (decal_globals->locked_count > 256)
				{
					struct decal_datum *decal = data_iterator_next(&iterator);

					if (decal)
					{
						if (TEST_FLAG(decal->flags, _decal_locked_bit))
						{
							uint32_t roll_seed = *seed_address;
							bool should_unlock =
								chupa_blood_halo_decal_insert_unlock_roll(
									&roll_seed, 1,
									decal->cluster_index == NONE);
							*seed_address = roll_seed;
							if (should_unlock)
							{
								SET_FLAG(decal->flags, _decal_locked_bit, FALSE);
								decal_globals->locked_count--;
							}
						}
					}
					else
					{
						data_iterator_new(&iterator, global_decal_data);
						if (++restart_count >= 100)
						{
							error(
								_error_silent,
								"### ERROR decals: failed to unlock decals during insert -- tell Bernie!!");
							return NONE;
						}
					}
				}

				if (decal_globals->locked_count < 0 &&
					!decal_insert_locked_count_reported)
				{
					error(
						_error_silent,
						"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
						decal_globals->locked_count);
					decal_insert_locked_count_reported = TRUE;
				}
			}
		}
		else
		{
			new_decal->flags = 0;
		}

		if (next_decal_index != NONE)
		{
			struct decal_datum *next = DECAL_GET(next_decal_index);

			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 556,
				next->cluster_index==cluster_index);

			if (next->previous_decal_index != NONE)
			{
				DECAL_GET(next->previous_decal_index)->next_decal_index = decal_index;
			}
			else
			{
				decal_set_first_decal_index(cluster_index, layer, decal_index);
			}

			new_decal->previous_decal_index = next->previous_decal_index;
			next->previous_decal_index = decal_index;
			new_decal->next_decal_index = next_decal_index;
			new_decal->cluster_index = cluster_index;
			new_decal->layer = layer;
		}
		else
		{
			decal_reinsert(decal_index, cluster_index, layer);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
	}

	return decal_index;
}

/* ---------- public code ---------- */

#ifdef CHUPA_SHELL
#include "map_fields.h"

#define DECAL_DATUM_FIELDS(F, T) \
	F(T, flags) \
	F(T, cluster_index) \
	F(T, layer) \
	F(T, position) \
	F(T, creation_time) \
	F(T, sequence_index) \
	F(T, sprite_index) \
	F(T, bitmap_index) \
	F(T, lifetime) \
	F(T, decay_time) \
	F(T, color) \
	F(T, intensity) \
	F(T, quad_count) \
	F(T, definition_index) \
	F(T, previous_decal_index) \
	F(T, next_decal_index)
HALO_MAP_CODEC(decal, 0x314c4344, struct decal_datum, DECAL_DATUM_FIELDS)
#undef DECAL_DATUM_FIELDS

int rasterizer_decal_storage_valid(int32_t id, size_t bytes);
static struct decal_globals staged_decal_globals;

int halo_decals_valid(const struct chupa_datum_pool *pool, int staged)
{
	uint8_t tag_valid[MAXIMUM_DECALS_PER_MAP];
	uint8_t storage_valid[MAXIMUM_DECALS_PER_MAP];
	int32_t i;

	if (!decal_globals) return 0;
	if (!pool || !pool->records || pool->end > MAXIMUM_DECALS_PER_MAP ||
		pool->stride != sizeof(struct decal_datum)) return 0;
	for (i = 0; i < (int32_t)pool->end; ++i)
	{
		const struct decal_datum *row = (const void *)
			(pool->records + (size_t)i * pool->stride);
		uint32_t handle = ((uint32_t)(uint16_t)row->identifier << 16) |
			(uint32_t)i;
		tag_valid[i] = (uint8_t)halo_checkpoint_tag_valid(
			row->definition_index, DECAL_GROUP_TAG);
		storage_valid[i] = (uint8_t)(row->quad_count > 0 &&
			rasterizer_decal_storage_valid((int32_t)handle,
				(size_t)row->quad_count * sizeof(struct decal_quad)));
	}
	return chupa_blood_halo_decals_valid(
		(const struct chupa_halo_decal_datum *)pool->records,
		(size_t)pool->end,
		(int32_t)pool->live, staged != FALSE,
		(const struct chupa_halo_decal_globals *)decal_globals, 1,
		tag_valid, (size_t)pool->end,
		storage_valid, (size_t)pool->end,
		(struct chupa_halo_decal_globals *)&staged_decal_globals, 1);
}

void halo_decals_publish(void)
{
	chupa_blood_halo_decals_publish(
		(struct chupa_halo_decal_globals *)decal_globals, 1,
		(const struct chupa_halo_decal_globals *)&staged_decal_globals, 1);
}
#endif

void decals_initialize(
	void)
{
	global_decal_data = game_state_owned_data_new(HALO_DECALS,
		"decals",
		MAXIMUM_DECALS_PER_MAP,
		sizeof(struct decal_datum));
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 593, global_decal_data);
	global_decal_data->identifier_zero_invalid = TRUE;

	decal_globals = game_state_malloc(
		"decal globals",
		NULL,
		sizeof(struct decal_globals));
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 596, decal_globals);

	rasterizer_decals_initialize();

	decal_geometry_reset();
}

void decals_initialize_for_new_map(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 610, global_decal_data);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 611, decal_globals);

	decal_globals_reset();

	data_make_valid(global_decal_data);
	rasterizer_decals_initialize_for_new_map();

	decal_geometry_reset();
}

void decals_dispose_from_old_map(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 777, global_decal_data);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 778, decal_globals);
	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decals_dispose(
	void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_unlock(
	boolean permanent)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 801, global_decal_data);

	if (global_decal_data->valid)
	{
		struct data_iterator iterator;
		struct decal_datum *decal;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 808, decal_globals);

		data_iterator_new(&iterator, global_decal_data);
		while ((decal = data_iterator_next(&iterator)) != NULL)
		{
			uint32_t flags = chupa_blood_halo_decal_unlock_datum(
				(struct chupa_halo_decal_datum *)decal, 1,
				permanent != FALSE);
			if ((flags & CHUPA_HALO_DECAL_UNLOCK_FLAG_LOCKED_CLEARED) != 0)
				decal_globals->locked_count -= 1;
			if ((flags & CHUPA_HALO_DECAL_UNLOCK_FLAG_PERMANENT_CLEARED) != 0)
				decal_globals->permanent_count -= 1;
		}

		if (decal_globals->locked_count != 0)
		{
			if (!decals_unlock_locked_count_reported)
			{
				error(
					_error_silent,
					"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
					decal_globals->locked_count);
				decals_unlock_locked_count_reported = TRUE;
			}
			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count != 0)
		{
			if (!decals_unlock_permanent_count_reported)
			{
				error(
					_error_silent,
					"### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!",
					decal_globals->permanent_count);
				decals_unlock_permanent_count_reported = TRUE;
			}
			decal_globals->permanent_count = 0;
		}
	}

	decal_geometry_reset();
}

int32_t decal_get_first_decal_index(
	short cluster_index,
	short layer)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1006,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1007,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	return decal_globals_first(cluster_index, layer);
}

void decal_new_from_media_collision(
	int32_t decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	(void)decal_definition_index;
	(void)collision;
	(void)velocity;
	(void)radius_modifier;
	(void)permanent;
	(void)forced_sequence_index;
	(void)editor_geometry;
	chupa_blood_halo_decal_new_from_media_collision();
}

void render_debug_decals(
	void)
{
	if (debug_decals)
	{
		short decal_surface_vertex_base = 0;
		short decal_surface_index;

		for (decal_surface_index = 0;
			decal_surface_index<decal_geometry.decal_surface_count;
			decal_surface_index++)
		{
			short decal_surface_vertex_count =
				decal_geometry.decal_surface_vertex_counts[decal_surface_index];
			struct decal_vertex *previous_decal_vertex =
				&decal_geometry.decal_vertices[
					decal_surface_vertex_base + decal_surface_vertex_count - 1];
			short decal_surface_vertex_index;

			for (decal_surface_vertex_index = 0;
				decal_surface_vertex_index<
					decal_geometry.decal_surface_vertex_counts[decal_surface_index];
				decal_surface_vertex_index++)
			{
				struct decal_vertex *decal_vertex =
					&decal_geometry.decal_vertices[
						decal_surface_vertex_base + decal_surface_vertex_index];

				render_debug_line(
					TRUE,
					&previous_decal_vertex->position,
					&decal_vertex->position,
					global_real_argb_yellow);
				render_debug_point(
					TRUE,
					&decal_vertex->position,
					0.0625f,
					decal_vertex->clipped
						? global_real_argb_red
						: global_real_argb_white);

				previous_decal_vertex = decal_vertex;
			}

			{
				short other_decal_surface_index;

				for (other_decal_surface_index = 0;
					other_decal_surface_index<decal_geometry.decal_surface_count;
					other_decal_surface_index++)
				{
					if (other_decal_surface_index!=decal_surface_index)
					{
						int32_t other_surface_index =
							decal_geometry.decal_surface_indices[other_decal_surface_index];
						int32_t surface_index =
							decal_geometry.decal_surface_indices[decal_surface_index];

						if (surface_index==other_surface_index)
						{
							error(
								_error_silent,
								"### ERROR decals: duplicate surface indices in queue -- tell Bernie!!");
						}
					}
				}
			}

			decal_surface_vertex_base += decal_surface_vertex_count;
		}

		{
			short rendered_cluster_index;

			for (rendered_cluster_index = 0;
				rendered_cluster_index<render.rendered_cluster_count;
				rendered_cluster_index++)
			{
				short cluster_index =
					rendered_cluster_get(rendered_cluster_index)->cluster_index;
				short layer;

				for (layer = 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
				{
					int32_t decal_index = decal_get_first_decal_index(cluster_index, layer);

					while (decal_index!=NONE)
					{
						struct decal_datum *decal = DECAL_GET(decal_index);
						char string[64];

						sprintf(
							string,
							"%d",
							decal->quad_count * NUMBER_OF_VERTICES_PER_QUADRALATERAL);
						render_debug_string_at_point(
							FALSE,
							&decal->position,
							string,
							global_real_argb_red);

						decal_index = decal->next_decal_index;
					}
				}
			}
		}
	}
}

pixel32 real_a_rgb_color_to_pixel32(
	real alpha,
	real_rgb_color const *color)
{
	pixel32 result;
	struct chupa_halo_decal_rgb_color color_abi;

	match_assert(
		"..\\bitmaps\\bitmaps_inlines.h",
		243,
		alpha>=0.0f && alpha<=1.0f);
	match_vassert(
		"..\\bitmaps\\bitmaps_inlines.h",
		244,
		valid_real_rgb_color(color),
		csprintf(
			temporary,
			"%s: assert_valid_real_rgb_color(%f, %f, %f)",
			"color",
			color->red,
			color->green,
			color->blue));

	color_abi.red = color->red;
	color_abi.green = color->green;
	color_abi.blue = color->blue;
	result = (pixel32)chupa_blood_halo_decal_real_a_rgb_color_to_pixel32(
		alpha, &color_abi, 1);
	return result;
}

void decals_update(
	void)
{
	if (global_decal_data->valid)
	{
		struct data_iterator iterator;

		data_iterator_new(&iterator, global_decal_data);

		while (data_iterator_next(&iterator))
		{
			decal_update(iterator.datum_index);
		}
	}
}

void decals_delete_permanent_from_cluster(
	short cluster_index)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 887,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 893, decal_globals);

		for (layer = 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
		{
			int32_t decal_index;

			if (cluster_index==NONE)
			{
				decal_index = (layer==0)
					? decal_globals->first_disconnected_decal_index
					: NONE;
			}
			else
			{
				decal_index = decal_get_first_decal_index(cluster_index, layer);
			}

			while (decal_index!=NONE)
			{
				struct decal_datum *decal = DECAL_GET(decal_index);
				int32_t next_decal_index = decal->next_decal_index;

				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 920, decal->cluster_index==cluster_index);

				if (chupa_blood_halo_decal_clear_permanent(
					(struct chupa_halo_decal_datum *)decal, 1))
				{
					decal_globals->permanent_count -= 1;

					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 927,
						!TEST_FLAG(decal->flags, _decal_locked_bit));

					rasterizer_decal_vertices_delete(decal_index);
				}

				decal_index = next_decal_index;
			}
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 936, decal_globals->permanent_count>=0);
	}
}

void decal_delete_permanent(
	int32_t decal_index)
{
	struct decal_datum *decal = DECAL_GET(decal_index);

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 947, decal);

	if (chupa_blood_halo_decal_clear_permanent(
		(struct chupa_halo_decal_datum *)decal, 1))
		decal_globals->permanent_count -= 1;
	if (chupa_blood_halo_decal_clear_locked(
		(struct chupa_halo_decal_datum *)decal, 1))
		decal_globals->locked_count -= 1;

	rasterizer_decal_vertices_delete(decal_index);
}

void decal_delete(
	int32_t decal_index)
{
	struct decal_datum *decal = DECAL_GET(decal_index);
	struct chupa_halo_decal_delete_plan plan;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 947, decal);

	chupa_blood_halo_decal_delete_plan(
		(struct chupa_halo_decal_datum const *)decal, 1, &plan, 1);

	if ((plan.flags & CHUPA_HALO_DECAL_DELETE_PLAN_REPORT_LOCKED) != 0 &&
		!decal_delete_locked_reported)
	{
		error(
			_error_silent,
			"### ERROR decals: deleting locked decal (#%d) -- tell Bernie!!",
			decal_index);
		decal_delete_locked_reported = TRUE;
	}

	if ((plan.flags & CHUPA_HALO_DECAL_DELETE_PLAN_REPORT_PERMANENT) != 0 &&
		!decal_delete_permanent_reported)
	{
		error(
			_error_silent,
			"### ERROR decals: deleting permanent decal (#%d) -- tell Bernie!!",
			decal_index);
		decal_delete_permanent_reported = TRUE;
	}

	if ((plan.flags & CHUPA_HALO_DECAL_DELETE_PLAN_HAS_NEXT) != 0)
	{
		DECAL_GET(plan.next_decal_index)->previous_decal_index =
			plan.previous_decal_index;
	}

	if ((plan.flags & CHUPA_HALO_DECAL_DELETE_PLAN_HAS_PREVIOUS) != 0)
	{
		DECAL_GET(plan.previous_decal_index)->next_decal_index =
			plan.next_decal_index;
	}
	else if ((plan.flags &
		CHUPA_HALO_DECAL_DELETE_PLAN_DISCONNECTED_HEAD) != 0)
	{
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 987,
			decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index =
			plan.next_decal_index;
	}
	else
	{
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 992,
			decal_get_first_decal_index(plan.cluster_index, plan.layer)==decal_index);
		decal_set_first_decal_index(
			plan.cluster_index,
			plan.layer,
			plan.next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

void decals_disconnect_from_structure_bsp(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 713, global_decal_data);

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 719, decal_globals);

		for (cluster_index= 0; cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE_ADAPTER; cluster_index++)
		{
			short layer;

			for (layer= 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
			{
				int32_t first_decal_index= decal_get_first_decal_index(cluster_index, layer);
				int32_t decal_index= first_decal_index;
				int32_t iteration_count= 0;

				while (decal_index!=NONE)
				{
					struct decal_datum *decal= DECAL_GET(decal_index);
					int32_t next_decal_index= decal->next_decal_index;

					if (iteration_count++>MAXIMUM_DECALS_PER_MAP)
					{
						error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
						break;
					}

					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 746, decal->cluster_index==cluster_index);

					decal->cluster_index= NONE;

					if (decal->next_decal_index==NONE)
					{
						decal->next_decal_index= decal_globals->first_disconnected_decal_index;

						if (decal_globals->first_disconnected_decal_index!=NONE)
						{
							DECAL_GET(decal_globals->first_disconnected_decal_index)->previous_decal_index= decal_index;
						}

						decal_globals->first_disconnected_decal_index= first_decal_index;

						decal_set_first_decal_index(cluster_index, layer, NONE);
					}

					decal_index= next_decal_index;
				}
			}
		}
	}
}

void decals_reconnect_to_structure_bsp(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 633, global_decal_data);

	if (global_decal_data->valid)
	{
		int32_t decal_index;
		int32_t iteration_count= 0;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 641, decal_globals);

		decal_index= decal_globals->first_disconnected_decal_index;

		while (decal_index!=NONE)
		{
			struct decal_datum *decal= DECAL_GET(decal_index);
			int32_t next_decal_index= decal->next_decal_index;
			struct location location;

			if (iteration_count++>MAXIMUM_DECALS_PER_MAP)
			{
				error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
				break;
			}

			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 660, decal->cluster_index==NONE);
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 661,
				decal->layer>=0 && decal->layer<NUMBER_OF_DECAL_LAYERS);

			decal_check(decal_index, FALSE);

			scenario_location_from_point(&location, &decal->position);

			if (location.cluster_index!=NONE)
			{
				if (decal->next_decal_index!=NONE)
				{
					DECAL_GET(decal->next_decal_index)->previous_decal_index= decal->previous_decal_index;
				}

				if (decal->previous_decal_index!=NONE)
				{
					DECAL_GET(decal->previous_decal_index)->next_decal_index= decal->next_decal_index;
				}
				else
				{
					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 682,
						decal_globals->first_disconnected_decal_index==decal_index);

					decal_globals->first_disconnected_decal_index= decal->next_decal_index;
				}

				decal_reinsert(decal_index, location.cluster_index, decal->layer);
			}

			decal_check(decal_index, FALSE);

			decal_index= next_decal_index;
		}
	}
}

void decal_new_from_collision(
	int32_t decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	struct collision_bsp *collision_bsp = global_collision_bsp_get();
	boolean reuse_previous_geometry = FALSE;
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_rectangle2d sprite_bounds;
	real radius = 0.0f;
	short sequence_index = 0;
	short sprite_index = 0;
	short bitmap_index = 0;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2033, collision);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2034, velocity);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2035, decals_enabled);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2037, !editor_geometry);

	while (decal_definition_index!=NONE)
	{
		short surface_queue_read_index = 0;
		short deviant_surface_count = 0;
		struct decal_definition *definition = decal_definition_get(decal_definition_index);
		struct bitmap_group *bitmap_group = bitmap_group_get(definition->shader.map.index);
		struct chupa_halo_decal_wrap_parameters wrap_parameters;

		if (!VALID_INDEX(definition->type, NUMBER_OF_DECAL_TYPES))
		{
			error(
				_error_silent,
				"decal %s has type %d (made a scratch)",
				tag_get_name(decal_definition_index),
				definition->type);
			definition->type = _decal_type_scratch;
		}

		if (!reuse_previous_geometry)
		{
			struct chupa_halo_decal_basis_result basis_result;
			uint32_t *seed_address = get_global_local_random_seed_address();
			uint32_t seed_state = *seed_address;
			struct chupa_halo_camera_point3 collision_point;
			struct chupa_halo_camera_vector3 plane_normal;
			struct chupa_halo_camera_vector3 velocity_abi;

			collision_point.x = collision->point.x;
			collision_point.y = collision->point.y;
			collision_point.z = collision->point.z;
			plane_normal.i = collision->plane.n.i;
			plane_normal.j = collision->plane.n.j;
			plane_normal.k = collision->plane.n.k;
			velocity_abi.i = velocity->i;
			velocity_abi.j = velocity->j;
			velocity_abi.k = velocity->k;
			chupa_blood_halo_decal_basis_from_collision(
				(uint16_t)definition->flags,
				&collision_point, 1,
				&plane_normal, 1,
				&velocity_abi, 1,
				definition->radius_lower_bound,
				definition->radius_upper_bound,
				radius_modifier,
				(short)bitmap_group->sequences.count,
				forced_sequence_index,
				&seed_state, 1,
				&basis_result, 1);
			*seed_address = seed_state;
			memcpy(&basis, &basis_result.basis, sizeof(basis));
			radius = basis_result.radius;
			sequence_index = basis_result.sequence_index;
			if (basis_result.sequence_clamped)
			{
				error(_error_silent,
					"### DECALS: Bernie doesn't understand how local_random_range() works, don't tell Jason!!");
			}
			sprite_index = 0;
		}

		if (bitmap_group->type==_bitmap_group_type_sprites)
		{
			struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(
				&bitmap_group->sequences,
				sequence_index,
				struct bitmap_group_sequence);
			struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(
				&sequence->sprites,
				sprite_index,
				struct bitmap_group_sprite);
			struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(
				&bitmap_group->bitmaps,
				sprite->bitmap_index,
				struct bitmap_data);
			struct chupa_halo_decal_bounds2d sprite_bounds_abi;
			struct chupa_halo_decal_bounds2d extent_abi;
			struct chupa_halo_decal_point2d registration_abi;

			bitmap_index = sprite->bitmap_index;
			sprite_bounds_abi.x0 = sprite->bounds.x0;
			sprite_bounds_abi.x1 = sprite->bounds.x1;
			sprite_bounds_abi.y0 = sprite->bounds.y0;
			sprite_bounds_abi.y1 = sprite->bounds.y1;
			registration_abi.x = sprite->registration_point.x;
			registration_abi.y = sprite->registration_point.y;
			chupa_blood_halo_decal_bounds_for_definition(
				(uint16_t)definition->flags,
				definition->runtime_maximum_sprite_extent,
				(short)bitmap_group->type,
				bitmap->width,
				bitmap->height,
				&sprite_bounds_abi, 1,
				&registration_abi, 1,
				radius,
				&sprite_bounds_abi, 1,
				&extent_abi, 1);
			memcpy(&sprite_bounds, &sprite_bounds_abi,
				sizeof(sprite_bounds));
			memcpy(&extent, &extent_abi, sizeof(extent));
		}
		else
		{
			struct chupa_halo_decal_bounds2d sprite_bounds_abi;
			struct chupa_halo_decal_bounds2d extent_abi;
			struct chupa_halo_decal_point2d registration_abi;
			struct bitmap_data *bitmap = NULL;

			bitmap_index = 0;
			memset(&sprite_bounds_abi, 0, sizeof(sprite_bounds_abi));
			memset(&registration_abi, 0, sizeof(registration_abi));
			if (TEST_FLAG(definition->flags,
				_decal_definition_preserve_aspect_bit))
			{
				bitmap = TAG_BLOCK_GET_ELEMENT(
					&bitmap_group->bitmaps,
					0,
					struct bitmap_data);
			}
			chupa_blood_halo_decal_bounds_for_definition(
				(uint16_t)definition->flags,
				definition->runtime_maximum_sprite_extent,
				(short)bitmap_group->type,
				bitmap ? bitmap->width : 0,
				bitmap ? bitmap->height : 0,
				&sprite_bounds_abi, 1,
				&registration_abi, 1,
				radius,
				&sprite_bounds_abi, 1,
				&extent_abi, 1);
			memcpy(&sprite_bounds, &sprite_bounds_abi,
				sizeof(sprite_bounds));
			memcpy(&extent, &extent_abi, sizeof(extent));
		}

		if (!permanent)
		{
			_texture_cache_bitmap_get_hardware_format(
				TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, struct bitmap_data),
				FALSE,
				TRUE);
		}

		{
			struct decal_projection projection;
			int32_t surface_queue[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			int32_t deviant_surface_list[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			int32_t deviant_surface_bunch[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			struct chupa_halo_decal_plane3d deviant_surface_planes[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			short surface_queue_write_index;
			real_rectangle3d normal_bounds;

			decal_projection_create(&basis, &extent, &projection);
			normal_bounds.x0 = basis.up.i;
			normal_bounds.x1 = basis.up.i;
			normal_bounds.y0 = basis.up.j;
			normal_bounds.y1 = basis.up.j;
			normal_bounds.z0 = basis.up.k;
			normal_bounds.z1 = basis.up.k;
			decal_geometry.decal_surface_count = 0;
			decal_geometry.decal_vertex_count = 0;
			surface_queue[0] = collision->surface_index;
			surface_queue_write_index = 1;

			while (surface_queue_read_index<surface_queue_write_index)
			{
				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2353,
					surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2354,
					surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

				decal_clip_to_surface(
					&decal_geometry,
					&projection,
					surface_queue[surface_queue_read_index++],
					TRUE,
					radius,
					definition->type,
					surface_queue,
					&surface_queue_write_index,
					deviant_surface_list,
					&deviant_surface_count);
			}

			decal_get_wrap_parameters(definition->type, &wrap_parameters);
			if (wrap_parameters.wrap && deviant_surface_count>0)
			{
				short remaining_deviant_surface_count = deviant_surface_count;
				short plane_index;

				for (plane_index = 0;
					plane_index<deviant_surface_count;
					plane_index++)
				{
					int32_t surface_index = deviant_surface_list[plane_index];
					struct collision_surface *plane_surface;
					real_plane3d plane;
					memset(&deviant_surface_planes[plane_index], 0,
						sizeof(deviant_surface_planes[plane_index]));
					if (surface_index == NONE)
						continue;
					plane_surface = TAG_BLOCK_GET_ELEMENT(
						&collision_bsp->surfaces,
						surface_index,
						struct collision_surface);
					bsp3d_get_plane_from_designator(
						&collision_bsp->bsp3d,
						plane_surface->plane_designator,
						&plane);
					deviant_surface_planes[plane_index].normal.i = plane.n.i;
					deviant_surface_planes[plane_index].normal.j = plane.n.j;
					deviant_surface_planes[plane_index].normal.k = plane.n.k;
					deviant_surface_planes[plane_index].distance = plane.d;
				}

				while (remaining_deviant_surface_count>0)
				{
					short deviant_surface_bunch_size;
					short deviant_surface_index;

					deviant_surface_bunch_size =
						(short)chupa_blood_halo_decal_wrap_bunch_select(
							deviant_surface_list,
							MAXIMUM_DECAL_SURFACE_QUEUE_SIZE,
							deviant_surface_planes,
							MAXIMUM_DECAL_SURFACE_QUEUE_SIZE,
							deviant_surface_count,
							wrap_parameters.minimum_wrap_angle_degrees,
							deviant_surface_bunch,
							MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
					if (deviant_surface_bunch_size <= 0)
						break;

					{
						int32_t closest_surface_index = NONE;
						real closest_minimum_distance = 0.0f;
						real closest_maximum_distance = 0.0f;
						real_plane3d closest_plane;
						real_point3d closest_vertex1;
						real_point3d closest_vertex2;
						short bunch_index;

						for (bunch_index = 0;
							bunch_index<deviant_surface_bunch_size;
							bunch_index++)
						{
							int32_t bunch_surface_index = deviant_surface_bunch[bunch_index];
							struct collision_surface *bunch_surface = TAG_BLOCK_GET_ELEMENT(
								&collision_bsp->surfaces,
								bunch_surface_index,
								struct collision_surface);
							int32_t edge_index = bunch_surface->first_edge_index;
							short edge_count = 0;

							do
							{
								struct collision_edge *edge;
								boolean surface_on_right;
								struct collision_vertex *edge_start;
								struct collision_vertex *edge_end;
								real minimum_distance;
								real maximum_distance;

								if (!collision_surface_edge_ring_continues(collision_bsp, edge_index, edge_count++) ||
									!decal_collision_edge_vertices_valid(collision_bsp, edge_index))
								{
									break;
								}
								edge = TAG_BLOCK_GET_ELEMENT(
									&collision_bsp->edges,
									edge_index,
									struct collision_edge);
								surface_on_right = edge->surface_indices[1]==bunch_surface_index;
								edge_start = TAG_BLOCK_GET_ELEMENT(
									&collision_bsp->vertices,
									edge->vertex_indices[!surface_on_right],
									struct collision_vertex);
								edge_end = TAG_BLOCK_GET_ELEMENT(
									&collision_bsp->vertices,
									edge->vertex_indices[surface_on_right],
									struct collision_vertex);
								minimum_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &edge_start->point));
								maximum_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &edge_end->point));

								if (minimum_distance>maximum_distance)
								{
									real swap_distance = minimum_distance;

									minimum_distance = maximum_distance;
									maximum_distance = swap_distance;
								}

								if (closest_surface_index==NONE ||
									(minimum_distance<=closest_minimum_distance &&
										maximum_distance<=closest_maximum_distance))
								{
									bsp3d_get_plane_from_designator(
										&collision_bsp->bsp3d,
										bunch_surface->plane_designator,
										&closest_plane);
									closest_minimum_distance = minimum_distance;
									closest_maximum_distance = maximum_distance;
									closest_vertex1 = edge_start->point;
									closest_vertex2 = edge_end->point;
									closest_surface_index = bunch_surface_index;
								}

								edge_index = edge->edge_indices[surface_on_right];
							}
							while (edge_index!=bunch_surface->first_edge_index);
						}

						match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2493,
							closest_surface_index!=NONE);

						{
							struct chupa_halo_decal_plane3d closest_plane_abi;
							struct chupa_halo_camera_point3 vertex1_abi;
							struct chupa_halo_camera_point3 vertex2_abi;
							struct chupa_halo_decal_wrap_result wrap_result;
							struct decal_projection wrapped_projection;

							closest_plane_abi.normal.i = closest_plane.n.i;
							closest_plane_abi.normal.j = closest_plane.n.j;
							closest_plane_abi.normal.k = closest_plane.n.k;
							closest_plane_abi.distance = closest_plane.d;
							vertex1_abi.x = closest_vertex1.x;
							vertex1_abi.y = closest_vertex1.y;
							vertex1_abi.z = closest_vertex1.z;
							vertex2_abi.x = closest_vertex2.x;
							vertex2_abi.y = closest_vertex2.y;
							vertex2_abi.z = closest_vertex2.z;

							chupa_blood_halo_decal_wrap_projection(
								(struct chupa_halo_camera_matrix4x3 const *)&basis, 1,
								(struct chupa_halo_decal_bounds2d const *)&extent, 1,
								&closest_plane_abi, 1,
								&vertex1_abi, 1,
								&vertex2_abi, 1,
								(struct chupa_halo_decal_projection const *)&projection, 1,
								&wrap_result, 1);

							if (wrap_result.normalized)
							{
								normal_bounds.x0 = MIN(wrap_result.basis.up.i, normal_bounds.x0);
								normal_bounds.x1 = MAX(wrap_result.basis.up.i, normal_bounds.x1);
								normal_bounds.y0 = MIN(wrap_result.basis.up.j, normal_bounds.y0);
								normal_bounds.y1 = MAX(wrap_result.basis.up.j, normal_bounds.y1);
								normal_bounds.z0 = MIN(wrap_result.basis.up.k, normal_bounds.z0);
								normal_bounds.z1 = MAX(wrap_result.basis.up.k, normal_bounds.z1);
							}
							else
							{
								error(_error_silent,
									"### ERROR: decals: failed to wrap decal around edge -- tell Bernie!!");
							}
							memcpy(&wrapped_projection, &wrap_result.projection,
								sizeof(wrapped_projection));

							for (deviant_surface_index = 0;
								deviant_surface_index<deviant_surface_bunch_size;
								deviant_surface_index++)
							{
								decal_clip_to_surface(
									&decal_geometry,
									&wrapped_projection,
									deviant_surface_bunch[deviant_surface_index],
									FALSE,
									radius,
									definition->type,
									NULL,
									NULL,
									NULL,
									NULL);
							}
						}
					}

					remaining_deviant_surface_count -= deviant_surface_bunch_size;
				}
			}

			if (decal_geometry.decal_surface_count<=0 || decal_geometry.decal_vertex_count<=0)
			{
				return;
			}

			{
				real_vector3d offset = { 0.0f, 0.0f, 0.0f };
				short decal_quad_count;
				int32_t cache_size;
				int32_t cache_index;

				if (normal_bounds.x1 - normal_bounds.x0<=0.5f &&
					normal_bounds.y1 - normal_bounds.y0<=0.5f &&
					normal_bounds.z1 - normal_bounds.z0<=0.5f)
				{
					offset.i = normal_bounds.x0 + normal_bounds.x1;
					offset.j = normal_bounds.y0 + normal_bounds.y1;
					offset.k = normal_bounds.z0 + normal_bounds.z1;
					normalize3d(&offset);
					scale_vector3d(&offset, rasterizer_debug_options.zoffset, &offset);
				}

				decal_quad_count = (short)chupa_blood_halo_decal_geometry_quad_count(
					decal_geometry_abi(), 1);

				cache_size = decal_quad_count * sizeof(struct decal_quad);
				cache_index = rasterizer_decal_vertices_new(cache_size);

				if (cache_index!=NONE)
				{
					int32_t decal_index = decal_insert(
						cache_index,
						collision->location.cluster_index,
						definition->layer,
						NONE,
						permanent);

					if (decal_index!=NONE)
					{
						struct decal_datum *decal = DECAL_GET(decal_index);
						struct decal_quad *quads = rasterizer_decal_vertices_lock(
							(short)cache_index,
							cache_size);

						if (quads)
						{
							struct chupa_halo_decal_metadata_input meta;
							struct chupa_halo_camera_point3 camera_offset;
							uint32_t *seed_address = get_global_local_random_seed_address();
							uint32_t seed_state = *seed_address;
							int32_t built;

							camera_offset.x = offset.i;
							camera_offset.y = offset.j;
							camera_offset.z = offset.k;
							built = chupa_blood_halo_decal_build_quads(
								decal_geometry_abi(), 1,
								(struct chupa_halo_decal_bounds2d const *)&sprite_bounds, 1,
								&camera_offset, 1,
								(struct chupa_halo_decal_quad *)quads,
								(size_t)decal_quad_count);
							match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2764,
								built == decal_quad_count);

							memset(&meta, 0, sizeof(meta));
							meta.definition_index = decal_definition_index;
							meta.flags = (uint32_t)definition->flags;
							meta.sequence_index = sequence_index;
							meta.bitmap_index = bitmap_index;
							meta.creation_time = game_time_get();
							meta.quad_count = decal_quad_count;
							meta.position.x = collision->point.x;
							meta.position.y = collision->point.y;
							meta.position.z = collision->point.z;
							meta.lifetime_lower = definition->lifetime_lower_bound;
							meta.lifetime_upper = definition->lifetime_upper_bound;
							meta.decay_lower = definition->decay_time_lower_bound;
							meta.decay_upper = definition->decay_time_upper_bound;
							meta.intensity_lower = definition->intensity_lower_bound;
							meta.intensity_upper = definition->intensity_upper_bound;
							meta.color_lower.red = definition->color_lower_bound.red;
							meta.color_lower.green = definition->color_lower_bound.green;
							meta.color_lower.blue = definition->color_lower_bound.blue;
							meta.color_upper.red = definition->color_upper_bound.red;
							meta.color_upper.green = definition->color_upper_bound.green;
							meta.color_upper.blue = definition->color_upper_bound.blue;
							chupa_blood_halo_decal_datum_metadata(
								(struct chupa_halo_decal_datum *)decal, 1,
								&meta, 1,
								&seed_state, 1);
							*seed_address = seed_state;

							rasterizer_decal_vertices_unlock();
							reuse_previous_geometry = TEST_FLAG(
								definition->flags,
								_decal_definition_geometry_inherited_by_next_decal_in_chain_bit);
							decal_definition_index = definition->next_decal_in_chain.index;
						}
						else
						{
							rasterizer_decal_vertices_delete(cache_index);
							if (debug_decals)
							{
								error(_error_silent, "### WTF decals: failed to lock vertices");
							}
							return;
						}
					}
					else
					{
						rasterizer_decal_vertices_delete(cache_index);
						if (debug_decals)
						{
							error(_error_silent,
								"### WTF decals: failed to insert decal (locked=%d, permanent=%d)",
								decal_globals->locked_count,
								decal_globals->permanent_count);
						}
						return;
					}
				}
				else
				{
					if (debug_decals)
					{
						error(_error_silent,
							"### WTF decals: failed to allocate vertices (locked=%d, permanent=%d)",
							decal_globals->locked_count,
							decal_globals->permanent_count);
					}
					return;
				}
			}
		}
	}
}

void decal_new(
	int32_t decal_definition_index,
	real_point3d const *origin,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	if (decals_enabled)
	{
		uint32_t *local_random_seed_address = get_global_local_random_seed_address();
		uint32_t local_random_seed = 0;
		struct collision_result collision;

		if (permanent)
		{
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1533, local_random_seed_address);
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1534, origin);

			local_random_seed = *local_random_seed_address;
			*local_random_seed_address = ((uint32_t const *)origin)[2]
				^ ((uint32_t const *)origin)[1]
				^ ((uint32_t const *)origin)[0]
				^ 0xdeadc0de;
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1550,
			global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
		global_current_collision_users[global_current_collision_user_depth++] =
			_collision_user_decals;

		if (collision_test_vector(
			FLAG(_collision_test_front_facing_surfaces_bit) |
				FLAG(_collision_test_structure_bit) |
				FLAG(_collision_test_media_bit) |
				FLAG(_collision_test_try_to_keep_location_valid_bit),
			origin,
			velocity,
			NONE,
			&collision))
		{
			if (collision.type==_collision_result_media)
			{
				decal_new_from_media_collision(decal_definition_index, &collision, velocity,
					radius_modifier, permanent, forced_sequence_index, editor_geometry);
			}
			else if (collision.type==_collision_result_structure)
			{
				struct decal_definition *definition = decal_definition_get(decal_definition_index);

				if (!TEST_FLAG(definition->flags, _decal_definition_water_effect_bit))
				{
					decal_new_from_collision(decal_definition_index, &collision, velocity,
						radius_modifier, permanent, forced_sequence_index, editor_geometry);
				}
			}
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1586,
			global_current_collision_user_depth > 1);
		--global_current_collision_user_depth;

		if (permanent)
		{
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1590, local_random_seed_address);

			*local_random_seed_address = local_random_seed;
		}
	}
}
