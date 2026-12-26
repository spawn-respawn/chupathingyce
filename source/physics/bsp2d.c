/*
BSP2D.C

symbols in this file:
00136590 0070:
	_bsp2d_test_point (0000)
*/

/* ---------- headers */

#include "../cseries/cseries.h"
#include "../cseries/errors.h" /* port: error */
#include "bsp2d.h"
#include "bsp2d_query.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

/* port: whether a map's malformed bsp2d was reported (once) */
static boolean warned_about_bsp2d_nodes;

/* ---------- public code */

static struct chupa_bsp2d_ref bsp2d_ref_from_halo(int32_t index)
{
	if (index == NONE)
		return (struct chupa_bsp2d_ref){CHUPA_BSP2D_EMPTY, 0};
	if (index & LONG_MIN)
		return (struct chupa_bsp2d_ref){CHUPA_BSP2D_LEAF, (size_t)(index & LONG_MAX)};
	return (struct chupa_bsp2d_ref){CHUPA_BSP2D_NODE, (size_t)index};
}

static bool bsp2d_read_node(const void *context, size_t index, struct chupa_bsp2d_node *out)
{
	struct tag_block const *nodes = context;
	struct bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(nodes, index, struct bsp2d_node);
	*out = (struct chupa_bsp2d_node){
		node->plane.n.i, node->plane.n.j, node->plane.d,
		{bsp2d_ref_from_halo(node->child_indices[0]), bsp2d_ref_from_halo(node->child_indices[1])},
	};
	return true;
}

int32_t bsp2d_test_point(
	struct tag_block const *nodes,
	real_point2d const *point,
	int32_t node_index)
{
	struct chupa_bsp2d_ref result = chupa_bsp2d_query(bsp2d_ref_from_halo(node_index),
		nodes->count > 0 ? (size_t)nodes->count : 0, MAXIMUM_BSP2D_TRAVERSAL_DEPTH,
		point->x, point->y, bsp2d_read_node, nodes);

	if (result.kind == CHUPA_BSP2D_LEAF)
		return (int32_t)result.index;
	if (result.kind == CHUPA_BSP2D_INVALID && !warned_about_bsp2d_nodes)
	{
		error(_error_silent, "a bsp2d node is not one of the bsp's, or is more than %d deep",
			MAXIMUM_BSP2D_TRAVERSAL_DEPTH);
		warned_about_bsp2d_nodes = TRUE;
	}
	return NONE;
}

/* ---------- private code */
