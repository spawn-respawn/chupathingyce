/* The stubs, for the builds with no decoder of their own: bink_ffmpeg.c
implements the SDK's own entry points behind the same HALO_BINK_FFMPEG the
build sets, and this file compiles to nothing when it is. */
#ifndef HALO_BINK_FFMPEG

/*
BINK_NULL.C

The Bink video SDK entry points bink_playback.c uses. There is no Bink
decoder in the native builds (the RAD SDK is proprietary), so BinkOpen reports that a movie cannot be
opened and the game skips it, exactly as it does for a missing movie file.

The prototypes match the declarations in bink_playback.c; the RAD SDK's
RADEXPLINK is __stdcall.
*/

#include "platform.h"

typedef void *(__stdcall *rad_memory_allocate_proc)(uint32_t size);
typedef void (__stdcall *rad_memory_free_proc)(void *memory);
typedef void *(__stdcall *bink_sound_system_open_proc)(uint32_t param);
typedef struct BINK *HBINK;

void __stdcall RADSetMemory(rad_memory_allocate_proc allocate, rad_memory_free_proc release)
{
	(void)allocate;
	(void)release;
}

void *__stdcall BinkOpenDirectSound(uint32_t param)
{
	(void)param;
	return NULL;
}

int32_t __stdcall BinkSetSoundSystem(bink_sound_system_open_proc open, uint32_t param)
{
	(void)open;
	(void)param;
	return 0;
}

void __stdcall BinkSetIOSize(uint32_t io_size)
{
	(void)io_size;
}

HBINK __stdcall BinkOpen(const char *name, uint32_t flags)
{
	(void)flags;
	/* (no movie at all: attract_mode.c has said so already) */
	if (name && name[0])
		platform_log("Bink video: skipping \"%s\" (this build has no movie decoder)", name);
	return NULL;
}

/* never reached without an open movie */

void __stdcall BinkClose(HBINK bink) { (void)bink; }
int32_t __stdcall BinkDoFrame(HBINK bink) { (void)bink; return 0; }
void __stdcall BinkNextFrame(HBINK bink) { (void)bink; }
int32_t __stdcall BinkWait(HBINK bink) { (void)bink; return 0; }

int32_t __stdcall BinkCopyToBuffer(HBINK bink, void *destination, int32_t destination_pitch,
	uint32_t destination_height, uint32_t destination_x, uint32_t destination_y,
	uint32_t flags)
{
	(void)bink; (void)destination; (void)destination_pitch; (void)destination_height;
	(void)destination_x; (void)destination_y; (void)flags;
	return 0;
}

void __stdcall BinkGetSummary(HBINK bink, void *summary) { (void)bink; (void)summary; }
void __stdcall BinkGetRealtime(HBINK bink, void *realtime, uint32_t frame_count) { (void)bink; (void)realtime; (void)frame_count; }

#endif /* !HALO_BINK_FFMPEG */
