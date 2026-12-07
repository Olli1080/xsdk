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

// Milestone 79 step 6, the first half (docs/scope/79-cpp-library.md, docs/scope/79-findings.md F19): what
// std::stacktrace gives on the console as xsdk links it today, with -lstdc++exp. libstdc++ walks the stack with
// _Unwind_Backtrace, so addresses are expected; description(), source_file() and source_line() go through libbacktrace,
// which looks for the running executable by /proc/self/exe and finds none, so they are expected empty. This logs what
// comes back, every entry's address, and the address of each function in the chain, so the log can be matched against
// the title's .elf with addr2line (build/probe_stacktrace.elf, the addresses are absolute).

namespace
{

const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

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

} // namespace

int main()
{
	xsdk_log_write("probe_stacktrace: std::stacktrace as xsdk links it, with -lstdc++exp");
	xsdk_log_write("probe_stacktrace: functions: main 0x%08X, outer 0x%08X, middle 0x%08X, innermost 0x%08X",
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&main)), static_cast<unsigned>(reinterpret_cast<uintptr_t>(&outer)),
		static_cast<unsigned>(reinterpret_cast<uintptr_t>(&middle)), static_cast<unsigned>(reinterpret_cast<uintptr_t>(&innermost)));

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

	xsdk_log_write("probe_stacktrace: done");
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("probe_stacktrace: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
