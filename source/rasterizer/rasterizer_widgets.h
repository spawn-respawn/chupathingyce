/*
RASTERIZER_WIDGETS.H

header included in hcex build.
*/

#ifndef __RASTERIZER_WIDGETS_H
#define __RASTERIZER_WIDGETS_H
#pragma once

/* ---------- headers */

#include "cseries.h"

#define RASTERIZER_WIDGET_SIGNATURES_OWNED

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

typedef void (*rasterizer_widget_render_proc)(
	int32_t object_index,
	int32_t widget_index);

/* ---------- prototypes/RASTERIZER.C */

void rasterizer_widget_submit(
	int32_t object_index,
	int32_t widget_index,
	real_point3d const *centroid,
	rasterizer_widget_render_proc render_proc);
void rasterizer_widget_begin(
	short type,
	word flags);
boolean rasterizer_widget_set_texture(
	short stage_index,
	int32_t bitmap_group_index,
	short sequence_index);
void rasterizer_widget_set_tint_factor(
	real tint_factor);
void rasterizer_widget_set_zbuffer_enable(
	boolean zbuffer_enable);
void rasterizer_widget_draw_sprite2d(
	real_point2d const *point,
	real radius,
	real_vector2d const *scale,
	real_vector2d const *texture_scale,
	real rotation,
	uint32_t color);
void rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real_vector2d const *scale,
	real rotation,
	uint32_t color);
int32_t rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	int32_t index);
int32_t rasterizer_widget_get_occlusion_test_result(
	int32_t index);

/* ---------- prototypes/RASTERIZER_XBOX_WIDGETS.C */

void _rasterizer_widget_submit(
	int32_t object_index,
	int32_t widget_index,
	real_point3d const *centroid,
	rasterizer_widget_render_proc render_proc);
void _rasterizer_widget_begin(
	short type,
	word flags);
boolean _rasterizer_widget_set_texture(
	short stage_index,
	int32_t bitmap_group_index,
	short sequence_index);
void _rasterizer_widget_set_tint_factor(
	real tint_factor);
void _rasterizer_widget_set_zbuffer_enable(
	boolean zbuffer_enable);
void _rasterizer_widget_draw_sprite2d(
	real_point2d const *point,
	real radius,
	real_vector2d const *scale,
	real_vector2d const *texture_scale,
	real rotation,
	uint32_t color);
void _rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real_vector2d const *scale,
	real rotation,
	uint32_t color);
int32_t _rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	int32_t index);
int32_t _rasterizer_widget_get_occlusion_test_result(
	int32_t index);
#ifndef HALO_CONSOLE_WAITED_VISIBILITY_TESTS
/* port: a slot's latest count, never waited for, and in test the number of
the test it is of (d3d8_visibility_test_number's; 0: none yet). The count is
of that test or a later one of the slot (rasterizer_xbox_widgets.c) */
int32_t rasterizer_widget_port_occlusion_test_count(
	int32_t index,
	uint32_t *test);
#endif
void _rasterizer_widget_end(
	void);

/* ---------- globals */

/* ---------- public code */

#endif // __RASTERIZER_WIDGETS_H
