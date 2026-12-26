/* Test-only tick observer, built against the same converted declarations
 * for both executables. Never compare padding, pointers or render state. */
#ifdef CAMPAIGN_TEST
#include "cseries.h"
#include "ai/actors.h"
#include "game/game.h"
#include "objects/objects.h"
#include "interface/ui_widget.h"
#include <stdio.h>
#include <stdlib.h>
#include "../../source/serialization/crc32.h"
#ifdef CHUPA_SHELL
#include "../../source/game/state/live_objects.h"
extern void campaign_checkpoint(int tick);
#endif

extern void determinism_check_tick_end(void);
extern int determinism_check_ticks_done(void);
extern void campaign_time_update(real delta);
extern struct data_array *effect_data, *effect_location_data;
extern struct data_array *particle_data, *contrail_data, *contrail_point_data;
extern struct data_array *particle_systems, *system_particles, *global_decal_data, *flag_data, *antenna_data;
extern struct { struct data_array *glow_data, *glow_particle_data; } glow_globals;

/* Seed cosmetic effects before the map builds looping attachments. The
 * input recording seeds gameplay only; never reseed during restoration. */
extern void campaign_start_clock(void);
void game_time_initialize_for_new_map(void)
{
    *get_global_local_random_seed_address() = 17;
    campaign_start_clock();
}

/* Once the campaign starts, run the simulation window without interleaving
 * host frames. Even stock vs stock diverges with wall-clock frame updates. */
void game_time_update(real delta)
{
    if (delta <= 0 || main_menu_is_active()) {
        campaign_time_update(delta);
        return;
    }
    campaign_time_update(1.0f/30.0f);
    for (int i = 1; i < 2400 && !main_menu_is_active(); ++i) {
        int before = determinism_check_ticks_done();
        if (before < 0) break;
        campaign_time_update(1.0f/30.0f);
        if (determinism_check_ticks_done() == before) {
            fprintf(stderr, "campaign stalled at tick %d\n", before);
            exit(185);
        }
    }
}

#define HASH(value) crc = chupa_crc32_update(crc, &(value), sizeof(value))

static uint32_t counters(uint32_t crc, const struct data_array *array)
{
    HASH(array->first_free_absolute_index);
    HASH(array->count);
    HASH(array->actual_count);
    HASH(array->next_identifier);
    return crc;
}

void campaign_tick(void)
{
    int tick = determinism_check_ticks_done();
    if (tick >= 0 && !main_menu_is_active()) {
        int human = 0, covenant = 0, firing = 0, damaged = 0, dead = 0;
        uint32_t crc = chupa_crc32_begin();
        struct data_iterator it;
        struct actor_datum *a;
        data_iterator_new(&it, actor_data);
        while ((a = data_iterator_next(&it))) {
            HASH(it.datum_index);
            HASH(a->meta.unit_index);
            HASH(a->meta.team_index);
            HASH(a->meta.active);
            HASH(a->state.action);
            HASH(a->state.combat_status);
            HASH(a->target.target_prop_index);
            HASH(a->control.current_fire_target_type);
            HASH(a->control.fire_state);
            HASH(a->output.throttle);
            HASH(a->output.aiming_vector);
            HASH(a->output.control_flags);
            HASH(a->output.analog_primary_trigger);
            HASH(a->input.recent_body_damage);
            HASH(a->input.recent_shield_damage);
            if (!a->meta.active) continue;
            human += a->meta.team_index == _game_team_human;
            covenant += a->meta.team_index == _game_team_covenant;
            firing += a->output.analog_primary_trigger > 0;
            damaged += a->input.recent_body_damage > 0 || a->input.recent_shield_damage > 0;
        }
        uint32_t ai = crc;
        crc = chupa_crc32_begin();
        struct object_iterator units;
        object_iterator_new(&units, _object_mask_unit, 0);
        while (object_iterator_next(&units)) {
            struct object_datum *unit = object_get(units.index);
            HASH(units.index);
            HASH(unit->object.damage_flags);
            dead += TEST_FLAG(unit->object.damage_flags, _object_dead_bit) != 0;
        }
        uint32_t damage = crc;
        crc = counters(chupa_crc32_begin(), actor_data);
        crc = counters(crc, swarm_data);
        crc = counters(crc, swarm_component_data);
        crc = counters(crc, effect_data);
        crc = counters(crc, effect_location_data);
        crc = counters(crc, particle_data);
        crc = counters(crc, contrail_data);
        crc = counters(crc, contrail_point_data);
        crc = counters(crc, particle_systems);
        crc = counters(crc, system_particles);
        crc = counters(crc, global_decal_data);
        crc = counters(crc, flag_data);
        crc = counters(crc, antenna_data);
        crc = counters(crc, glow_globals.glow_data);
        crc = counters(crc, glow_globals.glow_particle_data);
#ifdef CHUPA_SHELL
        const struct chupa_datum_pool *headers = &chupa_objects.store.headers;
        HASH(headers->cursor);
        HASH(headers->end);
        HASH(headers->live);
        HASH(headers->next);
#else
        crc = counters(crc, object_header_data);
#endif
        fprintf(stderr, "combat %d %08x %08x %08x %d %d %d %d %d\n",
                tick, ai, damage, crc, human, covenant, firing, damaged, dead);
#ifdef CHUPA_SHELL
        static int restored;
        if (!restored && human && covenant &&
            (getenv("CHUPA_NIGHT_APPROACH") ? tick == 1500 : firing && damaged)) {
            campaign_checkpoint(tick);
            restored = 1;
        }
#endif
    }
    determinism_check_tick_end();
}
#endif
