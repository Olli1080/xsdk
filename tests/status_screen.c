#include "status_screen.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"
#include "xsdk/thread.h"

// See status_screen.h. The colours are the XbStore client's (xex-client/src/theme.h), as 0xAARRGGBB.

enum {
	BUFFERS = 3,
	SWAP_INTERVAL = 1,
	BEGIN_TIMEOUT_MS = 2000,
	MARGIN = 64,
	LINE_CHARS = 118,
	NAME_MAX = 160,
	FAILED_SHOWN = 12,
	// Frames closer than this are skipped, but for a group, a failure and the last one.
	REDRAW_MS = 100,
	BAR_CELLS = 56,
	COLOUR_BACKGROUND = 0xFF202020,
	COLOUR_ACCENT = 0xFF00A3A3,
	COLOUR_TRACK = 0xFF3C3C3C,
	COLOUR_SUCCESS = 0xFF2ECC71,
	COLOUR_ERROR = 0xFFFF0000,
	COLOUR_WHITE = 0xFFFFFFFF,
	COLOUR_DIM = 0xFF999999,
	FULL_BLOCK_UTF8_BYTES = 3,
};

typedef struct {
	bool open;
	pthread_t owner;
	uint32_t width;
	uint32_t height;
	char title[64];
	char group[64];
	unsigned group_index;
	unsigned group_count;
	unsigned passed;
	unsigned failed;
	char last[NAME_MAX];
	char failures[FAILED_SHOWN][NAME_MAX];
	unsigned failure_next;
	char note[NAME_MAX];
	double note_fraction;
	uint64_t started_ms;
	uint64_t drawn_ms;
} Screen;

static Screen screen;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
// What status_run's checks run on, and its result.
static struct {
	int (*body)(void *);
	void *context;
	int result;
	bool done;
} run;

static uint64_t now_ms(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

static void copy(char *to, size_t size, const char *from)
{
	snprintf(to, size, "%s", from ? from : "");
}

// A bar of full blocks: `filled` of BAR_CELLS in the accent colour, the rest in the track's.
static void draw_bar(int32_t y, double fraction)
{
	char full[BAR_CELLS * FULL_BLOCK_UTF8_BYTES + 1];
	const unsigned filled = fraction <= 0 ? 0 : fraction >= 1 ? BAR_CELLS : (unsigned)(fraction * BAR_CELLS);
	size_t at = 0;
	for (unsigned i = 0; i < BAR_CELLS; i++) {
		memcpy(full + at, "\xE2\x96\x88", FULL_BLOCK_UTF8_BYTES);
		at += FULL_BLOCK_UTF8_BYTES;
	}
	full[at] = 0;
	xsdk_text_draw(MARGIN, y, 2, COLOUR_TRACK, full);
	if (filled) {
		full[filled * FULL_BLOCK_UTF8_BYTES] = 0;
		xsdk_text_draw(MARGIN, y, 2, COLOUR_ACCENT, full);
	}
}

static void draw_frame(const Screen *s, uint32_t address)
{
	char line[NAME_MAX + 32];
	xsdk_gpu_set_target(s->width, s->height);
	xsdk_text_draw(MARGIN, MARGIN, 3, COLOUR_WHITE, s->title);

	snprintf(line, sizeof line, "Running: %s", s->group[0] ? s->group : "starting");
	xsdk_text_draw(MARGIN, MARGIN + 80, 2, COLOUR_ACCENT, line);
	if (s->group_count) {
		snprintf(line, sizeof line, "%u / %u", s->group_index + 1, s->group_count);
		uint32_t width = 0;
		uint32_t height = 0;
		xsdk_text_measure(line, 2, &width, &height);
		xsdk_text_draw((int32_t)s->width - MARGIN - (int32_t)width, MARGIN + 80, 2, COLOUR_DIM, line);
		draw_bar(MARGIN + 130, (double)s->group_index / s->group_count);
	}

	snprintf(line, sizeof line, "%u passed", s->passed);
	xsdk_text_draw(MARGIN, MARGIN + 190, 2, COLOUR_SUCCESS, line);
	uint32_t passed_width = 0;
	uint32_t height = 0;
	xsdk_text_measure(line, 2, &passed_width, &height);
	snprintf(line, sizeof line, "%u failed", s->failed);
	xsdk_text_draw(MARGIN + (int32_t)passed_width + 40, MARGIN + 190, 2, s->failed ? COLOUR_ERROR : COLOUR_DIM, line);
	const uint64_t seconds = (now_ms() - s->started_ms) / 1000;
	snprintf(line, sizeof line, "%u:%02u", (unsigned)(seconds / 60), (unsigned)(seconds % 60));
	uint32_t elapsed_width = 0;
	xsdk_text_measure(line, 2, &elapsed_width, &height);
	xsdk_text_draw((int32_t)s->width - MARGIN - (int32_t)elapsed_width, MARGIN + 190, 2, COLOUR_DIM, line);

	int32_t y = MARGIN + 240;
	if (s->note[0]) {
		xsdk_text_draw(MARGIN, y, 2, COLOUR_WHITE, s->note);
		y += 40;
		if (s->note_fraction >= 0) {
			draw_bar(y, s->note_fraction);
			y += 50;
		}
	}
	snprintf(line, sizeof line, "%.*s", LINE_CHARS, s->last);
	xsdk_text_draw(MARGIN, y, 1, COLOUR_DIM, line);
	y += 36;
	for (unsigned i = 0; i < FAILED_SHOWN; i++) {
		// The newest last: the ring starts after the one written last.
		const char *failure = s->failures[(s->failure_next + i) % FAILED_SHOWN];
		if (!failure[0])
			continue;
		snprintf(line, sizeof line, "FAIL %.*s", LINE_CHARS - 5, failure);
		xsdk_text_draw(MARGIN, y, 1, COLOUR_ERROR, line);
		y += 24;
	}
	xsdk_gpu_resolve(address, s->width, s->height, COLOUR_BACKGROUND);
}

// One frame of `s` now.
static NTSTATUS redraw(const Screen *s)
{
	uint32_t address = 0;
	const NTSTATUS status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
	if (!NT_SUCCESS(status))
		return status;
	draw_frame(s, address);
	xsdk_present_end();
	return STATUS_SUCCESS;
}

// Draws one frame if the caller is the opening thread and the last frame is old enough, or `force`. Holds the lock.
static void draw(bool force)
{
	if (!screen.open || !pthread_equal(pthread_self(), screen.owner))
		return;
	const uint64_t now = now_ms();
	if (!force && now - screen.drawn_ms < REDRAW_MS)
		return;
	if (NT_SUCCESS(redraw(&screen)))
		screen.drawn_ms = now;
}

bool status_open(const char *title)
{
	if (screen.open)
		return true;
	memset(&screen, 0, sizeof screen);
	copy(screen.title, sizeof screen.title, title);
	screen.note_fraction = -1;
	if (!NT_SUCCESS(xsdk_gpu_open()))
		return false;
	if (!NT_SUCCESS(xsdk_text_open())) {
		(void)xsdk_gpu_close();
		return false;
	}
	if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &screen.width, &screen.height))) {
		xsdk_text_close();
		(void)xsdk_gpu_close();
		return false;
	}
	screen.owner = pthread_self();
	screen.started_ms = now_ms();
	screen.open = true;
	pthread_mutex_lock(&lock);
	draw(true);
	pthread_mutex_unlock(&lock);
	return true;
}

