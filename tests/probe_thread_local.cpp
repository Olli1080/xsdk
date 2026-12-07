#include <malloc.h>
#include <pthread.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "status_screen.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"

// Milestone 79's open question (docs/TODO.md): xsdk_test crashed twice, at the first thread that used a
// `thread_local std::string`, after about 700 checks, and not in library_check, which runs the same step. This title
// takes the question apart. Every permutation of what ran before (a setup), what the thread does (an action) and how
// the thread is made (a mode) runs in a process of its own: the title writes the permutation's number to a state file,
// runs it, writes the result and launches itself again for the next. A crash ends one process and one permutation; the
// next start finds the "running" mark, writes "crashed" and goes on. The state file is removed at the end, and the
// summary names every permutation that failed or crashed.
//
// The screen shows each result after its permutation, not during it: the status screen opens the GPU, and a setup
// that needs it open says so.

namespace
{

const char STATE_PATH[] = "hdd:/probe_thread_local.state";
const char STORE_CLIENT[] = "hdd:/Apps/xbstore/xbstore.xex";

// ---- what a thread does ------------------------------------------------------------------------------------------

std::atomic<int> destroyed;

struct Tracked {
	std::string text{std::string(100, 'x')};
	~Tracked() { destroyed++; }
};

thread_local std::string namespace_text(100, 'y');

bool action_nothing()
{
	return true;
}

bool action_int()
{
	thread_local int number = 5;
	number++;
	return number == 6;
}

bool action_string()
{
	thread_local std::string text(100, 'x');
	text += 'y';
	return text.size() == 101;
}

bool action_vector()
{
	thread_local std::vector<int> numbers(64, 3);
	numbers.push_back(1);
	return numbers.size() == 65;
}

bool action_tracked()
{
	thread_local Tracked tracked;
	tracked.text += 'y';
	return tracked.text.size() == 101;
}

bool action_namespace_string()
{
	namespace_text += 'z';
	return namespace_text.size() == 101;
}

bool action_two()
{
	thread_local std::string first(10, 'a');
	thread_local Tracked second;
	return first.size() == 10 && second.text.size() == 100;
}

bool action_local_string()
{
	std::string text(100, 'x');
	text += 'y';
	return text.size() == 101;
}

std::once_flag *round_flag;

bool action_call_once()
{
	int ran = 0;
	std::call_once(*round_flag, [&ran] { ran = 1; });
	return true;
}

pthread_key_t exit_key;

void key_destroyed(void *)
{
	destroyed++;
}

bool action_key()
{
	return pthread_setspecific(exit_key, &exit_key) == 0;
}

struct Action {
	const char *name;
	bool (*run)();
	int tracked; // Tracked objects the thread leaves to destroy.
};

const Action ACTIONS[] = {
	{"nothing", action_nothing, 0},
	{"thread_local int", action_int, 0},
	{"thread_local std::string", action_string, 0},
	{"thread_local std::vector", action_vector, 0},
	{"thread_local with a destructor", action_tracked, 1},
	{"namespace-scope thread_local std::string", action_namespace_string, 0},
	{"two thread_locals", action_two, 1},
	{"a local std::string, no thread_local", action_local_string, 0},
	{"std::call_once on one flag", action_call_once, 0},
	{"a pthread key with a destructor", action_key, 1},
};
constexpr size_t A_LOCAL_STRING = 7, A_CALL_ONCE = 8, A_KEY = 9;
constexpr size_t NOTHING_ACTION = 0, A_STRING = 2, A_TRACKED = 4, A_NAMESPACE_STRING = 5, A_INT = 1;

// ---- how a thread is made ----------------------------------------------------------------------------------------

struct Work {
	bool (*run)();
	std::atomic<int> bad{0};
	std::atomic<int> done{0};
} work;

void body()
{
	if (!work.run())
		work.bad++;
	work.done++;
}

void *pthread_body(void *)
{
	body();
	return nullptr;
}

enum Mode { JOIN, DETACH, ASYNC, PTHREAD, JTHREAD, TWO_AT_ONCE, EIGHT_AT_ONCE, TWENTY_IN_A_ROW, MODE_COUNT };

const char *const MODE_NAMES[MODE_COUNT] = {"std::thread, joined", "std::thread, detached", "std::async", "pthread_create",
	"std::jthread", "two threads at once", "eight threads at once", "twenty threads in a row"};
const int MODE_THREADS[MODE_COUNT] = {1, 1, 1, 1, 1, 2, 8, 20};

void make_threads(Mode mode)
{
	switch (mode) {
	case JOIN:
		std::thread(body).join();
		break;
	case DETACH:
		std::thread(body).detach();
		for (int i = 0; i < 600 && work.done.load() < 1; i++)
			(void)xsdk_thread_sleep(5);
		break;
	case ASYNC:
		std::async(std::launch::async, body).get();
		break;
	case PTHREAD: {
		pthread_t thread;
		if (pthread_create(&thread, nullptr, pthread_body, nullptr) == 0)
			pthread_join(thread, nullptr);
		break;
	}
	case JTHREAD: {
		std::jthread thread(body);
		break;
	}
	case TWO_AT_ONCE:
	case EIGHT_AT_ONCE: {
		std::vector<std::thread> threads;
		for (int i = 0; i < MODE_THREADS[mode]; i++)
			threads.emplace_back(body);
		for (std::thread &thread : threads)
			thread.join();
		break;
	}
	case TWENTY_IN_A_ROW:
		for (int i = 0; i < 20; i++)
			std::thread(body).join();
		break;
	case MODE_COUNT:
		break;
	}
}

// ---- what ran before ---------------------------------------------------------------------------------------------

std::atomic<int> key_destructors;

void key_destructor(void *)
{
	key_destructors++;
}

void setup_none() {}

void setup_exception_main()
{
	try {
		throw std::runtime_error("thrown on the main thread");
	} catch (const std::exception &) {
	}
}

void setup_exception_worker()
{
	std::thread([] {
		try {
			throw std::runtime_error("thrown in a thread");
		} catch (const std::exception &) {
		}
	}).join();
}

void setup_hundred_threads()
{
	for (int i = 0; i < 100; i++)
		std::thread([] {}).join();
}

void setup_keys()
{
	pthread_key_t keys[80];
	unsigned count = 0;
	while (count < 80 && pthread_key_create(&keys[count], nullptr) == 0)
		count++;
	xsdk_log_write("probe_thread_local: %u thread-local slots were free", count);
	for (unsigned i = 0; i < count; i++)
		(void)pthread_key_delete(keys[i]);
}

void setup_mallinfo()
{
	xsdk_log_write("probe_thread_local: heap in use %u", static_cast<unsigned>(mallinfo().uordblks));
}

void setup_int_in_two_threads()
{
	static thread_local int tag = -1;
	std::thread([] { tag = 0; }).join();
	std::thread([] { tag = 1; }).join();
	tag = 7;
	if (tag != 7)
		xsdk_log_write("probe_thread_local: the main thread's thread_local int changed under it");
}

void setup_string_on_main()
{
	thread_local std::string text(100, 'm');
	text += 'n';
}

void setup_pthread_exit()
{
	if (pthread_key_create(&exit_key, key_destructor) != 0)
		return;
	pthread_t thread;
	pthread_create(
		&thread, nullptr,
		[](void *) -> void * {
			pthread_setspecific(exit_key, &exit_key);
			pthread_exit(nullptr);
			return nullptr;
		},
		nullptr);
	pthread_join(thread, nullptr);
	(void)pthread_key_delete(exit_key);
}

void setup_locks()
{
	std::shared_mutex shared;
	shared.lock();
	shared.unlock();
	shared.lock_shared();
	shared.unlock_shared();
	std::timed_mutex timed;
	timed.lock();
	timed.unlock();
	std::recursive_mutex recursive;
	recursive.lock();
	recursive.lock();
	recursive.unlock();
	recursive.unlock();
}

void setup_heap_churn()
{
	std::vector<void *> blocks;
	for (size_t i = 0; i < 2000; i++)
		blocks.push_back(::operator new(16 + (i * 37) % 4000));
	for (size_t i = blocks.size(); i-- > 0;)
		::operator delete(blocks[i]);
}

void setup_key_made()
{
	(void)pthread_key_create(&exit_key, key_destroyed);
}

void setup_screen_closed()
{
	(void)status_open("setup");
	status_close();
}

// What library_check runs before its thread_local step: the locks, 100 threads, the slot count and the heap's.
void setup_library_steps()
{
	setup_locks();
	setup_hundred_threads();
	setup_keys();
	setup_mallinfo();
}

struct Setup {
	const char *name;
	void (*run)();
	bool screen_open; // The status screen is open while the thread runs.
};

const Setup SETUPS[] = {
	{"nothing before", setup_none, false},
	{"an exception thrown and caught on the main thread", setup_exception_main, false},
	{"an exception thrown and caught in a thread", setup_exception_worker, false},
	{"100 threads made and joined", setup_hundred_threads, false},
	{"every thread-local slot taken and given back", setup_keys, false},
	{"mallinfo called", setup_mallinfo, false},
	{"a thread_local int used in two threads", setup_int_in_two_threads, false},
	{"a thread_local std::string used on the main thread", setup_string_on_main, false},
	{"a thread ended by pthread_exit with a key destructor", setup_pthread_exit, false},
	{"locks locked and unlocked", setup_locks, false},
	{"2000 blocks allocated and freed", setup_heap_churn, false},
	{"the status screen opened and closed", setup_screen_closed, false},
	{"the status screen open", setup_none, true},
	{"the steps library_check runs before it", setup_library_steps, false},
	{"a pthread key with a destructor made", setup_key_made, false},
};
constexpr size_t S_KEY = 14;

// ---- the permutations --------------------------------------------------------------------------------------------

struct Permutation {
	size_t setup;
	size_t action;
	Mode mode;
	int rounds;
};

// Every action alone first, then each setup with the actions that matter, then each mode with the two that matter.
std::vector<Permutation> permutations()
{
	std::vector<Permutation> list;
	for (size_t action = 0; action < sizeof ACTIONS / sizeof ACTIONS[0]; action++)
		list.push_back({action == A_KEY ? S_KEY : size_t{0}, action, JOIN, 1});
	const size_t main_actions[] = {A_INT, A_STRING, A_TRACKED, A_NAMESPACE_STRING};
	for (size_t setup = 1; setup < sizeof SETUPS / sizeof SETUPS[0]; setup++)
		for (size_t action : main_actions)
			list.push_back({setup, action, JOIN, 1});
	for (int mode = JOIN + 1; mode < MODE_COUNT; mode++) {
		list.push_back({0, A_STRING, static_cast<Mode>(mode), 1});
		list.push_back({0, A_TRACKED, static_cast<Mode>(mode), 1});
	}
	// What the first run left open: the crashes were with two threads or more alive at once, so each action goes through
	// 25 rounds of two and of eight threads, to tell thread_local from the heap, call_once and the keys.
	const size_t concurrent_actions[] = {NOTHING_ACTION, A_LOCAL_STRING, A_INT, A_STRING, A_NAMESPACE_STRING, A_TRACKED, A_CALL_ONCE, A_KEY};
	for (Mode mode : {TWO_AT_ONCE, EIGHT_AT_ONCE})
		for (size_t action : concurrent_actions)
			list.push_back({action == A_KEY ? S_KEY : size_t{0}, action, mode, 25});
	return list;
}

std::string name_of(const Permutation &p)
{
	return std::string(SETUPS[p.setup].name) + " / " + ACTIONS[p.action].name + " / " + MODE_NAMES[p.mode] +
		(p.rounds > 1 ? " x" + std::to_string(p.rounds) : "");
}

// ---- the state file ----------------------------------------------------------------------------------------------

enum class Result : char { Missing, Running, Ok, Failed, Crashed };

std::vector<Result> read_state(size_t count)
{
	std::vector<Result> results;
	FILE *file = std::fopen(STATE_PATH, "r");
	if (!file)
		return results;
	unsigned index;
	char word[16];
	while (std::fscanf(file, "%u %15s", &index, word) == 2) {
		if (index >= count)
			continue;
		if (results.size() <= index)
			results.resize(index + 1, Result::Missing);
		results[index] = word[0] == 'o' ? Result::Ok
			: word[0] == 'f'            ? Result::Failed
			: word[0] == 'c'            ? Result::Crashed
										: Result::Running;
	}
	std::fclose(file);
	return results;
}

void write_state(size_t index, const char *word)
{
	FILE *file = std::fopen(STATE_PATH, "a");
	if (!file) {
		xsdk_log_write("probe_thread_local: %s can't be written: errno %d", STATE_PATH, errno);
		return;
	}
	std::fprintf(file, "%u %s\n", static_cast<unsigned>(index), word);
	std::fclose(file);
}

// ---- running one -------------------------------------------------------------------------------------------------

bool run_one(const Permutation &p)
{
	const Setup &setup = SETUPS[p.setup];
	const Action &action = ACTIONS[p.action];
	if (setup.screen_open)
		(void)status_open("setup");
	setup.run();
	work.run = action.run;
	work.bad = 0;
	work.done = 0;
	destroyed = 0;
	const int threads = MODE_THREADS[p.mode] * p.rounds;
	const int expected_destroyed = action.tracked * threads;
	for (int round = 0; round < p.rounds; round++) {
		round_flag = new std::once_flag;
		make_threads(p.mode);
		delete round_flag;
		round_flag = nullptr;
	}
	// A detached thread ends after it counts itself done: give its destructors a moment.
	for (int i = 0; i < 200 && destroyed.load() < expected_destroyed; i++)
		(void)xsdk_thread_sleep(5);
	if (setup.screen_open)
		status_close();
	const bool ran = work.done.load() == threads && work.bad.load() == 0;
	const bool cleaned = destroyed.load() == expected_destroyed;
	xsdk_log_write("probe_thread_local: threads done %d of %d, wrong %d, destructors run %d of %d", work.done.load(),
		threads, work.bad.load(), destroyed.load(), expected_destroyed);
	return ran && cleaned;
}

// One frame of how far it is, after the permutation, then the screen goes down again.
void show(const std::vector<Permutation> &list, const std::vector<Result> &results, bool last)
{
	if (!status_open("thread_local permutations"))
		return;
	size_t failed = 0;
	for (size_t i = 0; i < results.size(); i++) {
		if (results[i] == Result::Ok) {
			status_check(name_of(list[i]).c_str(), true);
		} else {
			status_check((std::string(results[i] == Result::Crashed ? "CRASHED " : "wrong ") + name_of(list[i])).c_str(), false);
			failed++;
		}
	}
	const size_t shown = results.size() < list.size() ? results.size() : list.size() - 1;
	status_group(last ? (failed ? "done, with failures" : "done, all passed") : name_of(list[shown]).c_str(), static_cast<unsigned>(shown), static_cast<unsigned>(list.size()));
	(void)xsdk_thread_sleep(last ? (failed ? 12000 : 3000) : 150);
	status_close();
}

void summary(const std::vector<Permutation> &list, const std::vector<Result> &results)
{
	size_t ok = 0, failed = 0, crashed = 0;
	for (size_t i = 0; i < results.size(); i++) {
		const char *word = results[i] == Result::Ok ? "ok     " : results[i] == Result::Crashed ? "CRASHED" : "FAILED ";
		xsdk_log_write("probe_thread_local: [%2u] %s %s", static_cast<unsigned>(i + 1), word, name_of(list[i]).c_str());
		ok += results[i] == Result::Ok;
		failed += results[i] == Result::Failed;
		crashed += results[i] == Result::Crashed;
	}
	xsdk_log_write("probe_thread_local: %u permutations: %u ok, %u failed, %u crashed", static_cast<unsigned>(list.size()),
		static_cast<unsigned>(ok), static_cast<unsigned>(failed), static_cast<unsigned>(crashed));
}

[[noreturn]] void go_on(const char *path, uint32_t next)
{
	(void)xsdk_launch(path, &next, sizeof next);
	xsdk_log_write("probe_thread_local: xsdk_launch(%s) failed: errno %d; start the title again to go on", path, errno);
	std::exit(1);
}

} // namespace

