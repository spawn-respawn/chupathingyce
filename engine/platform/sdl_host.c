#include "sdl_host.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

struct chupa_host
{
	SDL_Window *window;
	SDL_Renderer *renderer;
};

struct chupa_host *chupa_host_open(const char *title, int width, int height, bool hidden)
{
	struct chupa_host *host;

	if (!SDL_Init(SDL_INIT_VIDEO))
		return NULL;
	host = malloc(sizeof(*host));
	if (!host)
	{
		SDL_Quit();
		SDL_OutOfMemory();
		return NULL;
	}
	if (!SDL_CreateWindowAndRenderer(title, width, height, hidden ? SDL_WINDOW_HIDDEN : 0,
		&host->window, &host->renderer))
	{
		SDL_Quit();
		free(host);
		return NULL;
	}
	return host;
}

#if defined(CHUPA_METAL) || defined(CHUPA_VULKAN)
struct chupa_host *chupa_host_open_3d_ex(const char *title, int width, int height, bool hidden)
{
	if (!SDL_Init(SDL_INIT_VIDEO))
		return NULL;
	struct chupa_host *host = calloc(1, sizeof(*host));
	if (host)
		host->window = SDL_CreateWindow(title, width, height,
			#ifdef CHUPA_METAL
			SDL_WINDOW_METAL |
#else
			SDL_WINDOW_VULKAN |
#endif
			(hidden ? SDL_WINDOW_HIDDEN : 0) |
			SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	else
		SDL_OutOfMemory();
	if (!host || !host->window)
	{
		free(host);
		SDL_Quit();
		return NULL;
	}
	return host;
}

struct chupa_host *chupa_host_open_3d(const char *title, int width, int height)
{
	return chupa_host_open_3d_ex(title, width, height, false);
}

SDL_Window *chupa_host_window(struct chupa_host *host)
{
	return host->window;
}

bool chupa_host_relative_mouse(struct chupa_host *host, bool enabled)
{
	return host && SDL_SetWindowRelativeMouseMode(host->window, enabled);
}
#endif

bool chupa_host_title(struct chupa_host *host, const char *title)
{
	return SDL_SetWindowTitle(host->window, title);
}

void chupa_host_close(struct chupa_host *host)
{
	if (host->renderer)
		SDL_DestroyRenderer(host->renderer);
	SDL_DestroyWindow(host->window);
	free(host);
	SDL_Quit();
}

const char *chupa_host_error(void)
{
	return SDL_GetError();
}

struct chupa_host_input chupa_host_poll(void)
{
	struct chupa_host_input input = {0};
	SDL_Event event;
	const bool *keys;
	unsigned count;

	for (count = 0; count < 256 && SDL_PollEvent(&event); count++)
		if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
			input.quit = true;
	keys = SDL_GetKeyboardState(NULL);
	input.x = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) -
		(keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]);
	input.y = (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]) -
		(keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]);
	input.quit |= keys[SDL_SCANCODE_ESCAPE];
	return input;
}

uint64_t chupa_host_now_ns(void)
{
	return SDL_GetTicksNS();
}

void chupa_host_yield(void)
{
	SDL_Delay(1);
}

static bool set_color(struct chupa_host *host, uint32_t rgb)
{
	return SDL_SetRenderDrawColor(host->renderer, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb, 255);
}

bool chupa_host_clear(struct chupa_host *host, uint32_t rgb)
{
	return set_color(host, rgb) && SDL_RenderClear(host->renderer);
}

bool chupa_host_box(struct chupa_host *host, struct chupa_box2 box, uint32_t rgb)
{
	const SDL_FRect rect = {box.left, box.top, box.right - box.left, box.bottom - box.top};
	return set_color(host, rgb) && SDL_RenderFillRect(host->renderer, &rect);
}

bool chupa_host_present(struct chupa_host *host)
{
	return SDL_RenderPresent(host->renderer);
}
