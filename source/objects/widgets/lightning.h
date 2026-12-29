/*
LIGHTNING.H

header included in hcex build.
*/

#ifndef __LIGHTNING_H
#define __LIGHTNING_H
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include "objects/widgets/widget_types.h"

/* ---------- constants */

enum { MAXIMUM_LIGHTNINGS = 256 };

/* ---------- structures */

struct lightning_globals
{
	struct data_array *lightning_data;
};

struct lightning_datum
{
	struct datum_header header;
	short __unknown2;
	int32_t definition_index;
};

#ifndef HALO_64BIT
typedef char lightning_globals_size_assert[
	sizeof(struct lightning_globals) == 0x4 ? 1 : -1];
#endif
typedef char lightning_datum_size_assert[
	sizeof(struct lightning_datum) == 0x8 ? 1 : -1];

/* ---------- prototypes/LIGHTNING.C */

void lightnings_initialize(
	void);

void lightnings_dispose(
	void);
void lightnings_initialize_for_new_map(
	void);
void lightnings_dispose_from_old_map(
	void);

int32_t lightning_new(
	int32_t definition_index);

void lightning_delete(
	int32_t lightning_index);

void lightning_submit(
	int32_t object_index,
	int32_t widget_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation);

void lightning_render(
	void);

/* ---------- public code */

#endif // __LIGHTNING_H
