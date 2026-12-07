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
// status_run is the way to show it: the checks run on a thread of their own, and the thread that called it draws a frame
// every tenth of a second from a copy of the state, so the elapsed time runs through a check that takes seconds, a wait on
// the network among them, and a check never waits for a frame. The title's main thread is the one that draws; the checks'
// thread has the default stack and runs on the same hardware thread. The screen takes the GPU, the text ring and the
// display (about 12 MB of GPU memory), so a title runs the checks that don't need them under it and the rest after it
// returns, which closes it. Where the display can't be opened, the checks run on the calling thread and every call does
// nothing.
//
// status_open and status_close draw from the opening thread alone, one frame a call, for a title that has no long
// checks and wants the main thread for them.

// Runs body(context) on a thread of its own under the screen, and returns what it returns. status_group, status_check and
// status_note may be called from the body, from any thread; status_open and status_close must not.
int status_run(const char *title, int (*body)(void *context), void *context);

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
