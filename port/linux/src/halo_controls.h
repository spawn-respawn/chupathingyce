/* The port and converted-world host must agree on action order, physical key
 * names, input state and mouse scaling. No game globals or profile I/O here. */
#ifndef HALO_SDL_CONTROLS_H
#define HALO_SDL_CONTROLS_H
#include <stdint.h>
#include "../include/halo_keyboard.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

struct halo_control_definition { const char *setting, *label, *initial; };
#define MAXIMUM_BINDINGS 2
#include "halo_input_codes.h"

static const struct
{
	const char *name;
	int input;
} named_inputs[] =
{
	/* (SDL's names are "," and "Keypad ,", which a list of bindings, split
	at commas, cannot hold) */
	{ "Comma", SDL_SCANCODE_COMMA },
	{ "Keypad Comma", SDL_SCANCODE_KP_COMMA },
	/* (SDL's is "\\", which a TOML string holds only escaped: controls.delta's
	Mac default names it) */
	{ "Backslash", SDL_SCANCODE_BACKSLASH },
	{ "Mouse Left", INPUT_MOUSE + SDL_BUTTON_LEFT },
	{ "Mouse Right", INPUT_MOUSE + SDL_BUTTON_RIGHT },
	{ "Mouse Middle", INPUT_MOUSE + SDL_BUTTON_MIDDLE },
	{ "Mouse 4", INPUT_MOUSE + SDL_BUTTON_X1 },
	{ "Mouse 5", INPUT_MOUSE + SDL_BUTTON_X2 },
	{ "Wheel", INPUT_WHEEL },
	{ "Wheel Up", INPUT_WHEEL_UP },
	{ "Wheel Down", INPUT_WHEEL_DOWN },
};

/* (the C library's case: SDL's string functions are not the Android
guest's) */
static inline int halo_same_input_name(const char *a, const char *b)
{
	for (; *a && *b; a++, b++)
	{
		if ((*a >= 'a' && *a <= 'z' ? *a - 32 : *a) != (*b >= 'a' && *b <= 'z' ? *b - 32 : *b))
			return 0;
	}
	return *a == *b;
}

static inline int halo_binding_from_name(const char *name)
{
	SDL_Scancode scancode;
	size_t index;

	for (index = 0; index < sizeof(named_inputs) / sizeof(named_inputs[0]); index++)
	{
		if (halo_same_input_name(name, named_inputs[index].name))
			return named_inputs[index].input;
	}
	/* (the other mouse buttons, as halo_input_name names them) */
	if (!strncmp(name, "Mouse ", 6) && name[6] >= '1' && name[6] <= '9' && !name[7] &&
		name[6] - '0' < PLATFORM_MOUSE_BUTTON_COUNT)
	{
		return INPUT_MOUSE + (name[6] - '0');
	}
	scancode = SDL_GetScancodeFromName(name);
	return scancode != SDL_SCANCODE_UNKNOWN ? (int)scancode : -1;
}

static inline void halo_binding_name(int input, char *name, size_t size)
{
	size_t index;

	for (index = 0; index < sizeof(named_inputs) / sizeof(named_inputs[0]); index++)
	{
		if (named_inputs[index].input == input)
		{
			snprintf(name, size, "%s", named_inputs[index].name);
			return;
		}
	}
	if (input >= 0 && input < SDL_SCANCODE_COUNT && *SDL_GetScancodeName((SDL_Scancode)input))
		snprintf(name, size, "%s", SDL_GetScancodeName((SDL_Scancode)input));
	else if (input >= INPUT_MOUSE && input < INPUT_WHEEL)
		snprintf(name, size, "Mouse %d", input - INPUT_MOUSE);
	else
		snprintf(name, size, "%s", "");
}


static inline void halo_binding_read(const char *text, int inputs[MAXIMUM_BINDINGS],
	const char *setting, void (*invalid)(const char *, const char *))
{
	int slot;

	for (slot = 0; slot < MAXIMUM_BINDINGS; slot++)
	{
		char name[64];
		size_t length;

		inputs[slot] = -1;
		while (*text == ' ' || *text == ',')
			text++;
		length = strcspn(text, ",");
		if (!length)
			continue;
		snprintf(name, sizeof(name), "%.*s", (int)length, text);
		while (*name && name[strlen(name) - 1] == ' ')
			name[strlen(name) - 1] = 0;
		inputs[slot] = halo_binding_from_name(name);
		if (inputs[slot] < 0 && invalid)
			invalid(setting, name);
		text += length;
	}
}


static inline int halo_binding_held(const unsigned char *keys, const unsigned char *buttons,
	int wheel, int wheel_direction, int code)
{
	if (code < 0)
		return 0;
	if (code < SDL_SCANCODE_COUNT)
		return keys[code] != 0;
	if (code < INPUT_WHEEL)
		return buttons && buttons[code - INPUT_MOUSE];
	if (code == INPUT_WHEEL)
		return wheel;
	return wheel && wheel_direction == (code == INPUT_WHEEL_UP ? 1 : -1);
}


static inline uint32_t halo_binding_actions(const unsigned char *keys, const unsigned char *buttons,
	int wheel, int direction, int camera_free, const int bindings[][MAXIMUM_BINDINGS])
{
	uint32_t held = 0;
	int action, slot;
	for (action = 0; action < NUMBER_OF_HALO_KEYBOARD_ACTIONS; action++)
	{
		for (slot = 0; slot < MAXIMUM_BINDINGS; slot++)
		{
			/* (on the debug camera the middle button is the camera's) */
			if (camera_free && bindings[action][slot] == INPUT_MOUSE + SDL_BUTTON_MIDDLE)
				continue;
			if (halo_binding_held(keys, buttons, wheel, direction, bindings[action][slot]))
				held |= 1UL << action;
		}
	}
	return held;
}

static inline void halo_mouse_delta(float x, float y, float sensitivity, float vertical,
	int invert, float *yaw, float *pitch)
{
	const float scale = 0.0022f;
	*yaw += -x * scale * sensitivity;
	*pitch += (invert ? y : -y) * scale * vertical;
}
#endif
