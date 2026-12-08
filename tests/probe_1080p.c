#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include "gpu_private.h"
#include "log_image.h"
#include "tiled_index.h"
#include "xsdk/display.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"

// Can a title show 1920x1080 one to one on a 1080p output? First the GPU alone: a 1920x1080 colour target from eDRAM
// tile 0, cleared and resolved, every pixel read back. Then a picture the CPU draws, shown with the library's own plan
// for that size, which turns the scaler off; every frame goes through VdSwap. A on controller 1 switches between it and
// the same scene as a 1280x720 title would show it, each pixel the average of what it covers, through the scaler: the
// same sizes on screen, the squares grey at 1080p and blue at 720p. The patches are lines 1, 2 and 3 screen pixels
// wide, left to right, upright above and level below. White border and four coloured corners in view mean nothing is
// cut off, a round ring means nothing is stretched. Back ends it, as does three minutes without a button.

enum {
	WIDTH = 1920,
	HEIGHT = 1080,
	SMALL_WIDTH = 1280,
	SMALL_HEIGHT = 720,
	CORNER = 64,
	SQUARE = 120,
	RING_HALF_WIDTH = 2,
	PATCH = 200,
	PATCH_GAP = 40,
	PATCH_COLUMNS = 3,
	PATCH_ROWS = 2,
	// A 720p pixel covers 1.5 screen pixels each way, which three samples each way weigh exactly.
	SAMPLES = 3,
	CLEAR_ARGB = 0xFF204060,
	WHITE = 0xFFFFFFFF,
	BLACK = 0xFF000000,
	RED = 0xFFFF0000,
	GREEN = 0xFF00FF00,
	BLUE = 0xFF0000FF,
	YELLOW = 0xFFFFFF00,
	CYAN = 0xFF00FFFF,
	GREY_DARK = 0xFF303030,
	GREY_LIGHT = 0xFF505050,
	BLUE_DARK = 0xFF202840,
	BLUE_LIGHT = 0xFF304060,
	GPU_TIMEOUT_MS = 1000,
	FRAME_MS = 16,
	IDLE_FRAMES = 3 * 60 * 60,
	// Longer than two frames, so the line counter passes its top.
	COUNTER_SAMPLE_NS = 40000000,
};

// Display registers by index, as src/display.c names them.
enum {
	D1GRPH_PITCH = 0x1848,
	R500_D1MODE_V_COUNTER = 0x194C,
	AVIVO_D1MODE_VIEWPORT_SIZE = 0x1961,
	AVIVO_D1SCL_SCALER_ENABLE = 0x1964,
};

typedef struct {
	uint32_t width;
	uint32_t height;
	volatile uint32_t *pixels;
	DisplaySize size;
} Picture;

static const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

static unsigned passed_count;
static unsigned failed_count;

static void check(const char *name, bool passed)
{
	xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	passed_count += passed;
	failed_count += !passed;
}

// The scene at a pixel of the 1920x1080 screen; blue tells which of the two pictures is up.
static uint32_t scene_argb(uint32_t x, uint32_t y, bool blue)
{
	const uint32_t right = WIDTH - 1;
	const uint32_t bottom = HEIGHT - 1;
	if (x == 0 || y == 0 || x == right || y == bottom)
		return WHITE;
	if (y <= CORNER && (x <= CORNER || x >= right - CORNER))
		return x <= CORNER ? RED : GREEN;
	if (y >= bottom - CORNER && (x <= CORNER || x >= right - CORNER))
		return x <= CORNER ? BLUE : YELLOW;
	const uint32_t left = (WIDTH - PATCH_COLUMNS * PATCH - (PATCH_COLUMNS - 1) * PATCH_GAP) / 2;
	const uint32_t top = (HEIGHT - PATCH_ROWS * PATCH - (PATCH_ROWS - 1) * PATCH_GAP) / 2;
	for (uint32_t row = 0; row < PATCH_ROWS; row++) {
		for (uint32_t column = 0; column < PATCH_COLUMNS; column++) {
			const uint32_t patch_x = x - (left + column * (PATCH + PATCH_GAP));
			const uint32_t patch_y = y - (top + row * (PATCH + PATCH_GAP));
			if (patch_x < PATCH && patch_y < PATCH)
				return (row ? patch_y : patch_x) / (column + 1) & 1 ? WHITE : BLACK;
		}
	}
	const int32_t dx = (int32_t)x - WIDTH / 2;
	const int32_t dy = (int32_t)y - HEIGHT / 2;
	const int32_t radius = HEIGHT * 5 / 12;
	const int32_t inner = radius - RING_HALF_WIDTH;
	const int32_t outer = radius + RING_HALF_WIDTH;
	if (dx * dx + dy * dy >= inner * inner && dx * dx + dy * dy <= outer * outer)
		return CYAN;
	const bool light = (x / SQUARE + y / SQUARE) & 1;
	if (!blue)
		return light ? GREY_LIGHT : GREY_DARK;
	return light ? BLUE_LIGHT : BLUE_DARK;
}

