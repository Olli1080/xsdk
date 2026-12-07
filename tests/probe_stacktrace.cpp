#include <malloc.h>
#include <time.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <stacktrace>
#include <string>
#include <thread>

#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/xam.h"

// Milestone 79 step 6 (docs/scope/79-cpp-library.md, docs/scope/79-findings.md F19), built with the ELF reader of
// XSDK_STACKTRACE=elf and its .elf beside the .xex: libstdc++ walks the stack with _Unwind_Backtrace, and libbacktrace
// reads names, files and lines from the ELF's DWARF. It checks both, and logs every entry's address and each function's,
// so the log can be matched against the .elf with addr2line (the addresses are absolute). Run without the .elf, it is
// the deliberate break: the address checks pass and those on names and lines fail.

namespace
{

const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

unsigned passed_count;
unsigned failed_count;

void check(const char *name, bool passed)
{
	xsdk_log_write("%s: stacktrace: %s", passed ? "PASS" : "FAIL", name);
	(passed ? passed_count : failed_count)++;
}

void log_trace(const char *what, const std::stacktrace &trace)
{
	xsdk_log_write("probe_stacktrace: %s: %u entries, empty() %d", what, static_cast<unsigned>(trace.size()), trace.empty());
	unsigned at = 0;
	for (const std::stacktrace_entry &entry : trace) {
		const std::string description = entry.description();
		const std::string file = entry.source_file();
		xsdk_log_write("probe_stacktrace:   #%u address 0x%08X description \"%s\" file \"%s\" line %u", at++,
			static_cast<unsigned>(entry.native_handle()), description.c_str(), file.c_str(),
			static_cast<unsigned>(entry.source_line()));
	}
}

[[gnu::noinline]] std::stacktrace innermost()
{
	return std::stacktrace::current();
}

[[gnu::noinline]] std::stacktrace middle()
{
	std::stacktrace trace = innermost();
	asm volatile("" ::: "memory");
	return trace;
}

[[gnu::noinline]] std::stacktrace outer()
{
	std::stacktrace trace = middle();
	asm volatile("" ::: "memory");
	return trace;
}

[[gnu::noinline]] std::stacktrace skipping()
{
	return std::stacktrace::current(1, 2);
}

// Whether an entry's address is inside the function, which none of these three is longer than.
bool inside(const std::stacktrace_entry &entry, std::stacktrace (*function)())
{
	const uintptr_t start = reinterpret_cast<uintptr_t>(function);
	return entry.native_handle() > start && entry.native_handle() < start + 256;
}

void check_trace(const std::stacktrace &trace, const std::stacktrace &skipped, const std::stacktrace &threaded)
{
	const bool deep = trace.size() >= 4;
	check("current() three calls deep holds the three functions' addresses, innermost first",
		deep && inside(trace[0], innermost) && inside(trace[1], middle) && inside(trace[2], outer));
	check("current(1, 2) skips one entry and gives two", skipped.size() == 2);
	const char *const names[] = { "innermost", "middle", "outer", "main" };
	bool named = deep;
	bool placed = deep;
	for (unsigned i = 0; deep && i < 4; i++) {
		named = named && trace[i].description().find(names[i]) != std::string::npos;
		placed = placed && trace[i].source_file().ends_with("probe_stacktrace.cpp") && trace[i].source_line() > 0;
	}
	check("description() names the function the trace was taken in and the callers below it", named);
	check("source_file() and source_line() give this file and a line", placed);
	check("a std::thread's trace names the function it was taken in",
		!threaded.empty() && threaded[0].description().find("innermost") != std::string::npos);
}

} // namespace

int main()
{
	xsdk_log_write("probe_stacktrace: std::stacktrace as xsdk links it, with -lstdc++exp");
	xsdk_log_write("probe_stacktrace: functions: main 0x%08X, outer 0x%08X, middle 0x%08X, innermost 0x%08X",
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&main)),
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&outer)),
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&middle)),
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&innermost)));

	// What the first name costs: libbacktrace opens the ELF and reads its DWARF on the first description().
	{
		const std::stacktrace trace = outer();
		const size_t heap_before = static_cast<size_t>(mallinfo().uordblks);
		struct timespec start;
		clock_gettime(CLOCK_MONOTONIC, &start);
		const std::string first = trace[0].description();
		struct timespec end;
		clock_gettime(CLOCK_MONOTONIC, &end);
		const double first_ms = static_cast<double>(end.tv_sec - start.tv_sec) * 1000.0 + static_cast<double>(end.tv_nsec - start.tv_nsec) / 1e6;
		const size_t heap_after = static_cast<size_t>(mallinfo().uordblks);
		clock_gettime(CLOCK_MONOTONIC, &start);
		const std::string second = trace[1].description();
		clock_gettime(CLOCK_MONOTONIC, &end);
		const double second_ms = static_cast<double>(end.tv_sec - start.tv_sec) * 1000.0 + static_cast<double>(end.tv_nsec - start.tv_nsec) / 1e6;
		xsdk_log_write("probe_stacktrace: the first description() \"%s\" took %.1f ms and left %u bytes more on the heap; the second \"%s\" %.1f ms",
			first.c_str(), first_ms, static_cast<unsigned>(heap_after - heap_before), second.c_str(), second_ms);
	}

	log_trace("current() three calls deep", outer());
	log_trace("current(1, 2): skip one, at most two", skipping());

	std::stacktrace from_thread;
	std::thread([&] { from_thread = outer(); }).join();
	log_trace("current() three calls deep, in a std::thread", from_thread);

	const std::string text = std::to_string(outer());
	xsdk_log_write("probe_stacktrace: to_string gives %u bytes: \"%.200s\"", static_cast<unsigned>(text.size()), text.c_str());

	check_trace(outer(), skipping(), from_thread);
	xsdk_log_write("probe_stacktrace: %u passed, %u failed", passed_count, failed_count);
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("probe_stacktrace: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
