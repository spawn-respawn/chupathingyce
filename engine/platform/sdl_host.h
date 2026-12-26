#ifndef CHUPA_PLATFORM_SDL_HOST_H
#define CHUPA_PLATFORM_SDL_HOST_H

#include <stdbool.h>
#include <stdint.h>

#include "../world/room.h"

struct chupa_host;
struct chupa_host_input { int x, y; bool quit; int turn, tilt, rise; bool jump, interact, fire, guide, walk; };

struct chupa_host *chupa_host_open(const char *title, int width, int height, bool hidden);
struct chupa_host *chupa_host_open_3d(const char *title, int width, int height);
struct chupa_host *chupa_host_open_3d_ex(const char *title, int width, int height, bool hidden);
bool chupa_host_relative_mouse(struct chupa_host *host, bool enabled);
bool chupa_host_title(struct chupa_host *host, const char *title);
void chupa_host_close(struct chupa_host *host);
const char *chupa_host_error(void);
struct chupa_host_input chupa_host_poll(void);
uint64_t chupa_host_now_ns(void);
void chupa_host_yield(void);
bool chupa_host_clear(struct chupa_host *host, uint32_t rgb);
bool chupa_host_box(struct chupa_host *host, struct chupa_box2 box, uint32_t rgb);
bool chupa_host_present(struct chupa_host *host);

#endif
