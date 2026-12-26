/*
WIDGETS.H

header included in hcex build.
*/

#ifndef __WIDGETS_H
#define __WIDGETS_H
#pragma once

/* ---------- headers */

#include "../../cseries/cseries.h"
#include "../../math/real_math.h"
#include "../../memory/data.h"

/* ---------- constants */

/* ---------- structures */

struct render_animation;
struct render_lighting;

struct widget_datum
{
	struct datum_header header;
	short type;
	int32_t type_datum_index;
	int32_t next_widget_index;
};

typedef char widget_datum_size_assert[
	sizeof(struct widget_datum) == 0xC ? 1 : -1];

/* ---------- macros */

#ifndef CHUPA_SHELL
#define widget_get(widget_index) \
	((struct widget_datum *)datum_get(widget_data, (widget_index)))
#endif

/* ---------- prototypes/WIDGETS.C */

void widgets_initialize(
	void);
void widgets_initialize_for_new_map(
	void);
void widgets_dispose_from_old_map(
	void);
void widgets_dispose(
	void);
short tag_group_to_widget_type(
	uint32_t group_tag);
void widgets_new(
	int32_t object_index);
void widgets_delete(
	int32_t object_index);
boolean widgets_need_lighting(
	int32_t widget_index);
void widgets_render(
	int32_t object_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation);
void widgets_update(
	real delta);

/* ---------- globals */

extern struct data_array *widget_data;

/* ---------- public code */

#endif // __WIDGETS_H