// The average of the screen pixels under a pixel of the 720p picture.
static uint32_t small_argb(uint32_t x, uint32_t y)
{
	uint32_t red = 0;
	uint32_t green = 0;
	uint32_t blue = 0;
	for (uint32_t j = 0; j < SAMPLES; j++) {
		for (uint32_t i = 0; i < SAMPLES; i++) {
			const uint32_t argb = scene_argb((6 * x + 1 + 2 * i) / 4, (6 * y + 1 + 2 * j) / 4, true);
			red += argb >> 16 & 0xFF;
			green += argb >> 8 & 0xFF;
			blue += argb & 0xFF;
		}
	}
	const uint32_t count = SAMPLES * SAMPLES;
	return 0xFF000000u | red / count << 16 | green / count << 8 | blue / count;
}

// The display reads a word's bytes as B, G, R, A (docs/HARDWARE.md, "A title's buffer on screen").
static void draw_picture(const Picture *picture)
{
	for (uint32_t y = 0; y < picture->height; y++) {
		for (uint32_t x = 0; x < picture->width; x++) {
			const uint32_t argb = picture->width == WIDTH ? scene_argb(x, y, false) : small_argb(x, y);
			picture->pixels[tiled_index(x, y, picture->width)] = __builtin_bswap32(argb);
		}
	}
	__asm__ volatile("sync" ::: "memory");
}

// The front buffer's pixel, for the log; what the display makes of it afterwards isn't in it.
static uint32_t buffer_rgb(const void *context, uint32_t x, uint32_t y)
{
	const Picture *const picture = context;
	return __builtin_bswap32(picture->pixels[tiled_index(x, y, picture->width)]) & 0xFFFFFF;
}

static uint32_t wrong_pixels(const Picture *picture, uint32_t expected)
{
	uint32_t wrong = 0;
	for (uint32_t y = 0; y < picture->height; y++) {
		for (uint32_t x = 0; x < picture->width; x++) {
			const uint32_t got = picture->pixels[tiled_index(x, y, picture->width)];
			if (got == expected)
				continue;
			if (!wrong)
				xsdk_log_write("1080p: pixel %u,%u is %08X, not %08X", (unsigned)x, (unsigned)y, (unsigned)got,
					(unsigned)expected);
			wrong++;
		}
	}
	return wrong;
}

// xsdk_gpu_set_target keeps depth below colour, which doesn't fit at this size, so colour goes to tile 0 and no depth.
static void check_gpu_target(const Picture *picture)
{
	const uint32_t tiles = xsdk_gpu_target_tiles(WIDTH, HEIGHT);
	xsdk_log_write("1080p: a %ux%u colour target takes %u of %u eDRAM tiles", (unsigned)WIDTH, (unsigned)HEIGHT,
		(unsigned)tiles, (unsigned)XSDK_EDRAM_TILES);
	const uint32_t address = xsdk_gpu_address(picture->pixels);
	xsdk_gpu_set_resolve_clears(true, false);
	// The first resolve clears eDRAM to the colour, the second copies that.
	xsdk_gpu_set_target_at(WIDTH, HEIGHT, 0, 0);
	xsdk_gpu_resolve(address, WIDTH, HEIGHT, CLEAR_ARGB);
	xsdk_gpu_set_target_at(WIDTH, HEIGHT, 0, 0);
	xsdk_gpu_resolve(address, WIDTH, HEIGHT, 0);
	const NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), GPU_TIMEOUT_MS);
	xsdk_gpu_set_resolve_clears(true, true);
	check("the GPU finishes two 1920x1080 resolves", NT_SUCCESS(status));
	if (NT_SUCCESS(status))
		check("every pixel of the resolved target is the clear colour",
			wrong_pixels(picture, __builtin_bswap32(CLEAR_ARGB)) == 0);
}

static uint32_t highest_line(void)
{
	struct timespec start;
	struct timespec now;
	(void)clock_gettime(CLOCK_MONOTONIC, &start);
	uint32_t highest = 0;
	do {
		const uint32_t line = gpu_registers[R500_D1MODE_V_COUNTER];
		highest = line > highest ? line : highest;
		(void)clock_gettime(CLOCK_MONOTONIC, &now);
	} while ((now.tv_sec - start.tv_sec) * 1000000000ll + now.tv_nsec - start.tv_nsec < COUNTER_SAMPLE_NS);
	return highest;
}

