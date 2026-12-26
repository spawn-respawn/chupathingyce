#ifndef __ACTOR_PLACEMENT_H
#define __ACTOR_PLACEMENT_H
#pragma once

#include "../cseries/cseries.h"

struct actor_starting_location;

int32_t actor_place(
	int32_t actor_variant_definition_index,
	int32_t encounter_index,
	int32_t squad_index,
	struct actor_starting_location *starting_location,
	boolean upgrade_major,
	short initial_variant);

#endif // __ACTOR_PLACEMENT_H
