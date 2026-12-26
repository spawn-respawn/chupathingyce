/*
GUEST_START.C

Entry point of the guest image. The host maps the image, fills in its
import table and calls __guest_start on the main thread, already running on
a stack in guest memory. This sets up musl (thread pointer, environment,
page size), runs the image's constructors and calls the game's main().
*/

#include <limits.h>
#ifndef NGROUPS_MAX
#define NGROUPS_MAX 65536
#endif
#include "pthread_impl.h"
#if defined(__MACH__)
#include "../../include/halo_android_abi.h"
#else
#include "libc.h"
#include "../../include/halo_android_abi.h"
#endif

#include <stdlib.h>

extern char __guest_image_end[];
extern unsigned long long __host_import_table[];
extern const char __host_import_names[];
extern const unsigned int __host_import_count;
extern void (*__guest_init_start[])(void);
extern void (*__guest_init_end[])(void);

#if UINTPTR_MAX > UINT32_MAX
/* The host language server checks this 32-bit guest unit with 64-bit ABI. */
#define GUEST_ADDR(symbol) 0u
#else
#define GUEST_ADDR(symbol) ((uint32_t)(uintptr_t)(symbol))
#endif
#define GUEST_PTR(type, value) ((type)(uintptr_t)(value))

#if defined(__MACH__)
/* The guest uses musl's libc state; keep host syntax checks self-contained. */
static struct { size_t page_size; size_t *auxv; } libc;
#endif

void __guest_start(const struct halo_guest_boot *boot);
void __guest_thread_start(unsigned int thread);
unsigned int __guest_thread_attach(void);
void __guest_thread_initialize_main(void);

extern char **__environ;

#ifdef HALO_WINDOW_REBASE
/* where the host put the Xbox memory window, and how large it is
(port/linux/src/xbox_memory.c; source/cseries/xbox_address.h) */
extern uint32_t platform_contiguous_base;
extern uint32_t platform_contiguous_size;
#endif

__attribute__((section("__TEXT,__guest_header"), used))
const struct halo_guest_header __guest_header =
{
	HALO_GUEST_MAGIC,
	HALO_GUEST_ABI_VERSION,
	GUEST_ADDR(__guest_image_end),
	GUEST_ADDR(__host_import_table),
	GUEST_ADDR(__host_import_names),
	GUEST_ADDR(&__host_import_count),
	GUEST_ADDR(__guest_start),
	GUEST_ADDR(__guest_thread_start),
	GUEST_ADDR(__guest_thread_attach),
	GUEST_ADDR(__guest_init_start),
	GUEST_ADDR(__guest_init_end),
};

/* the game's entry point (source/main/main.c) */
extern int main(int argc, char **argv);

void __guest_start(const struct halo_guest_boot *boot)
{
	void (**constructor)(void);
	int result;

	libc.page_size = boot->page_size;
	libc.auxv = (size_t *)(uintptr_t)"\0\0\0\0\0\0\0";
	__environ = GUEST_PTR(char **, boot->environment);
#ifdef HALO_WINDOW_REBASE
	/* before the constructors: the platform layer's reserves the window */
	platform_contiguous_base = boot->contiguous_base;
	platform_contiguous_size = boot->contiguous_size;
#endif
	__guest_thread_initialize_main();

	for (constructor = __guest_init_start; constructor < __guest_init_end; constructor++)
		(*constructor)();

	result = main((int)boot->argc, GUEST_PTR(char **, boot->argv));
	exit(result);
}
