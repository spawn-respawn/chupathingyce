/*
SOUND_DSOUND.H

file has inline function assertions.
*/

#ifndef __SOUND_DSOUND_H
#define __SOUND_DSOUND_H
#pragma once

/* ---------- headers */

#include "../cseries/cseries.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct IDirectSound;
struct platform_sound_channel_properties;
struct platform_sound_listener_properties;
struct sound_location;
struct sound_permutation;
struct sound_platform_definition;
struct sound_preferences;

/* ---------- prototypes/SOUND_DSOUND_XBOX.C */

uint32_t sound_samples_per_second(
	short sample_rate);
int32_t dsound_frequency_from_pitch(
	int32_t samples_per_second,
	real pitch);
int32_t dsound_angle_from_angle(
	real angle);
int32_t dsound_occlusion_from_occlusion(
	real occlusion);
int32_t dsound_obstruction_from_obstruction(
	real obstruction);
struct IDirectSound *dsound_get(
	void);

/* ---------- globals */

extern struct sound_platform_definition platform_sound_dsound;

/* ---------- public code */

#endif // __SOUND_DSOUND_H
