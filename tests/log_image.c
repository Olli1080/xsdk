#include "log_image.h"

#include <stdint.h>
#include <time.h>

#include "xsdk/log.h"

// "image: name width height", then "image-data:" lines of base64, then "image-end: name crc32". The data is runs of one
// colour, row after row: two bytes of count, then red, green and blue.
enum {
	RUN_BYTES = 5,
	LONGEST_RUN = 0xFFFF,
	// 60 runs, 400 characters of base64: inside a log line.
	LINE_BYTES = 60 * RUN_BYTES,
	// The network log drops what the PC can't take at once.
	LINE_PAUSE_NS = 2000000,
	CRC_POLYNOMIAL = (int)0xEDB88320,
};

typedef struct {
	uint8_t bytes[LINE_BYTES];
	uint32_t count;
	uint32_t crc;
} Line;

static void put_line(Line *line)
{
	static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	if (!line->count)
		return;
	// A multiple of 3, so no line needs padding but the last.
	char text[LINE_BYTES / 3 * 4 + 1];
	uint32_t out = 0;
	for (uint32_t i = 0; i < line->count; i += 3) {
		const uint32_t left = line->count - i;
		const uint32_t three = (uint32_t)line->bytes[i] << 16 | (left > 1 ? (uint32_t)line->bytes[i + 1] << 8 : 0) |
			(left > 2 ? line->bytes[i + 2] : 0);
		text[out++] = digits[three >> 18];
		text[out++] = digits[three >> 12 & 63];
		text[out++] = left > 1 ? digits[three >> 6 & 63] : '=';
		text[out++] = left > 2 ? digits[three & 63] : '=';
	}
	text[out] = 0;
	xsdk_log_write("image-data: %s", text);
	line->count = 0;
	const struct timespec pause = { .tv_nsec = LINE_PAUSE_NS };
	(void)nanosleep(&pause, NULL);
}

// zlib's CRC-32, a bit at a time.
static uint32_t crc32_byte(uint32_t crc, uint8_t byte)
{
	crc ^= byte;
	for (uint32_t bit = 0; bit < 8; bit++)
		crc = crc >> 1 ^ ((uint32_t)CRC_POLYNOMIAL & (0u - (crc & 1)));
	return crc;
}

static void put_run(Line *line, uint32_t rgb, uint32_t length)
{
	const uint8_t run[RUN_BYTES] = { (uint8_t)(length >> 8), (uint8_t)length, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8),
		(uint8_t)rgb };
	for (uint32_t i = 0; i < RUN_BYTES; i++) {
		line->bytes[line->count++] = run[i];
		line->crc = crc32_byte(line->crc, run[i]);
	}
	if (line->count == LINE_BYTES)
		put_line(line);
}

void log_image(const char *name, uint32_t width, uint32_t height, LogImagePixel pixel, const void *context)
{
	xsdk_log_write("image: %s %u %u", name, (unsigned)width, (unsigned)height);
	Line line = { .crc = 0xFFFFFFFF };
	uint32_t colour = 0;
	uint32_t length = 0;
	for (uint32_t y = 0; y < height; y++) {
		for (uint32_t x = 0; x < width; x++) {
			const uint32_t rgb = pixel(context, x, y);
			if (length && (rgb != colour || length == LONGEST_RUN)) {
				put_run(&line, colour, length);
				length = 0;
			}
			colour = rgb;
			length++;
		}
	}
	if (length)
		put_run(&line, colour, length);
	put_line(&line);
	xsdk_log_write("image-end: %s %08X", name, (unsigned)~line.crc);
}
