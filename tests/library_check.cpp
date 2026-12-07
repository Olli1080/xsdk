#include <cerrno>
#include <cstdio>
#include <unistd.h>

#include "status_screen.h"
#include "tests.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"

// A title for the library checks of milestone 79 alone (tests/test_cpp_stdlib.cpp), so the XbStore client's tests
// screen runs them in about a minute and a check that hangs doesn't take xsdk_test's other 700 with it. xsdk_test runs
// the same checks. It launches the client back at its end, as launch_from_store does.

static const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

static int passed_count;
static int failed_count;

extern "C" void check(const char *name, bool passed)
{
	xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	status_check(name, passed);
	if (passed)
		passed_count++;
	else
		failed_count++;
}

int main()
{
	xsdk_log_write("library_check: the C++ library checks of milestone 79");
	(void)status_open("C++ library checks");
	status_group("milestone 79", 0, 0);
	test_cpp_stdlib();
	xsdk_log_write("library_check: %d passed, %d failed", passed_count, failed_count);
	status_group(failed_count ? "done, with failures" : "done, all passed", 0, 0);
	(void)xsdk_thread_sleep(failed_count ? 8000 : 2500);
	status_close();
	if (access(STORE_CLIENT, F_OK) != 0) {
		xsdk_log_write("library_check: %s isn't there; going to the dashboard", STORE_CLIENT);
		return failed_count != 0;
	}
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("library_check: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
