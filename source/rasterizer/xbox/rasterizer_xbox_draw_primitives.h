/*
RASTERIZER_XBOX_DRAW_PRIMITIVES.H
*/

#ifndef __RASTERIZER_XBOX_DRAW_PRIMITIVES_H
#define __RASTERIZER_XBOX_DRAW_PRIMITIVES_H
#pragma once

/* ---------- headers */

#include "cseries.h"

/* ---------- structures */

struct triangle_buffer;
struct vertex_buffer;

/* ---------- prototypes/RASTERIZER_XBOX_DRAW_PRIMITIVES.C */

boolean rasterizer_dynamic_geometry_initialize(
	void);
void rasterizer_dynamic_geometry_begin(
	void);
void rasterizer_dynamic_geometry_end(
	void);
void rasterizer_dynamic_geometry_dispose(
	void);
int32_t _rasterizer_dynamic_triangles_new(
	int32_t count);
short *_rasterizer_dynamic_triangles_lock(
	int32_t dynamic_triangle_buffer_index);
void _rasterizer_dynamic_triangles_unlock(
	int32_t dynamic_triangle_buffer_index);
void _rasterizer_dynamic_triangles_delete(
	int32_t dynamic_triangle_buffer_index);
int32_t _rasterizer_dynamic_vertices_new(
	short type,
	int32_t count);
short _rasterizer_dynamic_vertices_get_type(
	int32_t dynamic_vertex_buffer_index);
void *_rasterizer_dynamic_vertices_lock(
	int32_t dynamic_vertex_buffer_index);
void _rasterizer_dynamic_vertices_unlock(
	int32_t dynamic_vertex_buffer_index);
void _rasterizer_dynamic_vertices_delete(
	int32_t dynamic_vertex_buffer_index);
void rasterizer_draw_dynamic_vertices(
	int32_t first_primitive_index,
	int32_t primitive_count,
	int32_t dynamic_vertex_buffer_index,
	short vertices_per_primitive);
void rasterizer_draw_dynamic_triangles_dynamic_vertices(
	int32_t dynamic_triangle_buffer_index,
	int32_t first_triangle_index,
	int32_t triangle_count,
	int32_t dynamic_vertex_buffer_index);
void rasterizer_draw_dynamic_triangles_static_vertices(
	int32_t dynamic_triangle_buffer_index,
	int32_t first_triangle_index,
	int32_t triangle_count,
	struct vertex_buffer const *vertex_buffer);
void rasterizer_draw_dynamic_triangles_static_vertices2(
	int32_t dynamic_triangle_buffer_index,
	int32_t first_triangle_index,
	int32_t triangle_count,
	struct vertex_buffer const *vertex_buffer0,
	struct vertex_buffer const *vertex_buffer1);
void rasterizer_draw_static_triangles_dynamic_vertices(
	struct triangle_buffer const *triangle_buffer,
	int32_t first_triangle_index,
	int32_t triangle_count,
	int32_t dynamic_vertex_buffer_index);
void rasterizer_draw_static_triangles_static_vertices(
	struct triangle_buffer const *triangle_buffer,
	int32_t first_triangle_index,
	int32_t triangle_count,
	struct vertex_buffer const *vertex_buffer);
void rasterizer_draw(
	struct triangle_buffer const *triangle_buffer,
	int32_t dynamic_triangle_buffer_index,
	int32_t first_triangle_index,
	int32_t triangle_count,
	struct vertex_buffer const *vertex_buffer,
	int32_t dynamic_vertex_buffer_index);

#endif // __RASTERIZER_XBOX_DRAW_PRIMITIVES_H
