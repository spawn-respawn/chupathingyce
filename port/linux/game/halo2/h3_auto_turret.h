/*
H3_AUTO_TURRET.H

port: the turrets a Halo 3 multiplayer level's script arms (h3_auto_turret.c).
*/

#ifndef __H3_AUTO_TURRET_H
#define __H3_AUTO_TURRET_H

struct h3_cache;

/* (the level's make, h3_campaign.c) no turrets; the level's script's read */
void h3_auto_turrets_clear(void);
void h3_auto_turrets_gather(struct h3_cache *cache, uint32_t scenario);
/* (the level's make: h3_effects.inc) the Halo 3 effects this file plays,
made named: the cache's tag of the k-th, NONE past the last */
int32_t h3_auto_turrets_effect(int32_t k);
/* each tick, on every machine (halo2_mode.c) */
void h3_auto_turrets_update(void);

#endif
