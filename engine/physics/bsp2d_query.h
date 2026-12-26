#ifndef CHUPA_PHYSICS_BSP2D_QUERY_H
#define CHUPA_PHYSICS_BSP2D_QUERY_H

#include <stdbool.h>
#include <stddef.h>
#ifdef CHUPA_BLOOD_PHYSICS
#include "blood_abi.h"
#endif

enum chupa_bsp2d_kind { CHUPA_BSP2D_EMPTY, CHUPA_BSP2D_NODE, CHUPA_BSP2D_LEAF, CHUPA_BSP2D_INVALID };

struct chupa_bsp2d_ref
{
	enum chupa_bsp2d_kind kind;
	size_t index;
};

struct chupa_bsp2d_node
{
	float nx, ny, distance;
	struct chupa_bsp2d_ref children[2]; /* negative, then nonnegative */
};

typedef bool (*chupa_bsp2d_read)(const void *context, size_t index, struct chupa_bsp2d_node *node);

/* A node read must supply a complete node on success. The query checks the
 * node index before each read. The budget caps node visits, including cycles. */
static inline struct chupa_bsp2d_ref chupa_bsp2d_query(struct chupa_bsp2d_ref root,
	size_t node_count, size_t visit_budget, float x, float y, chupa_bsp2d_read read_node,
	const void *context)
{
#ifdef CHUPA_BLOOD_PHYSICS
	return chupa_blood_physics_bsp2d_query(&root, node_count, visit_budget, x, y,
		(uint64_t)(uintptr_t)read_node, (uint64_t)(uintptr_t)context);
#else
	struct chupa_bsp2d_ref next = root;
	while (next.kind == CHUPA_BSP2D_NODE)
	{
		struct chupa_bsp2d_node node;
		if (visit_budget == 0 || next.index >= node_count || !read_node ||
			!read_node(context, next.index, &node))
			return (struct chupa_bsp2d_ref){CHUPA_BSP2D_INVALID, 0};

		--visit_budget;
		float distance = (node.nx * x + node.ny * y) - node.distance;
		next = node.children[distance >= 0.0f];
	}
	if (next.kind != CHUPA_BSP2D_LEAF && next.kind != CHUPA_BSP2D_EMPTY)
		return (struct chupa_bsp2d_ref){CHUPA_BSP2D_INVALID, 0};
	return next;
#endif
}

#endif
