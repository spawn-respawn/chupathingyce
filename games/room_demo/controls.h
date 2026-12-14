#ifndef ROOM_CONTROLS_H
#define ROOM_CONTROLS_H
#include "platform/sdl_host.h"
#include <SDL3/SDL.h>

#include "../../port/linux/src/halo_controls.h"
#define ACTION_COUNT NUMBER_OF_HALO_KEYBOARD_ACTIONS
struct preferences {
    int bind[ACTION_COUNT][2];
    float sensitivity, vertical, volume, music, effects;
    bool invert;
};
const char *action_label(int i);
extern struct preferences prefs;
SDL_Window *chupa_host_window(struct chupa_host *host);
void controls_load(void);
bool controls_save(void);
const char *binding_name(int code);
int binding_code(const SDL_Event *event);
struct chupa_host_input controls_poll(double *yaw, double *pitch, bool *closed);
#endif
