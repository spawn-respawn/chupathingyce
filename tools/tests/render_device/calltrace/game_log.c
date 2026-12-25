/*
GAME_LOG.C

Logging stand-ins for the game functions every moved file calls (errors,
asserts, memory), for the call trace (tools/test_render_device_calltrace.py).
A file's own (its helpers in rasterizer_xbox.c, bitmaps.c) are its driver's.
*/

#include "cseries.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer.h"

void trace(char const *format, ...);
int32_t d3d8_log_place(void const *pointer);

struct rasterizer_globals_definition rasterizer_globals;

void error(short priority, char const *format, ...)
{
	trace("error %d %s\n", priority, format);
}

/* (the failed call it names, to its arguments, and its code: how a file
spelled the call's arguments in its line isn't a Direct3D 8 call, and a
buffer the backend makes logs its own spelling) */
void rasterizer_error(int32_t error_result, char const *format, ...)
{
	int length = 0;

	while (format[length] && format[length] != '(')
		length++;
	trace("rasterizer_error %d %.*s\n", error_result, length, format);
}

void display_assert(char *information, char *file, int32_t line, boolean fatal)
{
	trace("assert %s %d %d\n", information ? information : "", line, fatal);
	(void)file;
}

#ifdef HALO_RELEASE
/* (a release build's asserts) */
void release_assert_failed(char const *information, char const *file, int32_t line, boolean fatal)
{
	trace("assert %s %d %d\n", information ? information : "", line, fatal);
	(void)file;
}
#endif

void system_exit(int32_t code)
{
	trace("system_exit %d\n", code);
}

/* (a copy into the Direct3D 8 layer's memory, d3d8_log.c's block or lock
memory, by its place there; copies elsewhere, such as a moved file's into
frame memory, aren't Direct3D 8 calls and aren't logged) */
void *csmemcpy(void *destination, void const *source, uint32_t size)
{
	unsigned char *to = destination;
	unsigned char const *from = source;
	uint32_t index;
	int32_t place = d3d8_log_place(destination);

	if (place >= 0)
	{
		trace("csmemcpy %d %u", place, size);
		for (index = 0; index < size && index < 16; index++)
			trace(" %02x", from[index]);
		trace("\n");
	}
	for (index = 0; index < size; index++)
		to[index] = from[index];
	return destination;
}

void *csmemset(void *destination, int32_t value, uint32_t size)
{
	unsigned char *to = destination;

	while (size--)
		*to++ = (unsigned char)value;
	return destination;
}
