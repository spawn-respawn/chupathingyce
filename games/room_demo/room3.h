#ifndef ROOM_DEMO_ROOM3_H
#define ROOM_DEMO_ROOM3_H

#include "world/room.h"
#include <stdbool.h>

bool room3_animation(bool smoke);
bool room3_glb(const char *path, bool smoke, unsigned clip);
bool room3_run(const struct chupa_room *room, float radius, bool smoke);

#endif
