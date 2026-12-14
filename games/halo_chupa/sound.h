#ifndef ROOM_SOUND_H
#define ROOM_SOUND_H
#include <stdbool.h>

enum cue { MENU_CURSOR, MENU_ACCEPT, MENU_BACK, MENU_ERROR, TITLE_INTRO, TITLE_MUSIC,
           GAME_PICKUP, GAME_SHOT, GAME_HIT, GAME_EMPTY, CUE_COUNT };
bool sound_open(const char *directory, bool menu);
void sound_close(void);
void sound_play(enum cue cue);
void sound_update(void);
bool sound_check_music(void);
#endif
