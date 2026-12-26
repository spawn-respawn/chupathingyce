/*
POWERUP_TIMERS.C

display.powerup_timers: a small line of the HUD's text for each local player
with the seconds left on their timed powerups. The original game shows none.

Active camouflage and full spectrum vision count down in the player's
powerup_durations (players.c's player_update_powerups, one a tick; the
distributed netcode sends them to a client). An overshield has no timer: the
shield above full drains by a fixed step each tick of a multiplayer game
(damage.c), so what is left of it gives the time; in campaign it does not
drain and shows none. hud.c calls in here.
*/

#include "../../../source/cseries/cseries.h"
#include "../../../source/game/game.h"
#include "../../../source/game/game_engine.h"
#include "../../../source/game/players.h"
#include "../../../source/interface/hud_messaging.h"
#include "../../../source/objects/objects.h"
#include "../../../source/rasterizer/rasterizer.h"
#include "../../../source/render/render.h"
#include "../../../source/text/draw_string.h"
#include "../../../source/text/font_group.h"
#include "../../../source/text/unicode.h"
#include "../../../source/units/units.h"

#include "powerup_timers.h"

/* ---------- constants */

/* damage.c: an overshield's drain each tick, and the most it charges to */
#define POWERUP_TIMERS_OVERSHIELD_DRAIN 0.00074074074f
#define POWERUP_TIMERS_OVERSHIELD_MAXIMUM 3.0f

/* ---------- prototypes */

/* port_config.c */
int config_boolean(char const *name);
uint32_t config_changes(void);

/* ---------- private code */

static boolean powerup_timers_enabled(
	void)
{
	static boolean enabled = FALSE;
	static uint32_t read_at = (uint32_t)-1;

	/* (read again when Settings changes it) */
	if (read_at != config_changes())
	{
		read_at = config_changes();
		enabled = config_boolean("display.powerup_timers") != 0;
	}

	return enabled;
}

/* whole seconds left of `ticks`, rounded up */
static int32_t powerup_timers_seconds(
	int32_t ticks)
{
	return (ticks + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
}

/* the ticks left of a unit's overshield, or 0 for none (or none that drains) */
static int32_t powerup_timers_overshield_ticks(
	int32_t unit_index)
{
	struct unit_datum *unit = unit_try_and_get(unit_index);
	real above_full;

	if (!unit || !game_engine_running() || unit->object.maximum_shield_vitality <= 0.0f)
		return 0;
	/* (still charging: all of it will drain) */
	if (TEST_FLAG(unit->object.damage_flags, _object_shield_over_charging_bit))
		above_full = POWERUP_TIMERS_OVERSHIELD_MAXIMUM - 1.0f;
	else
		above_full = unit->object.shield_vitality - 1.0f;
	if (above_full <= 0.0f)
		return 0;

	return (int32_t)(above_full / POWERUP_TIMERS_OVERSHIELD_DRAIN);
}

/* adds "<name> <seconds>" to `text`, after three spaces if it has some */
static void powerup_timers_append(
	wchar_t *text,
	uint32_t size,
	wchar_t const *name,
	int32_t ticks)
{
	uint32_t length = ustrlen(text);

	if (length + 1 >= size)
		return;
	usnprintf(text + length, size - length - 1, length ? L"   %s %d" : L"%s %d", name, powerup_timers_seconds(ticks));
	text[size - 1] = 0;
}

/* ---------- public code */

void powerup_timers_draw(
	short local_player_index)
{
	int32_t player_index = local_player_get_player_index(local_player_index);
	int32_t font_index = hud_get_font_index();
	struct player_datum *player;
	struct font_header *font;
	real_argb_color color = *global_real_argb_white;
	rectangle2d bounds;
	wchar_t text[96];
	int32_t ticks;
	short height;

	if (!powerup_timers_enabled() || player_index == NONE || font_index == NONE)
		return;
	player = player_get(player_index);
	if (player->unit_index == NONE)
		return;
	text[0] = 0;
	ticks = player->powerup_durations[_player_powerup_active_camouflage];
	if (ticks > 0)
		powerup_timers_append(text, NUMBEROF(text), L"CAMO", ticks);
	ticks = powerup_timers_overshield_ticks(player->unit_index);
	if (ticks > 0)
		powerup_timers_append(text, NUMBEROF(text), L"OVERSHIELD", ticks);
	ticks = player->powerup_durations[_player_powerup_full_spectrum_vision];
	if (ticks > 0)
		powerup_timers_append(text, NUMBEROF(text), L"VISION", ticks);
	if (!text[0])
		return;
	/* one line, centered near the top of the view, in the HUD's font */
	font = font_definition_get(font_index);
	height = (short)(font->ascending_height + font->descending_height);
	bounds = render.camera.window_bounds;
	bounds.y0 = (short)(bounds.y0 + 24);
	bounds.y1 = (short)(bounds.y0 + height);
	color.alpha = 0.7f;
	/* draw mode 2: centered */
	draw_string_set_draw_mode(font_index, NONE, 2, 0, &color);
	rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, text);
}
