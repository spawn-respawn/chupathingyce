/*
METAL_UPSTREAM_COMPAT.C

Compatibility definitions for upstream 0.9.3 interfaces the native Metal
front end has not ported yet. Keeping these symbols here lets the Metal build
link cleanly; the non-Metal macOS build carries the full implementations.
*/

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <objc/objc.h>

#include "port_config.h"

#ifndef FALSE
#define FALSE 0
#endif
#ifndef DWORD
typedef uint32_t DWORD;
#endif
#ifndef D3DCOLOR
typedef uint32_t D3DCOLOR;
#endif

struct program_entry;
struct vertex_shader_object;
struct halo_ml_targets;
struct opensauce_model_draw;

/* ---------- port_config.c ---------- */

void (*config_renderer_written)(void) = NULL;

int network_online_allowed(void)
{
	return config_boolean("network.online");
}

void config_read_only(void)
{
}

const char *config_game_binding(int game, const char *setting)
{
	(void)game;
	return setting;
}

int config_override(const char *name, const char *value, const char *note)
{
	(void)name;
	(void)value;
	(void)note;
	return 0;
}

void config_override_clear(const char *name)
{
	(void)name;
}

const char *config_override_note(const char *name)
{
	(void)name;
	return NULL;
}

int config_new_default_follow(const char *name)
{
	(void)name;
	return 0;
}

const char *config_preset_shown(void)
{
	return NULL;
}

const char *config_preset_setting(int index)
{
	(void)index;
	return NULL;
}

int config_preset_choose(const char *preset)
{
	(void)preset;
	return 0;
}

const char *config_lighting_shown(void)
{
	return "custom";
}

const char *config_lighting_knob(int index)
{
	(void)index;
	return NULL;
}

int config_lighting_choose(const char *level)
{
	(void)level;
	return 0;
}

const char *config_display_mode(void)
{
	return "windowed";
}

void config_window_size(char *text, size_t size)
{
	if (text && size)
		snprintf(text, size, "640x480");
}

int config_opensauce_effects(void)
{
	return 0;
}

const char *config_playlist_downloads(void)
{
	return "ask";
}

int config_map_downloads_choose(const char *word)
{
	(void)word;
	return 0;
}

void config_map_downloads_reset(void)
{
}

int config_launcher_mode_asks(void)
{
	return 0;
}

const char *config_launcher_mode_named(void)
{
	return "";
}

int config_launcher_mode_answered(void)
{
	return 0;
}

int config_launcher_mode_asks_chosen(void)
{
	return 0;
}

int config_launcher_mode_choose(const char *mode)
{
	(void)mode;
	return 0;
}

const char *config_audio_hrtf(void)
{
	return "off";
}

int config_audio_reverb(void)
{
	return 0;
}

const char *config_audio_spatial_word(void)
{
	return NULL;
}

int config_audio_spatial_choose(const char *word)
{
	(void)word;
	return 0;
}

void config_audio_spatial_reset(void)
{
}

const char *config_hdr_shown(void)
{
	return NULL;
}

int config_hdr_choose(const char *level)
{
	(void)level;
	return 0;
}

int config_interpolation(void)
{
	return 1;
}

int config_frame_rate_choose(const char *value)
{
	(void)value;
	return 0;
}

void config_frame_rate_reset(void)
{
}

const char *config_vsync_shown(void)
{
	return "off";
}

int config_vsync_choose(const char *level)
{
	(void)level;
	return 0;
}

int config_look_summary(char *text, size_t size)
{
	if (text && size)
		text[0] = 0;
	return 0;
}

void config_look_log(const char *where)
{
	(void)where;
}

const char *config_look_value(const char *name)
{
	(void)name;
	return NULL;
}

const char *config_section_name(int index)
{
	(void)index;
	return NULL;
}

int config_setting_retired(const char *name)
{
	(void)name;
	return 0;
}

/* ---------- d3d8_gl.c / d3d8_resources.c ---------- */

int halo_h3_model_scale_draw = 0;

void halo2_custom_fragment_install(void)
{
}

struct program_entry *halo2_custom_program_entry(struct vertex_shader_object *program, BOOL immediate)
{
	(void)program;
	(void)immediate;
	return NULL;
}

void halo2_custom_uniforms(struct program_entry *entry)
{
	(void)entry;
}

struct program_entry *halo2_custom_uniforms_then(struct program_entry *entry)
{
	return entry;
}

int halo_ml_renderer_ready(void)
{
	return 0;
}

int halo_ml_renderer_bgfx(void)
{
	return 0;
}

int halo_ml_targets_get(short x0, short y0, short x1, short y1, int resolve_color,
	struct halo_ml_targets *out)
{
	(void)x0;
	(void)y0;
	(void)x1;
	(void)y1;
	(void)resolve_color;
	(void)out;
	return 0;
}

void halo_ml_targets_drawn(int drew)
{
	(void)drew;
}

int halo_opensauce_pp_motion_blur(float amount, float vignette)
{
	(void)amount;
	(void)vignette;
	return 0;
}

int halo_opensauce_pp_object_depth(float near_clip, float far_clip)
{
	(void)near_clip;
	(void)far_clip;
	return 0;
}

