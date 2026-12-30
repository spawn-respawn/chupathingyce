#include "simulation_clock.h"
#include "../../../engine/assets/content_bytes.h"
#include "../../../engine/memory/arena.h"
#include "../../../engine/serialization/crc32.h"
#include <math.h>
#include <stdalign.h>
#include <string.h>

/* One simulation per shell. The arena and the checkpoint slot have separate
 * lifetimes; only the latter is in the legacy game-state image. */
static struct chupa_sim_clock *clock_state;
static unsigned char *slot;

struct chupa_sim_clock *chupa_clock_open(struct chupa_arena *arena, void *checkpoint_slot)
{
    if (clock_state || !arena || !checkpoint_slot) return NULL;
    clock_state = chupa_arena_allocate(arena,sizeof(*clock_state),__alignof__(struct chupa_sim_clock));
    if (!clock_state) return NULL;
    *clock_state = (struct chupa_sim_clock){0};
    slot = checkpoint_slot;
    memset(slot,0,CHUPA_CLOCK_BYTES);
    return clock_state;
}

void chupa_clock_close(void)
{
    clock_state = NULL;
    slot = NULL;
}

const void *chupa_clock_slot(void) { return slot; }

static int valid(const struct chupa_sim_clock *clock)
{
    return clock->initialized <= 1 && clock->active <= 1 && clock->paused <= 1 &&
           (!clock->active || clock->initialized) && isfinite(clock->speed) &&
           clock->speed >= 0 && clock->speed <= 100 && isfinite(clock->leftover_dt) &&
           clock->leftover_dt >= 0 && clock->leftover_dt < 100;
}

static void put32(unsigned char *p, uint32_t value)
{
    for (unsigned i=0; i<4; i++) p[i] = (unsigned char)(value >> (8*i));
}

static uint32_t checksum(const unsigned char *p)
{
    uint32_t crc = chupa_crc32_update(chupa_crc32_begin(),p,8);
    return chupa_crc32_update(crc,p+12,CHUPA_CLOCK_BYTES-12) ^ UINT32_MAX;
}

int chupa_clock_encode(unsigned char *wire)
{
    const struct chupa_sim_clock *c = clock_state;
    if (!wire || !c || !valid(c)) return 0;
    /* Preserve the historical field offsets. Version and CRC occupy the old
     * unused monitor bytes; no runtime address or native padding is saved. */
    wire[0] = c->initialized;
    wire[1] = c->active;
    wire[2] = c->paused;
    wire[3] = 0;
    memcpy(wire+4,"CLK1",4);
    put32(wire+12,(uint32_t)c->local_time);
    put32(wire+16,(uint16_t)c->last_local_time_elapsed);
    put32(wire+20,(uint32_t)c->server_time);
    uint32_t bits;
    memcpy(&bits,&c->speed,4);
    put32(wire+24,bits);
    memcpy(&bits,&c->leftover_dt,4);
    put32(wire+28,bits);
    put32(wire+8,checksum(wire));
    return 1;
}

int chupa_clock_capture(void)
{
    return chupa_clock_encode(slot);
}

int chupa_clock_decode(const unsigned char *wire, struct chupa_sim_clock *out)
{
    if (!wire || !out) return 0;
    /* The original game zero-initialized the entire block on map start. */
    if (content_u32le(wire+4) || content_u32le(wire+8)) {
        if (memcmp(wire+4,"CLK1",4) || content_u32le(wire+8) != checksum(wire)) return 0;
    }
    struct chupa_sim_clock staged = {
        .initialized = wire[0], .active = wire[1], .paused = wire[2],
        .local_time = (int32_t)content_u32le(wire+12),
        .last_local_time_elapsed = (int16_t)content_u16le(wire+16),
        .server_time = (int32_t)content_u32le(wire+20),
    };
    uint32_t speed = content_u32le(wire+24), dt = content_u32le(wire+28);
    memcpy(&staged.speed,&speed,4);
    memcpy(&staged.leftover_dt,&dt,4);
    if (!valid(&staged)) return 0;
    *out = staged;
    return 1;
}

void chupa_clock_commit(const struct chupa_sim_clock *staged)
{
    *clock_state = *staged;
}
