#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tests.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

// Milestone 79 step 3 (docs/scope/79-cpp-library.md, "`remove_all`"): does the kernel delete or rename a file or a
// folder while another handle on it is open, and with which share access on each side? Xenia ignores share access
// (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_io.cc:102-145), so only the console answers. The answer decides whether
// src/file.c and src/path.c open with FILE_SHARE_DELETE (as a POSIX title expects, TODO.md, "A folder removed while
// it's open") or whether `unlinkat` and `rmdir` must close the folder's own handle first.
//
// On each volume found (hdd:, and a stick in usb0: or usb1:, with a FATX stick in one run and an exFAT one in
// another), below xsdk_test_remove_open:
//   1. The matrix, in the log as lines of its own and not as checks, as it finds out. For a file and for an empty
//   folder,
//      and for deleting and for renaming it: a first handle, opened the way open() and opendir() open (read access,
//      share read and write) or with FILE_SHARE_DELETE added; then a second open for DELETE sharing nothing (what
//      unlinkat and rename did before step 3), read and write, or all three. Each step's status is logged, and after a
//      delete whether the name is still there with the second handle closed and with both closed, and whether the first
//      handle can still read.
//   2. Checks of what a POSIX title expects of libxsdk: unlink and rename of a file the title holds open, rmdir of a
//      folder it holds open, and a tree three folders deep removed in the order libstdc++'s remove_all uses
//      (gcc:libstdc++-v3/src/c++17/fs_dir.cc:492-506). They failed before step 3 (the share access above), which is why
//      they are here.

enum {
	SHARE_RW = FILE_SHARE_READ | FILE_SHARE_WRITE,
	SHARE_ALL = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
	PATH_BYTES = 192,
	CHECK_NAME_BYTES = 128,
	// A path with a few names added to one of PATH_BYTES.
	LONGER_BYTES = PATH_BYTES + 32,
	SYNC = FILE_SYNCHRONOUS_IO_NONALERT,
};

typedef struct {
	const char *name;
	const char *root;
} Volume;

static const Volume volumes[] = {
	{ "hdd", "\\Device\\Harddisk0\\Partition1\\" },
	{ "usb0", "\\Device\\Mass0\\" },
	{ "usb1", "\\Device\\Mass1\\" },
};

static const uint32_t shares[] = { SHARE_RW, SHARE_ALL };
static const uint32_t second_shares[] = { 0, SHARE_RW, SHARE_ALL };

static const char *share_name(uint32_t share)
{
	switch (share) {
	case 0:
		return "none";
	case SHARE_RW:
		return "R+W";
	case SHARE_ALL:
		return "R+W+D";
	default:
		return "?";
	}
}

static const char *status_name(NTSTATUS status)
{
	switch (status) {
	case STATUS_SUCCESS:
		return "ok";
	case STATUS_SHARING_VIOLATION:
		return "sharing violation";
	case STATUS_DELETE_PENDING:
		return "delete pending";
	case STATUS_ACCESS_DENIED:
		return "access denied";
	case STATUS_OBJECT_NAME_NOT_FOUND:
		return "not found";
	case STATUS_OBJECT_NAME_COLLISION:
		return "name exists";
	case STATUS_DIRECTORY_NOT_EMPTY:
		return "directory not empty";
	case STATUS_CANNOT_DELETE:
		return "cannot delete";
	case STATUS_NO_SUCH_FILE:
		return "no such file";
	default:
		return "";
	}
}

// "0xC0000043 (sharing violation)", in a buffer that lives for the call that logs it.
static const char *show(char buffer[48], NTSTATUS status)
{
	const char *const name = status_name(status);
	if (*name)
		snprintf(buffer, 48, "0x%08X (%s)", (unsigned)status, name);
	else
		snprintf(buffer, 48, "0x%08X", (unsigned)status);
	return buffer;
}

static NTSTATUS open_nt(
	const char *path, uint32_t access, uint32_t share, uint32_t disposition, uint32_t options, HANDLE *handle)
{
	const uint16_t length = (uint16_t)strlen(path);
	const ANSI_STRING name = { .length = length, .maximum_length = (uint16_t)(length + 1), .pointer = (char *)path };
	const OBJECT_ATTRIBUTES attributes = { .root_directory = 0, .name = &name };
	IO_STATUS_BLOCK io_status;
	return NtCreateFile(handle, access | SYNCHRONIZE, &attributes, &io_status, NULL, FILE_ATTRIBUTE_NORMAL, share,
		disposition, options | SYNC);
}

