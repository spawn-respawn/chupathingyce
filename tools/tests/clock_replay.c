/* Only the replay test redirects game_time.c's end-of-tick call here.
 * Use the actual macOS game's public ABI, file I/O and image validation. */
#include "../../games/halo_chupa/simulation_clock.h"
#include "../../games/halo/gameplay/devices/device_group_store.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

extern void determinism_check_tick_end(void);
extern unsigned char determinism_check_replaying(void);
extern int game_time_get(void);
extern void game_state_save(void);
extern unsigned char game_state_port_saved_game_valid(void);
extern unsigned char game_state_read_from_file(void);

void clock_replay_tick(void)
{
    static int tested;
    if (!tested && determinism_check_replaying() && game_time_get() == 120) {
        unsigned char expected[CHUPA_CLOCK_BYTES];
        struct device_group_store *groups = chupa_device_groups();
        unsigned char expected_groups[DEVICE_GROUP_IMAGE] = {0};
        unsigned char restored_groups[DEVICE_GROUP_IMAGE] = {0};
        tested = 1;
        if (!device_group_capture(groups, expected_groups, sizeof(expected_groups))) exit(95);
        game_state_save();
        if (!game_state_port_saved_game_valid()) exit(91);
        memcpy(expected,chupa_clock_slot(),sizeof(expected));
        chupa_clock_commit(&(struct chupa_sim_clock){.initialized=1,.local_time=17,.server_time=18});
        if (game_time_get() != 17 || !chupa_clock_capture()) exit(92);
        /* Even a map without placed groups must recover its allocator. */
        chupa_datum_reset(&groups->pool, 7);
        if (chupa_datum_new(&groups->pool) == UINT32_MAX) exit(96);
        groups->rows[0].actual_value = 0.375f;
        if (!game_state_read_from_file()) exit(93);
        if (!device_group_capture(groups, restored_groups, sizeof(restored_groups)) ||
            memcmp(expected_groups, restored_groups, sizeof(expected_groups))) exit(97);
        if (game_time_get() != 120 || !chupa_clock_capture() ||
            memcmp(expected,chupa_clock_slot(),sizeof(expected))) exit(94);
        fprintf(stderr,"Chupa clock: checkpoint restored at tick 120\n");
    }
    determinism_check_tick_end();
}
