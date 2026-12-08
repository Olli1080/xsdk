#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include "bar_scene.h"
#include "gpu_private.h"
#include "log_image.h"
#include "tiled_index.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/xam.h"

// The Guide over a 1920x1080 frame drew garbled copies of itself at the top of its surface, moving with its selection;
// over 1280x720 it didn't. The guess: XAM leaves its own picture in eDRAM's first tiles, where the 1920x1080 frame
// starts, so the title's next frame holds it and XAM draws it under the Guide again. Each opening of the Guide tries a
// place for the frame: from tile 0, and from tile 416, the last 1632 of eDRAM's 2048. Open the Guide for five seconds
// and close it, twice. The front buffer and XAM's surface of each then go into the log as pictures.

enum {
	BUFFERS = 3,
	SWAP_INTERVAL = 1,
	BAR_ARGB = 0xFF00FFFF,
	BEGIN_TIMEOUT_MS = 5000,
	GPU_TIMEOUT_MS = 1000,
	// Frames of XAM's in a row before the pictures are copied, four seconds.
	COPY_AFTER_FRAMES = 240,
	IDLE_FRAMES = 5 * 60 * 60,
	FULL_WIDTH = 1920,
	FULL_HEIGHT = 1080,
	PLACES = 2,
	PICTURES = 2 * PLACES,
};

static const uint32_t color_tiles[PLACES] = { 0, 416 };
// A front buffer and XAM's surface for each place.
static const char *const names[PICTURES] = { "front-from-tile-0", "guide-from-tile-0", "front-from-tile-416",
	"guide-from-tile-416" };

#define STORE_CLIENT "hdd:/Apps/xbstore/xbstore.xex"

// A picture as copied, row by row.
typedef struct {
	uint32_t *pixels;
	uint32_t width;
	uint32_t height;
} Copy;

static uint32_t copy_rgb(const void *context, uint32_t x, uint32_t y)
{
	const Copy *const copy = context;
	return __builtin_bswap32(copy->pixels[y * copy->width + x]) & 0xFFFFFF;
}

static void copy_picture(volatile const uint32_t *pixels, uint32_t width, uint32_t height, uint32_t pitch, Copy *copy)
{
	free(copy->pixels);
	*copy = (Copy){ .width = width, .height = height };
	copy->pixels = malloc((size_t)width * height * 4);
	if (!copy->pixels) {
		xsdk_log_write("guide: no memory to copy %ux%u", (unsigned)width, (unsigned)height);
		return;
	}
	for (uint32_t y = 0; y < height; y++) {
		for (uint32_t x = 0; x < width; x++)
			copy->pixels[y * width + x] = pixels[tiled_index(x, y, pitch)];
	}
	xsdk_log_write("guide: %ux%u, pitch %u, copied", (unsigned)width, (unsigned)height, (unsigned)pitch);
}

// Presents until Back, the last place's opening has closed, or the idle time runs out.
static void run(BarScene *scene, Copy *copies)
{
	uint32_t width = 0;
	uint32_t height = 0;
	const NTSTATUS status = xsdk_present_open(XSDK_DISPLAY_1080P, BUFFERS, SWAP_INTERVAL, &width, &height);
	if (!NT_SUCCESS(status) || width != FULL_WIDTH || height != FULL_HEIGHT) {
		xsdk_log_write(
			"guide: no 1920x1080 present: 0x%08X, %ux%u", (unsigned)status, (unsigned)width, (unsigned)height);
		return;
	}
	scene->full = true;
	xsdk_gpu_set_resolve_clears(true, false);
	uint32_t place = 0;
	uint32_t system_frames = 0;
	uint32_t in_a_row = 0;
	uint32_t frame = 0;
	bool copied = false;
	uint16_t held = 0;
	xsdk_log_write("guide: from tile %u: open the Guide", (unsigned)color_tiles[place]);
	for (uint32_t idle = 0; idle < IDLE_FRAMES && place < PLACES; idle++) {
		uint32_t address;
		if (!NT_SUCCESS(xsdk_present_begin(&address, BEGIN_TIMEOUT_MS))) {
			xsdk_log_write("guide: no buffer came off screen");
			break;
		}
		scene->color_tile = color_tiles[place];
		bar_scene_draw(scene, frame++, address);
		xsdk_present_end();
		XsdkPresentStats stats;
		xsdk_present_stats(&stats);
		in_a_row = stats.system_frames != system_frames ? in_a_row + 1 : 0;
		system_frames = stats.system_frames;
		if (in_a_row == COPY_AFTER_FRAMES) {
			if (NT_SUCCESS(xsdk_gpu_wait(xsdk_gpu_fence(), GPU_TIMEOUT_MS))) {
				const GpuSurface surface = xsdk_present_system_surface();
				copy_picture(xsdk_present_pixels(address), width, height, width, &copies[2 * place]);
				copy_picture(surface.pixels, surface.width, surface.height, surface.pitch, &copies[2 * place + 1]);
			}
			copied = true;
		}
		// The Guide closed after its copies: on to the next place.
		if (copied && !in_a_row) {
			copied = false;
			place++;
			if (place < PLACES)
				xsdk_log_write("guide: from tile %u: open the Guide", (unsigned)color_tiles[place]);
		}
		INPUT_STATE input;
		const bool pad = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
		const uint16_t buttons = pad ? input.gamepad.buttons : 0;
		const uint16_t pressed = buttons & (uint16_t)~held;
		held = buttons;
		if (buttons)
			idle = 0;
		if (pressed & INPUT_GAMEPAD_BACK)
			break;
	}
	xsdk_present_close();
	xsdk_gpu_set_resolve_clears(true, true);
}

int main(void)
{
	xsdk_log_write("guide: open the Guide twice, five seconds each, then the pictures are sent");
	BarScene scene;
	if (!NT_SUCCESS(xsdk_gpu_open()) || !bar_scene_open(&scene, BAR_ARGB)) {
		xsdk_log_write("guide: no GPU or no scene");
		return 1;
	}
	Copy copies[PICTURES] = { 0 };
	run(&scene, copies);
	bar_scene_close(&scene);
	// The GPU is XAM's again before the pictures, which take a while with nothing shown.
	(void)xsdk_gpu_close();
	for (uint32_t i = 0; i < PICTURES; i++) {
		if (copies[i].pixels)
			log_image(names[i], copies[i].width, copies[i].height, copy_rgb, &copies[i]);
		free(copies[i].pixels);
	}
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, NULL, 0);
	xsdk_log_write("guide: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
