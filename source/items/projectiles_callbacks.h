/*
PROJECTILES_CALLBACKS.H

Projectile object-type callback declarations.
*/

#ifndef __PROJECTILES_CALLBACKS_H
#define __PROJECTILES_CALLBACKS_H
#pragma once

#include "../cseries/cseries.h"

/* ---------- prototypes/PROJECTILES.C */

boolean projectile_new(
	int32_t projectile_index);
boolean projectile_update(
	int32_t projectile_index);
void projectile_export_function_values(
	int32_t projectile_index);
void projectile_handle_deleted_object(
	int32_t projectile_index,
	int32_t deleted_object_index);
boolean projectile_handle_parent_destroyed(
	int32_t projectile_index);

#endif // __PROJECTILES_CALLBACKS_H
