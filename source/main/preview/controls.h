#ifndef CHUPA_HALO_CONTROLS_H
#define CHUPA_HALO_CONTROLS_H
#include "../../platform/sdl_host.h"
#include "../../../port/linux/include/halo_keyboard.h"

typedef struct SDL_Window SDL_Window;
typedef union SDL_Event SDL_Event;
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
void controls_restore(void);
bool controls_save(void);
const char *binding_name(int code);
int binding_code(const SDL_Event *event);
struct chupa_host_input controls_poll(double *yaw, double *pitch, bool *closed);
#endif
