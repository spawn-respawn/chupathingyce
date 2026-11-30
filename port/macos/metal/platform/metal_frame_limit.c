/* The native Metal backend presents its own drawable; pace without a GL swap. */
#include "platform.h"
#include "sdl_platform.h"
#include "port_config.h"
#include "frame_limit.h"
#include "metal_platform.h"

#include <SDL3/SDL.h>

static Uint64 frame_interval_ns(void)
{
	static int vsync;
	static long maximum;
	static unsigned long read_at = (unsigned long)-1;
	float refresh = 0.0f;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		vsync = config_boolean("display.vsync");
		maximum = config_integer("display.max_fps");
	}
	if (!vsync && !maximum)
		refresh = platform_display_refresh_rate();
	return (Uint64)metal_frame_interval_ns(vsync, maximum, refresh);
}

void platform_video_frame_limit(void)
{
	static uint64_t next_frame;
	Uint64 interval = frame_interval_ns();
	Uint64 wait;

	if (!interval)
		return;
	wait = metal_frame_wait_ns(SDL_GetTicksNS(), &next_frame, interval);
	if (wait)
		SDL_DelayPrecise(wait);
}
