#ifndef CHUPA_APP_CONNECTOR_H
#define CHUPA_APP_CONNECTOR_H

#include <stdint.h>

/* C ABI connector implemented by a C game module linked into a Blood-first
 * chupa app. The Blood application entry point owns the engine, host window
 * and main loop; it calls create -> tick* -> shutdown on this module.
 * host is an opaque chupa AppHost handle. tick returns 0 to continue, 1 to
 * request a clean quit, and negative values to fail the run. */
uint64_t chupa_game_create(uint64_t host);
int32_t chupa_game_tick(uint64_t instance, double seconds);
void chupa_game_shutdown(uint64_t instance);

#endif
