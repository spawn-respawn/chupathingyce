/*
PLACEHOLDER_DEFINITIONS.H

header included in hcex build.
*/

#ifndef __PLACEHOLDER_DEFINITIONS_H
#define __PLACEHOLDER_DEFINITIONS_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/PLACEHOLDER_DEFINITIONS.C */

void placeholder_initialize(void);
void placeholder_initialize_for_new_map(void);
void placeholder_dispose_from_old_map(void);
void placeholder_dispose(void);
void placeholder_place(int32_t placeholder_index, struct scenario_placeholder_datum *scenario_placeholder);
boolean placeholder_new(int32_t object_index);
void placeholder_delete(int32_t placeholder_index);

/* ---------- globals */

/* ---------- public code */

#endif // __PLACEHOLDER_DEFINITIONS_H
