#include <malloc.h>
#include <pthread.h>

#include <algorithm>
#include <any>
#include <atomic>
#include <barrier>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <condition_variable>
#include <cstring>
#include <exception>
#include <execution>
#include <expected>
#include <filesystem>
#include <flat_map>
#include <flat_set>
#include <format>
#include <fstream>
#include <functional>
#include <future>
#include <generator>
#include <latch>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <new>
#include <numbers>
#include <numeric>
#include <optional>
#include <print>
#include <random>
#include <ranges>
#include <semaphore>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <span>
#include <spanstream>
#include <stdexcept>
#include <stdfloat>
#include <stop_token>
#include <sstream>
#include <string>
#include <string_view>
#include <syncstream>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "status_screen.h"
#include "tests.h"
#include "xsdk/log.h"

namespace fs = std::filesystem;
namespace chrono = std::chrono;
using namespace std::chrono_literals;

// Milestone 79's verification list (docs/scope/79-cpp-library.md): the library features that need the platform, run on
// the console, each check its own line. Step 1's inventory only compiled and linked them. Each one that waits is
// bounded or sits in a thread another check can outlast, so a broken feature fails its line instead of ending the run
// where it stands; the waits that aren't (a latch, a barrier) are what they test.

namespace
{

constexpr int THREADS = 6;

using Clock = chrono::steady_clock;

double milliseconds_since(Clock::time_point start)
{
	return chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Two readers in a shared_mutex at once, and a writer alone.
void shared_mutex_shares_for_readers_and_not_for_writers()
{
	std::shared_mutex lock;
	std::atomic<int> inside{0};
	std::atomic<int> peak{0};
	std::atomic<bool> overlap{false};
	// Two readers that wait for each other, up to two seconds: they are in together, or the lock didn't share.
	const auto reader_pair = [&] {
		std::shared_lock hold(lock);
		const int now = ++inside;
		int seen = peak.load();
		while (now > seen && !peak.compare_exchange_weak(seen, now)) {
		}
		const auto start = Clock::now();
		while (inside.load() < 2 && milliseconds_since(start) < 2000)
			std::this_thread::yield();
		--inside;
	};
	{
		std::thread first(reader_pair);
		std::thread second(reader_pair);
		first.join();
		second.join();
	}
	check("library: two readers hold a shared_mutex at once", peak.load() == 2);

	std::atomic<int> readers{0};
	std::atomic<int> writers{0};
	std::atomic<long> total{0};
	long guarded = 0;
	std::vector<std::thread> threads;
	for (int t = 0; t < THREADS; t++) {
		threads.emplace_back([&, t] {
			for (int i = 0; i < 300; i++) {
				if (t % 3 == 0) {
					std::unique_lock hold(lock);
					if (readers.load() != 0 || writers.load() != 0)
						overlap = true;
					writers++;
					guarded++;
					std::this_thread::yield();
					writers--;
				} else {
					std::shared_lock hold(lock);
					if (writers.load() != 0)
						overlap = true;
					readers++;
					total += guarded > 0 ? 1 : 0;
					readers--;
				}
			}
		});
	}
	for (std::thread &thread : threads)
		thread.join();
	check("library: a writer holds a shared_mutex alone, readers never beside it", !overlap && guarded == 600);
	check("library: shared_mutex try_lock fails while a reader holds it", [&] {
		std::shared_lock hold(lock);
		return !lock.try_lock() && lock.try_lock_shared() && (lock.unlock_shared(), true);
	}());
}

// The timed mutexes: a wait that times out does so near its limit, and one that is released inside it gets the lock.
// A relative wait may end up to 1.4 ms early on the console (docs/PARITY.md), so early counts from 2 ms before.
void timed_mutexes_time_out_near_their_limit()
{
	std::timed_mutex mutex;
	mutex.lock();
	bool got = true;
	double waited = 0;
	std::thread([&] {
		const auto start = Clock::now();
		got = mutex.try_lock_for(50ms);
		waited = milliseconds_since(start);
	}).join();
	xsdk_log_write("library: timed_mutex::try_lock_for(50 ms) gave %d after %.2f ms", got ? 1 : 0, waited);
	check("library: timed_mutex::try_lock_for times out within 2 ms before and 10 ms after its limit",
		!got && waited >= 48.0 && waited <= 60.0);

	bool until_got = true;
	double until_waited = 0;
	std::thread([&] {
		const auto start = Clock::now();
		until_got = mutex.try_lock_until(Clock::now() + 30ms);
		until_waited = milliseconds_since(start);
	}).join();
	xsdk_log_write("library: timed_mutex::try_lock_until(+30 ms) gave %d after %.2f ms", until_got ? 1 : 0,
		until_waited);
	check("library: timed_mutex::try_lock_until times out within 2 ms before and 10 ms after its limit",
		!until_got && until_waited >= 28.0 && until_waited <= 40.0);

	bool released_got = false;
	std::thread waiter([&] { released_got = mutex.try_lock_for(2000ms); });
	std::this_thread::sleep_for(30ms);
	mutex.unlock();
	waiter.join();
	check("library: timed_mutex::try_lock_for takes the lock a release inside its limit leaves", released_got);
	mutex.unlock();

	std::recursive_timed_mutex recursive;
	recursive.lock();
	recursive.lock();
	bool other_got = true;
	std::thread([&] { other_got = recursive.try_lock_for(20ms); }).join();
	recursive.unlock();
	bool still_held = true;
	std::thread([&] { still_held = recursive.try_lock_for(20ms); }).join();
	recursive.unlock();
	bool free_now = false;
	std::thread([&] {
		free_now = recursive.try_lock_for(20ms);
		if (free_now)
			recursive.unlock();
	}).join();
	check("library: recursive_timed_mutex holds across two locks and frees after two unlocks",
		!other_got && !still_held && free_now);
}

void barrier_latch_and_semaphores_across_six_threads()
{
	constexpr int PHASES = 3;
	std::atomic<int> completions{0};
	std::atomic<int> arrived[PHASES] = {};
	std::atomic<bool> early{false};
	std::barrier phase(THREADS, [&]() noexcept { completions++; });
	{
		std::vector<std::thread> threads;
		for (int t = 0; t < THREADS; t++) {
			threads.emplace_back([&] {
				for (int p = 0; p < PHASES; p++) {
					arrived[p]++;
					phase.arrive_and_wait();
					if (arrived[p].load() != THREADS)
						early = true;
				}
			});
		}
		for (std::thread &thread : threads)
			thread.join();
	}
	check("library: a barrier of six threads holds each phase until all arrive, and completes it once",
		!early && completions.load() == PHASES);

	std::latch ready(THREADS);
	std::atomic<int> work{0};
	const bool latch_open_early = ready.try_wait();
	std::vector<std::thread> threads;
	for (int t = 0; t < THREADS; t++) {
		threads.emplace_back([&] {
			work++;
			ready.count_down();
		});
	}
	ready.wait();
	const int seen = work.load();
	for (std::thread &thread : threads)
		thread.join();
	check("library: a latch of six opens once all have counted down", !latch_open_early && seen == THREADS);

	std::counting_semaphore<THREADS> semaphore(0);
	const auto start = Clock::now();
	const bool none = semaphore.try_acquire();
	const bool timed = semaphore.try_acquire_for(20ms);
	const double waited = milliseconds_since(start);
	check("library: counting_semaphore::try_acquire_for times out when empty, near its limit",
		!none && !timed && waited >= 18.0 && waited <= 40.0);
	std::atomic<int> acquired{0};
	threads.clear();
	for (int t = 0; t < THREADS; t++) {
		threads.emplace_back([&] {
			semaphore.acquire();
			acquired++;
		});
	}
	semaphore.release(THREADS);
	for (std::thread &thread : threads)
		thread.join();
	check("library: counting_semaphore::release(6) lets six threads through, and no more",
		acquired.load() == THREADS && !semaphore.try_acquire());

	std::binary_semaphore ping(0);
	std::binary_semaphore pong(0);
	int rounds = 0;
	std::thread answerer([&] {
		for (int i = 0; i < 1000; i++) {
			ping.acquire();
			rounds++;
			pong.release();
		}
	});
	bool in_step = true;
	for (int i = 0; i < 1000; i++) {
		ping.release();
		in_step = in_step && pong.try_acquire_for(2000ms);
	}
	answerer.join();
	check("library: binary_semaphore passes 1,000 rounds between two threads", in_step && rounds == 1000);
}

// A line written through an osyncstream goes out whole: six threads' lines never interleave.
void osyncstream_keeps_lines_whole()
{
	constexpr int LINES = 200;
	constexpr int WIDTH = 40;
	std::ostringstream out;
	std::vector<std::thread> threads;
	for (int t = 0; t < THREADS; t++) {
		threads.emplace_back([&out, t] {
			for (int i = 0; i < LINES; i++) {
				std::osyncstream line(out);
				line << 'T' << t << ':';
				for (int c = 0; c < WIDTH; c++) {
					line << static_cast<char>('a' + t);
					if (c % 10 == 9)
						std::this_thread::yield();
				}
				line << '\n';
			}
		});
	}
	for (std::thread &thread : threads)
		thread.join();
	std::istringstream in(out.str());
	std::string text;
	int count = 0;
	bool whole = true;
	while (std::getline(in, text)) {
		count++;
		whole = whole && text.size() == 3 + WIDTH && text[0] == 'T' && text[2] == ':' &&
			std::ranges::all_of(text.substr(3), [&](char c) { return c == 'a' + (text[1] - '0'); });
	}
	check("library: osyncstream's lines from six threads never interleave", whole && count == THREADS * LINES);
}

void a_pool_resource_shared_by_six_threads_leaves_the_heap_whole()
{
	const size_t before = static_cast<size_t>(mallinfo().uordblks);
	std::atomic<long> sums{0};
	{
		std::pmr::synchronized_pool_resource pool;
		std::vector<std::thread> threads;
		for (int t = 0; t < THREADS; t++) {
			threads.emplace_back([&pool, &sums] {
				std::pmr::vector<int> numbers(&pool);
				for (int i = 0; i < 2000; i++)
					numbers.push_back(i);
				std::pmr::string text(&pool);
				for (int i = 0; i < 200; i++)
					text += "pool ";
				sums += std::accumulate(numbers.begin(), numbers.end(), 0L) + static_cast<long>(text.size());
			});
		}
		for (std::thread &thread : threads)
			thread.join();
	}
	const size_t after = static_cast<size_t>(mallinfo().uordblks);
	xsdk_log_write("library: heap in use %u -> %u around a synchronized_pool_resource", static_cast<unsigned>(before),
		static_cast<unsigned>(after));
	check("library: six threads draw from a synchronized_pool_resource, each sum right",
		sums.load() == THREADS * (1999L * 2000 / 2 + 1000));
	check("library: a synchronized_pool_resource gives its heap back when it goes", after == before);
}

// How many thread-local storage slots a title can still take: the XEX asks for 64 a thread, and a thread_local object
// with a destructor takes one for its list the first time, which libstdc++ ends the title over (std::terminate) when
// none is left. Each one taken is let go again.
unsigned free_thread_slots()
{
	pthread_key_t keys[80];
	unsigned count = 0;
	while (count < 80 && pthread_key_create(&keys[count], nullptr) == 0)
		count++;
	for (unsigned i = 0; i < count; i++)
		(void)pthread_key_delete(keys[i]);
	return count;
}

size_t heap_in_use()
{
	return static_cast<size_t>(mallinfo().uordblks);
}

// What the heap holds after `count` rounds of one thing, against before them, with one round first to set up what is
// made once. The pool check above found 112 bytes left; each primitive on its own says which one keeps them.
template <class Round>
void leaves_the_heap_whole(const char *what, int count, Round round)
{
	round();
	const size_t before = heap_in_use();
	for (int i = 0; i < count; i++)
		round();
	const size_t after = heap_in_use();
	xsdk_log_write("library: heap in use %u -> %u after %d x %s", static_cast<unsigned>(before),
		static_cast<unsigned>(after), count, what);
	check(("library: " + std::to_string(count) + " x " + what + " leave the heap whole").c_str(), after == before);
}

void each_primitive_leaves_the_heap_whole()
{
	leaves_the_heap_whole("a shared_mutex locked and shared-locked", 1000, [] {
		std::shared_mutex lock;
		lock.lock();
		lock.unlock();
		lock.lock_shared();
		lock.unlock_shared();
	});
	leaves_the_heap_whole("a timed_mutex locked", 1000, [] {
		std::timed_mutex lock;
		lock.lock();
		lock.unlock();
		(void)lock.try_lock_for(0ms);
		lock.unlock();
	});
	leaves_the_heap_whole("a recursive_mutex locked twice", 1000, [] {
		std::recursive_mutex lock;
		lock.lock();
		lock.lock();
		lock.unlock();
		lock.unlock();
	});
	leaves_the_heap_whole("a condition_variable notified", 1000, [] {
		std::condition_variable_any signal;
		std::condition_variable plain;
		signal.notify_all();
		plain.notify_all();
	});
	leaves_the_heap_whole("a thread made and joined", 100, [] { std::thread([] {}).join(); });
	const unsigned slots = free_thread_slots();
	xsdk_log_write("library: %u thread-local slots are free", slots);
	check("library: a thread-local slot is free for a thread_local destructor's list", slots >= 2);
	if (slots >= 2) {
		// A crash here ended xsdk_test's run on the console, not library_check's: one line before and after each step
		// says which one it is.
		xsdk_log_write("library: thread_local steps: a thread that does nothing");
		std::thread([] {}).join();
		xsdk_log_write("library: thread_local steps: a thread with a thread_local int");
		std::thread([] {
			thread_local int number = 5;
			number++;
		}).join();
		xsdk_log_write("library: thread_local steps: a thread with a thread_local std::string, made");
		std::thread([] {
			xsdk_log_write("library: thread_local steps: in the thread, before the string");
			thread_local std::string text(100, 'x');
			xsdk_log_write("library: thread_local steps: in the thread, the string is made");
			text += 'y';
			xsdk_log_write("library: thread_local steps: in the thread, the string is changed");
		}).join();
		xsdk_log_write("library: thread_local steps: that thread joined");
		leaves_the_heap_whole("a thread that uses thread_local storage", 50, [] {
			std::thread([] {
				thread_local std::string text(100, 'x');
				text += 'y';
			}).join();
		});
	}
	leaves_the_heap_whole("a latch, a barrier and a semaphore made", 1000, [] {
		std::latch latch(1);
		std::barrier barrier(1);
		std::counting_semaphore<4> semaphore(1);
		latch.count_down();
		barrier.arrive_and_wait();
		semaphore.acquire();
	});
	leaves_the_heap_whole("an unsynchronized_pool_resource used", 200, [] {
		std::pmr::unsynchronized_pool_resource pool;
		void *block = pool.allocate(48);
		pool.deallocate(block, 48);
	});
	leaves_the_heap_whole("a synchronized_pool_resource used by one thread", 200, [] {
		std::pmr::synchronized_pool_resource pool;
		void *block = pool.allocate(48);
		pool.deallocate(block, 48);
	});
	leaves_the_heap_whole("a synchronized_pool_resource used by two threads", 50, [] {
		std::pmr::synchronized_pool_resource pool;
		std::thread other([&pool] { pool.deallocate(pool.allocate(48), 48); });
		pool.deallocate(pool.allocate(48), 48);
		other.join();
	});
}

void random_device_draws_differ()
{
	std::random_device device;
	std::set<unsigned> distinct;
	unsigned first = 0;
	bool all_equal = true;
	for (int i = 0; i < 1000; i++) {
		const unsigned value = device();
		if (i == 0)
			first = value;
		all_equal = all_equal && value == first;
		distinct.insert(value);
	}
	xsdk_log_write("library: random_device gave %u distinct values in 1,000 draws", static_cast<unsigned>(distinct.size()));
	check("library: 1,000 random_device draws are not all equal", !all_equal);
	check("library: 1,000 random_device draws hold at least 900 distinct values", distinct.size() >= 900);

	// The default draws from newlib's arc4random, which getentropy only seeds: seeded wrong, its draws still differ,
	// as the break giving zeros showed. This token draws from getentropy itself.
	std::random_device direct("getentropy");
	std::set<unsigned> drawn;
	for (int i = 0; i < 1000; i++)
		drawn.insert(direct());
	check("library: random_device(\"getentropy\") gives at least 900 distinct values in 1,000", drawn.size() >= 900);
}

uint64_t next_bits(uint64_t &state)
{
	state ^= state << 13;
	state ^= state >> 7;
	state ^= state << 17;
	return state;
}

template <class Float, class Bits>
int round_trips(int count, Bits (*bits_of)(uint64_t))
{
	uint64_t state = 0x9E3779B97F4A7C15ULL;
	int wrong = 0;
	for (int i = 0; i < count; i++) {
		const Float value = std::bit_cast<Float>(bits_of(next_bits(state)));
		if (!std::isfinite(value)) {
			i--;
			continue;
		}
		char text[64];
		const auto written = std::to_chars(text, text + sizeof text, value);
		Float read = 0;
		const auto parsed = std::from_chars(text, written.ptr, read);
		if (written.ec != std::errc{} || parsed.ec != std::errc{} || parsed.ptr != written.ptr ||
			std::memcmp(&read, &value, sizeof value) != 0)
			wrong++;
	}
	return wrong;
}

std::string shown(double value)
{
	char text[64];
	const auto written = std::to_chars(text, text + sizeof text, value);
	return std::string(text, written.ptr);
}

void charconv_round_trips_exactly()
{
	const int wrong_doubles = round_trips<double, uint64_t>(10000, [](uint64_t bits) { return bits; });
	const int wrong_floats = round_trips<float, uint32_t>(10000, [](uint64_t bits) { return static_cast<uint32_t>(bits); });
	xsdk_log_write("library: charconv round trips wrong: %d doubles, %d floats of 10,000", wrong_doubles, wrong_floats);
	check("library: to_chars then from_chars gives back 10,000 doubles exactly", wrong_doubles == 0);
	check("library: to_chars then from_chars gives back 10,000 floats exactly", wrong_floats == 0);
	check("library: to_chars gives the shortest form: 0.1, 100, 1e+21, 5e-324 and 1.5",
		shown(0.1) == "0.1" && shown(100.0) == "100" && shown(1e21) == "1e+21" && shown(5e-324) == "5e-324" &&
			shown(1.5) == "1.5");

	char text[64];
	const auto small = std::to_chars(text, text + sizeof text, 0.1f);
	check("library: to_chars of 0.1f is \"0.1\"", std::string_view(text, small.ptr) == "0.1");
	long double wide = 1.0L / 3.0L;
	const auto wide_written = std::to_chars(text, text + sizeof text, wide);
	long double wide_read = 0;
	const auto wide_parsed = std::from_chars(text, wide_written.ptr, wide_read);
	check("library: a long double round-trips through to_chars and from_chars",
		wide_written.ec == std::errc{} && wide_parsed.ec == std::errc{} && wide_read == wide);

	bool integers = true;
	uint64_t state = 12345;
	for (int i = 0; i < 2000; i++) {
		const auto value = static_cast<int64_t>(next_bits(state));
		const int base = 2 + i % 35;
		char digits[80];
		const auto written = std::to_chars(digits, digits + sizeof digits, value, base);
		int64_t read = 0;
		const auto parsed = std::from_chars(digits, written.ptr, read, base);
		integers = integers && written.ec == std::errc{} && parsed.ec == std::errc{} && read == value;
	}
	check("library: 2,000 integers round-trip through to_chars and from_chars in bases 2 to 36", integers);
	int narrow = 0;
	const char big[] = "99999999999999999999";
	const char word[] = "abc";
	check("library: from_chars gives result_out_of_range and invalid_argument where the standard has them",
		std::from_chars(big, big + sizeof big - 1, narrow).ec == std::errc::result_out_of_range &&
			std::from_chars(word, word + 3, narrow).ec == std::errc::invalid_argument);
}

// Without TBB the policies run serially, which the standard allows (decision 3); what comes out must be right.
void execution_policies_give_the_right_answers()
{
	std::vector<int> numbers(10000);
	std::iota(numbers.rbegin(), numbers.rend(), 0);
	std::sort(std::execution::par, numbers.begin(), numbers.end());
	const bool sorted = std::is_sorted(numbers.begin(), numbers.end()) && numbers.front() == 0 && numbers.back() == 9999;
	const long sum = std::reduce(std::execution::par_unseq, numbers.begin(), numbers.end(), 0L);
	std::for_each(std::execution::par, numbers.begin(), numbers.end(), [](int &n) { n += 1; });
	const long squares = std::transform_reduce(std::execution::par, numbers.begin(), numbers.begin() + 100, 0L,
		std::plus<>(), [](int n) { return static_cast<long>(n) * n; });
	check("library: sort, reduce, for_each and transform_reduce under execution::par give the right answers",
		sorted && sum == 9999L * 10000 / 2 && numbers.front() == 1 && squares == 100L * 101 * 201 / 6);
}

int make_in_a_c_way(int **out)
{
	*out = static_cast<int *>(std::malloc(sizeof(int)));
	if (!*out)
		return -1;
	**out = 77;
	return 0;
}

struct Freed
{
	void operator()(int *pointer) const { std::free(pointer); }
};

struct SeesUnwinding
{
	int *count;
	~SeesUnwinding() { *count = std::uncaught_exceptions(); }
};

struct alignas(256) Wide
{
	char bytes[256];
};

std::generator<int> fibonacci(int count)
{
	int a = 0;
	int b = 1;
	for (int i = 0; i < count; i++) {
		co_yield a;
		const int next = a + b;
		a = b;
		b = next;
	}
}

// Features that are header-only, one compile-and-run line each: GCC's code for this target has been wrong before.
void header_only_features_run()
{
	std::optional<int> maybe = 4;
	std::variant<int, std::string> either = std::string("xsdk");
	std::any anything = 42;
	check("library: optional, variant and any hold and give back what they were given",
		maybe.value_or(0) == 4 && std::get<std::string>(either) == "xsdk" && std::any_cast<int>(anything) == 42 &&
			std::visit([](const auto &v) { return std::format("{}", v); }, either) == "xsdk");

	const int values[] = {5, 6, 7, 8};
	const std::span<const int> middle = std::span(values).subspan(1, 2);
	check("library: span's subspan is the two values in the middle", middle.size() == 2 && middle[0] == 6 && middle[1] == 7);

	const auto halve = [](int n) -> std::expected<int, std::string> {
		if (n % 2)
			return std::unexpected(std::string("odd"));
		return n / 2;
	};
	check("library: expected carries a value and an error through and_then",
		halve(8).and_then(halve).value() == 2 && halve(6).and_then(halve).error() == "odd");

	std::flat_map<int, std::string> map;
	map[3] = "three";
	map[1] = "one";
	map.insert({2, "two"});
	check("library: flat_map keeps its keys sorted and finds them",
		map.keys()[0] == 1 && map.keys()[2] == 3 && map.find(2)->second == "two" && map.size() == 3);

	check("library: bit's popcount, countl_zero, byteswap, bit_cast and rotl are right",
		std::popcount(0xF0F0u) == 8 && std::countl_zero(uint32_t{1}) == 31 && std::byteswap(uint32_t{0x01020304}) == 0x04030201u &&
			std::bit_cast<uint32_t>(1.0f) == 0x3F800000u && std::rotl(uint32_t{0x80000001}, 1) == 3u);

	const auto evens = std::views::iota(1, 21) | std::views::filter([](int n) { return n % 2 == 0; }) |
		std::views::transform([](int n) { return n * n; }) | std::ranges::to<std::vector>();
	check("library: ranges' iota, filter, transform and to<vector> give ten squares", evens.size() == 10 && evens[0] == 4 &&
		evens[9] == 400);

	long fib_sum = 0;
	for (int n : fibonacci(10))
		fib_sum += n;
	check("library: std::generator yields the first ten Fibonacci numbers, which sum to 88", fib_sum == 88);

	std::move_only_function<int()> owner = [pointer = std::make_unique<int>(5)] { return *pointer; };
	check("library: move_only_function calls a lambda that owns a unique_ptr", owner() == 5);

	std::unique_ptr<int, Freed> output;
	const int made = make_in_a_c_way(std::out_ptr(output));
	check("library: out_ptr hands a C function's pointer to a unique_ptr", made == 0 && output && *output == 77);

	const char numbers[] = "12 34";
	std::ispanstream stream(std::span<const char>(numbers, sizeof numbers - 1));
	int one = 0;
	int two = 0;
	stream >> one >> two;
	check("library: ispanstream reads two integers from a span", one == 12 && two == 34);

	int shared = 0;
	std::atomic_ref<int> reference(shared);
	reference.fetch_add(5);
	reference.store(reference.load() * 2);
	std::atomic<std::shared_ptr<int>> pointer{std::make_shared<int>(1)};
	pointer.store(std::make_shared<int>(2));
	check("library: atomic_ref and atomic<shared_ptr> store and load", shared == 10 && *pointer.load() == 2);

	check("library: source_location names its line and its function",
		std::source_location::current().line() == __LINE__ &&
			std::string_view(std::source_location::current().function_name()).contains("header_only_features_run"));

	int unwinding = -1;
	try {
		SeesUnwinding probe{&unwinding};
		throw 1;
	} catch (int) {
	}
	check("library: uncaught_exceptions is 1 in a destructor while one unwinds", unwinding == 1);

	auto *wide = new Wide;
	void *raw = ::operator new(1024, std::align_val_t{512});
	check("library: new gives an over-aligned type 256 bytes and an aligned_val_t of 512 its alignment",
		reinterpret_cast<uintptr_t>(wide) % 256 == 0 && reinterpret_cast<uintptr_t>(raw) % 512 == 0);
	delete wide;
	::operator delete(raw, std::align_val_t{512});

	const double pi = 3.14159265358979323846;
	check("library: the special maths functions beta, riemann_zeta, legendre and comp_ellint_1 are right",
		std::fabs(std::beta(2.0, 3.0) - 1.0 / 12) < 1e-9 && std::fabs(std::riemann_zeta(2.0) - pi * pi / 6) < 1e-9 &&
			std::fabs(std::legendre(2, 0.5) + 0.125) < 1e-9 && std::fabs(std::comp_ellint_1(0.0) - pi / 2) < 1e-9);

	check("library: format prints a vector as a range", std::format("{}", std::vector<int>{1, 2, 3}) == "[1, 2, 3]");
}

fs::path make_directory()
{
	for (const char *root : { "game:/xsdk_stdlib_test", "cache:/xsdk_stdlib_test" }) {
		std::error_code error;
		fs::remove_all(root, error);
		if (fs::create_directory(root, error))
			return root;
	}
	return {};
}

void print_goes_to_a_file()
{
	const fs::path directory = make_directory();
	check("library: a test directory", !directory.empty());
	if (directory.empty())
		return;
	const std::string path = (directory / "print.txt").string();
	FILE *file = std::fopen(path.c_str(), "w");
	if (file) {
		std::print(file, "{} and {:>5}|{:.2f}\n", "print", 42, 2.5);
		std::println(file, "second {}", 7);
		std::fclose(file);
	}
	std::string text;
	if (FILE *back = std::fopen(path.c_str(), "r")) {
		char buffer[128] = {};
		text.assign(buffer, std::fread(buffer, 1, sizeof buffer - 1, back));
		std::fclose(back);
	}
	check("library: std::print and println write to a FILE*", text == "print and    42|2.50\nsecond 7\n");
	std::error_code error;
	fs::remove_all(directory, error);
}

// Step 5's time zones, as far as they need no new code: libstdc++'s embedded tzdata, not current_zone().
void time_zones_and_calendar_run()
{
	using namespace chrono;
	check("library: the calendar knows 2024-02-29 is a Thursday, and 2026-02-29 isn't a date",
		weekday{sys_days{2024y / February / 29}} == Thursday && !(2026y / February / 29).ok());
	try {
		const auto berlin = locate_zone("Europe/Berlin");
		const sys_time<seconds> summer = sys_days{2026y / July / 1} + 12h;
		const sys_time<seconds> winter = sys_days{2026y / January / 15} + 12h;
		const auto summer_offset = berlin->get_info(summer).offset;
		const auto winter_offset = berlin->get_info(winter).offset;
		check("library: Europe/Berlin is +2 h in summer and +1 h in winter",
			summer_offset == hours{2} && winter_offset == hours{1});
		const zoned_time shown_summer{berlin, summer};
		check("library: a zoned_time shows 12:00 UTC in July as 14:00 in Berlin",
			hh_mm_ss{shown_summer.get_local_time() - floor<days>(shown_summer.get_local_time())}.hours() == hours{14});
	} catch (const std::exception &error) {
		xsdk_log_write("library: time zones threw: %s", error.what());
		check("library: Europe/Berlin is +2 h in summer and +1 h in winter", false);
		check("library: a zoned_time shows 12:00 UTC in July as 14:00 in Berlin", false);
	}
	try {
		const auto before = utc_clock::from_sys(sys_days{2016y / December / 31});
		const auto after = utc_clock::from_sys(sys_days{2017y / January / 1});
		check("library: utc_clock counts the leap second at the end of 2016: that day lasts 86,401 s",
			duration_cast<seconds>(after - before).count() == 86401);
	} catch (const std::exception &error) {
		xsdk_log_write("library: utc_clock threw: %s", error.what());
		check("library: utc_clock counts the leap second at the end of 2016: that day lasts 86,401 s", false);
	}
}

// std::async, promises and call_once. probe_thread_local found std::async hanging the title: pthread_once ran every
// routine under one lock, and the task's thread needed a once of its own while get() waited for it inside call_once.
void async_futures_and_call_once()
{
	check("library: std::async returns its task's value", std::async(std::launch::async, [] { return 42; }).get() == 42);
	check("library: a thread_local std::string in a std::async task", std::async(std::launch::async, [] {
		thread_local std::string text(100, 'x');
		text += 'y';
		return text.size();
	}).get() == 101);
	check("library: a std::async task's exception comes out of get()", [] {
		try {
			std::async(std::launch::async, []() -> int { throw std::runtime_error("from the task"); }).get();
		} catch (const std::runtime_error &) {
			return true;
		}
		return false;
	}());

	std::once_flag outer;
	std::once_flag inner;
	std::atomic<int> inner_ran{0};
	std::call_once(outer, [&] {
		std::thread([&] { std::call_once(inner, [&] { inner_ran++; }); }).join();
	});
	check("library: a call_once routine can wait for a thread that runs another call_once", inner_ran.load() == 1);

	std::once_flag shared;
	std::atomic<int> shared_ran{0};
	std::vector<std::thread> threads;
	for (int t = 0; t < 8; t++)
		threads.emplace_back([&] { std::call_once(shared, [&] { shared_ran++; std::this_thread::sleep_for(5ms); }); });
	for (std::thread &thread : threads)
		thread.join();
	check("library: eight threads on one once_flag run its routine once", shared_ran.load() == 1);

	std::promise<int> promise;
	std::shared_future<int> future = promise.get_future().share();
	std::atomic<int> sum{0};
	threads.clear();
	for (int t = 0; t < 4; t++)
		threads.emplace_back([&] { sum += future.get(); });
	std::this_thread::sleep_for(10ms);
	promise.set_value(5);
	for (std::thread &thread : threads)
		thread.join();
	check("library: four threads wait on one shared_future and all get its value", sum.load() == 20);

	std::packaged_task<int(int)> task([](int x) { return x * 2; });
	std::future<int> doubled = task.get_future();
	std::thread(std::move(task), 21).join();
	check("library: a packaged_task run on a thread fills its future", doubled.get() == 42);
}

std::atomic<int> destruction_order;
int first_key_ended_at;
int second_key_ended_at;

void first_key_destructor(void *)
{
	first_key_ended_at = ++destruction_order;
}

void second_key_destructor(void *)
{
	second_key_ended_at = ++destruction_order;
}

std::atomic<int> concurrent_destroyed;

struct Counted
{
	std::string text{std::string(100, 'x')};
	~Counted() { concurrent_destroyed++; }
};

// A thread's key destructors run newest key first, so libstdc++'s list of thread_local destructors (its key is made
// after emutls's) runs before emutls frees the objects. Run the other way, two threads ending together crashed the
// title: one's destructors read blocks the other had already taken from the heap.
void thread_local_objects_end_before_their_storage()
{
	pthread_key_t first;
	pthread_key_t second;
	const bool made = pthread_key_create(&first, first_key_destructor) == 0 && pthread_key_create(&second, second_key_destructor) == 0;
	check("library: two thread-specific keys with destructors are made", made);
	if (made) {
		destruction_order = 0;
		std::thread([&] {
			(void)pthread_setspecific(first, &first);
			(void)pthread_setspecific(second, &second);
		}).join();
		check("library: a thread's key destructors run newest key first", second_key_ended_at == 1 && first_key_ended_at == 2);
		(void)pthread_key_delete(first);
		(void)pthread_key_delete(second);
	}

	constexpr int THREADS = 4;
	constexpr int ROUNDS = 50;
	concurrent_destroyed = 0;
	std::atomic<int> wrong{0};
	for (int round = 0; round < ROUNDS; round++) {
		std::vector<std::thread> threads;
		for (int t = 0; t < THREADS; t++) {
			threads.emplace_back([&] {
				thread_local Counted counted;
				thread_local std::string text(100, 'y');
				counted.text += 'z';
				text += 'z';
				if (counted.text.size() != 101 || text.size() != 101)
					wrong++;
			});
		}
		for (std::thread &thread : threads)
			thread.join();
	}
	check("library: four threads at once, 50 rounds, each with thread_local objects that have destructors",
		wrong.load() == 0 && concurrent_destroyed.load() == THREADS * ROUNDS);
}

// A shared_timed_mutex gives up near its limit, a writer while it's read and a reader while it's written.
void a_shared_timed_mutex_times_out()
{
	std::shared_timed_mutex mutex;
	bool writer_refused = false;
	bool reader_refused = false;
	const auto refused_in_time = [](auto attempt) {
		const Clock::time_point start = Clock::now();
		const bool taken = attempt();
		const double waited = milliseconds_since(start);
		return !taken && waited >= 18.0 && waited <= 30.0;
	};
	mutex.lock_shared();
	std::thread([&] { writer_refused = refused_in_time([&] { return mutex.try_lock_for(20ms); }); }).join();
	mutex.unlock_shared();
	mutex.lock();
	std::thread([&] { reader_refused = refused_in_time([&] { return mutex.try_lock_shared_for(20ms); }); }).join();
	mutex.unlock();
	const bool written = mutex.try_lock_for(20ms);
	if (written)
		mutex.unlock();
	const bool read = mutex.try_lock_shared_for(20ms);
	if (read)
		mutex.unlock_shared();
	check("library: shared_timed_mutex times out a writer while read and a reader while written",
		writer_refused && reader_refused && written && read);
}

void the_other_clocks_and_types_run()
{
	const chrono::sys_seconds new_year = chrono::sys_days{ chrono::year{ 2020 } / 1 / 1 };
	const chrono::utc_seconds utc = chrono::utc_clock::from_sys(new_year);
	check("library: tai_clock is 37 s and gps_clock 18 s ahead of UTC in 2020",
		std::format("{:%F %T}", chrono::tai_clock::from_utc(utc)) == "2020-01-01 00:00:37" &&
			std::format("{:%F %T}", chrono::gps_clock::from_utc(utc)) == "2020-01-01 00:00:18");
	const auto back = chrono::clock_cast<chrono::system_clock>(chrono::clock_cast<chrono::file_clock>(new_year));
	const chrono::duration<double> apart =
		chrono::clock_cast<chrono::system_clock>(chrono::file_clock::now()) - chrono::system_clock::now();
	check("library: file_clock keeps the system's time", back == new_year && std::fabs(apart.count()) < 1.0);

	// Read through volatile, so the console divides.
	volatile float one = 1.0f;
	const std::float32_t third32 = static_cast<std::float32_t>(one) / 3.0f32;
	const std::float64_t third64 = static_cast<std::float64_t>(one) / 3.0f64;
	check("library: float32_t and float64_t compute and format",
		std::format("{}", third32) == "0.33333334" && std::format("{}", third64) == "0.3333333333333333");
	// The console's cache lines are 128 bytes.
	xsdk_log_write("library: hardware_destructive_interference_size %u",
		static_cast<unsigned>(std::hardware_destructive_interference_size));
	check("library: hardware_destructive_interference_size is a 128-byte cache line",
		std::hardware_destructive_interference_size == 128);
}

bool write_text(const fs::path &path, std::string_view text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
	file.close();
	return file.good();
}

std::string read_text(const fs::path &path)
{
	std::ifstream file(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// The operations of std::filesystem that test_cpp_filesystem and test_cpp_library leave out.
void filesystem_operations_run()
{
	const fs::path directory = make_directory();
	check("library: a directory for the filesystem operations", !directory.empty());
	if (directory.empty())
		return;
	const fs::path tree = directory / "tree";
	const fs::path top = tree / "top.txt";
	const fs::path below = tree / "inner" / "below.txt";
	std::error_code error;
	fs::create_directories(tree / "inner", error);
	const bool written = !error && write_text(top, "top") && write_text(below, "below");

	unsigned entries = 0;
	int deepest = 0;
	for (auto at = fs::recursive_directory_iterator(tree, error); !error && at != fs::recursive_directory_iterator();
		at.increment(error)) {
		entries++;
		deepest = std::max(deepest, at.depth());
	}
	check("library: recursive_directory_iterator walks a folder, the folder in it and both files",
		written && !error && entries == 3 && deepest == 1);

	const fs::path copy = tree / "copy.txt";
	const bool copied = fs::copy_file(top, copy, error) && !error && read_text(copy) == "top";
	const bool refused = !fs::copy_file(below, copy, error) && error == std::errc::file_exists;
	const bool overwritten =
		fs::copy_file(below, copy, fs::copy_options::overwrite_existing, error) && !error && read_text(copy) == "below";
	check("library: copy_file copies, refuses to overwrite and overwrites when told", copied && refused && overwritten);

	const fs::path other = directory / "other";
	fs::copy(tree, other, fs::copy_options::recursive, error);
	check("library: copy takes a tree whole",
		!error && read_text(other / "top.txt") == "top" && read_text(other / "inner" / "below.txt") == "below");

	const fs::path round_about = tree / "inner" / ".." / "top.txt";
	const fs::path real = fs::canonical(round_about, error);
	const bool resolved = !error && real.filename() == "top.txt" && real.string().find("..") == std::string::npos;
	(void)fs::canonical(tree / "missing.txt", error);
	check("library: canonical takes .. out of a path that is there, and refuses one that isn't",
		resolved && error == std::errc::no_such_file_or_directory);

	const bool same = fs::equivalent(top, round_about, error) && !error;
	const bool different = !fs::equivalent(top, below, error) && !error;
	check("library: equivalent tells a file by two paths from another file", same && different);

	fs::create_directory(directory / "empty", error);
	const bool empty = fs::is_empty(directory / "empty", error) && !error;
	const bool holding = !fs::is_empty(tree, error) && !error;
	check("library: is_empty tells an empty folder from one that holds files",
		empty && holding && !fs::is_empty(top, error) && !error);

	const bool file_seen = fs::is_regular_file(fs::symlink_status(top, error)) && !error;
	check("library: symlink_status sees a file and a folder as they are",
		file_seen && fs::is_directory(fs::symlink_status(tree, error)) && !error);

	const fs::path before = fs::current_path(error);
	fs::current_path(tree, error);
	const bool moved = !error && read_text("top.txt") == "top";
	fs::current_path(before, error);
	check("library: current_path moves where relative names start", moved && !error);

	const bool down = fs::relative(below, tree, error) == fs::path("inner/below.txt") && !error;
	check("library: relative and proximate give the way from one path to another",
		down && fs::proximate(tree, below.parent_path(), error) == fs::path("..") && !error);

	constexpr size_t BIG_BYTES = 8 << 20;
	const uintmax_t free_before = fs::space(directory, error).available;
	const bool grown = !error && write_text(directory / "big.bin", std::string(BIG_BYTES, 'x'));
	const uintmax_t taken = free_before - fs::space(directory, error).available;
	xsdk_log_write("library: a file of %u bytes took %llu of the free space", static_cast<unsigned>(BIG_BYTES),
		static_cast<unsigned long long>(taken));
	// A MiB over for the clusters and for the log, which grows beside it.
	check("library: space goes down by what a file takes",
		grown && !error && taken >= BIG_BYTES && taken < BIG_BYTES + (1 << 20));

	fs::remove_all(directory, error);
}

// A C function that takes a pointer and leaves another in its place, for inout_ptr.
void count_up_in_a_c_way(int **value)
{
	const int old = **value;
	delete *value;
	*value = new int(old + 1);
}

enum class Shade : short { dark = 7, light = 9 };

int lightness(Shade shade)
{
	switch (shade) {
	case Shade::dark:
		return 1;
	case Shade::light:
		return 2;
	}
	std::unreachable();
}

void a_stop_request_wakes_a_waiter()
{
	std::mutex mutex;
	std::condition_variable_any signal;
	bool woken_by_stop = false;
	bool called = false;
	std::jthread waiter([&](std::stop_token token) {
		std::unique_lock lock(mutex);
		woken_by_stop = !signal.wait(lock, token, [] { return false; }) && token.stop_requested();
	});
	const std::stop_callback callback(waiter.get_stop_token(), [&] { called = true; });
	std::this_thread::sleep_for(5ms);
	waiter.request_stop();
	waiter.join();
	check(
		"library: a stop request wakes a jthread waiting on its token, and runs the callback", woken_by_stop && called);
}

// The names of the inventory that nothing else here uses. Their inputs go through volatile, so the console computes.
void the_small_features_run()
{
	char buffer[256];
	std::pmr::monotonic_buffer_resource arena(buffer, sizeof buffer, std::pmr::null_memory_resource());
	const char *const first = static_cast<char *>(arena.allocate(64, 8));
	const char *const second = static_cast<char *>(arena.allocate(64, 8));
	bool refused = false;
	try {
		(void)arena.allocate(512, 8);
	} catch (const std::bad_alloc &) {
		refused = true;
	}
	check("library: monotonic_buffer_resource hands out its buffer and no more",
		first >= buffer && second >= first + 64 && second + 64 <= buffer + sizeof buffer && refused);

	std::mutex one;
	std::mutex other;
	int count = 0;
	{
		const std::jthread forwards([&] {
			for (int i = 0; i < 1000; i++) {
				const std::scoped_lock lock(one, other);
				count++;
			}
		});
		const std::jthread backwards([&] {
			for (int i = 0; i < 1000; i++) {
				const std::scoped_lock lock(other, one);
				count++;
			}
		});
	}
	check("library: scoped_lock takes two mutexes in either order and counts whole", count == 2000);

	a_stop_request_wakes_a_waiter();

	volatile int twelve = 12;
	const int dozen = twelve;
	std::vector<int> hundred(100);
	std::iota(hundred.begin(), hundred.end(), 0);
	std::vector<int> picked;
	std::mt19937 engine(static_cast<unsigned>(dozen));
	std::sample(hundred.begin(), hundred.end(), std::back_inserter(picked), 10, engine);
	check("library: clamp, gcd, lcm, sample and numbers::pi give the right answers",
		std::clamp<int>(dozen, 0, 9) == 9 && std::gcd<int, int>(dozen, 18) == 6 &&
			std::lcm<int, int>(dozen, 18) == 36 && picked.size() == 10 && std::ranges::is_sorted(picked) &&
			std::ranges::adjacent_find(picked) == picked.end() &&
			std::fabs(std::cos(std::numbers::pi * dozen) - 1.0) < 1e-12);

	const std::flat_set<int> set{ dozen, 3, 7, 3 };
	check("library: flat_set keeps one of each key, sorted",
		std::ranges::equal(set, std::vector<int>{ 3, 7, 12 }) && set.contains(7) && !set.contains(4));

	std::unique_ptr<int> owned = std::make_unique<int>(dozen);
	count_up_in_a_c_way(std::inout_ptr(owned));
	check("library: inout_ptr hands a unique_ptr to a C function and takes what comes back", owned && *owned == 13);

	volatile Shade shade = Shade::light;
	check("library: to_underlying gives an enum's number, and a switch ends in unreachable",
		std::to_underlying(Shade::dark) == 7 && lightness(shade) == 2);
}

} // namespace

extern "C" void test_cpp_stdlib(void)
{
	struct Step
	{
		const char *name;
		void (*run)();
	};
	const Step steps[] = {
		{"shared_mutex", shared_mutex_shares_for_readers_and_not_for_writers},
		{"shared_timed_mutex", a_shared_timed_mutex_times_out},
		{"timed mutexes", timed_mutexes_time_out_near_their_limit},
		{"barrier, latch and semaphores", barrier_latch_and_semaphores_across_six_threads},
		{"osyncstream", osyncstream_keeps_lines_whole},
		{"a pool resource shared by six threads", a_pool_resource_shared_by_six_threads_leaves_the_heap_whole},
		{"the heap after each primitive", each_primitive_leaves_the_heap_whole},
		{"async, futures and call_once", async_futures_and_call_once},
		{"thread_local objects in threads that end together", thread_local_objects_end_before_their_storage},
		{"random_device", random_device_draws_differ},
		{"charconv", charconv_round_trips_exactly},
		{"execution policies", execution_policies_give_the_right_answers},
		{"header-only features", header_only_features_run},
		{"print", print_goes_to_a_file},
		{"time zones and the calendar", time_zones_and_calendar_run},
		{"the other clocks and types", the_other_clocks_and_types_run},
		{"filesystem operations", filesystem_operations_run},
		{"the small features", the_small_features_run},
	};
	constexpr size_t COUNT = sizeof steps / sizeof steps[0];
	xsdk_log_write("library: %u thread-local slots are free at the start", free_thread_slots());
	for (size_t i = 0; i < COUNT; i++) {
		status_note(steps[i].name, static_cast<double>(i) / COUNT);
		steps[i].run();
	}
}
