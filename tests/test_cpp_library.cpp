#include <malloc.h>
#include <pthread.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <clocale>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cuchar>
#include <filesystem>
#include <fstream>
#include <locale>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "../src/zone_private.h"
#include "tests.h"
#include "xsdk/jit.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"

namespace fs = std::filesystem;

// Milestone 79 step 2 (docs/scope/79-cpp-library.md): what the toolchain rebuild with the second ABI changed, seen from
// C++: a mutex that holds its critical section, a 64-bit off_t, the names libstdc++ now has, a __clear_cache that
// flushes, the headers libstdc++ sees, and <cuchar>.

static_assert(sizeof(off_t) == 8, "off_t is 64 bits");
static_assert(sizeof(std::streamoff) == 8, "streamoff is 64 bits");
static_assert(sizeof(pthread_mutex_t) == 32, "a state word and a critical section");

namespace
{

constexpr int MUTEX_COUNT = 10000;
constexpr int RACE_ROUNDS = 20000;
constexpr int RACE_THREADS = 6;
constexpr int RACE_INCREMENTS = 50;
constexpr size_t CACHE_LINE_BYTES = 128;

// What std::mutex leaked before: each one that was locked took 28 bytes of the heap for good.
void mutexes_keep_the_heap_whole()
{
	const size_t before = static_cast<size_t>(mallinfo().uordblks);
	for (int i = 0; i < MUTEX_COUNT; i++) {
		std::mutex mutex;
		mutex.lock();
		mutex.unlock();
	}
	const size_t after = static_cast<size_t>(mallinfo().uordblks);
	xsdk_log_write("library: heap in use %u -> %u after %d std::mutex", static_cast<unsigned>(before),
		static_cast<unsigned>(after), MUTEX_COUNT);
	check("library: 10,000 std::mutex locked and let go leave the heap whole", after == before);
}

void zeroed_memory_is_a_mutex()
{
	auto *mutex = static_cast<pthread_mutex_t *>(calloc(1, sizeof(pthread_mutex_t)));
	if (!mutex) {
		check("library: calloc of a mutex", false);
		return;
	}
	const bool locked = pthread_mutex_lock(mutex) == 0 && pthread_mutex_lock(mutex) == 0;
	const bool freed = pthread_mutex_unlock(mutex) == 0 && pthread_mutex_unlock(mutex) == 0;
	const bool again = pthread_mutex_trylock(mutex) == 0 && pthread_mutex_unlock(mutex) == 0;
	check("library: zeroed memory is a mutex that locks twice, and unlocks twice", locked && freed && again);
	free(mutex);
	pthread_mutex_t on_stack = PTHREAD_MUTEX_INITIALIZER;
	check("library: PTHREAD_MUTEX_INITIALIZER is all zeros", [&] {
		unsigned char zeros[sizeof(on_stack)] = {};
		return std::memcmp(&on_stack, zeros, sizeof(on_stack)) == 0;
	}());
}

// Threads that meet a mutex for the first time at once: the one that wins sets its critical section up, and the rest
// must wait for it, so the count comes out whole. Six threads, each on a hardware thread of its own (an unplaced thread
// runs where its creator does, and threads that never run at once never race), made once and used for every round: a
// round zeroes the mutex, lets the six go together and counts. Broken on purpose
// (tests/breaks/library_mutex_race.patch) it takes more rounds than a hundred to lose a count.
struct Race {
	alignas(16) pthread_mutex_t mutex;
	int counter = 0;
	std::atomic<int> generation{ 0 };
	std::atomic<int> arrived{ 0 };
	std::atomic<int> finished{ 0 };
	std::atomic<bool> quit{ false };
};

// A round takes about a millisecond; broken on purpose a thread can be left on a critical section that was set up
// twice, and wait there for good.
constexpr std::chrono::seconds RACE_ROUND_LIMIT{ 3 };

void first_use_is_raced()
{
	Race *const race = new Race;
	std::vector<std::thread> threads;
	for (int i = 0; i < RACE_THREADS; i++) {
		threads.emplace_back([race, i] {
			(void)xsdk_thread_move(static_cast<uint32_t>(i % XSDK_HARDWARE_THREADS));
			int seen = 0;
			for (;;) {
				while (race->generation.load() == seen && !race->quit.load())
					std::this_thread::yield();
				if (race->quit.load())
					return;
				seen = race->generation.load();
				race->arrived.fetch_add(1);
				while (race->arrived.load() < RACE_THREADS) {
				}
				for (int n = 0; n < RACE_INCREMENTS; n++) {
					(void)pthread_mutex_lock(&race->mutex);
					race->counter++;
					(void)pthread_mutex_unlock(&race->mutex);
				}
				race->finished.fetch_add(1);
			}
		});
	}
	bool whole = true;
	bool stuck = false;
	int lost_in = 0;
	for (int round = 0; round < RACE_ROUNDS && whole; round++) {
		std::memset(&race->mutex, 0, sizeof(race->mutex));
		race->counter = 0;
		race->arrived.store(0);
		race->finished.store(0);
		race->generation.fetch_add(1);
		const auto start = std::chrono::steady_clock::now();
		while (race->finished.load() < RACE_THREADS) {
			if (std::chrono::steady_clock::now() - start > RACE_ROUND_LIMIT) {
				stuck = true;
				break;
			}
			std::this_thread::yield();
		}
		whole = !stuck && race->counter == RACE_THREADS * RACE_INCREMENTS;
		lost_in = round;
	}
	if (stuck) {
		// Threads waiting on a broken critical section never come back: leave them and what they use where they are.
		for (std::thread &thread : threads)
			thread.detach();
		xsdk_log_write("library: round %d of the first-use race never finished, %d of %d threads done", lost_in,
			race->finished.load(), RACE_THREADS);
	} else {
		race->quit.store(true);
		for (std::thread &thread : threads)
			thread.join();
		if (!whole)
			xsdk_log_write("library: the count came out %d of %d in round %d", race->counter,
				RACE_THREADS * RACE_INCREMENTS, lost_in);
		delete race;
	}
	check("library: six threads racing a mutex's first use count whole", whole);
}

void names_libstdcxx_has_now()
{
	void *const block = std::aligned_alloc(256, 1024);
	check("library: std::aligned_alloc gives a 256-byte aligned block",
		block && reinterpret_cast<uintptr_t>(block) % 256 == 0);
	std::free(block);
	std::timespec time{};
	const int base = std::timespec_get(&time, TIME_UTC);
	// 2020-01-01; the console's clock may be wrong, but not by years back.
	check("library: std::timespec_get gives TIME_UTC and a time after 2020",
		base == TIME_UTC && time.tv_sec > 1577836800);
	check("library: std::timespec_get refuses another base", std::timespec_get(&time, 0) == 0);
	// Taking the addresses links the functions; calling quick_exit would end the run. The pointers are volatile so the
	// compiler can't fold the comparison away.
	void (*volatile quick)(int) = &std::quick_exit;
	int (*volatile at_quick)(void (*)()) = &std::at_quick_exit;
	check("library: std::quick_exit and std::at_quick_exit link", quick != nullptr && at_quick != nullptr);
}

[[gnu::noinline]] long long take(const volatile long long *from)
{
	return *from;
}

[[gnu::noinline]] void count_one(int *count)
{
	(*count)++;
}

// A record form sets CR0 from the low 32 bits on the console, so the toolchain's GCC makes none on a 64-bit value
// (docs/scope/79-findings.md, F26). Each of these keeps a long long over a call and tests it, which it used to compile
// to `mr.` and a branch.
[[gnu::noinline]] long long count_if_negative(const volatile long long *from, int *count)
{
	const long long value = take(from);
	if (value < 0)
		count_one(count);
	return value;
}

[[gnu::noinline]] long long count_if_positive(const volatile long long *from, int *count)
{
	const long long value = take(from);
	if (value > 0)
		count_one(count);
	return value;
}

[[gnu::noinline]] long long count_if_not_zero(const volatile long long *from, int *count)
{
	const long long value = take(from);
	if (value != 0)
		count_one(count);
	return value;
}

void long_longs_are_tested_whole()
{
	// 2^31 and a bit, whose low word looks negative, and plus and minus 2^32, whose low word is zero.
	static const volatile long long values[] = { 0x90000000LL, 0x100000000LL, -0x100000000LL };
	int negative = 0;
	int positive = 0;
	int not_zero = 0;
	for (const volatile long long &value : values) {
		(void)count_if_negative(&value, &negative);
		(void)count_if_positive(&value, &positive);
		(void)count_if_not_zero(&value, &not_zero);
	}
	xsdk_log_write(
		"library: of three long longs %d are negative, %d positive, %d not zero", negative, positive, not_zero);
	check("library: a long long is tested whole, at 2^31 and at plus and minus 2^32",
		negative == 1 && positive == 2 && not_zero == 3);
}

void clear_cache_flushes()
{
	void *pool;
	size_t bytes;
	xsdk_jit_pool(&pool, &bytes);
	if (bytes < 2 * CACHE_LINE_BYTES) {
		check("library: the executable pool is there", false);
		return;
	}
	auto *code = static_cast<uint32_t *>(pool);
	auto function = reinterpret_cast<uint32_t (*)()>(pool);
	code[0] = 0x3860002A; // li r3,42
	code[1] = 0x4E800020; // blr
	__builtin___clear_cache(reinterpret_cast<char *>(code), reinterpret_cast<char *>(code + 2));
	check("library: code flushed with __builtin___clear_cache returns 42", function() == 42);
	code[0] = 0x38600063; // li r3,99
	__builtin___clear_cache(reinterpret_cast<char *>(code), reinterpret_cast<char *>(code + 2));
	check("library: rewritten code flushed with __builtin___clear_cache returns 99", function() == 99);
	// A range that begins in the middle of a line and ends past the next.
	auto *across =
		reinterpret_cast<uint32_t *>(static_cast<unsigned char *>(pool) + CACHE_LINE_BYTES - sizeof(uint32_t));
	auto across_function = reinterpret_cast<uint32_t (*)()>(across);
	across[0] = 0x38600029; // li r3,41
	across[1] = 0x38630001; // addi r3,r3,1
	across[2] = 0x4E800020; // blr
	__builtin___clear_cache(reinterpret_cast<char *>(across) + 1, reinterpret_cast<char *>(across + 3));
	check("library: a range across two lines flushed with __builtin___clear_cache returns 42", across_function() == 42);
}

// C.UTF-8 is the one multibyte locale beside "C" (newlib's generic model); U+20AC is three bytes and U+1F600 four,
// which UTF-16 holds as a pair.
void uchar_converts()
{
	const char *const set = std::setlocale(LC_CTYPE, "C.UTF-8");
	check("library: the C.UTF-8 locale is there", set != nullptr);
	if (!set)
		return;
	std::mbstate_t state{};
	char out[8] = {};
	size_t length = std::c32rtomb(out, U'€', &state);
	check("library: c32rtomb writes U+20AC as E2 82 AC",
		length == 3 && static_cast<unsigned char>(out[0]) == 0xE2 && static_cast<unsigned char>(out[1]) == 0x82 &&
			static_cast<unsigned char>(out[2]) == 0xAC);

	char32_t c32 = 0;
	state = {};
	length = std::mbrtoc32(&c32, "\xE2\x82\xAC", 3, &state);
	check("library: mbrtoc32 reads E2 82 AC as U+20AC", length == 3 && c32 == U'€');

	char16_t c16 = 0;
	state = {};
	length = std::mbrtoc16(&c16, "\xF0\x9F\x98\x80", 4, &state);
	const bool high = length == 4 && c16 == 0xD83D;
	length = std::mbrtoc16(&c16, "", 1, &state);
	check("library: mbrtoc16 gives U+1F600 as D83D, then DE00 with (size_t)-3",
		high && length == static_cast<size_t>(-3) && c16 == 0xDE00);

	state = {};
	size_t first = std::c16rtomb(out, 0xD83D, &state);
	size_t second = std::c16rtomb(out, 0xDE00, &state);
	check("library: c16rtomb writes D83D DE00 as the four bytes of U+1F600",
		first == 0 && second == 4 && static_cast<unsigned char>(out[0]) == 0xF0 &&
			static_cast<unsigned char>(out[3]) == 0x80);
	// UTF-8 units: the first comes with the call that reads the character, the rest with (size_t)-3.
	char8_t c8 = 0;
	state = {};
	length = std::mbrtoc8(&c8, "\xE2\x82\xAC", 3, &state);
	const bool first_unit = length == 3 && c8 == 0xE2;
	const size_t second_length = std::mbrtoc8(&c8, "", 1, &state);
	const bool second_unit = second_length == static_cast<size_t>(-3) && c8 == 0x82;
	const size_t third_length = std::mbrtoc8(&c8, "", 1, &state);
	check("library: mbrtoc8 gives U+20AC as E2, then 82 and AC with (size_t)-3",
		first_unit && second_unit && third_length == static_cast<size_t>(-3) && c8 == 0xAC);
	state = {};
	const size_t held_1 = std::c8rtomb(out, 0xE2, &state);
	const size_t held_2 = std::c8rtomb(out, 0x82, &state);
	const size_t whole = std::c8rtomb(out, 0xAC, &state);
	check("library: c8rtomb holds E2 82 until AC, then writes the three bytes",
		held_1 == 0 && held_2 == 0 && whole == 3 && static_cast<unsigned char>(out[0]) == 0xE2 &&
			static_cast<unsigned char>(out[2]) == 0xAC);
	state = {};
	check("library: c16rtomb refuses a lone low surrogate",
		std::c16rtomb(out, 0xDE00, &state) == static_cast<size_t>(-1));
	state = {};
	check("library: c32rtomb refuses a code point past U+10FFFF",
		std::c32rtomb(out, 0x110000, &state) == static_cast<size_t>(-1));
	(void)std::setlocale(LC_CTYPE, "C");
}

fs::path make_directory()
{
	for (const char *root : { "game:/xsdk_lib_test", "cache:/xsdk_lib_test" }) {
		std::error_code error;
		fs::remove_all(root, error);
		if (fs::create_directory(root, error))
			return root;
	}
	return {};
}

// F20: libstdc++ sets a time through utime once the sysroot's <utime.h> declares it; FATX keeps two-second steps.
void filesystem_sees_the_sysroot_headers()
{
	const fs::path directory = make_directory();
	check("library: a test directory", !directory.empty());
	if (directory.empty())
		return;
	const fs::path file = directory / "stamped.txt";
	std::ofstream(file) << "x";
	std::error_code error;
	const fs::file_time_type wanted = fs::file_time_type::clock::now() - std::chrono::hours(24 * 30);
	fs::last_write_time(file, wanted, error);
	check("library: last_write_time sets a time", !error);
	if (error)
		xsdk_log_write("library: last_write_time: %s", error.message().c_str());
	const fs::file_time_type got = fs::last_write_time(file, error);
	const auto difference = got > wanted ? got - wanted : wanted - got;
	check("library: last_write_time reads it back within 2 s", !error && difference <= std::chrono::seconds(2));

	const fs::space_info space = fs::space(directory, error);
	struct statvfs disk;
	const bool known = !error && statvfs(directory.c_str(), &disk) == 0;
	xsdk_log_write("library: fs::space available %llu bytes, statvfs %llu",
		static_cast<unsigned long long>(space.available),
		known ? static_cast<unsigned long long>(disk.f_bavail) * disk.f_frsize : 0ULL);
	check("library: fs::space has what statvfs has",
		known && space.available == static_cast<uintmax_t>(disk.f_bavail) * disk.f_frsize);
	fs::remove_all(directory, error);
}

// Step 4: no links, the owner's write bit as the only permission, and a temporary folder. The permission check takes
// the test directory to be on FATX, which keeps no read-only attribute, as test_files.c's chmod check does.
void filesystem_without_links_or_permissions()
{
	const fs::path directory = make_directory();
	if (directory.empty())
		return;
	const fs::path file = directory / "plain.txt";
	std::ofstream(file) << "x";

	std::error_code symbolic;
	fs::create_symlink(file, directory / "symbolic", symbolic);
	std::error_code hard;
	fs::create_hard_link(file, directory / "hard", hard);
	bool thrown = false;
	try {
		fs::create_symlink(file, directory / "symbolic");
	} catch (const fs::filesystem_error &error) {
		thrown = error.code() == std::errc::not_supported;
	}
	std::error_code read;
	(void)fs::read_symlink(file, read);
	std::error_code counted;
	const uintmax_t links = fs::hard_link_count(file, counted);
	xsdk_log_write("library: create_symlink %d, create_hard_link %d, read_symlink %d, thrown %d, links %llu",
		symbolic.value(), hard.value(), read.value(), thrown, static_cast<unsigned long long>(links));
	check("library: links are refused with ENOTSUP, a file has one and reads as none",
		symbolic == std::errc::not_supported && hard == std::errc::not_supported && thrown &&
			read == std::errc::invalid_argument && !counted && links == 1);

	std::error_code removed;
	fs::permissions(file, fs::perms::owner_write, fs::perm_options::remove, removed);
	std::error_code added;
	fs::permissions(file, fs::perms::owner_write, fs::perm_options::add, added);
	std::error_code error;
	const fs::perms after = fs::status(file, error).permissions();
	xsdk_log_write("library: permissions: write bit removed %d, added %d, mode %o", removed.value(), added.value(),
		static_cast<unsigned>(after));
	check("library: permissions keeps the write bit and refuses to drop it with EPERM",
		removed == std::errc::operation_not_permitted && !added && !error &&
			(after & fs::perms::owner_write) != fs::perms::none);
	fs::remove_all(directory, error);
}

// xsdk_test's title ID, and those of library_check and library_break (Makefile).
bool is_a_test_title(const std::string &name)
{
	return name == "5853444B" || name == "58534455" || name == "58534456";
}

void temp_directory_is_the_titles_own()
{
	std::error_code error;
	const fs::path first = fs::temp_directory_path(error);
	xsdk_log_write("library: temp_directory_path %s: %s", first.c_str(), error.message().c_str());
	check("library: temp_directory_path is hdd:'s folder named by the title ID",
		!error && first.parent_path() == "hdd:/.xsdk_tmp" && is_a_test_title(first.filename().string()));
	// Gone, it is made again by the next question.
	std::error_code gone;
	if (!first.empty())
		fs::remove_all(first, gone);
	const fs::path second = fs::temp_directory_path(error);
	std::string read;
	if (!error) {
		std::ofstream(second / "temp.txt") << "kept";
		std::ifstream(second / "temp.txt") >> read;
		fs::remove(second / "temp.txt", gone);
	}
	check("library: temp_directory_path makes its folder when asked, and takes a file",
		!first.empty() && !error && second == first && read == "kept");
}

// Step 5: the zone table against libstdc++'s own data, the names it gives, and current_zone on this console.

// When a rule's change comes in a year, the clocks standing minutes_east of UTC just before it.
std::chrono::sys_seconds change_at(const XsdkZoneChange &change, std::chrono::year year, int minutes_east)
{
	using namespace std::chrono;
	const month month_of_change{ change.month };
	const weekday day{ change.day };
	const sys_days date = change.week == 5 ? sys_days{ year / month_of_change / day[last] }
										   : sys_days{ year / month_of_change / day[change.week] };
	return sys_seconds{ date } + hours{ change.hour } - minutes{ minutes_east };
}

bool keeps_the_rule(const std::chrono::time_zone &zone, const XsdkZoneRule &rule)
{
	using namespace std::chrono;
	const auto offset = [&zone](sys_seconds at) { return zone.get_info(at).offset; };
	const seconds standard = minutes{ rule.standard_east };
	const seconds daylight = minutes{ rule.daylight_east };
	const year checked{ 2027 };
	if (rule.start.month == 0)
		return offset(sys_days{ checked / January / 15 }) == standard &&
			offset(sys_days{ checked / July / 15 }) == standard;
	const sys_seconds start = change_at(rule.start, checked, rule.standard_east);
	const sys_seconds end = change_at(rule.end, checked, rule.daylight_east);
	return offset(start - 1s) == standard && offset(start) == daylight && offset(end - 1s) == daylight &&
		offset(end) == standard;
}

void zone_table_matches_the_data()
{
	size_t kept = 0;
	for (size_t i = 0; i < xsdk_zone_rule_count; i++) {
		const XsdkZoneRule &rule = xsdk_zone_rules[i];
		try {
			if (keeps_the_rule(*std::chrono::locate_zone(rule.name), rule))
				kept++;
			else
				xsdk_log_write("library: %s doesn't keep its rule", rule.name);
		} catch (const std::exception &error) {
			xsdk_log_write("library: %s: %s", rule.name, error.what());
		}
	}
	xsdk_log_write("library: %u of %u zones keep their rule", static_cast<unsigned>(kept),
		static_cast<unsigned>(xsdk_zone_rule_count));
	check("library: every zone of xsdk's table keeps its rule in libstdc++'s data", kept == xsdk_zone_rule_count);
}

// XAM's form of a zone, minutes west of UTC, with Sunday changes; month 0 for no daylight saving.
TIME_ZONE_INFORMATION console_zone(
	int bias, int start_month, int start_week, int start_hour, int end_month, int end_week, int end_hour)
{
	TIME_ZONE_INFORMATION info{};
	info.bias = bias;
	info.daylight_date.month = static_cast<uint16_t>(start_month);
	info.daylight_date.day = static_cast<uint16_t>(start_week);
	info.daylight_date.hour = static_cast<uint16_t>(start_hour);
	info.standard_date.month = static_cast<uint16_t>(end_month);
	info.standard_date.day = static_cast<uint16_t>(end_week);
	info.standard_date.hour = static_cast<uint16_t>(end_hour);
	info.daylight_bias = start_month ? -60 : 0;
	return info;
}

bool named(const TIME_ZONE_INFORMATION &info, const char *expected)
{
	char name[XSDK_ZONE_NAME_BYTES];
	(void)xsdk_zone_name(&info, name);
	if (std::strcmp(name, expected) == 0)
		return true;
	xsdk_log_write("library: a zone named %s, not %s", name, expected);
	return false;
}

void zones_are_named()
{
	// Berlin, US Eastern and the unset one are as the console gave them (docs/HARDWARE.md, "Drives, time zones and
	// Xbox Home, milestone 54").
	const bool berlin = named(console_zone(-60, 3, 5, 2, 10, 5, 3), "Europe/Berlin");
	const bool eastern = named(console_zone(300, 3, 2, 2, 11, 1, 2), "America/New_York");
	const bool unset = named(console_zone(0, 0, 0, 0, 0, 0, 0), "Etc/UTC");
	// An hour east with the United States' changes is no zone's.
	const bool unknown = named(console_zone(-60, 3, 2, 2, 11, 1, 2), "Etc/GMT-1");
	check("library: xsdk names Berlin, US Eastern, an unset console and a rule no zone keeps",
		berlin && eastern && unset && unknown);
}

// localtime's offset from UTC at an instant.
std::chrono::seconds local_offset(std::chrono::sys_seconds at)
{
	using namespace std::chrono;
	const std::time_t time = static_cast<std::time_t>(at.time_since_epoch().count());
	std::tm local{};
	localtime_r(&time, &local);
	const sys_days date{ year{ local.tm_year + 1900 } / month{ static_cast<unsigned>(local.tm_mon + 1) } /
		day{ static_cast<unsigned>(local.tm_mday) } };
	return date + hours{ local.tm_hour } + minutes{ local.tm_min } + seconds{ local.tm_sec } - at;
}

void current_zone_is_the_consoles()
{
	using namespace std::chrono;
	static const char PREFIX[] = "/usr/share/zoneinfo/";
	char target[128] = {};
	const ssize_t length = readlink("/etc/localtime", target, sizeof(target) - 1);
	bool agrees = length > 0 && std::strncmp(target, PREFIX, sizeof(PREFIX) - 1) == 0;
	try {
		const time_zone *const zone = current_zone();
		agrees = agrees && zone == locate_zone(target + sizeof(PREFIX) - 1);
		const sys_seconds now = floor<seconds>(system_clock::now());
		const year this_year = year_month_day{ floor<days>(now) }.year();
		for (const sys_seconds at : { now, sys_seconds{ sys_days{ this_year / January / 15 } },
				 sys_seconds{ sys_days{ this_year / July / 15 } } }) {
			const seconds from_zone = zone->get_info(at).offset;
			const seconds from_localtime = local_offset(at);
			xsdk_log_write("library: current_zone %.*s, %lld s east; localtime %lld s",
				static_cast<int>(zone->name().size()), zone->name().data(), static_cast<long long>(from_zone.count()),
				static_cast<long long>(from_localtime.count()));
			agrees = agrees && from_zone == from_localtime;
		}
	} catch (const std::exception &error) {
		xsdk_log_write("library: current_zone: %s", error.what());
		agrees = false;
	}
	check("library: current_zone is the zone /etc/localtime names, at localtime's offsets", agrees);
}

} // namespace

extern "C" void test_cpp_library(void)
{
	mutexes_keep_the_heap_whole();
	zeroed_memory_is_a_mutex();
	first_use_is_raced();
	names_libstdcxx_has_now();
	long_longs_are_tested_whole();
	clear_cache_flushes();
	uchar_converts();
	filesystem_sees_the_sysroot_headers();
	filesystem_without_links_or_permissions();
	temp_directory_is_the_titles_own();
	zone_table_matches_the_data();
	zones_are_named();
	current_zone_is_the_consoles();
}