// Whether the path answers a query for its attributes: the file or folder is there.
static NTSTATUS query_nt(const char *path)
{
	const uint16_t length = (uint16_t)strlen(path);
	const ANSI_STRING name = { .length = length, .maximum_length = (uint16_t)(length + 1), .pointer = (char *)path };
	const OBJECT_ATTRIBUTES attributes = { .root_directory = 0, .name = &name };
	FILE_NETWORK_OPEN_INFORMATION information;
	return NtQueryFullAttributesFile(&attributes, &information);
}

// "there", "gone", or the status when the query fails some other way (a name pending deletion may answer so). Two
// buffers, as one log line may hold two answers.
static const char *there(const char *path)
{
	static char answers[2][48];
	static unsigned next;
	const NTSTATUS status = query_nt(path);
	if (NT_SUCCESS(status))
		return "there";
	if (status == STATUS_OBJECT_NAME_NOT_FOUND || status == STATUS_NO_SUCH_FILE)
		return "gone";
	char *const answer = answers[next++ % 2];
	return show(answer, status);
}

static NTSTATUS dispose(HANDLE handle)
{
	const FILE_DISPOSITION_INFORMATION disposition = { .delete_file = 1 };
	IO_STATUS_BLOCK io_status;
	return NtSetInformationFile(
		handle, &io_status, &disposition, sizeof(disposition), FILE_DISPOSITION_INFORMATION_CLASS);
}

static NTSTATUS rename_to(HANDLE handle, const char *target)
{
	const uint16_t length = (uint16_t)strlen(target);
	const FILE_RENAME_INFORMATION information = { .replace_if_exists = 1,
		.name = { .length = length, .maximum_length = (uint16_t)(length + 1), .pointer = (char *)target } };
	IO_STATUS_BLOCK io_status;
	return NtSetInformationFile(handle, &io_status, &information, sizeof(information), FILE_RENAME_INFORMATION_CLASS);
}

// Removes what a case left, whatever handles are open now: all handles of ours are closed by then.
static void clean(const char *path)
{
	HANDLE handle;
	if (NT_SUCCESS(open_nt(path, DELETE, SHARE_ALL, FILE_OPEN, 0, &handle))) {
		(void)dispose(handle);
		(void)NtClose(handle);
	}
}

static bool make_file(const char *path)
{
	HANDLE handle;
	if (!NT_SUCCESS(open_nt(path, GENERIC_WRITE, SHARE_ALL, FILE_OVERWRITE_IF, FILE_NON_DIRECTORY_FILE, &handle)))
		return false;
	IO_STATUS_BLOCK io_status;
	const NTSTATUS status = NtWriteFile(handle, 0, NULL, NULL, &io_status, "xsdk", 4, NULL);
	(void)NtClose(handle);
	return NT_SUCCESS(status);
}

static bool make_folder(const char *path)
{
	HANDLE handle;
	const NTSTATUS status = open_nt(path, GENERIC_READ, SHARE_ALL, FILE_OPEN_IF, FILE_DIRECTORY_FILE, &handle);
	if (NT_SUCCESS(status))
		(void)NtClose(handle);
	return NT_SUCCESS(status);
}

