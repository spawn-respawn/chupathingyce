/*
HS_LIBRARY_EXTERNAL.H

header included in hcex build.
*/

#ifndef __HS_LIBRARY_EXTERNAL_H
#define __HS_LIBRARY_EXTERNAL_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/EXAMPLE.C */

boolean hs_not(
	boolean value);
void hs_print(
	char const *message);
int32_t hs_players(
	void);
boolean hs_objects_can_see_object(
	int32_t object_list_index,
	int32_t object_index,
	real degrees);
boolean hs_objects_can_see_flag(
	int32_t object_list_index,
	short cutscene_flag_index,
	real degrees);
void hs_object_create(
	short object_name_index);
void hs_object_destroy(
	int32_t object_index);
void hs_object_destroy_all(
	void);
void hs_object_create_containing(
	char const *object_name);
void hs_object_destroy_containing(
	char const *object_name);
int32_t hs_object_list_get_element(
	int32_t object_list_index,
	short element_index);
void hs_object_set_shield(
	int32_t object_index,
	real shield_vitality);
void hs_object_set_permutation(
	int32_t object_index,
	char const *region_name,
	char const *permutation_name);
void hs_objects_predict(
	int32_t object_list_index);
void hs_objects_delete_by_definition(
	int32_t definition_index);
void hs_effect_new(
	int32_t effect_definition_index,
	short cutscene_flag_index);
void hs_effect_new_from_object_marker(
	int32_t effect_definition_index,
	int32_t object_index,
	char const *marker_name);
void hs_damage_new(
	int32_t damage_definition_index,
	short cutscene_flag_index);
void hs_damage_object(
	int32_t damage_definition_index,
	int32_t object_index);
real hs_sound_get_gain(
	char const *tag_name);
void hs_sound_set_gain(
	char const *tag_name,
	real gain);
boolean hs_trigger_volume_test_objects_all(
	short trigger_volume_index,
	int32_t object_list_index);
boolean hs_trigger_volume_test_objects_any(
	short trigger_volume_index,
	int32_t object_list_index);
void hs_object_create_anew(
	short object_name_index);
void hs_object_create_anew_containing(
	char const *object_name);
void hs_object_teleport(
	int32_t object_index,
	short cutscene_flag_index);
void hs_object_set_facing(
	int32_t object_index,
	short cutscene_flag_index);
void hs_teleport_players_not_in_trigger_volume(
	short trigger_volume_index,
	short cutscene_flag_index);

/* ---------- globals */

/* ---------- public code */

#endif // __HS_LIBRARY_EXTERNAL_H
