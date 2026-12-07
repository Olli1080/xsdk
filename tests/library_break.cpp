#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "status_screen.h"
#include "tests.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"

// The "each broken on purpose once" check of milestone 79 step 2 (docs/scope/79-cpp-library.md, Verification), without
// xsdk_test's 700 other checks: library_break_0.xex is the checks as they are, and library_break_1.xex to _7.xex are
// the same checks built with one of tests/breaks/library_*.patch each, which should fail the checks named for it. Each
// runs test_cpp_library() in a process of its own, writes a line to a state file, and starts the next, as
// probe_thread_local does; the last one logs the table and goes back to the XbStore client.

namespace
{

const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";
#ifdef BREAK_STDLIB
const char STATE_PATH[] = "hdd:/stdlib_break.state";
#else
const char STATE_PATH[] = "hdd:/library_break.state";
#endif

struct Variant {
	const char *name;
	// Parts of the names of the checks that have to fail, a line each; none for the checks as they are.
	const char *check;
};

#ifdef BREAK_STDLIB
// What of xsdk lies under test_cpp_stdlib's checks, and last_write_time's of test_cpp_library, broken a part at a time
// (tests/stdlib_break.cpp). The checks that rest on the compiler and libstdc++ alone have no break.
const Variant VARIANTS[] = {
	{ "as they are", nullptr },
	{ "library_locks",
		"two readers hold a shared_mutex at once\n"
		"timed_mutex::try_lock_for times out\n"
		"timed_mutex::try_lock_until times out\n"
		"shared_timed_mutex times out a writer" },
	{ "library_entropy",
		"gives at least 900 distinct values in 1,000" },
	{ "library_files",
		"last_write_time reads it back\n"
		"equivalent tells a file by two paths\n"
		"current_path moves where relative names start\n"
		"space goes down by what a file takes" },
};
#else
// library_noflush.patch is not among them: it runs code the console may not have been told about, and when its check
// failed the title crashed at its end. tests/breaks/build.sh builds it into an xsdk_test of its own.
const Variant VARIANTS[] = {
	{ "as they are", nullptr },
	{ "library_mutex_leak", "10,000 std::mutex locked and let go leave the heap whole" },
	{ "library_mutex_race", "six threads racing a mutex's first use count whole" },
	{ "library_timespec_get_zero", "std::timespec_get gives TIME_UTC and a time after 2020" },
	{ "library_uchar_nolow", "mbrtoc16 gives U+1F600 as D83D, then DE00 with (size_t)-3" },
	{ "library_record_forms", "a long long is tested whole, at 2^31 and at plus and minus 2^32" },
	{ "library_filesystem",
		"links are refused with ENOTSUP\n"
		"permissions keeps the write bit\n"
		"temp_directory_path makes its folder when asked" },
	{ "library_zones",
		"every zone of xsdk's table keeps its rule\n"
		"xsdk names Berlin\n"
		"current_zone is the zone /etc/localtime names" },
};
#endif
constexpr unsigned VARIANT_COUNT = sizeof(VARIANTS) / sizeof(VARIANTS[0]);

int passed_count;
std::vector<std::string> failed_names;

// The number in "library_break_<number>.xex", and where its digits are.
bool parse_name(const std::string &image, size_t &digits_at, unsigned &number)
{
	const size_t dot = image.rfind(".xex");
	if (dot == std::string::npos || dot == 0)
		return false;
	size_t start = dot;
	while (start > 0 && image[start - 1] >= '0' && image[start - 1] <= '9')
		start--;
	if (start == dot)
		return false;
	digits_at = start;
	number = static_cast<unsigned>(std::atoi(image.substr(start, dot - start).c_str()));
	return true;
}

bool failed_the_check(const std::string &check)
{
	for (const std::string &name : failed_names) {
		if (name.find(check) != std::string::npos)
			return true;
	}
	return false;
}

bool failed_each_check(const std::string &checks)
{
	size_t start = 0;
	while (start < checks.size()) {
		const size_t end = std::min(checks.find('\n', start), checks.size());
		if (!failed_the_check(checks.substr(start, end - start)))
			return false;
		start = end + 1;
	}
	return true;
}

// "<number>|<passed>|<failed>|<the named check failed: 1, 0, or 2 for none named>|<its names, joined by ;>".
void record(unsigned number)
{
	const char *const check = VARIANTS[number].check;
	const int named = check ? (failed_each_check(check) ? 1 : 0) : 2;
	std::string names;
	for (const std::string &name : failed_names)
		names += (names.empty() ? "" : "; ") + name;
	FILE *state = std::fopen(STATE_PATH, "a");
	if (!state) {
		xsdk_log_write("library_break: %s wasn't opened: errno %d", STATE_PATH, errno);
		return;
	}
	std::fprintf(state, "%u|%d|%u|%d|%s\n", number, passed_count, static_cast<unsigned>(failed_names.size()), named,
		names.c_str());
	std::fclose(state);
}

// The table of the variants that have run; the last one passes final and clears the state.
void summary(bool final)
{
	FILE *state = std::fopen(STATE_PATH, "r");
	if (!state) {
		xsdk_log_write("library_break: no state file, no table");
		return;
	}
	xsdk_log_write("library_break: each variant of the library checks, with its checks broken on purpose");
	char line[1024];
	unsigned wrong = 0;
	while (std::fgets(line, sizeof line, state)) {
		unsigned number = 0;
		int passed = 0;
		unsigned failed = 0;
		int named = 0;
		if (std::sscanf(line, "%u|%d|%u|%d|", &number, &passed, &failed, &named) != 4 || number >= VARIANT_COUNT)
			continue;
		const bool as_wanted = number == 0 ? failed == 0 : named == 1;
		wrong += as_wanted ? 0 : 1;
		const char *const checks = VARIANTS[number].check;
		const unsigned wanted =
			checks ? 1 + static_cast<unsigned>(std::count(checks, checks + std::strlen(checks), '\n')) : 0;
		xsdk_log_write("library_break: %u %-26s %d passed, %u failed: %s%s", number, VARIANTS[number].name, passed,
			failed, as_wanted ? (number == 0 ? "none, as wanted" : "its checks failed, as wanted") : "NOT AS WANTED",
			(number != 0 && failed > wanted) ? " (more failed with it)" : "");
	}
	std::fclose(state);
	xsdk_log_write("library_break: %u of %u variants not as wanted", wrong, VARIANT_COUNT);
	if (final)
		(void)unlink(STATE_PATH);
}

int run_checks(void *)
{
	status_group("milestone 79", 0, 0);
	test_cpp_library();
#ifdef BREAK_STDLIB
	test_cpp_stdlib();
#endif
	status_group(failed_names.empty() ? "done, none failed" : "done, with failures", 0, 0);
	(void)xsdk_thread_sleep(1500);
	return 0;
}

} // namespace