static void log_display(const Picture *picture)
{
	const uint32_t scaler = gpu_registers[AVIVO_D1SCL_SCALER_ENABLE];
	const uint32_t viewport = gpu_registers[AVIVO_D1MODE_VIEWPORT_SIZE];
	const uint32_t pitch = gpu_registers[D1GRPH_PITCH];
	const uint32_t line = highest_line();
	xsdk_log_write("1080p: showing %ux%u: scaler %u, viewport %ux%u, pitch %u, highest line %u",
		(unsigned)picture->width, (unsigned)picture->height, (unsigned)scaler, (unsigned)(viewport >> 16),
		(unsigned)(viewport & 0xFFFF), (unsigned)pitch, (unsigned)line);
	check("the viewport and pitch are the picture's",
		viewport == (picture->width << 16 | picture->height) && pitch == picture->width);
	check("the scaler is off for 1920x1080 and on for 1280x720", scaler == (picture->width != WIDTH));
}

// As xsdk_present_end does it: the frame goes to VdSwap, and XAM's surface shows instead while the Guide is open.
static NTSTATUS show_frame(const Picture *picture)
{
	GpuSurface system;
	const bool guide = xsdk_gpu_swap(picture->pixels, picture->width, picture->height, &system);
	const NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), GPU_TIMEOUT_MS);
	if (!NT_SUCCESS(status))
		return status;
	if (!guide)
		return xsdk_display_show_sized(xsdk_gpu_address(picture->pixels), &picture->size);
	DisplaySize size;
	(void)xsdk_display_plan(system.width, system.height, system.pitch, &size);
	return xsdk_display_show_sized(system.address, &size);
}

static void show_until_back(Picture *pictures)
{
	uint32_t shown = 0;
	uint16_t held = 0;
	uint32_t idle = 0;
	bool logged = false;
	while (idle < IDLE_FRAMES) {
		const NTSTATUS status = show_frame(&pictures[shown]);
		if (!NT_SUCCESS(status)) {
			xsdk_log_write("1080p: showing a frame failed: 0x%08X", (unsigned)status);
			check("every frame shows", false);
			return;
		}
		if (!logged)
			log_display(&pictures[shown]);
		logged = true;
		INPUT_STATE input;
		const bool pad = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
		const uint16_t buttons = pad ? input.gamepad.buttons : 0;
		const uint16_t pressed = buttons & (uint16_t)~held;
		held = buttons;
		if (pressed & INPUT_GAMEPAD_BACK)
			return;
		if (pressed & INPUT_GAMEPAD_A) {
			shown ^= 1;
			logged = false;
		}
		idle = buttons ? 0 : idle + 1;
		(void)xsdk_thread_sleep(FRAME_MS);
	}
	xsdk_log_write("1080p: three minutes without a button");
}

static bool allocate(Picture *picture, uint32_t width, uint32_t height)
{
	picture->width = width;
	picture->height = height;
	picture->pixels = xsdk_gpu_alloc(xsdk_gpu_resolve_bytes(width, height));
	if (!picture->pixels)
		xsdk_log_write("1080p: no memory for %ux%u", (unsigned)width, (unsigned)height);
	return picture->pixels && xsdk_display_plan(width, height, width, &picture->size);
}

static void run(void)
{
	uint32_t width = 0;
	uint32_t height = 0;
	const NTSTATUS status = xsdk_display_open(XSDK_DISPLAY_720P, &width, &height);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("1080p: xsdk_display_open failed: 0x%08X", (unsigned)status);
		check("the display opens", false);
		return;
	}
	uint32_t output_width = 0;
	uint32_t output_height = 0;
	const bool scaling = xsdk_display_output(&output_width, &output_height);
	check("the output is 1920x1080 progressive", scaling && output_width == WIDTH && output_height == HEIGHT);
	Picture pictures[2] = { 0 };
	if (!failed_count && allocate(&pictures[0], WIDTH, HEIGHT) && allocate(&pictures[1], SMALL_WIDTH, SMALL_HEIGHT)) {
		check_gpu_target(&pictures[0]);
		draw_picture(&pictures[0]);
		draw_picture(&pictures[1]);
		// Now, while nothing of the title's shows: holding a picture without VdSwap has hung the console.
		log_image("buffer-1080p", WIDTH, HEIGHT, buffer_rgb, &pictures[0]);
		log_image("buffer-720p", SMALL_WIDTH, SMALL_HEIGHT, buffer_rgb, &pictures[1]);
		show_until_back(pictures);
	}
	xsdk_display_close();
	for (uint32_t i = 0; i < 2; i++) {
		if (pictures[i].pixels)
			xsdk_gpu_free(pictures[i].pixels);
	}
}

int main(void)
{
	xsdk_log_write("1080p: a 1920x1080 front buffer shown one to one");
	NTSTATUS status = xsdk_gpu_open();
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("1080p: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
		return 1;
	}
	run();
	status = xsdk_gpu_close();
	check("the GPU closes", NT_SUCCESS(status));
	xsdk_log_write("1080p: %u passed, %u failed", passed_count, failed_count);
	if (access(STORE_CLIENT, F_OK) != 0)
		return failed_count ? 1 : 0;
	(void)xsdk_launch(STORE_CLIENT, NULL, 0);
	xsdk_log_write("1080p: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
