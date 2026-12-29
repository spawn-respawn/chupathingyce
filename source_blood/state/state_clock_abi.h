#ifndef CHUPA_HALO_STATE_CLOCK_ABI_H
#define CHUPA_HALO_STATE_CLOCK_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C view of the runtime clock struct, matching `SimClock` in
 * state_clock.blood and `struct chupa_sim_clock` in
 * source/game/state/simulation_clock.h. */
struct chupa_halo_state_clock {
    int32_t local_time;
    int32_t server_time;
    float speed;
    float leftover_dt;
    int16_t last_local_time_elapsed;
    uint8_t initialized;
    uint8_t active;
    uint8_t paused;
};

enum { CHUPA_HALO_STATE_CLOCK_BYTES = 32 };

bool chupa_blood_halo_state_clock_valid(int32_t local_time, int32_t server_time, float speed,
                                        float leftover_dt, int16_t last_local_time_elapsed,
                                        uint8_t initialized, uint8_t active, uint8_t paused);
bool chupa_blood_halo_state_clock_encode(int32_t local_time, int32_t server_time, float speed,
                                         float leftover_dt, int16_t last_local_time_elapsed,
                                         uint8_t initialized, uint8_t active, uint8_t paused,
                                         unsigned char *wire, size_t wire_len);
bool chupa_blood_halo_state_clock_decode(const unsigned char *wire, size_t wire_len,
                                         struct chupa_halo_state_clock *out, size_t out_len);
bool chupa_blood_halo_state_clock_commit(struct chupa_halo_state_clock *state, size_t state_len,
                                         int32_t local_time, int32_t server_time, float speed,
                                         float leftover_dt, int16_t last_local_time_elapsed,
                                         uint8_t initialized, uint8_t active, uint8_t paused);

#endif