// One case: a first handle with `first` shared, a second open for DELETE sharing `second`, then the operation.
static void run_case(const char *volume, const char *base, bool folder, bool rename, uint32_t first, uint32_t second)
{
	char path[PATH_BYTES];
	char moved[PATH_BYTES];
	snprintf(path, sizeof path, "%s\\case_%s", base, folder ? "folder" : "file");
	snprintf(moved, sizeof moved, "%s\\moved_%s", base, folder ? "folder" : "file");
	clean(path);
	clean(moved);
	if (!(folder ? make_folder(path) : make_file(path))) {
		xsdk_log_write("remove_open: %s: cannot make %s", volume, path);
		return;
	}

	char text[48];
	char more[48];
	char line[480];
	HANDLE first_handle;
	// open() reads with GENERIC_READ (src/file.c); opendir() opens the folder the same way.
	NTSTATUS status = open_nt(
		path, GENERIC_READ, first, FILE_OPEN, folder ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE, &first_handle);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("remove_open: %s %s %s first=%s second=%s: first open %s", volume, folder ? "folder" : "file",
			rename ? "rename" : "delete", share_name(first), share_name(second), show(text, status));
		return;
	}

	HANDLE second_handle;
	status = open_nt(path, DELETE, second, FILE_OPEN, 0, &second_handle);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("remove_open: %s %s %s first=%s second=%s: second open %s", volume, folder ? "folder" : "file",
			rename ? "rename" : "delete", share_name(first), share_name(second), show(text, status));
		(void)NtClose(first_handle);
		clean(path);
		return;
	}

	const NTSTATUS operation = rename ? rename_to(second_handle, moved) : dispose(second_handle);
	int used = snprintf(line, sizeof line, "remove_open: %s %s %s first=%s second=%s: second open ok, %s %s", volume,
		folder ? "folder" : "file", rename ? "rename" : "delete", share_name(first), share_name(second),
		rename ? "rename" : "dispose", show(text, operation));

	if (NT_SUCCESS(operation)) {
		const char *const here = rename ? moved : path;
		// The name as seen right after the operation, with both handles open.
		used += snprintf(line + used, sizeof line - (size_t)used, "; %s with both open: %s",
			rename ? "new name" : "name", there(here));
		if (rename)
			used += snprintf(line + used, sizeof line - (size_t)used, ", old name: %s", there(path));
		else {
			// What a title that opens the name again meets (POSIX: not found; NT: delete pending).
			HANDLE again;
			const NTSTATUS again_status = open_nt(path, GENERIC_READ, SHARE_ALL, FILE_OPEN, 0, &again);
			used += snprintf(line + used, sizeof line - (size_t)used, ", open again %s", show(more, again_status));
			if (NT_SUCCESS(again_status))
				(void)NtClose(again);
		}
		if (!folder) {
			char buffer[4];
			IO_STATUS_BLOCK io_status;
			const NTSTATUS read_status =
				NtReadFile(first_handle, 0, NULL, NULL, &io_status, buffer, sizeof buffer, NULL);
			used +=
				snprintf(line + used, sizeof line - (size_t)used, ", first handle reads %s", show(more, read_status));
		}
	}
	(void)NtClose(second_handle);
	if (NT_SUCCESS(operation)) {
		used += snprintf(line + used, sizeof line - (size_t)used, "; second closed: %s", there(rename ? moved : path));
	}
	(void)NtClose(first_handle);
	if (NT_SUCCESS(operation)) {
		used += snprintf(line + used, sizeof line - (size_t)used, "; both closed: %s%s%s", there(rename ? moved : path),
			rename ? ", old name " : "", rename ? there(path) : "");
	}
	xsdk_log_write("%s", line);
	clean(path);
	clean(moved);
}

// libstdc++'s remove_all on a folder: each folder's stream is opened, its entries removed (a folder recursively),
// and the folder itself deleted with its own stream still open.
static int remove_tree(const char *path)
{
	DIR *const dir = opendir(path);
	if (!dir)
		return errno;
	int first_error = 0;
	struct dirent *entry;
	while ((entry = readdir(dir)) != NULL) {
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;
		char child[PATH_BYTES + 260];
		snprintf(child, sizeof child, "%s/%s", path, entry->d_name);
		int error = 0;
		if (entry->d_type == DT_DIR)
			error = remove_tree(child);
		else if (unlink(child) != 0)
			error = errno;
		if (error && !first_error)
			first_error = error;
	}
	if (rmdir(path) != 0 && !first_error)
		first_error = errno;
	(void)closedir(dir);
	return first_error;
}

// Makes a tree three folders deep with a file at each level.
static bool make_tree(const char *top)
{
	static const char *const levels[] = { "", "/b", "/b/c" };
	char path[LONGER_BYTES];
	for (size_t i = 0; i < sizeof levels / sizeof levels[0]; i++) {
		snprintf(path, sizeof path, "%s%s", top, levels[i]);
		if (mkdir(path, 0777) != 0 && errno != EEXIST)
			return false;
		snprintf(path, sizeof path, "%s%s/file.txt", top, levels[i]);
		FILE *const file = fopen(path, "w");
		if (!file)
			return false;
		(void)fclose(file);
	}
	return true;
}

