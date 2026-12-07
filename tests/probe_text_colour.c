#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "log_image.h"
#include "text_font.h"
#include "tiled_index.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"
#include "xsdk/texture.h"
#include "xsdk/xam.h"

// TODO.md, "A second colour of text in a frame scatters it": draws strings in two colours, on the screen as Starship's
// first run did and into a texture, compares every pixel of the frame with the font's bits, and puts it into the log.

enum {
	WIDTH = 1280,
	HEIGHT = 720,
	FENCE_TIMEOUT_MS = 1000,
	BEGIN_TIMEOUT_MS = 200,
	BUFFERS = 2,
	// Starship's colours.
	LIGHT_ARGB = (int)0xFFEEEEEA,
	DARK_ARGB = (int)0xFF2A2A2C,
	SCREEN_ARGB = (int)0xFF0D0D0E,
	GREY_ARGB = (int)0xFF808080,
	FULL_BLOCK = 0x2588,
	LEFT = 100,
	TOP = 100,
	CELLS = 16,
	TEXTURE_FRAMES = 30,
	SCREEN_LEFT = 128,
	BAR_TOP = 430,
	BAR_CELLS = 50,
	SCREEN_FRAMES = 600,
	CHECK_EVERY = 50,
	// Rounding of a colour that went through floats.
	TOLERANCE = 1,
	LEFT_BIT = 0x8000,
	MAX_MISSES_LOGGED = 4,
	MAX_STRINGS = 4,
	TEXT_BYTES = BAR_CELLS * 3 + 1,
	BUSY_BYTES = 4 << 20,
};

static const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

typedef struct {
	int32_t x;
	int32_t y;
	uint32_t scale;
	uint32_t argb;
	char text[TEXT_BYTES];
} String;

typedef struct {
	uint32_t background;
	uint32_t count;
	String strings[MAX_STRINGS];
} Screen;

typedef struct {
	const char *name;
	bool moving;
	// A second thread working through memory, as Starship's extraction did.
	bool busy;
	uint32_t point;
} ScreenCase;

static XsdkTexture frame;
// The frame as it should be and as it was read back, 0x00RRGGBB.
static uint32_t expected[WIDTH * HEIGHT];
static uint32_t got[WIDTH * HEIGHT];
static atomic_bool stop_busy;
static unsigned passed_count;
static unsigned failed_count;

static void check(const char *name, bool passed)
{
	xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	passed_count += passed;
	failed_count += !passed;
}

static uint32_t got_at(const void *context, uint32_t x, uint32_t y)
{
	(void)context;
	return got[y * WIDTH + x];
}

static uint32_t glyph_of(uint32_t point)
{
	for (uint32_t i = 0; i < TEXT_FONT_GLYPHS; i++) {
		if (text_font_code_points[i] == point)
			return i;
	}
	return 0;
}

// cells of one code point as UTF-8, below 0x80 or above 0x7FF.
static void fill_run(char *out, uint32_t point, uint32_t cells)
{
	for (uint32_t i = 0; i < cells; i++) {
		if (point < 0x80) {
			*out++ = (char)point;
			continue;
		}
		*out++ = (char)(0xE0 | point >> 12);
		*out++ = (char)(0x80 | (point >> 6 & 0x3F));
		*out++ = (char)(0x80 | (point & 0x3F));
	}
	*out = 0;
}

static String *add_string(Screen *screen, int32_t x, int32_t y, uint32_t scale, uint32_t argb)
{
	String *const added = &screen->strings[screen->count++];
	*added = (String){ .x = x, .y = y, .scale = scale, .argb = argb };
	return added;
}

static void paint_glyph(uint32_t glyph, uint32_t left, uint32_t top, const String *string)
{
	for (uint32_t y = 0; y < XSDK_TEXT_CELL_HEIGHT * string->scale; y++) {
		for (uint32_t x = 0; x < XSDK_TEXT_CELL_WIDTH * string->scale; x++) {
			if (text_font_rows[glyph][y / string->scale] << x / string->scale & LEFT_BIT)
				expected[(top + y) * WIDTH + left + x] = string->argb & 0xFFFFFF;
		}
	}
}

static void paint_expected(const Screen *screen)
{
	for (uint32_t i = 0; i < WIDTH * HEIGHT; i++)
		expected[i] = screen->background & 0xFFFFFF;
	for (uint32_t i = 0; i < screen->count; i++) {
		const String *const string = &screen->strings[i];
		uint32_t left = (uint32_t)string->x;
		uint32_t top = (uint32_t)string->y;
		for (const uint8_t *s = (const uint8_t *)string->text; *s; s++) {
			if (*s == '\n') {
				left = (uint32_t)string->x;
				top += XSDK_TEXT_CELL_HEIGHT * string->scale;
				continue;
			}
			uint32_t point = *s;
			if (point >= 0x80) {
				point = (point & 0x0F) << 12 | (s[1] & 0x3Fu) << 6 | (s[2] & 0x3Fu);
				s += 2;
			}
			paint_glyph(glyph_of(point), left, top, string);
			left += XSDK_TEXT_CELL_WIDTH * string->scale;
		}
	}
}

