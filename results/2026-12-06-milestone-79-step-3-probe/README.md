# Milestone 79, step 3: deleting and renaming while a handle is open (console, 2026-12-06)

The first console run of xsdk_test built with the second ABI (680 passed, 7 failed), started from the XbStore client's test
screen, its log sent over UDP to the server: [xsdk_test-hdd-before-step-3.log](xsdk_test-hdd-before-step-3.log). No stick
was in, so `usb0:` and `usb1:` were skipped; only `hdd:` (FATX) was probed. `tests/test_remove_open.c` made the lines
below (`remove_open: ...`).

## What the kernel did on `hdd:`

A first handle opened the way `open()` and `opendir()` did (read access, share read and write) or with `FILE_SHARE_DELETE`
added; a second open for `DELETE`, sharing nothing, read and write, or all three; then dispose or rename. The same for a
file and for an empty folder:

| first handle shares | second open shares | second open | dispose / rename |
|---|---|---|---|
| R+W | none, R+W, R+W+D | `0xC0000043` sharing violation | not reached |
| R+W+D | none | `0xC0000043` sharing violation | not reached |
| R+W+D | R+W | ok | ok, file and folder alike |
| R+W+D | R+W+D | ok | ok, file and folder alike |

- Both sides have to share deleting, and the deleter has to share what the first handle's access needs (read at least):
  a first handle that doesn't share deleting refuses every second open, and one that does refuses a second open that
  shares nothing.
- After a dispose the name stays: it is still found, it opens again (no delete-pending status), and the first handle
  keeps reading. It goes when the last handle closes (`second closed: there; both closed: gone`). POSIX removes the name
  at once.
- After a rename the old name is gone at once and the new one is there.

## What libxsdk did before this step

Its `open()` shared R+W only, and `unlinkat`, `rename` and `truncate` opened sharing nothing (src/file.c, src/path.c):
`unlink`, `rename`, `rmdir` of what the title itself held open, and a tree three folders deep in `remove_all`'s order, all
failed with errno 16 (`EBUSY`): the four `remove_open: hdd:` FAILs.

## The change

`FILE_SHARE_DELETE` (kernel.h); `open()` shares R+W+D (src/file.c); `open_resolved` in src/path.c, which opens for
`unlinkat`, `rename`, `truncate`, `chmod` and `mkdir`, shares R+W+D; `statvfs`'s handle too. Built as xsdk_test and
published to the client's test screen; the console result is below ("After the change").

## After the change (console, 2026-12-06)

- [xsdk_test-hdd-with-remove_all.log](xsdk_test-hdd-with-remove_all.log): 714 passed, 0 failed. The four
  `remove_open: hdd:` checks pass, and so does `filesystem remove_all removes folders within folders`, which calls
  libstdc++'s own `fs::remove_all` on a tree three folders deep (before, that call was avoided: TODO.md). The C.UTF-8
  locale and the `<cuchar>` checks pass too (F21).
- [launch_check-1-first-start.log](launch_check-1-first-start.log) to [launch_check-3-done.log](launch_check-3-done.log):
  the launch round trip, 5 of 5, beside and from outside the title's folder through `launch:`. Its first outside run
  failed because the data held 64 bytes and the path to go back to, from the client's tests folder, is 71: the test's
  size was fixed, not the library.
- [large_file-hdd-before-fgetpos-fix.log](large_file-hdd-before-fgetpos-fix.log) (3 of 32 failed) and
  [large_file-hdd-after-fgetpos-fix.log](large_file-hdd-after-fgetpos-fix.log) (all pass): `fgetpos` and `fsetpos` past
  2 GiB, F22.
- [xsdk_test-usb0-exfat-no-driver.log](xsdk_test-usb0-exfat-no-driver.log): an exFAT stick in, and no exFAT driver
  loaded on the console. `\Device\Mass0\` opens with 0xC000014F (`STATUS_UNRECOGNIZED_VOLUME`), so `remove_open` skipped
  `usb0:` again. The `drives: usb:` check failed on it, as it knew only "no device" (ENOENT) and a readable one; it takes
  EIO for that status now.
- [xsdk_test-usb0-fat32.log](xsdk_test-usb0-fat32.log): 718 passed, 0 failed, with a 30 GB stick the console formatted
  itself in `usb0:` (`usb1:` empty). The console's own format is FAT32, not FATX: no partition table, a hidden empty
  `Content` folder and `name.txt` holding the device name in UTF-16 big-endian. The kernel mounts it as
  `\Device\Mass0\`: `drives: usb:` lists the root (3 entries, one of them Windows' `System Volume Information`) and
  `statvfs` gives 16384-byte units, 1877882 of 1877888 free. `remove_open` ran on `usb0:` with the same answers as on
  `hdd:` in every row: a second open without delete sharing is 0xC0000043, with it the delete and rename go through
  while the handles are open, and `unlink`, `rename`, `rmdir` and a three-folder tree (`remove_all`'s way) pass. The
  PC's server received the whole log over UDP (1344 lines, text identical to the title's own `xsdk_test.log`, no
  line lost); the copy here is the console's.

## Not covered

A FATX stick (the console formats FAT32 now; FATX would need an older stick, a hard disk or a formatter), and exFAT,
which needs the milestone 77 driver loaded first (the user's console has none loaded as of 2026-12-06); a file another
title or the dashboard holds open; `remove_all` with a file still open in the tree, where the name stays until the last
close.

## Other results of the same run

- `library:` checks: 10,000 `std::mutex` leave the heap whole (35384 bytes before and after), zeroed memory is a mutex,
  `PTHREAD_MUTEX_INITIALIZER` is all zeros, six threads racing first use count whole, `aligned_alloc` 256-aligned,
  `timespec_get` and `quick_exit`, `__builtin___clear_cache` returns 42 and 99 and across two lines, `last_write_time`
  set and read back within 2 s, `fs::space` equals `statvfs` (414,681,858,048 bytes).
- `library: the C.UTF-8 locale is there` FAILED, so `<cuchar>`'s checks did not run: F21 in
  [79-findings.md](../../docs/scope/79-findings.md).
- `net: net_host.txt names the PC` failed (no `net_host.txt`, no `net_echo.py` on the PC) and
  `audio: XAudioGetSpeakerConfig gives 00010001` is the known audio setting (`00030001` here).
