#include <cerrno>
#include <cstdio>
#include <ctime>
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

// The console's own clock, so a gap between two log lines can be told from a delay in the UDP log: the server stamps
// each line when it arrives, and the std::async checks showed 0.8 to 1.8 s between lines that probe_async_timing then
// timed at 0.1 ms (docs/scope/79-findings.md, F24).
static double milliseconds()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<double>(now.tv_sec) * 1000.0 + static_cast<double>(now.tv_nsec) / 1e6;
}

extern "C" void check(const char *name, bool passed)
{
	static double last = milliseconds();
	const double now = milliseconds();
	if (now - last >= 20.0)
		xsdk_log_write("%s: %s (%.0f ms since the last check, by the console's clock)", passed ? "PASS" : "FAIL", name, now - last);
	else
		xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	last = now;
	status_check(name, passed);
	if (passed)
		passed_count++;
	else
		failed_count++;
}

// The checks, on the thread status_run makes; this one draws.
static int run_checks(void *)
{
	status_group("milestone 79", 0, 0);
	test_cpp_stdlib();
	xsdk_log_write("library_check: %d passed, %d failed", passed_count, failed_count);
	status_group(failed_count ? "done, with failures" : "done, all passed", 0, 0);
	(void)xsdk_thread_sleep(failed_count ? 8000 : 2500);
	return 0;
}

int main()
{
	xsdk_log_write("library_check: the C++ library checks of milestone 79");
	(void)status_run("C++ library checks", run_checks, nullptr);
	if (access(STORE_CLIENT, F_OK) != 0) {
		xsdk_log_write("library_check: %s isn't there; going to the dashboard", STORE_CLIENT);
		return failed_count != 0;
	}
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("library_check: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
