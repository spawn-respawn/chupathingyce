/*
GUEST_MEMORY_WATCH.C

Guest memory write tracking (port/linux/src/memory_watch.c's interface).
Page protection faults are delivered to the host, which owns signal
handling in the Android process, so the tracking itself lives there
(port/android/host/host_memory.c).
*/

#include "platform.h"
#include "guest_host.h"

void memory_watch_initialize(void)
{
	host_memory_watch_initialize();
}

void memory_watch_protect(uint32_t address, uint32_t size)
{
	host_memory_watch_protect(address, size);
}

uint32_t memory_watch_generation(uint32_t address, uint32_t size)
{
	return host_memory_watch_generation(address, size);
}

uint32_t memory_watch_serial(void)
{
	return host_memory_watch_serial();
}

void memory_watch_prepare_write(void *address, uint32_t size)
{
	host_memory_watch_prepare_write((unsigned int)address, size);
}

void memory_watch_forget(void *address, uint32_t size)
{
	host_memory_watch_forget((unsigned int)address, size);
}
