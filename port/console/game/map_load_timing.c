/*
MAP_LOAD_TIMING.C

Where a console's map load spends its time (map_load_timing.h), in the log
as "map load: <map>: ..." lines (port.txt on the Xbox 360). A load's lines:

  map load: bloodgulch: asked; not in a cache file
  map load: bloodgulch: copying into cache file 3 (43290 KB)
  map load: bloodgulch: copied in 2345 ms: read 22042 KB in 210 ms, unpacked in 1500 ms,
    wrote 43290 KB in 600 ms, waited 0 ms
  map load: bloodgulch: loading screen: 2400 ms (reads: none)
  map load: bloodgulch: scenario: 380 ms (reads: 2 for 8764 KB, 95 ms)
  map load: bloodgulch: started: 120 ms (reads: 31 for 2210 KB, 40 ms)
  map load: bloodgulch: first frame 2950 ms after it was asked for (loading screen 2400, scenario 380,
    started 120, the rest 50)
  map load: bloodgulch: the first 10 s of play: 214 reads for 13410 KB, 410 ms (88 the game waited for, 120 ms)

Counters and a clock only; nothing in the load changes.
*/

#include "cseries.h"
#include "cseries/cseries_windows.h"

#ifdef HALO_CONSOLE_LOAD_TIMING

#include <string.h>

#include "map_load_timing.h"

void platform_log(const char *format, ...);
#ifdef HALO_CONSOLE_COPY_OVERLAP
/* (port/linux/src/xbox_files.c: the copy's threads' time at the drive) */
void platform_file_copy_times(uint32_t *read_milliseconds, uint32_t *write_milliseconds);
#endif

enum
{
	_timing_idle,
	/* asked for, until the scenario is loaded */
	_timing_loading,
	/* the scenario loaded: its first frame is the next */
	_timing_first_frame,
	/* the first seconds of play */
	_timing_playing,

	PLAY_SECONDS = 10,
};

struct map_load_reads
{
	uint32_t count;
	unsigned long long bytes;
	long long ticks;
	uint32_t waited_count;
	long long waited_ticks;
};

static struct
{
	int state;
	char name[64];
	long long frequency;
	long long asked;
	long long step_start;
	long long play_start;
	uint32_t loading_screen_ms;
	uint32_t scenario_ms;
	uint32_t started_ms;
	/* the reads when the step began */
	struct map_load_reads step_reads;
	struct map_load_reads play_reads;
} timing;

/* (added to by the cache file thread alone, read by the game's) */
static volatile struct map_load_reads reads;

long long map_load_timing_now(
	void)
{
	LARGE_INTEGER now;

	QueryPerformanceCounter(&now);

	return now.QuadPart;
}

static uint32_t ticks_ms(
	long long ticks)
{
	if (!timing.frequency)
	{
		LARGE_INTEGER frequency;

		QueryPerformanceFrequency(&frequency);
		timing.frequency = frequency.QuadPart > 0 ? frequency.QuadPart : 1;
	}

	return ticks > 0 ? (uint32_t)(ticks * 1000 / timing.frequency) : 0;
}

static void reads_now(
	struct map_load_reads *result)
{
	result->count = reads.count;
	result->bytes = reads.bytes;
	result->ticks = reads.ticks;
	result->waited_count = reads.waited_count;
	result->waited_ticks = reads.waited_ticks;
}

/* the reads since since, in text */
static void reads_text(
	const struct map_load_reads *since,
	char *text,
	size_t size)
{
	struct map_load_reads now;

	reads_now(&now);
	if (now.count == since->count)
	{
		snprintf(text, size, "reads: none");
		return;
	}
	snprintf(text, size, "reads: %u for %u KB, %u ms",
		now.count - since->count,
		(uint32_t)((now.bytes - since->bytes) / 1024),
		ticks_ms(now.ticks - since->ticks));
}

void map_load_timing_begin(
	const char *map_name,
	int in_cache_file)
{
	const char *name = map_name;
	const char *slash;

	/* (the map's own name, without its path) */
	while ((slash = strpbrk(name, "\\/")) != NULL)
		name = slash + 1;
	memset(timing.name, 0, sizeof(timing.name));
	strncpy(timing.name, name, sizeof(timing.name) - 1);
	timing.state = _timing_loading;
	timing.asked = map_load_timing_now();
	timing.step_start = timing.asked;
	timing.loading_screen_ms = 0;
	timing.scenario_ms = 0;
	timing.started_ms = 0;
	reads_now(&timing.step_reads);
	platform_log("map load: %s: asked; %s", timing.name,
		in_cache_file ? "in a cache file already: no copy" : "not in a cache file");
}

