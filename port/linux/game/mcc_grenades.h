#ifndef MCC_GRENADES_H
#define MCC_GRENADES_H
#include <stdint.h>

boolean mcc_grenades_active(void);
short mcc_grenades_type_count(void);
short mcc_grenades_get(int32_t unit,short type);
void mcc_grenades_set(int32_t unit,short type,short count);
short mcc_grenades_total(int32_t unit);
short mcc_grenades_next(int32_t unit,short current,short delta);
short mcc_grenades_add(int32_t unit,short type,short count);
/* Clear/reset affect only the independently owned extra-slot state. */
void mcc_grenades_clear(int32_t unit);
void mcc_grenades_reset(void);
void mcc_grenades_initialize_unit(int32_t unit);
boolean mcc_grenades_pickup(int32_t unit,int32_t equipment);
void mcc_grenades_move_to_hand(int32_t unit);
void mcc_grenades_drop_extra(int32_t unit,void (*drop_item)(int32_t,int32_t));
void mcc_grenades_hud(short local_player,int32_t unit);

/* Stable little-endian snapshot: GMC4, version u16=1, record count u16;
 * records are full salted handle u32, slot2 u8, slot3 u8, zero u16.
 * Selection already belongs to the native unit game-state image. */
uint32_t mcc_grenades_snapshot(void *out,uint32_t capacity);
int mcc_grenades_snapshot_validate(void const *in,uint32_t bytes);
int mcc_grenades_restore(void const *in,uint32_t bytes);
#if defined(HALO_MCC) && !HALO_MCC
/* no MCC maps in this build (HALO_MCC, halo_port_features.h): the hooks
the shared code calls do nothing, their arguments unevaluated */
#define mcc_grenades_active() ((boolean)0)
#define mcc_grenades_add(a0, a1, a2) ((void)sizeof(a0), (void)sizeof(a1), (void)sizeof(a2), (short)0)
#define mcc_grenades_clear(a0) ((void)sizeof(a0), (void)0)
#define mcc_grenades_drop_extra(a0, a1) ((void)sizeof(a0), (void)sizeof(a1), (void)0)
#define mcc_grenades_get(a0, a1) ((void)sizeof(a0), (void)sizeof(a1), (short)0)
#define mcc_grenades_hud(a0, a1) ((void)sizeof(a0), (void)sizeof(a1), (void)0)
#define mcc_grenades_initialize_unit(a0) ((void)sizeof(a0), (void)0)
#define mcc_grenades_move_to_hand(a0) ((void)sizeof(a0), (void)0)
#define mcc_grenades_next(a0, a1, a2) ((void)sizeof(a0), (void)sizeof(a1), (void)sizeof(a2), (short)NONE)
#define mcc_grenades_pickup(a0, a1) ((void)sizeof(a0), (void)sizeof(a1), (boolean)0)
#define mcc_grenades_reset() ((void)0)
#define mcc_grenades_set(a0, a1, a2) ((void)sizeof(a0), (void)sizeof(a1), (void)sizeof(a2), (void)0)
#define mcc_grenades_total(a0) ((void)sizeof(a0), (short)0)
#define mcc_grenades_type_count() ((short)0)
#endif

#endif
