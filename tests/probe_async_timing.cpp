#include <time.h>
#include <unistd.h>

#include <cerrno>
#include <condition_variable>
#include <cstdio>
#include <future>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

#include "xsdk/log.h"
#include "xsdk/xam.h"

// TODO.md's open question and docs/scope/79-findings.md, F24: in library_check the std::async checks that start a thread
// took 0.8 to 1.8 s each, where a thread made and joined takes under 5 ms. This title times each piece the same
// way, ten runs of each in the order library_check ran them, and logs every run, so the log shows whether a piece is slow
// every time or only the first, and which piece it is.

namespace
{

const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";
constexpr int RUNS = 10;

double now_ms()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return static_cast<double>(now.tv_sec) * 1000.0 + static_cast<double>(now.tv_nsec) / 1e6;
}

// Runs `piece` RUNS times and logs every run's milliseconds on one line, then the smallest and largest.
template <class Piece>
void time_piece(const char *name, Piece piece)
{
	double runs[RUNS];
	for (double &run : runs) {
		const double start = now_ms();
		piece();
		run = now_ms() - start;
	}
	char line[256];
	int at = std::snprintf(line, sizeof line, "probe_async_timing: %-28s", name);
	double smallest = runs[0];
	double largest = runs[0];
	for (double run : runs) {
		at += std::snprintf(line + at, sizeof line - static_cast<size_t>(at), " %.1f", run);
		smallest = run < smallest ? run : smallest;
		largest = run > largest ? run : largest;
	}
	xsdk_log_write("%s | min %.1f max %.1f ms", line, smallest, largest);
}

void a_thread_made_and_joined()
{
	std::thread([] {}).join();
}

void a_thread_and_a_promise()
{
	std::promise<int> promise;
	std::future<int> future = promise.get_future();
	std::thread thread([&] { promise.set_value(1); });
	(void)future.get();
	thread.join();
}

void async_with_a_value()
{
	(void)std::async(std::launch::async, [] { return 1; }).get();
}

void async_deferred()
{
	(void)std::async(std::launch::deferred, [] { return 1; }).get();
}

void async_with_a_thread_local_string()
{
	(void)std::async(std::launch::async, [] {
		thread_local std::string text(100, 'x');
		text += 'y';
		return text.size();
	}).get();
}

void async_that_throws()
{
	try {
		std::async(std::launch::async, []() -> int { throw std::runtime_error("from the task"); }).get();
	} catch (const std::runtime_error &) {
	}
}

void a_thread_that_throws_and_catches()
{
	std::thread([] {
		try {
			throw std::runtime_error("in a thread");
		} catch (const std::runtime_error &) {
		}
	}).join();
}

void a_throw_on_the_main_thread()
{
	try {
		throw std::runtime_error("on the main thread");
	} catch (const std::runtime_error &) {
	}
}

void a_call_once_that_joins_a_thread_with_a_call_once()
{
	std::once_flag outer;
	std::once_flag inner;
	std::call_once(outer, [&] { std::thread([&] { std::call_once(inner, [] {}); }).join(); });
}

void a_condition_variable_round_trip()
{
	std::mutex lock;
	std::condition_variable signal;
	bool ready = false;
	std::thread thread([&] {
		std::lock_guard<std::mutex> guard(lock);
		ready = true;
		signal.notify_one();
	});
	{
		std::unique_lock<std::mutex> guard(lock);
		signal.wait(guard, [&] { return ready; });
	}
	thread.join();
}

void a_packaged_task_on_a_thread()
{
	std::packaged_task<int(int)> task([](int x) { return x * 2; });
	std::future<int> doubled = task.get_future();
	std::thread(std::move(task), 21).join();
	(void)doubled.get();
}

void a_thread_and_a_sleep_of_ten_ms()
{
	std::thread([] { std::this_thread::sleep_for(std::chrono::milliseconds(10)); }).join();
}

} // namespace

int main()
{
	xsdk_log_write("probe_async_timing: %d runs of each piece, every run's milliseconds, in library_check's order", RUNS);
	time_piece("thread made and joined", a_thread_made_and_joined);
	time_piece("thread and a promise", a_thread_and_a_promise);
	time_piece("async with a value", async_with_a_value);
	time_piece("async, deferred", async_deferred);
	time_piece("async, thread_local string", async_with_a_thread_local_string);
	time_piece("async that throws", async_that_throws);
	time_piece("thread that throws, catches", a_thread_that_throws_and_catches);
	time_piece("throw on the main thread", a_throw_on_the_main_thread);
	time_piece("call_once joins call_once", a_call_once_that_joins_a_thread_with_a_call_once);
	time_piece("condition_variable round trip", a_condition_variable_round_trip);
	time_piece("packaged_task on a thread", a_packaged_task_on_a_thread);
	time_piece("thread sleeping 10 ms", a_thread_and_a_sleep_of_ten_ms);
	xsdk_log_write("probe_async_timing: done");
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	xsdk_log_write("probe_async_timing: xsdk_launch(%s) failed: errno %d", STORE_CLIENT, errno);
	return 1;
}