static bool near(uint32_t a_rgb, uint32_t b_rgb)
{
	for (uint32_t shift = 0; shift < 24; shift += 8) {
		const uint32_t a = a_rgb >> shift & 0xFF;
		const uint32_t b = b_rgb >> shift & 0xFF;
		if ((a > b ? a - b : b - a) > TOLERANCE)
			return false;
	}
	return true;
}

static uint32_t wrong_pixels(const Screen *screen)
{
	paint_expected(screen);
	uint32_t wrong = 0;
	for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) {
		if (near(got[i], expected[i]))
			continue;
		if (wrong++ < MAX_MISSES_LOGGED)
			xsdk_log_write("text colour: (%u, %u) held %06X, not %06X", (unsigned)(i % WIDTH), (unsigned)(i / WIDTH),
				(unsigned)got[i], (unsigned)expected[i]);
	}
	return wrong;
}

static void draw_strings(const Screen *screen, bool wait_between)
{
	for (uint32_t i = 0; i < screen->count; i++) {
		const String *const string = &screen->strings[i];
		if (i && wait_between && !NT_SUCCESS(xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS)))
			xsdk_log_write("text colour: the GPU didn't finish a string");
		xsdk_text_draw(string->x, string->y, string->scale, string->argb, string->text);
	}
}

static void report(const char *name, uint32_t wrong, uint32_t at, uint32_t of)
{
	xsdk_log_write(
		"text colour: %s: %u pixels wrong in frame %u of %u", name, (unsigned)wrong, (unsigned)at, (unsigned)of);
	log_image(name, WIDTH, HEIGHT, got_at, NULL);
	check(name, wrong == 0);
}

// Starship's first-run screen, its bar in two colours as it first drew it.
static void starship_screen(Screen *screen, const ScreenCase *shown, uint32_t number)
{
	const uint32_t step = shown->moving ? number : 0;
	const uint32_t done = shown->moving ? number / 4 % (BAR_CELLS + 1) : BAR_CELLS / 3;
	*screen = (Screen){ .background = (uint32_t)SCREEN_ARGB };
	String *title = add_string(screen, SCREEN_LEFT, 200, 3, (uint32_t)LIGHT_ARGB);
	(void)snprintf(title->text, sizeof title->text, "Making sf64.o2r");
	String *lines = add_string(screen, SCREEN_LEFT, 290, 1, (uint32_t)LIGHT_ARGB);
	(void)snprintf(lines->text, sizeof lines->text,
		"From a ROM, once: this takes about a minute.\n\n%u of %u files, %u s", (unsigned)(step * 3), 15898u,
		(unsigned)(step / 60));
	String *filled = add_string(screen, SCREEN_LEFT, BAR_TOP, 1, (uint32_t)LIGHT_ARGB);
	fill_run(filled->text, shown->point, done);
	String *rest =
		add_string(screen, SCREEN_LEFT + (int32_t)(done * XSDK_TEXT_CELL_WIDTH), BAR_TOP, 1, (uint32_t)DARK_ARGB);
	fill_run(rest->text, shown->point, BAR_CELLS - done);
}

static void read_front(volatile const uint32_t *pixels)
{
	for (uint32_t y = 0; y < HEIGHT; y++) {
		for (uint32_t x = 0; x < WIDTH; x++)
			got[y * WIDTH + x] = __builtin_bswap32(pixels[tiled_index(x, y, WIDTH)]) & 0xFFFFFF;
	}
}

static void *work_memory(void *context)
{
	(void)context;
	while (!atomic_load(&stop_busy)) {
		uint8_t *const from = malloc(BUSY_BYTES);
		uint8_t *const to = malloc(BUSY_BYTES);
		if (from && to) {
			memset(from, 0x5A, BUSY_BYTES);
			memcpy(to, from, BUSY_BYTES);
			__asm__ volatile("" ::"r"(to) : "memory");
		}
		free(from);
		free(to);
	}
	return NULL;
}

// Frames shown one after another; every CHECK_EVERY, the buffer coming back is read: frame number - BUFFERS.
static void show_frames(const ScreenCase *shown)
{
	static Screen screen;
	uint32_t wrong = 0;
	uint32_t number = 0;
	for (; number <= SCREEN_FRAMES && !wrong; number++) {
		uint32_t address;
		if (!NT_SUCCESS(xsdk_present_begin(&address, BEGIN_TIMEOUT_MS))) {
			xsdk_log_write("text colour: no front buffer for frame %u", (unsigned)number);
			check(shown->name, false);
			return;
		}
		if (number && number % CHECK_EVERY == 0) {
			starship_screen(&screen, shown, number - BUFFERS);
			read_front(xsdk_present_pixels(address));
			wrong = wrong_pixels(&screen);
		}
		starship_screen(&screen, shown, number);
		xsdk_gpu_set_target(WIDTH, HEIGHT);
		draw_strings(&screen, false);
		xsdk_gpu_resolve(address, WIDTH, HEIGHT, screen.background);
		xsdk_present_end();
	}
	report(shown->name, wrong, number - 1, SCREEN_FRAMES);
}

