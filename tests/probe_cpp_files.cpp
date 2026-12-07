#include <sys/statvfs.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "status_screen.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"

namespace fs = std::filesystem;

// Milestone 79 step 3 and 4: what the hand-off lists as not yet run on the console. A file past 2 GiB through
// std::fstream and std::filesystem (the C calls passed in probe_large_file), resize_file down and up across 2 GiB, and
// remove_all on a tree that holds a file still open. The big file is 3 GiB and a page on hdd:, under FATX's 4 GiB; the
// zeros take about a minute to write. Everything is removed at the end.

namespace
{

constexpr int64_t PAGE = 4096;
constexpr int64_t GIB = int64_t{1} << 30;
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
	if (statvfs("hdd:/", &disk) != 0 || static_cast<int64_t>(disk.f_bavail) * static_cast<int64_t>(disk.f_frsize) < BIG + GIB) {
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
			if ((written & (int64_t{64} * 1024 * 1024 - 1)) == 0) {
				char note[64];
				std::snprintf(note, sizeof note, "Writing the big file: %lld of %lld MiB", static_cast<long long>(written >> 20),
					static_cast<long long>(BIG >> 20));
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
	xsdk_log_write("probe_cpp_files: fs::file_size gave %llu, error %d", static_cast<unsigned long long>(size), error.value());
	check("fs::file_size is 3 GiB and a page", !error && size == static_cast<uintmax_t>(BIG));
	check("fs::exists and is_regular_file see it", fs::exists(BIG_PATH, error) && fs::is_regular_file(BIG_PATH, error));

	{
		std::ifstream in(BIG_PATH, std::ios::binary);
		in.seekg(0, std::ios::end);
		check("seekg to the end tells the whole size", static_cast<int64_t>(in.tellg()) == BIG);
		in.seekg(-static_cast<std::streamoff>(sizeof MARK), std::ios::end);
		char back[sizeof MARK] = {};
		in.read(back, sizeof back);
		check("seekg from the end, then a read, finds the marker written there", in.good() && std::memcmp(back, MARK, sizeof MARK) == 0);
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

	fs::resize_file(BIG_PATH, static_cast<uintmax_t>(2 * GIB + GIB / 4), error);
	check("resize_file down to 2.25 GiB", !error && fs::file_size(BIG_PATH, error) == static_cast<uintmax_t>(2 * GIB + GIB / 4));
	fs::resize_file(BIG_PATH, static_cast<uintmax_t>(2 * GIB + GIB / 2), error);
	char added[16];
	std::memset(added, 0x55, sizeof added);
	const bool read = read_at(BIG_PATH, 2 * GIB + GIB / 2 - sizeof added, added, sizeof added);
	bool zeros = read;
	for (char c : added)
		zeros = zeros && c == 0;
	check("resize_file up to 2.5 GiB, the bytes it adds zero", !error && fs::file_size(BIG_PATH, error) == static_cast<uintmax_t>(2 * GIB + GIB / 2) && zeros);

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
	const std::uintmax_t removed = fs::remove_all(TREE, error);
	xsdk_log_write("probe_cpp_files: remove_all with a file open removed %llu, error %d (%s)", static_cast<unsigned long long>(removed),
		error.value(), error.message().c_str());
	check("remove_all reports no error with a file open in the tree", !error);
	check("the tree is gone while the handle is open", !fs::exists(TREE, error));
	held.close();
	check("the tree is still gone once the handle closes", !fs::exists(TREE, error));
	const bool recreated = fs::create_directory(TREE, error);
	check("a folder of the same name can be made again", recreated);
	fs::remove_all(TREE, error);
}

// The checks, on the thread status_run makes; this one draws.
int run_checks(void *)
{
	status_group("remove_all with a file open", 0, 0);
	remove_all_with_a_file_open();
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
