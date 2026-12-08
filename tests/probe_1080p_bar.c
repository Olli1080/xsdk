#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>

#include "bar_scene.h"
#include "tiled_index.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/xam.h"

// The 1080p Guide check's bar showed steps and the screen artifacts at the top: are they in the front buffer, there
// only while the bar moves, or there at 1280x720 too? A on controller 1 stops and starts the bar; a stopped frame is
// read back whole, and the log says which columns hold the bar on which rows, and what is neither bar nor background. Y
// switches between 1920x1080 and 1280x720. Back ends it, as do three minutes without a button.

enum {
	BUFFERS = 3,
	SWAP_INTERVAL = 1,
	BAR_ARGB = 0xFF00FFFF,
	// bar_scene.c's background.
	CLEAR_ARGB = 0xFF202020,
	BEGIN_TIMEOUT_MS = 5000,
	// Where the stopped bar stands: the frame whose bar starts at column 320 of 1280.
	BAR_POSITIONS = 160,
	STOPPED_POSITION = 40,
	IDLE_FRAMES = 3 * 60 * 60,
	MAX_RANGES_LOGGED = 24,
	MAX_OTHERS_LOGGED = 8,
};

#define STORE_CLIENT "hdd:/Apps/xbstore/xbstore.xex"

// A row's bar pixels: how many, the first and the last.
typedef struct {
	uint32_t count;
	uint32_t first;
	uint32_t last;
} Row;

static void log_range(uint32_t top, uint32_t bottom, const Row *row)
{
	if (row->count)
		xsdk_log_write("bar: rows %u to %u: columns %u to %u, %u pixels", (unsigned)top, (unsigned)bottom,
			(unsigned)row->first, (unsigned)row->last, (unsigned)row->count);
	else
		xsdk_log_write("bar: rows %u to %u: no bar", (unsigned)top, (unsigned)bottom);
}

// Reads the whole frame: rows with the same bar are logged as one range.
static void read_frame(volatile const uint32_t *pixels, uint32_t width, uint32_t height)
{
	const uint32_t bar = __builtin_bswap32(BAR_ARGB);
	const uint32_t clear = __builtin_bswap32(CLEAR_ARGB);
	Row range = { 0 };
	uint32_t top = 0;
	uint32_t ranges = 0;
	uint32_t others = 0;
	for (uint32_t y = 0; y < height; y++) {
		Row row = { 0 };
		for (uint32_t x = 0; x < width; x++) {
			const uint32_t held = pixels[tiled_index(x, y, width)];
			if (held == bar) {
				if (!row.count)
					row.first = x;
				row.last = x;
				row.count++;
			} else if (held != clear) {
				if (others < MAX_OTHERS_LOGGED)
					xsdk_log_write("bar: pixel (%u, %u) held %08X", (unsigned)x, (unsigned)y, (unsigned)held);
				others++;
			}
		}
		if (y && (row.count != range.count || row.first != range.first || row.last != range.last)) {
			if (ranges++ < MAX_RANGES_LOGGED)
				log_range(top, y - 1, &range);
			top = y;
		}
		range = row;
	}
	log_range(top, height - 1, &range);
	xsdk_log_write("bar: %ux%u read: %u ranges of rows, %u pixels neither bar nor background", (unsigned)width,
		(unsigned)height, (unsigned)(ranges + 1), (unsigned)others);
}

// Presents in one mode until Y or Back, or the idle time runs out. Returns whether to go on in the other mode.
static bool run_mode(BarScene *scene, XsdkDisplayMode mode, uint16_t *held)
{
	uint32_t width = 0;
	uint32_t height = 0;
	const NTSTATUS status = xsdk_present_open(mode, BUFFERS, SWAP_INTERVAL, &width, &height);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("bar: xsdk_present_open failed: 0x%08X", (unsigned)status);
		return false;
	}
	scene->full = width != BAR_FRAME_WIDTH;
	xsdk_gpu_set_resolve_clears(true, !scene->full);
	xsdk_log_write("bar: presenting %ux%u, the bar moving", (unsigned)width, (unsigned)height);
	bool other_mode = false;
	bool moving = true;
	uint32_t frame = 0;
	uint32_t stopped_frames = 0;
	for (uint32_t idle = 0; idle < IDLE_FRAMES; idle++) {
		uint32_t address;
		if (!NT_SUCCESS(xsdk_present_begin(&address, BEGIN_TIMEOUT_MS))) {
			xsdk_log_write("bar: no buffer came off screen");
			break;
		}
		// By now this buffer holds the stopped frame.
		if (!moving && stopped_frames == BUFFERS)
			read_frame(xsdk_present_pixels(address), width, height);
		bar_scene_draw(scene, frame, address);
		xsdk_present_end();
		if (moving)
			frame++;
		else
			stopped_frames++;
		INPUT_STATE input;
		const bool pad = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
		const uint16_t buttons = pad ? input.gamepad.buttons : 0;
		const uint16_t pressed = buttons & (uint16_t)~*held;
		*held = buttons;
		if (buttons)
			idle = 0;
		if (pressed & INPUT_GAMEPAD_BACK)
			break;
		if (pressed & INPUT_GAMEPAD_Y) {
			other_mode = true;
			break;
		}
		if (pressed & INPUT_GAMEPAD_A) {
			moving = !moving;
			stopped_frames = 0;
			if (!moving)
				frame = frame - frame % BAR_POSITIONS + STOPPED_POSITION;
			xsdk_log_write("bar: %s", moving ? "moving" : "stopped");
		}
	}
	XsdkPresentStats stats;
	xsdk_present_stats(&stats);
	xsdk_log_write("bar: %ux%u: %u flips, %u missed, %u late, the first at line %u", (unsigned)width, (unsigned)height,
		(unsigned)stats.flips, (unsigned)stats.missed, (unsigned)stats.late, (unsigned)stats.first_late_line);
	xsdk_present_close();
	xsdk_gpu_set_resolve_clears(true, true);
	return other_mode;
}

int main(void)
{
	xsdk_log_write("bar: A stops the bar, Y switches 1920x1080 and 1280x720, Back ends");
	BarScene scene;
	if (!NT_SUCCESS(xsdk_gpu_open()) || !bar_scene_open(&scene, BAR_ARGB)) {
		xsdk_log_write("bar: no GPU or no scene");
		return 1;
	}
	XsdkDisplayMode mode = XSDK_DISPLAY_1080P;
	uint16_t held = 0;
	while (run_mode(&scene, mode, &held))
		mode = mode == XSDK_DISPLAY_1080P ? XSDK_DISPLAY_720P : XSDK_DISPLAY_1080P;
	bar_scene_close(&scene);
	(void)xsdk_gpu_close();
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, NULL, 0);
	xsdk_log_write("bar: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
