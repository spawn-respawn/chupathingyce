/* Only the replay test redirects game_time.c's end-of-tick call here.
 * Use the actual macOS game's public ABI, file I/O and image validation. */
#include "../../games/halo_chupa/simulation_clock.h"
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
        tested = 1;
        game_state_save();
        if (!game_state_port_saved_game_valid()) exit(91);
        memcpy(expected,chupa_clock_slot(),sizeof(expected));
        chupa_clock_commit(&(struct chupa_sim_clock){.initialized=1,.local_time=17,.server_time=18});
        if (game_time_get() != 17 || !chupa_clock_capture()) exit(92);
        if (!game_state_read_from_file()) exit(93);
        if (game_time_get() != 120 || !chupa_clock_capture() ||
            memcmp(expected,chupa_clock_slot(),sizeof(expected))) exit(94);
        fprintf(stderr,"Chupa clock: checkpoint restored at tick 120\n");
    }
    determinism_check_tick_end();
}
