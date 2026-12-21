/*
GLOW.H

header included in hcex build.
*/

#ifndef __GLOW_H
#define __GLOW_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "objects/widgets/widget_types.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/EXAMPLE.C */

void glow_initialize(
	void);
void glow_initialize_for_new_map(
	void);
void glow_dispose_from_old_map(
	void);
void glow_dispose(
	void);
int32_t glow_new(
	int32_t definition_index);
void glow_delete(
	int32_t glow_index);
void glow_submit(
	int32_t object_index,
	int32_t glow_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation);

/* ---------- globals */

/* ---------- public code */

#endif // __GLOW_H
