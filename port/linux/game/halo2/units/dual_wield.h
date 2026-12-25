/*
DUAL_WIELD.H

port: Halo 2's dual wielding on a Halo 2 level - what h2_dual_wield.c
provides (written clean-room from observed behaviour). The
HUDs ask dual_wield_left_weapon; h2_ai.c places the AI's pairs.
*/

#ifndef __DUAL_WIELD_H
#define __DUAL_WIELD_H

/* nonzero once any unit has held a left weapon since the last map load */
extern int dual_wield_units_ever;

/* every left weapon forgotten (a map load) */
void dual_wield_reset(void);

/* the weapon in the unit's left hand on a Halo 2 level (NONE: none) */
int32_t dual_wield_left_weapon(int32_t unit_index);

/* whether the weapon is one of the dual-wieldable ones */
boolean dual_wield_weapon_pairs(int32_t weapon_index);

/* a weapon the caller made put in the unit's left hand: TRUE if it was */
boolean dual_wield_give_left(int32_t unit_index, int32_t weapon_index);

#endif
