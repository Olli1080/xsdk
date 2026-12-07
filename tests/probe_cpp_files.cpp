#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "status_screen.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"

namespace fs = std::filesystem;

// libstdc++'s remove_all calls unlinkat; the link wraps it (-Wl,--wrap=unlinkat in the Makefile) to count what it
// removes.
extern "C" int __real_unlinkat(int dir_fd, const char *path, int flags);

namespace
{
std::atomic<unsigned> unlink_calls;
std::atomic<unsigned> held_unlinks_ok;
std::atomic<unsigned> held_unlinks_failed;
std::atomic<int> held_last_errno;
} // namespace

extern "C" int __wrap_unlinkat(int dir_fd, const char *path, int flags)
{
	const unsigned call = unlink_calls++;
	const int result = __real_unlinkat(dir_fd, path, flags);
	const int error = result ? errno : 0;
	if (path && std::strstr(path, "held.txt")) {
		(result == 0 ? held_unlinks_ok : held_unlinks_failed)++;
		held_last_errno = error;
	}
	if (call < 12)
		xsdk_log_write(
			"probe_cpp_files: unlinkat(%d, \"%s\", %d) = %d, errno %d", dir_fd, path ? path : "", flags, result, error);
	errno = error;
	return result;
}

// Milestone 79 step 3 and 4: what the hand-off lists as not yet run on the console. A file past 2 GiB through
// std::fstream and std::filesystem (the C calls passed in probe_large_file), resize_file down and up across 2 GiB, and
// remove_all on a tree that holds a file still open. The big file is 3 GiB and a page on hdd:, under FATX's 4 GiB; the
// zeros take about a minute to write. Everything is removed at the end.

