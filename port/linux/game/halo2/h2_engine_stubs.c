/* H2_ENGINE_STUBS.C
	(port) Stand-ins for the engine functions and globals Project Ark added to its
	own engine (source/, port/linux/src) that Halo 2 mode's units call and this
	engine does not have yet. Each does nothing and answers zero, so the mode
	builds and loads; the ones a Halo 2 level needs to play as Ark plays it are
	ported for real one by one (a plan lists them by subsystem).
	Generated from Ark's definitions (their signatures as Ark has them):
	tools: arkfork-out/tools/stubgen.py. */

#include "cseries.h"
#include "player_cosmetics.h"
#include <string.h>
#include <stdint.h>
#ifndef BOOL
#define BOOL int
#endif

/* (port/linux/src/xbox_kernel.c) */
void platform_heap_usage(uint32_t *in_use, uint32_t *capacity)
{
	(void)in_use;
	(void)capacity;
}

/* (port/linux/game/tag_validate.c) */
void tag_validate_pack_allow_globals(boolean allowed)
{
	(void)allowed;
}

/* (source/scenario/scenario.c) */
uint32_t halo_scenario_generation;

/* (port/linux/game/tick_detail.c) */
int halo_tick_detail_state;

/* (source/cache/xbox_texture_cache.c) */
uint32_t texture_cache_hardware_format_size(void)
{
	return 0;
}

/* (source/cache/cache_files.c) */
int32_t cache_file_tag_data_size(void)
{
	return 0;
}

/* (port/linux/src/xbox_memory.c) */
void platform_memory_log(const char *when, const char *map_name)
{
	(void)when;
	(void)map_name;
}

/* (port/linux/src/xbox_memory.c) */
uint32_t platform_contiguous_largest_free(void)
{
	return 0;
}

/* (source/cache/cache_files.c) */
int32_t halo_loaded_tag_count;

/* (source/main/main.c) */
char halo_screenshot_name[64];

/* (port/linux/game/custom_edition_cache.c) */
boolean custom_edition_cache_tags_loaded(void)
{
	return 0;
}

/* (port/linux/game/tick_detail.c) */
void halo_tick_detail_end(const char *name, unsigned long long started)
{
	(void)name;
	(void)started;
}

/* (port/linux/game/tick_detail.c) */
unsigned long long halo_tick_detail_begin(void)
{
	return 0;
}

/* (port/linux/game/load_profile.c) */
int halo_game_thread_index(void)
{
	return 0;
}

/* (port/linux/src/d3d8_gl.c) */
void halo_d3d_buffer_in_place(const void *buffer, int in_place)
{
	(void)buffer;
	(void)in_place;
}

/* (source/ai/ai.c) */
boolean ai_globals_dialogue_triggers_are_enabled(void)
{
	return 0;
}

/* (source/cache/xbox_texture_cache.c) */
void texture_cache_hardware_format_make(struct bitmap_data *bitmap, void *texture)
{
	(void)bitmap;
	(void)texture;
}

/* (port/linux/src/xbox_kernel.c) */
void platform_heap_census_log(const char *when)
{
	(void)when;
}

/* (port/linux/src/xbox_memory.c) */
void platform_contiguous_side_end(void)
{
}

/* (port/linux/src/network_wire.c) */
int network_wire_crossplay(void)
{
	return 0;
}

/* (port/linux/src/stall_trace.c) */
void halo_stall_note(const char *what, uint32_t a, uint32_t b)
{
	(void)what;
	(void)a;
	(void)b;
}

/* (port/linux/game/dual_wield.c: dual_wield_units_ever, now in h2_dual_wield.c) */

/* (source/units/units.c) */

/* (source/rasterizer/xbox/rasterizer_xbox.c) */
uint32_t rasterizer_stand_in_draws;

/* (port/linux/src/xbox_files.c) */
int platform_mcc_root(char *out, uint32_t out_size)
{
	(void)out;
	(void)out_size;
	return 0;
}

/* (port/linux/src/xbox_memory.c) */
void* platform_contiguous_side_alloc(uint32_t size, uint32_t alignment)
{
	(void)size;
	(void)alignment;
	return 0;
}

