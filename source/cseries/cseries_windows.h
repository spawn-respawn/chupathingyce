/*
CSERIES_WINDOWS.H
*/

#ifndef __CSERIES_WINDOWS_H
#define __CSERIES_WINDOWS_H
#include <stdint.h>
#pragma once

/* ---------- includes */

#define DEBUG_KEYBOARD
#include <xtl.h>
#include <xbdm.h>

/* ---------- prototypes/CSERIES_WINDOWS.C */

void display_debug_string(
	const char *string);
void system_unique_identifier_get(
	void *identifier);
int32_t system_unique_identifiers_equal(
	const void *identifier1,
	const void *identifier2);
uint32_t system_milliseconds(
	void);
uint32_t system_seconds(
	void);
void system_get_user_name(
	char *user_name,
	short maximum_length);
void *system_calloc(
	int32_t count,
	int32_t size);
void *system_malloc(
	int32_t size);
void system_free(
	void *pointer);
void *system_realloc(
	void *pointer,
	int32_t size);
uint32_t system_get_used_memory_size(
	void *pointer);
struct system_memory_information
{
	int32_t free;
	int32_t total;
};
void system_memory_information_get(
	struct system_memory_information *information);
void system_show_wait_cursor(
	const char *file,
	int32_t line);
void system_alert(
	void);
void system_kill_screen_saver(
	void);

int32_t generic_exception_filter(
	uint32_t exception_code,
	PEXCEPTION_POINTERS exception_information);

/* ---------- prototypes/STACK_WALK_WINDOWS.C */

int32_t stack_walk_global_function_offset(
	void);
void stack_walk_disregard_symbol_names(
	boolean disregard);
void stack_walk_initialize(
	void);
void stack_walk_dispose(
	void);
void stack_walk(
	short levels_to_ignore);
void stack_walk_with_context(
	FILE *error_stream,
	short levels_to_ignore,
	CONTEXT *context_pointer);

#endif // __CSERIES_WINDOWS_H
