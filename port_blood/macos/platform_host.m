#pragma GCC visibility push(hidden)
#define CHUPA_APP_SEPARATE_ESCAPE 1
#include "../../../engine/platform/app_host.m"

extern SDL_Window *chupa_host_window(struct chupa_host *host);

bool blood_ui_mouse_mode(uint64_t host, bool relative)
{
    return host && chupa_host_relative_mouse((struct chupa_host *)(uintptr_t)host, relative);
}

// Sample alongside the existing event pump. Coordinates are logical, not Retina pixels.
void blood_ui_pointer(uint64_t host, uint32_t *state, size_t count)
{
    if (!host || !state || count != 4) return;
    SDL_Window *window = chupa_host_window((struct chupa_host *)(uintptr_t)host);
    int width = 0, height = 0, keys_count = 0;
    float x = 0, y = 0;
    SDL_MouseButtonFlags mouse = SDL_GetMouseState(&x, &y);
    state[0] = state[1] = UINT32_MAX;
    if (SDL_GetWindowSize(window, &width, &height) && width > 0 && height > 0 &&
        x >= 0 && y >= 0 && x < width && y < height) {
        state[0] = (uint32_t)(1280.0 * x / width);
        state[1] = (uint32_t)(720.0 * y / height);
    }
    const bool *keys = SDL_GetKeyboardState(&keys_count);
    bool enter = keys && keys_count > SDL_SCANCODE_RETURN && keys[SDL_SCANCODE_RETURN];
    bool escape = keys && keys_count > SDL_SCANCODE_ESCAPE && keys[SDL_SCANCODE_ESCAPE];
    bool backspace = keys && keys_count > SDL_SCANCODE_BACKSPACE && keys[SDL_SCANCODE_BACKSPACE];
    bool left = (mouse & SDL_BUTTON_LMASK) != 0;
    bool right = (mouse & SDL_BUTTON_RMASK) != 0;
    state[2] = left ? 2 : (enter ? 1 : 0);
    state[3] = (escape || backspace || right) ? 1 : 0;
}
