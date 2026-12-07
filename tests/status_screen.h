#ifndef XSDK_TESTS_STATUS_SCREEN_H
#define XSDK_TESTS_STATUS_SCREEN_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// What a console test title shows while it runs: its name, the group of checks it is in, a bar, the counts, the last
// check and the failures so far, in the XbStore client's colours. Without it the screen stays black through every
// check that isn't drawn, and a title waiting on the network looks hung.
//
// It draws from the thread that opened it, one frame a call, and starts no thread of its own, so the checks that time
// threads, waits and priorities see no other thread. It takes the GPU, the text ring and the display (about 12 MB of
// GPU memory), so a title opens it where no check needs them, and closes it before the first that does. Where the
// display can't be opened, every call does nothing.

// Opens the GPU, the text and a 720p display, and shows the first frame.
bool status_open(const char *title);
// The group the next checks belong to, number `index` of `count` (0 for no bar); shown at once.
void status_group(const char *name, unsigned index, unsigned count);
// One more finished check; a failure is listed. May be called from any thread; only the opening thread draws.
void status_check(const char *name, bool passed);
// A line under the bar, such as how much of a big file is written; 0 to 1 for a bar of its own, below 0 for none.
void status_note(const char *text, double fraction);
// Takes the screen down after a last frame, and frees the GPU.
void status_close(void);

#ifdef __cplusplus
}
#endif

#endif
