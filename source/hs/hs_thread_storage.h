#ifndef HALO_HS_THREAD_STORAGE_H
#define HALO_HS_THREAD_STORAGE_H

#include "../cseries/cseries.h"

/* Private layout shared by the interpreter and its checkpoint adapters. */
enum
{
	_hs_thread_type_script = 0,
	_hs_thread_type_global_initialize,
	_hs_thread_type_console_command,
	NUMBER_OF_HS_THREAD_TYPES,
};

enum
{
#ifdef HALO_64BIT
	/* doubled: stack frames hold two native pointers; and doubled again
	for Halo PC's maps, whose scripts run deeper than the Xbox's (Halo
	Kart's), which Halo PC's engine let them */
	HS_THREAD_STACK_SIZE = 0x800
#else
	HS_THREAD_STACK_SIZE = 0x200
#endif
};

struct hs_stack_frame
{
	struct hs_stack_frame *previous;
	int32_t expression_index;
	void *result;
	short size;
	byte data[2];
};

struct hs_thread_datum
{
	short identifier;
	byte type;
	byte flags;
	int32_t script_index;
	int32_t sleep_until;
	int32_t previous_sleep_until;
	struct hs_stack_frame *stack;
	int32_t result;
	/* sized by the limit the stack checks allow: with 0x200 here, a 64-bit
	   script deeper than 0x200 bytes wrote over the next thread's datum */
	byte stack_data[HS_THREAD_STACK_SIZE];
};

extern struct data_array *hs_thread_data;

#endif