static bool is_gone(const char *path)
{
	struct stat info;
	return stat(path, &info) != 0 && errno == ENOENT;
}

// What a POSIX title expects of libxsdk, through its own calls and its own open handles.
static void library_checks(const char *volume)
{
	char path[PATH_BYTES];
	char moved[PATH_BYTES];
	char name[CHECK_NAME_BYTES];
	struct stat info;

	// unlink while the title itself has the file open.
	snprintf(path, sizeof path, "%s:/xsdk_test_remove_open/lib_file.txt", volume);
	(void)remove(path);
	bool done = false;
	FILE *file = fopen(path, "w");
	if (file) {
		(void)fputs("xsdk", file);
		(void)fflush(file);
		errno = 0;
		done = unlink(path) == 0;
		if (!done)
			xsdk_log_write("remove_open: %s: unlink with the file open: errno %d", volume, errno);
		(void)fclose(file);
	}
	snprintf(name, sizeof name, "remove_open: %s: unlink removes a file the title has open", volume);
	check(name, done && is_gone(path));
	(void)remove(path);

	// rename while the title itself has the file open.
	snprintf(moved, sizeof moved, "%s:/xsdk_test_remove_open/lib_moved.txt", volume);
	(void)remove(moved);
	done = false;
	file = fopen(path, "w");
	if (file) {
		(void)fputs("xsdk", file);
		(void)fflush(file);
		errno = 0;
		done = rename(path, moved) == 0;
		if (!done)
			xsdk_log_write("remove_open: %s: rename with the file open: errno %d", volume, errno);
		(void)fclose(file);
	}
	snprintf(name, sizeof name, "remove_open: %s: rename moves a file the title has open", volume);
	check(name, done && stat(moved, &info) == 0 && is_gone(path));
	(void)remove(path);
	(void)remove(moved);

	// rmdir while the title itself has the folder open, as opendir does.
	snprintf(path, sizeof path, "%s:/xsdk_test_remove_open/lib_folder", volume);
	(void)rmdir(path);
	done = false;
	if (mkdir(path, 0777) == 0) {
		DIR *const dir = opendir(path);
		errno = 0;
		done = dir && rmdir(path) == 0;
		if (!done)
			xsdk_log_write("remove_open: %s: rmdir with the folder open: errno %d", volume, errno);
		if (dir)
			(void)closedir(dir);
	}
	snprintf(name, sizeof name, "remove_open: %s: rmdir removes a folder the title has open", volume);
	check(name, done && is_gone(path));
	(void)rmdir(path);

	// A tree removed in the order libstdc++'s remove_all uses.
	snprintf(path, sizeof path, "%s:/xsdk_test_remove_open/tree", volume);
	done = false;
	if (make_tree(path)) {
		const int error = remove_tree(path);
		if (error)
			xsdk_log_write("remove_open: %s: removing the tree: errno %d", volume, error);
		done = error == 0;
	} else {
		xsdk_log_write("remove_open: %s: the tree could not be made, errno %d", volume, errno);
	}
	snprintf(name, sizeof name, "remove_open: %s: a tree three folders deep goes, remove_all's way", volume);
	check(name, done && is_gone(path));
	(void)remove_tree(path);
}

static void run_volume(const Volume *volume)
{
	char base[128];
	snprintf(base, sizeof base, "%sxsdk_test_remove_open", volume->root);
	if (!make_folder(base)) {
		xsdk_log_write("remove_open: %s: not there (cannot make %s), skipped", volume->name, base);
		return;
	}
	xsdk_log_write("remove_open: %s: found, working in %s", volume->name, base);
	for (int kind = 0; kind < 2; kind++) {
		for (int operation = 0; operation < 2; operation++) {
			for (size_t i = 0; i < sizeof shares / sizeof shares[0]; i++) {
				for (size_t j = 0; j < sizeof second_shares / sizeof second_shares[0]; j++)
					run_case(volume->name, base, kind == 1, operation == 1, shares[i], second_shares[j]);
			}
		}
	}
	library_checks(volume->name);
	clean(base);
	xsdk_log_write("remove_open: %s: done, %s is %s", volume->name, base, there(base));
}

void test_remove_open(void)
{
	for (size_t i = 0; i < sizeof volumes / sizeof volumes[0]; i++)
		run_volume(&volumes[i]);
}