namespace
{

constexpr int64_t PAGE = 4096;
constexpr int64_t GIB = int64_t{ 1 } << 30;
constexpr int64_t BIG = 3 * GIB + PAGE;
constexpr size_t CHUNK = 1 << 20;
const char BIG_PATH[] = "hdd:/probe_cpp_files.bin";
const char TREE[] = "hdd:/probe_cpp_files_tree";
const char MARK[] = "XSDKLARGE-END";

int failed;

void check(const char *what, bool ok)
{
	xsdk_log_write("probe_cpp_files: %s: %s", ok ? "ok  " : "FAIL", what);
	status_check(what, ok);
	if (!ok)
		failed++;
}

bool read_at(const char *path, int64_t at, char *out, size_t length)
{
	std::ifstream in(path, std::ios::binary);
	in.seekg(static_cast<std::streamoff>(at), std::ios::beg);
	in.read(out, static_cast<std::streamsize>(length));
	return in.good() && in.gcount() == static_cast<std::streamsize>(length);
}

void big_file()
{
	struct statvfs disk;
	if (statvfs("hdd:/", &disk) != 0 ||
		static_cast<int64_t>(disk.f_bavail) * static_cast<int64_t>(disk.f_frsize) < BIG + GIB) {
		xsdk_log_write("probe_cpp_files: less than 4 GiB free on hdd:, the big file is left out");
		check("room for a 3 GiB file", false);
		return;
	}
	std::error_code error;
	fs::remove(BIG_PATH, error);
	{
		std::ofstream out(BIG_PATH, std::ios::binary);
		std::vector<char> zeros(CHUNK, 0);
		int64_t written = 0;
		while (out && written + static_cast<int64_t>(CHUNK) <= BIG - 64) {
			out.write(zeros.data(), static_cast<std::streamsize>(zeros.size()));
			written += static_cast<int64_t>(CHUNK);
			if ((written & (int64_t{ 64 } * 1024 * 1024 - 1)) == 0) {
				char note[64];
				std::snprintf(note, sizeof note, "Writing the big file: %lld of %lld MiB",
					static_cast<long long>(written >> 20), static_cast<long long>(BIG >> 20));
				status_note(note, static_cast<double>(written) / static_cast<double>(BIG));
			}
		}
		std::vector<char> rest(static_cast<size_t>(BIG - 64 - written), 0);
		out.write(rest.data(), static_cast<std::streamsize>(rest.size()));
		char tail[64] = {};
		std::memcpy(tail + 64 - sizeof MARK, MARK, sizeof MARK);
		out.write(tail, sizeof tail);
		check("std::ofstream writes 3 GiB and a page", out.good());
		check("tellp after the writes is the whole size", static_cast<int64_t>(out.tellp()) == BIG);
	}
	const uintmax_t size = fs::file_size(BIG_PATH, error);
	xsdk_log_write(
		"probe_cpp_files: fs::file_size gave %llu, error %d", static_cast<unsigned long long>(size), error.value());
	check("fs::file_size is 3 GiB and a page", !error && size == static_cast<uintmax_t>(BIG));
	check("fs::exists and is_regular_file see it", fs::exists(BIG_PATH, error) && fs::is_regular_file(BIG_PATH, error));

	{
		std::ifstream in(BIG_PATH, std::ios::binary);
		in.seekg(0, std::ios::end);
		check("seekg to the end tells the whole size", static_cast<int64_t>(in.tellg()) == BIG);
		in.seekg(-static_cast<std::streamoff>(sizeof MARK), std::ios::end);
		char back[sizeof MARK] = {};
		in.read(back, sizeof back);
		check("seekg from the end, then a read, finds the marker written there",
			in.good() && std::memcmp(back, MARK, sizeof MARK) == 0);
		in.clear();
		in.seekg(static_cast<std::streamoff>(2 * GIB + 100), std::ios::beg);
		check("seekg past 2 GiB tells its place", static_cast<int64_t>(in.tellg()) == 2 * GIB + 100);
		char zero[16];
		std::memset(zero, 0x55, sizeof zero);
		in.read(zero, sizeof zero);
		bool zeros = in.good();
		for (char c : zero)
			zeros = zeros && c == 0;
		check("a read past 2 GiB gives the zeros written there", zeros);
	}

	// resize_file gave EINVAL past 2 GiB without a line from the SDK's truncate: the same call straight, and through a
	// descriptor, tells which layer says it.
	errno = 0;
	const int direct = truncate(BIG_PATH, static_cast<off_t>(2 * GIB + GIB / 4));
	xsdk_log_write("probe_cpp_files: truncate(path, %lld) returned %d, errno %d, file_size then %llu",
		static_cast<long long>(2 * GIB + GIB / 4), direct, direct ? errno : 0,
		static_cast<unsigned long long>(fs::file_size(BIG_PATH, error)));
	{
		const int fd = open(BIG_PATH, O_RDWR);
		errno = 0;
		const int through = fd < 0 ? -2 : ftruncate(fd, static_cast<off_t>(2 * GIB + GIB / 4));
		xsdk_log_write("probe_cpp_files: ftruncate(fd, %lld) returned %d, errno %d",
			static_cast<long long>(2 * GIB + GIB / 4), through, through ? errno : 0);
		if (fd >= 0)
			close(fd);
		xsdk_log_write("probe_cpp_files: file_size after ftruncate %llu",
			static_cast<unsigned long long>(fs::file_size(BIG_PATH, error)));
	}
	fs::resize_file(BIG_PATH, static_cast<uintmax_t>(2 * GIB + GIB / 4), error);
	const int down_error = error.value();
	const uintmax_t down_size = fs::file_size(BIG_PATH, error);
	xsdk_log_write("probe_cpp_files: resize_file down to %llu: error %d (%s), file_size then %llu, error %d",
		static_cast<unsigned long long>(2 * GIB + GIB / 4), down_error,
		std::generic_category().message(down_error).c_str(), static_cast<unsigned long long>(down_size), error.value());
	check("resize_file down to 2.25 GiB", !down_error && down_size == static_cast<uintmax_t>(2 * GIB + GIB / 4));
	fs::resize_file(BIG_PATH, static_cast<uintmax_t>(2 * GIB + GIB / 2), error);
	const int up_error = error.value();
	xsdk_log_write("probe_cpp_files: resize_file up to %llu: error %d (%s), file_size then %llu",
		static_cast<unsigned long long>(2 * GIB + GIB / 2), up_error, std::generic_category().message(up_error).c_str(),
		static_cast<unsigned long long>(fs::file_size(BIG_PATH, error)));
	char added[16];
	std::memset(added, 0x55, sizeof added);
	const bool read = read_at(BIG_PATH, 2 * GIB + GIB / 2 - sizeof added, added, sizeof added);
	bool zeros = read;
	for (char c : added)
		zeros = zeros && c == 0;
	check("resize_file up to 2.5 GiB, the bytes it adds zero",
		!error && fs::file_size(BIG_PATH, error) == static_cast<uintmax_t>(2 * GIB + GIB / 2) && zeros);

	check("fs::remove takes the big file", fs::remove(BIG_PATH, error) && !fs::exists(BIG_PATH, error));
}

// A file held open when remove_all runs over its folder: with FILE_SHARE_DELETE on every open (milestone 79 step 3),
// the removal goes through, and nothing is left once the handle closes.
void remove_all_with_a_file_open()
{
	std::error_code error;
	fs::remove_all(TREE, error);
	check("the tree is made", fs::create_directories(std::string(TREE) + "/a/b", error));
	std::ofstream(std::string(TREE) + "/a/b/held.txt") << "held";
	std::ofstream(std::string(TREE) + "/a/other.txt") << "other";
	std::ofstream(std::string(TREE) + "/top.txt") << "top";
	std::ifstream held(std::string(TREE) + "/a/b/held.txt");
	check("a file in the tree is open", held.is_open());
	// On a thread of its own and with a time limit: a remove_all that never returns ends this run with a log of what it
	// did.
	std::atomic<bool> finished{ false };
	std::uintmax_t removed = 0;
	std::thread remover([&] {
		removed = fs::remove_all(TREE, error);
		finished = true;
	});
	const auto wait_for_it = [&] {
		for (int waited = 0; waited < 5000 && !finished; waited += 50)
			(void)xsdk_thread_sleep(50);
	};
	wait_for_it();
	const bool returned = finished;
	xsdk_log_write(
		"probe_cpp_files: remove_all with a file open %s within 5 s; unlinkat called %u times, held.txt %u ok, %u "
		"failed, last errno %d",
		returned ? "returned" : "did not return", unlink_calls.load(), held_unlinks_ok.load(),
		held_unlinks_failed.load(), held_last_errno.load());
	check("remove_all with a file open returns within 5 s", returned);
	if (!returned) {
		held.close();
		wait_for_it();
		xsdk_log_write("probe_cpp_files: with the handle closed remove_all %s; unlinkat called %u times",
			finished ? "returned" : "still has not returned", unlink_calls.load());
		check("remove_all returns once the handle is closed", finished);
		if (!finished) {
			// Its thread can't be stopped; leave it, and what follows would race with it.
			remover.detach();
			return;
		}
	}
	remover.join();
	xsdk_log_write("probe_cpp_files: remove_all with a file open removed %llu, error %d (%s)",
		static_cast<unsigned long long>(removed), error.value(), error.message().c_str());
	check("remove_all reports no error with a file open in the tree", !error);
	check("the tree is gone while the handle is open", !fs::exists(TREE, error));
	held.close();
	check("the tree is still gone once the handle closes", !fs::exists(TREE, error));
	const bool recreated = fs::create_directory(TREE, error);
	check("a folder of the same name can be made again", recreated);
	fs::remove_all(TREE, error);
}

// What the fix for remove_all would stand on: a file that is open is moved to another folder and deleted there, so its
// old folder is empty and can go while the handle is still open.
void move_an_open_file_out_and_delete()
{
	const std::string source = "hdd:/probe_cpp_files_src";
	const std::string trash = "hdd:/probe_cpp_files_trash";
	std::error_code error;
	fs::remove(trash + "/f.txt", error);
	fs::remove(source + "/f.txt", error);
	fs::remove(source, error);
	fs::remove(trash, error);
	check("the two folders are made", fs::create_directory(source, error) && fs::create_directory(trash, error));
	std::ofstream(source + "/f.txt") << "held";
	std::ifstream held(source + "/f.txt");
	check("the file is open", held.is_open());

	errno = 0;
	const int moved = rename((source + "/f.txt").c_str(), (trash + "/f.txt").c_str());
	xsdk_log_write(
		"probe_cpp_files: rename of the open file into another folder returned %d, errno %d", moved, moved ? errno : 0);
	check("an open file can be moved into another folder", moved == 0);
	if (moved != 0) {
		held.close();
		fs::remove(source + "/f.txt", error);
		fs::remove(source, error);
		fs::remove(trash, error);
		return;
	}
	check("its old name is gone from the old folder",
		!fs::exists(source + "/f.txt", error) && fs::is_empty(source, error));
	std::string text;
	held >> text;
	check("the open handle still reads it", text == "held");

	errno = 0;
	const int unlinked = unlink((trash + "/f.txt").c_str());
	xsdk_log_write(
		"probe_cpp_files: unlink of the moved open file returned %d, errno %d", unlinked, unlinked ? errno : 0);
	check("the moved file can be deleted while open", unlinked == 0);
	unsigned listed = 0;
	for (const fs::directory_entry &entry : fs::directory_iterator(trash, error)) {
		(void)entry;
		listed++;
	}
	xsdk_log_write("probe_cpp_files: the trash folder lists %u entries while the handle is open", listed);
	check("the old folder can be removed while the handle is open",
		fs::remove(source, error) && !fs::exists(source, error));
	held.close();
	fs::remove(trash + "/f.txt", error);
	check("the trash folder is empty once the handle closes", fs::is_empty(trash, error));
	fs::remove(trash, error);
}

// truncate(path, 2.25 GiB) failed with EINVAL from `length_bytes < 0`, which GCC compiled to `mr. r30,r4; blt`: the
// record form's CR0 says what the whole register is only in 64-bit mode (MSR[SF]), and the low word alone otherwise.
// 0x90000000 is negative as 32 bits, positive as 64; 0x100000000 is zero as 32 bits, positive as 64. CR0 is LT 8, GT 4,
// EQ 2.
unsigned record_form_cr0(uint64_t value)
{
	uint32_t cr;
	asm volatile("or. %0,%0,%0\n\tmfcr %1" : "+r"(value), "=r"(cr)::"cc");
	return cr >> 28;
}

void record_forms_see_64_bits()
{
	const unsigned low_word_negative = record_form_cr0(0x90000000ull);
	const unsigned low_word_zero = record_form_cr0(0x100000000ull);
	xsdk_log_write(
		"probe_cpp_files: or. of 0x90000000 gives CR0 %u (4 is positive as 64 bits, 8 negative as 32), of 0x100000000 "
		"gives %u (4 is positive, 2 zero as 32 bits)",
		low_word_negative, low_word_zero);
	// A measurement of the console, not a check of the SDK: 8 and 2 are what it gives (F26), so it is logged, not
	// failed.
	xsdk_log_write("probe_cpp_files: record forms see %s",
		low_word_negative == 4 && low_word_zero == 4 ? "all 64 bits" : "the low word only");
}

// The checks, on the thread status_run makes; this one draws.
int run_checks(void *)
{
	status_group("record forms on 64 bits", 0, 0);
	record_forms_see_64_bits();
	status_group("remove_all with a file open", 0, 0);
	remove_all_with_a_file_open();
	status_group("an open file moved and deleted", 0, 0);
	move_an_open_file_out_and_delete();
	status_group("a file of 3 GiB", 0, 0);
	big_file();
	xsdk_log_write("probe_cpp_files: %d failed", failed);
	status_group(failed ? "done, with failures" : "done, all passed", 0, 0);
	status_note("", -1);
	(void)xsdk_thread_sleep(failed ? 8000 : 2500);
	return 0;
}

} // namespace

int main()
{
	xsdk_log_write("probe_cpp_files: std::fstream and std::filesystem past 2 GiB; remove_all with an open file");
	(void)status_run("fstream and filesystem past 2 GiB", run_checks, nullptr);
	return failed != 0;
}