int main()
{
	const std::vector<Permutation> list = permutations();
	uint32_t from_launch = 0;
	const size_t data = xsdk_launch_data(&from_launch, sizeof from_launch);
	std::vector<Result> results = read_state(list.size());
	if (!results.empty() && results.back() == Result::Running) {
		xsdk_log_write("probe_thread_local: [%u] didn't finish, a crash or a hang: %s", static_cast<unsigned>(results.size()),
			name_of(list[results.size() - 1]).c_str());
		write_state(results.size() - 1, "crashed");
		results.back() = Result::Crashed;
	} else if (data == 0 && !results.empty()) {
		// Started by hand with a run that ended in a finished permutation: from the start again.
		(void)unlink(STATE_PATH);
		results.clear();
	}
	const size_t index = results.size();
	const char *const self = ExLoadedImageName ? ExLoadedImageName : STORE_CLIENT;
	if (index == 0)
		xsdk_log_write("probe_thread_local: %u permutations, each in a process of its own", static_cast<unsigned>(list.size()));

	if (index < list.size()) {
		xsdk_log_write("probe_thread_local: [%u/%u] %s", static_cast<unsigned>(index + 1), static_cast<unsigned>(list.size()),
			name_of(list[index]).c_str());
		write_state(index, "running");
		const bool good = run_one(list[index]);
		write_state(index, good ? "ok" : "failed");
		results.push_back(good ? Result::Ok : Result::Failed);
		xsdk_log_write("probe_thread_local: [%u/%u] %s", static_cast<unsigned>(index + 1), static_cast<unsigned>(list.size()),
			good ? "ok" : "FAILED");
	}
	const bool last = results.size() >= list.size();
	show(list, results, last);
	if (!last)
		go_on(self, static_cast<uint32_t>(results.size()));

	summary(list, results);
	(void)unlink(STATE_PATH);
	if (access(STORE_CLIENT, F_OK) != 0)
		return 0;
	(void)xsdk_launch(STORE_CLIENT, nullptr, 0);
	return 1;
}
