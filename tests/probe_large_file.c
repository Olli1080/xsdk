#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "xsdk/log.h"

// Milestone 79 step 2's spike (docs/scope/79-cpp-library.md, docs/scope/79-findings.md F10): with newlib's off_t 64
// bits, a file past 2 GiB is seen whole by lseek, pread, stat, fstat, ftruncate, fseeko, ftello, fgetpos and fsetpos.
// The file is 3 GiB and a page, on the content partition, as FATX holds files up to 4 GiB less one byte: past 2 GiB,
// where a 32-bit offset goes negative, and under 4 GiB, so no exFAT stick is needed. On a toolchain whose off_t is 32
// bits, the size check fails and the rest follows. Writing the zeros takes about a minute; the file is removed.

enum {
	PAGE_BYTES = 4096,
};

static const char PATH[] = "hdd:/probe_large_file.bin";
static const int64_t THREE_GIB = (int64_t)3 << 30;

static int failed;

static void check(const char *what, bool ok)
{
	xsdk_log_write("probe_large_file: %s: %s", ok ? "ok  " : "FAIL", what);
	if (!ok)
		failed++;
}

static void fill(unsigned char *page)
{
	for (int i = 0; i < PAGE_BYTES; i++)
		page[i] = (unsigned char)(i * 31 + 7);
}

int main(void)
{
	check("off_t is 64 bits", sizeof(off_t) == 8);
	check("fpos_t is 64 bits", sizeof(fpos_t) == 8);
	xsdk_log_write("probe_large_file: sizeof(off_t) %u, sizeof(fpos_t) %u, sizeof(struct stat) %u",
		(unsigned)sizeof(off_t), (unsigned)sizeof(fpos_t), (unsigned)sizeof(struct stat));

	unsigned char page[PAGE_BYTES];
	unsigned char back[PAGE_BYTES];
	fill(page);
	(void)remove(PATH);
	const int fd = open(PATH, O_RDWR | O_CREAT | O_TRUNC, 0666);
	check("the file opens", fd >= 0);
	if (fd < 0) {
		xsdk_log_write("probe_large_file: open failed, errno %d", errno);
		return 1;
	}

	// ftruncate writes the zeros it adds (src/file.c), so the file really is 3 GiB.
	check("ftruncate to 3 GiB", ftruncate(fd, (off_t)THREE_GIB) == 0);
	struct stat info;
	check("fstat sees 3 GiB", fstat(fd, &info) == 0 && (int64_t)info.st_size == THREE_GIB);
	check("stat sees 3 GiB", stat(PATH, &info) == 0 && (int64_t)info.st_size == THREE_GIB);

	check("lseek to 2 GiB", lseek(fd, (off_t)1 << 31, SEEK_SET) == ((off_t)1 << 31));
	check("lseek to 3 GiB", lseek(fd, (off_t)THREE_GIB, SEEK_SET) == (off_t)THREE_GIB);
	check("write a page at 3 GiB", write(fd, page, PAGE_BYTES) == PAGE_BYTES);
	check("lseek to the end is 3 GiB and a page", lseek(fd, 0, SEEK_END) == (off_t)THREE_GIB + PAGE_BYTES);
	check("stat sees 3 GiB and a page", stat(PATH, &info) == 0 && (int64_t)info.st_size == THREE_GIB + PAGE_BYTES);
	check("lseek back from the end", lseek(fd, -PAGE_BYTES, SEEK_END) == (off_t)THREE_GIB);

	memset(back, 0, sizeof(back));
	check("pread the page at 3 GiB", pread(fd, back, PAGE_BYTES, (off_t)THREE_GIB) == PAGE_BYTES);
	check("the page reads back", memcmp(page, back, PAGE_BYTES) == 0);
	memset(back, 0xFF, sizeof(back));
	check("pread at 2 GiB reads zeros", pread(fd, back, PAGE_BYTES, (off_t)1 << 31) == PAGE_BYTES);
	check("those are zeros", back[0] == 0 && back[PAGE_BYTES - 1] == 0);

	FILE *const file = fdopen(fd, "r+");
	check("fdopen", file != NULL);
	if (file) {
		check("fseeko to 3 GiB", fseeko(file, (off_t)THREE_GIB, SEEK_SET) == 0);
		check("ftello is 3 GiB", ftello(file) == (off_t)THREE_GIB);
		memset(back, 0, sizeof(back));
		check("fread the page", fread(back, 1, PAGE_BYTES, file) == PAGE_BYTES && memcmp(page, back, PAGE_BYTES) == 0);
		check("ftello is 3 GiB and a page", ftello(file) == (off_t)THREE_GIB + PAGE_BYTES);
		fpos_t position;
		check("fgetpos", fseeko(file, (off_t)THREE_GIB + 100, SEEK_SET) == 0 && fgetpos(file, &position) == 0);
		check("fsetpos back", fseeko(file, 0, SEEK_SET) == 0 && fsetpos(file, &position) == 0 &&
			ftello(file) == (off_t)THREE_GIB + 100);
		check("ftell refuses 3 GiB with EOVERFLOW, as long is 32 bits", ftell(file) == -1L && errno == EOVERFLOW);
		check("ftruncate to a page", ftruncate(fileno(file), PAGE_BYTES) == 0);
		check("stat sees a page", stat(PATH, &info) == 0 && info.st_size == PAGE_BYTES);
		(void)fclose(file);
	} else {
		(void)close(fd);
	}
	(void)remove(PATH);
	xsdk_log_write("probe_large_file: %s, %d failed", failed ? "FAILED" : "all passed", failed);
	return failed ? 1 : 0;
}