static void run_screen_cases(void)
{
	static const ScreenCase cases[] = {
		{ "screen-still", false, false, '#' },
		{ "screen-moving", true, false, '#' },
		{ "screen-busy", true, true, '#' },
		{ "screen-busy-blocks", true, true, FULL_BLOCK },
	};
	uint32_t width = 0;
	uint32_t height = 0;
	const NTSTATUS status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, 1, &width, &height);
	check("text colour: the display", NT_SUCCESS(status) && width == WIDTH && height == HEIGHT);
	if (!NT_SUCCESS(status))
		return;
	for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		pthread_t thread;
		atomic_store(&stop_busy, false);
		const bool started = cases[i].busy && pthread_create(&thread, NULL, work_memory, NULL) == 0;
		show_frames(&cases[i]);
		atomic_store(&stop_busy, true);
		if (started)
			(void)pthread_join(thread, NULL);
	}
	xsdk_present_close();
}

static bool draw_to_texture(const Screen *screen, bool wait_between)
{
	xsdk_gpu_set_target(WIDTH, HEIGHT);
	xsdk_gpu_resolve_texture(&frame, screen->background);
	xsdk_gpu_set_target(WIDTH, HEIGHT);
	draw_strings(screen, wait_between);
	xsdk_gpu_resolve_texture(&frame, 0);
	if (!NT_SUCCESS(xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS)))
		return false;
	for (uint32_t y = 0; y < HEIGHT; y++) {
		for (uint32_t x = 0; x < WIDTH; x++)
			got[y * WIDTH + x] = frame.texels[tiled_index(x, y, frame.pitch)] >> 8;
	}
	return true;
}

// Two runs of CELLS cells, drawn into the texture TEXTURE_FRAMES times.
static void run_pair(const char *name, uint32_t point, uint32_t first_argb, uint32_t second_argb, int32_t second_x,
	int32_t second_y, bool wait_between)
{
	static Screen screen;
	screen = (Screen){ .background = (uint32_t)GREY_ARGB };
	fill_run(add_string(&screen, LEFT, TOP, 1, first_argb)->text, point, CELLS);
	fill_run(add_string(&screen, second_x, second_y, 1, second_argb)->text, point, CELLS);
	uint32_t wrong = 0;
	uint32_t at = 0;
	for (; at < TEXTURE_FRAMES && !wrong; at++) {
		if (!draw_to_texture(&screen, wait_between)) {
			xsdk_log_write("text colour: the GPU didn't finish frame %u", (unsigned)at);
			check(name, false);
			return;
		}
		wrong = wrong_pixels(&screen);
	}
	report(name, wrong, at, TEXTURE_FRAMES);
}

static void run_texture_cases(void)
{
	const int32_t beside = LEFT + CELLS * XSDK_TEXT_CELL_WIDTH;
	const uint32_t light = (uint32_t)LIGHT_ARGB;
	const uint32_t dark = (uint32_t)DARK_ARGB;
	run_pair("one-colour-twice", FULL_BLOCK, light, light, beside, TOP, false);
	run_pair("two-colours", FULL_BLOCK, light, dark, beside, TOP, false);
	run_pair("two-colours-hash", '#', light, dark, beside, TOP, false);
	run_pair("dark-first", FULL_BLOCK, dark, light, beside, TOP, false);
	run_pair("two-colours-on-two-lines", FULL_BLOCK, light, dark, LEFT, TOP + 60, false);
	run_pair("two-colours-waited-between", FULL_BLOCK, light, dark, beside, TOP, true);
}

int main(void)
{
	xsdk_log_write("text colour: strings in two colours, on the screen and into a texture");
	NTSTATUS status = xsdk_gpu_open();
	if (NT_SUCCESS(status))
		status = xsdk_text_open();
	check("text colour: the GPU and the text", NT_SUCCESS(status));
	if (NT_SUCCESS(status)) {
		// The screen first, as in a title that has drawn nothing else.
		run_screen_cases();
		status = xsdk_texture_create(&frame, XSDK_FORMAT_R8G8B8A8, WIDTH, HEIGHT, 1, true);
		check("text colour: a frame to read back", NT_SUCCESS(status));
		if (NT_SUCCESS(status))
			run_texture_cases();
		xsdk_texture_free(&frame);
	}
	xsdk_text_close();
	(void)xsdk_gpu_close();
	xsdk_log_write("text colour: %u passed, %u failed", passed_count, failed_count);
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, NULL, 0);
	xsdk_log_write("text colour: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
