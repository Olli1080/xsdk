#ifndef XSDK_LOG_IMAGE_H
#define XSDK_LOG_IMAGE_H

#include <stdint.h>

// The pixel at (x, y) as 0xRRGGBB.
typedef uint32_t (*LogImagePixel)(const void *context, uint32_t x, uint32_t y);

// Puts a picture into the log, which tools/log_image.py turns into a PNG on the PC.
void log_image(const char *name, uint32_t width, uint32_t height, LogImagePixel pixel, const void *context);

#endif
