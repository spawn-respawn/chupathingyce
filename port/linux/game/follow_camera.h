/*
FOLLOW_CAMERA.H

The multiplayer follow camera: a player with a long wait to respawn watches
a living player from behind instead of their own body (follow_camera.c).
*/

#ifndef __FOLLOW_CAMERA_H
#define __FOLLOW_CAMERA_H
#include <stdint.h>

/* the unit a dead local player follows (LB/RB, or Q and E on the keyboard,
switch who), or NONE for the death camera: alive, a short wait to respawn,
the setting off, or nobody to follow */
int32_t follow_camera_unit(
	short local_player_index);

/* game_engine_player_killed: who killed whom, for following the killer in
a game without teams */
void follow_camera_player_killed(
	int32_t killing_player_index,
	int32_t dead_player_index);

/* the HUD line saying who a dead local player is following */
void follow_camera_draw(
	short local_player_index);

#endif