void status_group(const char *name, unsigned index, unsigned count)
{
	pthread_mutex_lock(&lock);
	copy(screen.group, sizeof screen.group, name);
	screen.group_index = index;
	screen.group_count = count;
	screen.note[0] = 0;
	screen.note_fraction = -1;
	draw(true);
	pthread_mutex_unlock(&lock);
}

void status_check(const char *name, bool passed)
{
	pthread_mutex_lock(&lock);
	if (passed) {
		screen.passed++;
	} else {
		screen.failed++;
		copy(screen.failures[screen.failure_next], NAME_MAX, name);
		screen.failure_next = (screen.failure_next + 1) % FAILED_SHOWN;
	}
	snprintf(screen.last, sizeof screen.last, "%s %s", passed ? "ok  " : "FAIL", name ? name : "");
	draw(!passed);
	pthread_mutex_unlock(&lock);
}

void status_note(const char *text, double fraction)
{
	pthread_mutex_lock(&lock);
	copy(screen.note, sizeof screen.note, text);
	screen.note_fraction = fraction;
	draw(false);
	pthread_mutex_unlock(&lock);
}

void status_close(void)
{
	pthread_mutex_lock(&lock);
	if (!screen.open) {
		pthread_mutex_unlock(&lock);
		return;
	}
	if (pthread_equal(pthread_self(), screen.owner)) {
		screen.group_index = screen.group_count ? screen.group_count - 1 : 0;
		draw(true);
	}
	screen.open = false;
	pthread_mutex_unlock(&lock);
	xsdk_present_close();
	xsdk_text_close();
	(void)xsdk_gpu_close();
}

static void *run_body(void *unused)
{
	(void)unused;
	run.result = run.body(run.context);
	__atomic_store_n(&run.done, true, __ATOMIC_RELEASE);
	return NULL;
}

int status_run(const char *title, int (*body)(void *), void *context)
{
	if (!status_open(title))
		return body(context);
	run.body = body;
	run.context = context;
	run.result = 0;
	run.done = false;
	pthread_t worker;
	if (pthread_create(&worker, NULL, run_body, NULL) != 0) {
		xsdk_log_write("status: the checks' thread wasn't made, they run on this one");
		const int result = body(context);
		status_close();
		return result;
	}
	// A frame every REDRAW_MS from a copy of the state, so a check that takes seconds, or a call that waits for the
	// lock, never holds the clock back and the checks never wait for a frame.
	while (!__atomic_load_n(&run.done, __ATOMIC_ACQUIRE)) {
		(void)xsdk_thread_sleep(REDRAW_MS);
		pthread_mutex_lock(&lock);
		const Screen copy = screen;
		pthread_mutex_unlock(&lock);
		if (NT_SUCCESS(redraw(&copy))) {
			pthread_mutex_lock(&lock);
			screen.drawn_ms = now_ms();
			pthread_mutex_unlock(&lock);
		}
	}
	(void)pthread_join(worker, NULL);
	status_close();
	return run.result;
}
