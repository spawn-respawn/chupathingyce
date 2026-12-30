/*
MENU_FILES.H

The menus' files (port/assets/menus: their XML, and the PNGs of their
bitmaps), embedded by tools/embed_assets.py; menu_files.c reads them, and
those in a menus folder beside config.toml, for the game (halo_menus.h).
*/

#ifndef MENU_FILES_H
#define MENU_FILES_H
#include <stdint.h>

/* an embedded file, by its path in port/assets/menus */
struct menu_file_embedded
{
	const char *path;
	const unsigned int *data;
	unsigned int size;
};

extern const struct menu_file_embedded menu_files_embedded[];
extern const unsigned int menu_files_embedded_count;

/* the GL texture standing for a menu bitmap's D3D texture (data: its Data),
decoded from its PNG on first use, and its mip levels; 0 if it is none */
unsigned int menu_art_texture(uint32_t data, uint32_t *levels);

/* for the overlay's art (port/common/ui/game/menu_pictures.c): the pixels of
the menu art registered for the bitmap whose pixels are at data (RGBA,
malloc'd; display.title_font's set), NULL if none or it can't be read; and
whether there is art for it */
unsigned char *menu_art_pixels(uint32_t data, uint32_t *width, uint32_t *height);
int menu_art_registered(uint32_t data);

#ifdef HALO_CONSOLE_HOST_ART
/* for a console's own renderer (the Switch's deko3d renderer): the file of
the art registered for the bitmap whose pixels are at data (NULL if none),
and that file's contents (NULL if it cannot be read) */
const char *menu_art_name(uint32_t data);
/* a number that changes whenever the art registered does, so an answer of
menu_art_name's can be kept until it changes */
uint32_t menu_art_serial(void);
const unsigned char *menu_art_png(const char *name, uint32_t *size);
#endif

#endif
