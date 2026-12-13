#ifndef ROOM_DEMO_VIEWER_H
#define ROOM_DEMO_VIEWER_H

#include "platform/sdl_host.h"
#include "render/renderer3.h"

typedef bool (*room3_frame)(void *context, struct chupa_renderer3 *, struct chupa_camera3, float seconds, uint8_t *probe);

bool room3_play(struct chupa_host *host, struct chupa_renderer3 *renderer, const struct chupa_room *room,
	float radius, struct chupa_camera3 camera, room3_frame animate, void *context);

#endif