/* (source/objects/objects.c) */
uint32_t object_node_compute_census[2];

/* (port/linux/game/dual_wield.c: dual_wield_left_weapon, now in h2_dual_wield.c - this stub answered 0, not NONE) */

/* (port/linux/game/custom_edition_cache.c) */
boolean custom_edition_cache_packs_allowed(uint32_t first_offset)
{
	(void)first_offset;
	return 0;
}

/* (source/cache/cache_files_windows.c) */
void cache_file_request_finish(void *completion_flag, int ok)
{
	(void)completion_flag;
	(void)ok;
}

/* (source/cache/cache_files_windows.c) */
short cache_file_read_bitmap(int32_t tag_index, int32_t offset, int32_t size, void *buffer, boolean *completion_flag_reference, boolean blocking)
{
	(void)tag_index;
	(void)offset;
	(void)size;
	(void)buffer;
	(void)completion_flag_reference;
	(void)blocking;
	return 0;
}

/* (port/linux/game/bots.c) */
int bots_player_is_bot(int32_t player_index)
{
	(void)player_index;
	return 0;
}

/* (port/linux/src/xbox_files.c) */
int xbox_files_read_fallback_directory(const char *host_directory, char *out, uint32_t out_size)
{
	(void)host_directory;
	(void)out;
	(void)out_size;
	return 0;
}

/* (port/linux/game/tag_validate.c) */
void tag_validate_pack_allow_structure(boolean allowed)
{
	(void)allowed;
}

/* (source/sound/sound_manager.c) */
int32_t sound_steal_fade_milliseconds;

/* (source/cache/xbox_sound_cache.c) */
boolean sound_cache_sound_in_use(struct sound_permutation *sound)
{
	(void)sound;
	return 0;
}

/* (port/linux/game/player_cosmetics.c's, which this build has not: the
game's own eighteen colours only) a profile's colour as chosen, NONE for
random */
short player_cosmetics_profile_color(int32_t profile_index, short primary_color_index)
{
	(void)profile_index;
	return primary_color_index >= 0 && primary_color_index < PLAYER_COSMETICS_CLASSIC_COLORS ? primary_color_index : NONE;
}

/* (the same) a colour's 0xRRGGBB, from the game's own table */
uint32_t player_cosmetics_color_rgb(short color)
{
	real_rgb_color player_profile_get_rgb_color(int32_t color_index);
	real_rgb_color rgb = player_profile_get_rgb_color(color);

	return ((uint32_t)(rgb.red * 255.0f + 0.5f) << 16) | ((uint32_t)(rgb.green * 255.0f + 0.5f) << 8) |
		(uint32_t)(rgb.blue * 255.0f + 0.5f);
}

/* (source/game/player_control.c) */
void player_control_set_movement_disabled(boolean disabled)
{
	(void)disabled;
}

/* (port/linux/src/xbox_memory.c) */
uint32_t platform_contiguous_side_usage(uint32_t *blocks)
{
	(void)blocks;
	return 0;
}

/* (port/linux/src/xbox_memory.c) */
void platform_contiguous_side_begin(void)
{
}

/* (source/objects/objects.c) */
byte object_region_damage_get(int32_t object_index, short region_index)
{
	(void)object_index;
	(void)region_index;
	return 0;
}

/* (port/linux/game/menu_scene_objects.c) */
int menu_scene_spartan_show(char const *camera, char const *placement, short color_index)
{
	(void)camera;
	(void)placement;
	(void)color_index;
	return 0;
}

/* (source/main/main.c) */
int32_t main_test_vehicle;

/* (source/main/main.c) */

/* (port/linux/src/xbox_memory.c) */
int halo_world_geometry_holds(const void *address, uint32_t size)
{
	(void)address;
	(void)size;
	return 0;
}

/* (port/linux/src/xbox_memory.c) */
unsigned char* halo_world_geometry_acquire(uint32_t bytes)
{
	(void)bytes;
	return 0;
}