extern "C" void check(const char *name, bool passed)
{
	xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	status_check(name, passed);
	if (passed)
		passed_count++;
	else
		failed_names.push_back(name);
}

int main()
{
	const std::string image = ExLoadedImageName ? ExLoadedImageName : "";
	size_t digits_at = 0;
	unsigned number = 0;
	const bool numbered = parse_name(image, digits_at, number) && number < VARIANT_COUNT;
	if (!numbered)
		number = 0;
	if (number == 0)
		(void)unlink(STATE_PATH);
	xsdk_log_write("library_break: variant %u of %u, %s", number, VARIANT_COUNT - 1, VARIANTS[number].name);

	char title[64];
	std::snprintf(title, sizeof title, "library break %u: %s", number, VARIANTS[number].name);
	(void)status_run(title, run_checks, nullptr);
	xsdk_log_write("library_break: %d passed, %u failed", passed_count, static_cast<unsigned>(failed_names.size()));
	record(number);

	if (numbered && number + 1 < VARIANT_COUNT) {
		const std::string next = image.substr(0, digits_at) + std::to_string(number + 1) + ".xex";
		if (access(next.c_str(), F_OK) == 0) {
			summary(false);
			(void)xsdk_launch(next.c_str(), nullptr, 0);
			xsdk_log_write("library_break: xsdk_launch(%s) failed: errno %d", next.c_str(), errno);
		} else {
			xsdk_log_write("library_break: %s isn't there", next.c_str());
		}
	}
	summary(true);
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("library_break: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
