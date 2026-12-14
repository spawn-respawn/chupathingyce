#ifndef ROOM_CONTROLS_H
#define ROOM_CONTROLS_H
#include "platform/sdl_host.h"
#include <SDL3/SDL.h>

enum action { FORWARD, BACKWARD, LEFT, RIGHT, JUMP, ACTION, FIRE, PAUSE, GUIDE, ACTION_COUNT };
enum { BIND_MOUSE = SDL_SCANCODE_COUNT, WHEEL_UP = BIND_MOUSE+10, WHEEL_DOWN, WHEEL };
struct preferences {
    int bind[ACTION_COUNT][2];
    float sensitivity, vertical, volume, music, effects;
    bool invert;
};
extern const char *const action_names[ACTION_COUNT];
extern struct preferences prefs;
SDL_Window *chupa_host_window(struct chupa_host *host);
void controls_load(void);
bool controls_save(void);
const char *binding_name(int code);
int binding_code(const SDL_Event *event);
struct chupa_host_input controls_poll(double *yaw, double *pitch, bool *closed);
#endif