/* (port/linux/src/frame_timing.c) */
void halo_progress_heartbeat(void)
{
}

/* (port/linux/src/menu_files.c) */
void halo_menus_file_free(unsigned char *data)
{
	(void)data;
}

/* (source/main/main.c) */
int halo_main_menu_loaded(void)
{
	return 0;
}

/* (port/linux/game/load_profile.c) */
unsigned long long halo_load_profile_now(void)
{
	return 0;
}

/* (port/linux/game/fine_profile.c) */
unsigned long long halo_fine_tick_now(void)
{
	return 0;
}

/* (port/linux/src/posix_files.c) */
int halo_file_identity(const char *xbox_path, uint32_t *size, uint32_t *seconds, uint32_t *nanoseconds)
{
	(void)xbox_path;
	(void)size;
	(void)seconds;
	(void)nanoseconds;
	return 0;
}

/* (tools/map_validate.c) */
void halo_custom_edition_memory_free(void *address)
{
	(void)address;
}

/* (port/linux/src/fsb_celt.c) */
size_t fsb_celt_decoder_bytes(int channels)
{
	(void)channels;
	return 0;
}

/* (emblem_net_player: h2_emblem_net.c) */

/* (port/linux/game/custom_edition_geometry.c) */
void custom_edition_part_palette_add(struct vertex_buffer const *vertex_buffer, byte const *nodes, short node_count)
{
	(void)vertex_buffer;
	(void)nodes;
	(void)node_count;
}

/* (port/linux/game/custom_edition_maps.c) */
boolean custom_edition_maps_turned_off(char const *name)
{
	(void)name;
	return 0;
}

/* (source/cache/cache_files_windows.c) */
boolean cache_files_cached_copy_unchanged(uint32_t token)
{
	(void)token;
	return 0;
}

/* (source/cache/cache_files_windows.c) */
FILE* cache_files_cached_copy_open(char const *map, uint32_t *token)
{
	(void)map;
	(void)token;
	return 0;
}

/* (source/items/weapons.c) */
real weapon_illumination_get(int32_t weapon_index)
{
	(void)weapon_index;
	return 0.0f;
}

/* (source/sound/game_sound.c) unspatialized_impulse_sound_new_gain: now game_sound.c's own (a HALO2 line) */

/* (source/sound/game_sound.c) unattached_impulse_sound_new_gain: now game_sound.c's own (a HALO2 line) */

/* (port/linux/game/tag_validate.c) */
void tag_validate_reserve_after_tags(uint32_t bytes)
{
	(void)bytes;
}

/* (port/linux/game/tag_validate.c) */
void tag_validate_reserve_after_bsps(uint32_t offset)
{
	(void)offset;
}

/* (port/linux/game/tag_validate.c) */
boolean tag_validate_pack_tags(void *tag_header, int32_t size, uint32_t file_offset, uint32_t file_size, char const *name, int32_t *corrections)
{
	/* (port, Halo 2 mode for now: a pack the builder made from the player's
	files is not checked here; the level made from it is, as every map is, as
	it loads - Ark's pack check is a later hook, planned) */
	(void)tag_header; (void)size; (void)file_offset; (void)file_size; (void)name;
	if (corrections)
		*corrections = 0;
	return TRUE;
}

/* (port/linux/game/tag_validate.c) */
void tag_validate_extra_buffers_clear(void)
{
}

/* (port/linux/game/tag_validate.c) */
boolean tag_validate_extra_buffers_add(void *vertex_buffers, int32_t vertex_buffer_count, void *index_buffers, int32_t index_buffer_count)
{
	(void)vertex_buffers; (void)vertex_buffer_count; (void)index_buffers; (void)index_buffer_count;
	return TRUE;
}

/* (port/linux/game/render_interpolation.c) */
uint32_t render_interpolation_frame_number(void)
{
	return 0;
}

/* (source/items/projectiles.c) */
void projectile_attach_at(int32_t projectile_index, int32_t object_index, short node_index, union real_point3d const *position)
{
	(void)projectile_index;
	(void)object_index;
	(void)node_index;
	(void)position;
}

