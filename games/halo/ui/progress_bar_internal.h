/*
PROGRESS_BAR_INTERNAL.H

Xbox render-state helpers owned by PROGRESS_BAR.C.
*/

#ifndef __PROGRESS_BAR_INTERNAL_H
#define __PROGRESS_BAR_INTERNAL_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include <xtl.h>

/* ---------- prototypes/PROGRESS_BAR.C */

void SetTextureStageStateSmart(
	uint32_t stage,
	D3DTEXTURESTAGESTATETYPE type,
	uint32_t value);

#endif /* __PROGRESS_BAR_INTERNAL_H */