void map_load_timing_copy_begin(
	const char *map_name,
	short slot,
	int32_t size)
{
	const char *name = map_name;
	const char *slash;

	while ((slash = strpbrk(name, "\\/")) != NULL)
		name = slash + 1;
	platform_log("map load: %s: copying into cache file %d (%d KB)", name, (int)slot, size / 1024);
}

void map_load_timing_copy_end(
	int32_t read_bytes,
	int32_t written_bytes,
	uint32_t total_ms,
	uint32_t read_ms,
	uint32_t unpack_ms,
	uint32_t write_ms,
	uint32_t waited_ms,
	int failed)
{
	const char *name = timing.state == _timing_loading ? timing.name : "(a copy ahead)";

	/* (the copy's thread: the name is the one being loaded, or the
	background copy's, which has no load of its own) */
#ifdef HALO_CONSOLE_COPY_OVERLAP
	/* (its reads and writes on threads of their own: what the copy waited
	for them, and how long the drive took) */
	uint32_t drive_read_ms;
	uint32_t drive_write_ms;

	platform_file_copy_times(&drive_read_ms, &drive_write_ms);
	platform_log("map load: %s: %s in %u ms: unpacked in %u ms; read %d KB (the drive %u ms, waited %u ms), "
		"wrote %d KB (the drive %u ms, waited %u ms), waited %u ms more",
		name, failed ? "copy failed" : "copied", total_ms, unpack_ms,
		read_bytes / 1024, drive_read_ms, read_ms, written_bytes / 1024, drive_write_ms, write_ms, waited_ms);
#else
	platform_log("map load: %s: %s in %u ms: read %d KB in %u ms, unpacked in %u ms, "
		"wrote %d KB in %u ms, waited %u ms",
		name, failed ? "copy failed" : "copied",
		total_ms, read_bytes / 1024, read_ms, unpack_ms, written_bytes / 1024, write_ms, waited_ms);
#endif
}

void map_load_timing_step(
	const char *step)
{
	long long now;
	uint32_t ms;
	char text[96];

	if (timing.state != _timing_loading && timing.state != _timing_first_frame)
		return;
	now = map_load_timing_now();
	ms = ticks_ms(now - timing.step_start);
	reads_text(&timing.step_reads, text, sizeof(text));
	platform_log("map load: %s: %s: %u ms (%s)", timing.name, step, ms, text);
	if (!strcmp(step, "loading screen"))
	{
		timing.loading_screen_ms = ms;
	}
	else if (!strcmp(step, "scenario"))
	{
		timing.scenario_ms = ms;
		timing.state = _timing_first_frame;
	}
	else
	{
		timing.started_ms += ms;
	}
	timing.step_start = now;
	reads_now(&timing.step_reads);
}

void map_load_timing_read(
	uint32_t bytes,
	long long ticks,
	int blocking)
{
	reads.count++;
	reads.bytes += bytes;
	reads.ticks += ticks;
	if (blocking)
	{
		reads.waited_count++;
		reads.waited_ticks += ticks;
	}
}

void map_load_timing_frame(
	void)
{
	long long now;

	if (timing.state == _timing_first_frame)
	{
		uint32_t total;
		uint32_t steps;

		now = map_load_timing_now();
		total = ticks_ms(now - timing.asked);
		steps = timing.loading_screen_ms + timing.scenario_ms + timing.started_ms;
		platform_log("map load: %s: first frame %u ms after it was asked for (loading screen %u, scenario %u, "
			"started %u, the rest %u)", timing.name, total, timing.loading_screen_ms, timing.scenario_ms,
			timing.started_ms, steps < total ? total - steps : 0);
		timing.state = _timing_playing;
		timing.play_start = now;
		reads_now(&timing.play_reads);
	}
	else if (timing.state == _timing_playing)
	{
		now = map_load_timing_now();
		if (ticks_ms(now - timing.play_start) >= PLAY_SECONDS * 1000)
		{
			struct map_load_reads now_reads;

			reads_now(&now_reads);
			platform_log("map load: %s: the first %d s of play: %u reads for %u KB, %u ms (%u the game waited "
				"for, %u ms)", timing.name, (int)PLAY_SECONDS,
				now_reads.count - timing.play_reads.count,
				(uint32_t)((now_reads.bytes - timing.play_reads.bytes) / 1024),
				ticks_ms(now_reads.ticks - timing.play_reads.ticks),
				now_reads.waited_count - timing.play_reads.waited_count,
				ticks_ms(now_reads.waited_ticks - timing.play_reads.waited_ticks));
			timing.state = _timing_idle;
		}
	}
}

#endif