/* (port/linux/game/player_looks.c) */
boolean player_looks_command(char const *arguments)
{
	(void)arguments;
	return 0;
}

/* (the same) no colours beyond the eighteen come in a player's icon on
this build: NONE, the game's record of its colour used */
short player_cosmetics_icon_color(short icon_index)
{
	(void)icon_index;
	return NONE;
}

/* (source/game/player_control.c) */
boolean player_control_action_test_vision_trigger(void)
{
	return 0;
}

/* (source/game/player_control.c) */
boolean player_control_action_test_melee(void)
{
	return 0;
}

/* (port/linux/src/xbox_files.c) */
int platform_file_foreground_busy(void)
{
	return 0;
}

/* (port/linux/src/xbox_files.c) */
void platform_file_card_hold(unsigned long long bytes, int write)
{
	(void)bytes;
	(void)write;
}

/* (port/linux/src/xbox_memory.c) */
void platform_contiguous_side_mark(uint32_t address, uint32_t size, uint32_t serial)
{
	(void)address;
	(void)size;
	(void)serial;
}

/* (port/linux/src/xbox_memory.c) */
void* platform_contiguous_grow_down(void *address, uint32_t size)
{
	(void)address;
	(void)size;
	return 0;
}

/* (port/linux/src/xbox_memory.c) */
void platform_contiguous_census(const char *when)
{
	(void)when;
}

/* (port/linux/src/xbox_memory.c) */
uint32_t platform_contiguous_block_size(const void *address)
{
	(void)address;
	return 0;
}

/* (source/physics/physics.c) */

/* (source/physics/physics.c) */

/* (source/sound/game_sound.c) object_impulse_sound_new_gain: now game_sound.c's own (a HALO2 line) */

/* (port/linux/game/network_coop.c) */
void network_coop_names_log(char const *who)
{
	(void)who;
}

/* (port/linux/game/menu_scene_objects.c) */
void menu_scene_spartan_hide(void)
{
}

/* (port/linux/game/menu_scene_objects.c) */
void menu_scene_spartan_color(short color_index)
{
	(void)color_index;
}

/* (port/linux/game/menu_scene_objects.c) */
boolean menu_scene_objects_frozen(int32_t object_index, real *suspension)
{
	(void)object_index;
	(void)suspension;
	return 0;
}

/* (source/main/main.c) */

/* (source/interface/hud_nav_points.c) */
void hud_port_deactivate_nav_point_with_position(int32_t position_index)
{
	(void)position_index;
}

/* (source/interface/hud_nav_points.c) */
void hud_port_activate_nav_point_with_position(short nav_index, int32_t position_index, float vertical_offset)
{
	(void)nav_index;
	(void)position_index;
	(void)vertical_offset;
}

/* (port/linux/src/xbox_memory.c) */
void halo_world_geometry_release(void *address)
{
	(void)address;
}

/* (port/linux/src/d3d8_gl.c) */
float halo_ui_pixel_scale(void)
{
	return 0.0f;
}

/* (port/linux/game/tick_thread.c) */
void halo_tick_wake_game_for_futures(void)
{
}

/* (port/linux/src/stall_trace.c) */
int halo_stall_trace_on(void)
{
	return 0;
}

/* (port/linux/src/stall_trace.c) */
int halo_stall_trace_enabled;

/* (port/linux/src/menu_files.c) */
unsigned char* halo_packs_file_read(char const *path, uint32_t *size)
{
	(void)path;
	(void)size;
	return 0;
}

/* (port/linux/src/d3d8_resources.c) */
BOOL halo_d3d_index_buffer_place(void *buffer, void *indices)
{
	(void)buffer;
	(void)indices;
	return 0;
}

/* (tools/map_validate.c) */
void* halo_custom_edition_memory_alloc(uint32_t bytes)
{
	(void)bytes;
	return 0;
}

/* (source/sound/game_sound.c) */
int32_t game_sound_background_looping_sound_index(void)
{
	return 0;
}

