#ifndef CHUPA_SIMULATION_CLOCK_H
#define CHUPA_SIMULATION_CLOCK_H

#include <stdint.h>

/* Runtime state, not the checkpoint layout. The monitor fields were unused. */
struct chupa_sim_clock {
    int32_t local_time, server_time;
    float speed, leftover_dt;
    int16_t last_local_time_elapsed;
    uint8_t initialized, active, paused;
};

enum { CHUPA_CLOCK_BYTES = 32 };
struct chupa_arena;
extern struct chupa_arena chupa_simulation;
struct chupa_sim_clock *chupa_clock_open(struct chupa_arena *arena, void *checkpoint_slot);
void chupa_clock_close(void);
const void *chupa_clock_slot(void);
int chupa_clock_capture(void);
int chupa_clock_encode(unsigned char *wire);
int chupa_clock_decode(const unsigned char *wire, struct chupa_sim_clock *out);
void chupa_clock_commit(const struct chupa_sim_clock *staged);

#endif
