#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/xam.h"

// A title for the XbStore client's Start button: published from the server's ingest folder as a homebrew title (a
// folder of default.xex and net_log.txt, "source":"files"), installed under Hdd1:\Games\<name> and started from the
// client's confirm screen, which launches it with no launch data. It logs where it runs and what it was given, so the
// log on the PC says whether the client's launch went as it should, and then launches the client back; a console
// without the client there goes to the dashboard, as any title not made for the store does.

static const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

static int failed;

static void check(const char *name, bool ok)
{
	xsdk_log_write("%s: %s", ok ? "PASS" : "FAIL", name);
	failed += !ok;
}

// Whether text holds part, in any case.
static bool has_part(const char *text, const char *part)
{
	const size_t part_bytes = strlen(part);
	for (const char *at = text; *at; at++) {
		if (strncasecmp(at, part, part_bytes) == 0)
			return true;
	}
	return false;
}

static bool ends_with(const char *text, const char *end)
{
	const size_t text_bytes = strlen(text);
	const size_t end_bytes = strlen(end);
	return text_bytes >= end_bytes && strcasecmp(text + text_bytes - end_bytes, end) == 0;
}

int main(int argc, char **argv)
{
	const char *const image = ExLoadedImageName ? ExLoadedImageName : "";
	xsdk_log_write("launch_from_store: running from %s, argc %d", image, argc);
	for (int i = 0; i < argc; i++)
		xsdk_log_write("launch_from_store: argv[%d] \"%s\"", i, argv[i]);
	uint8_t data[8];
	const size_t data_bytes = xsdk_launch_data(data, sizeof(data));
	xsdk_log_write("launch_from_store: %u bytes of launch data", (unsigned)data_bytes);

	// The client starts default.xex in the folder it installed the title to, with nothing else.
	check("launch_from_store: started as default.xex under Games, from the store's install folder",
		has_part(image, "\\Games\\") && ends_with(image, "\\default.xex"));
	check("launch_from_store: no launch data, as the client gives none", data_bytes == 0);
	// game: is the folder the title runs from, which holds the net_log.txt that sent this log.
	check("launch_from_store: net_log.txt is beside the title", access("game:\\net_log.txt", F_OK) == 0);

	xsdk_log_write("launch_from_store: %d failed; launching %s back", failed, STORE_CLIENT);
	if (access(STORE_CLIENT, F_OK) != 0) {
		xsdk_log_write("launch_from_store: %s isn't there; going to the dashboard", STORE_CLIENT);
		return failed != 0;
	}
	(void)xsdk_launch(STORE_CLIENT, NULL, 0);
	xsdk_log_write("launch_from_store: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