/* (source/sound/game_sound.c) */
short game_looping_sound_state(int32_t looping_sound_index)
{
	(void)looping_sound_index;
	return 0;
}

/* (source/game/game.c) */
real game_loading_screen_h2_origin(void)
{
	return 0.0f;
}

/* (source/game/game_engine.c) */
int32_t game_engine_time_left_seconds(void)
{
	/* (the stand-in's 0 drew the Halo 2 HUD's game clock ":00" all match; the gametype's
	time limit's seconds left now, as game_engine.c's own timer reads them - its minutes less the game's time -,
	NONE where it has none; HALO_H2_GAME_CLOCK=0: 0, as before) */
	struct game_variant_options;
	struct game_variant_options const *game_variant_options_get(void);
	int32_t game_time_get(void);
	int h2_bugfix1_switch(char const *name);
	int32_t h2_bugfix1_time_limit_minutes(void);
	static int on = -1;
	int32_t minutes, left;

	if (on < 0)
		on = h2_bugfix1_switch("GAME_CLOCK");
	if (!on)
		return 0;
	minutes = h2_bugfix1_time_limit_minutes();
	if (minutes <= 0)
		return NONE;
	left = minutes * 60L * 30L - game_time_get();
	return left > 0 ? (left + 29) / 30 : 0;
}

/* (source/game/game_engine.c) */
int32_t game_engine_in_game_ranking(int32_t *player_indices, int32_t *places, boolean *tied, int32_t maximum)
{
	(void)player_indices;
	(void)places;
	(void)tied;
	(void)maximum;
	return 0;
}

/* (port/linux/src/fsb_celt.c) */
int fsb_celt_decoder_start(void *memory, size_t bytes, int channels)
{
	(void)memory;
	(void)bytes;
	(void)channels;
	return 0;
}

/* (port/linux/src/fsb_celt.c) */
int fsb_celt_decode(void *decoder, uint8_t const *payload, uint32_t payload_bytes, int16_t *pcm)
{
	(void)decoder;
	(void)payload;
	(void)payload_bytes;
	(void)pcm;
	return 0;
}

/* (port/linux/game/field_of_view.c) */
boolean field_of_view_level_aspect_enabled(void)
{
	return 0;
}

/* (port/linux/game/field_of_view.c) */
short field_of_view_h3_reticle_pixels(short local_player_index, short half_height)
{
	/* (the first-person view's lowered reticle, h3_frame.c) */
	short h3_first_person_reticle_pixels(short local_player_index, short half_height);

	return h3_first_person_reticle_pixels(local_player_index, half_height);
}

/* (port/linux/game/custom_edition_sounds.c) */
void custom_edition_sounds_stop(void)
{
}

/* (port/linux/game/custom_edition_sounds.c) */
void custom_edition_sounds_h2_loaded(void)
{
}

/* (port/linux/game/custom_edition_maps.c) */
boolean custom_edition_maps_h2_level(char const *level_name)
{
	(void)level_name;
	return 0;
}

/* (port/linux/game/custom_edition_cache.c) */
void* custom_edition_cache_tag_cache(uint32_t *size)
{
	(void)size;
	return 0;
}

/* (port/linux/src/port_config.c's config_write, as h2_port_stubs.c's
config_write_real: an integer's text) */
int config_write(const char *name, const char *value);

int config_write_integer(const char *name, int32_t value)
{
	char text[32];

	snprintf(text, sizeof(text), "%d", value);
	return config_write(name, text);
}

/* (source/cutscene/cinematics.c) */
void cinematic_show_letterbox_immediate(boolean show)
{
	(void)show;
}

/* (source/cache/cache_files_windows.c) */
int cache_files_reads_pending(void)
{
	return 0;
}

/* (source/cache/cache_files_windows.c) */
boolean cache_files_precache_copy_progress(char *map_name, int32_t map_name_size, real *progress)
{
	(void)map_name;
	(void)map_name_size;
	(void)progress;
	return 0;
}

/* (source/cache/cache_files.c) */
boolean cache_file_is_halo2_level(void)
{
	return 0;
}

/* (source/ai/ai.c) */


