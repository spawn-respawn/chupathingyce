/*
CONNECTED_GEOMETRY.H

header included in hcex build.
*/

#ifndef __CONNECTED_GEOMETRY_H
#define __CONNECTED_GEOMETRY_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "math/real_math.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct connected_geometry_edge
{
	struct dynamic_array triangle_indices;
	int32_t point_indices[2];
	int32_t unused[2];
};

struct connected_geometry_triangle
{
	int32_t edge_designators[3];
	int32_t coplanar_group_index;
	int32_t unused[2];
};

struct connected_geometry
{
	struct dynamic_array points;
	struct dynamic_array edges;
	struct dynamic_array triangles;
};

/* ---------- prototypes/CONNECTED_GEOMETRY.C */

void connected_geometry_new(
	struct connected_geometry *geometry);
void connected_geometry_delete(
	struct connected_geometry *geometry);
int32_t connected_geometry_add_triangle(
	struct connected_geometry *geometry,
	real_point3d const *point0,
	real_point3d const *point1,
	real_point3d const *point2,
	boolean report_duplicates);
int32_t connected_geometry_group_coplanar(
	struct connected_geometry *geometry);

/* ---------- globals */

/* ---------- public code */

#endif // __CONNECTED_GEOMETRY_H