int32_t halo_screen_ui_view_offset(int32_t view_width)
{
	return view_width;
}

void halo_screen_ui_offset_view(int32_t view_width)
{
	(void)view_width;
}

void xgpu_draw_label(char const *pass, void const *shader)
{
	(void)pass;
	(void)shader;
}

void xgpu_draw_label_model(int32_t model_index, void const *lighting, uint32_t flags, int first_person)
{
	(void)model_index;
	(void)lighting;
	(void)flags;
	(void)first_person;
}

const char *xgpu_draw_list_request(const char *name)
{
	(void)name;
	return "draw_list is unavailable in the native Metal build";
}

void xgpu_draw_log_note(char const *pass, char const *members)
{
	(void)pass;
	(void)members;
}

void xgpu_opensauce_lightmap_draw(struct opensauce_model_draw const *draw)
{
	(void)draw;
}

void xgpu_opensauce_model_draw(struct opensauce_model_draw const *draw)
{
	(void)draw;
}

int xgpu_opensauce_model_supported(void)
{
	return 0;
}

const char *xgpu_renderer_word(void)
{
	return "metal";
}

/* ---------- hud_hires.c ---------- */

void hud_hires_mod_pictures_changed(void)
{
}

unsigned char *hud_hires_override_pixels(int32_t asset, uint32_t *width, uint32_t *height)
{
	(void)asset;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return NULL;
}

unsigned char *hud_hires_png_pixels(const void *png, uint32_t size, uint32_t *width, uint32_t *height)
{
	(void)png;
	(void)size;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return NULL;
}

int hud_hires_title_font_cyborg(void)
{
	return 0;
}

/* ---------- menu_files.c ---------- */

unsigned char *menu_art_pixels(uint32_t data, uint32_t *width, uint32_t *height)
{
	(void)data;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return NULL;
}

int menu_art_registered(uint32_t data)
{
	(void)data;
	return 0;
}

/* ---------- nv2a_vsh.c ---------- */

int nv2a_vertex_extra_output = 0;

/* ---------- text_hires.c ---------- */

int text_hires_font_measures(int32_t font, float *scale, float *width, int *large)
{
	(void)font;
	if (scale)
		*scale = 0.0f;
	if (width)
		*width = 0.0f;
	if (large)
		*large = 0;
	return 0;
}

/* ---------- ui_overlay.c ---------- */

int ui_overlay_art(int key, const unsigned char *pixels, int width, int height,
	float x, float y, float draw_width, float draw_height, unsigned int color)
{
	(void)key;
	(void)pixels;
	(void)width;
	(void)height;
	(void)x;
	(void)y;
	(void)draw_width;
	(void)draw_height;
	(void)color;
	return 0;
}

int ui_overlay_art_part(int key, const unsigned char *pixels, int width, int height,
	float u0, float v0, float u1, float v1, float x, float y,
	float draw_width, float draw_height, unsigned int color)
{
	(void)key;
	(void)pixels;
	(void)width;
	(void)height;
	(void)u0;
	(void)v0;
	(void)u1;
	(void)v1;
	(void)x;
	(void)y;
	(void)draw_width;
	(void)draw_height;
	(void)color;
	return 0;
}

int ui_overlay_art_known(int key)
{
	(void)key;
	return 0;
}

int ui_overlay_art_size(int key, int *width, int *height)
{
	(void)key;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return 0;
}

int ui_overlay_art_load(int key, const void *texture, float draw_width, float draw_height)
{
	(void)key;
	(void)texture;
	(void)draw_width;
	(void)draw_height;
	return 0;
}

void ui_overlay_art_forget(void)
{
}

void ui_overlay_art_fresh_screen(void)
{
}

void ui_overlay_menu_plasma(float x, float y, float width, float height, float radius,
	unsigned int color, unsigned int time_ms)
{
	(void)x;
	(void)y;
	(void)width;
	(void)height;
	(void)radius;
	(void)color;
	(void)time_ms;
}

void ui_overlay_menu_plasma_corners(float x, float y, float width, float height,
	const float radii[4], unsigned int color, unsigned int time_ms)
{
	(void)x;
	(void)y;
	(void)width;
	(void)height;
	(void)radii;
	(void)color;
	(void)time_ms;
}

float ui_overlay_prompt_button_size(int small)
{
	(void)small;
	return 32.0f;
}

void ui_overlay_tag_glyph(int large, unsigned int codepoint, float unit_scale, float unit_width,
	float cell_left, float cell_width, float baseline, unsigned int color)
{
	(void)large;
	(void)codepoint;
	(void)unit_scale;
	(void)unit_width;
	(void)cell_left;
	(void)cell_width;
	(void)baseline;
	(void)color;
}

/* ---------- xbox_textures.c ---------- */

unsigned char *xgpu_texture_override_rgba(const DWORD *resource, uint32_t *width, uint32_t *height)
{
	(void)resource;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return NULL;
}

unsigned char *xgpu_texture_rgba_palette(const DWORD *resource, const D3DCOLOR *palette,
	uint32_t *width, uint32_t *height)
{
	(void)resource;
	(void)palette;
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return NULL;
}
