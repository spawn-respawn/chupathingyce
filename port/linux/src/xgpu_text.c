/*
XGPU_TEXT.C

A growable string for the shader translators.
*/

#include "xgpu.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

void xgpu_text_append(struct xgpu_text *text, const char *format, ...)
{
	va_list arguments;
	int needed;

	for (;;)
	{
		va_start(arguments, format);
		needed = vsnprintf(text->buffer ? text->buffer + text->length : NULL,
			text->buffer ? text->capacity - text->length : 0, format, arguments);
		va_end(arguments);
		if (text->buffer && text->length + (uint32_t)needed < text->capacity)
		{
			text->length += (uint32_t)needed;
			return;
		}
		text->capacity = (text->capacity + (uint32_t)needed + 1) * 2;
		text->buffer = realloc(text->buffer, text->capacity);
	}
}
