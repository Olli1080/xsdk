# Milestone 79: findings and open points before step 1 is done

Written on 2026-12-06 from reading GCC 15.3.0's libstdc++ sources, newlib 4.6's headers and xsdk's own docs, with the
toolchain still building. Nothing here was run on the console. Companion to docs/scope/79-cpp-library.md.

**Severity.** High: the plan or a decision in it is wrong, or a goal can't be met as written. Medium: a feature
missing or wrong without an error, or a real cost. Low: rare, cosmetic or cheap.

**Confidence.** High: read in source or measured, with the place named. Medium: read in source, but the result
depends on what configure decided in this toolchain's build, which step 1's `c++config.h` shows. Low: inference or
unknown.

| # | Finding | Severity | Confidence | Settled by |
|---|---|---|---|---|
| F1 | The time zone decision (CLDR by Windows name) doesn't hold: XAM gives abbreviations | High | High | design |
| F2 | `current_zone()` gives UTC without saying so unless `readlink("/etc/localtime")` answers | Medium | High | design |
| F3 | libstdc++'s newlib branch skips detecting `aligned_alloc`, `quick_exit`, `timespec_get` and more | Medium | High (compiled, step 1) | step 2: done on the PC (results/2026-12-06-milestone-79-step-2/); console 2026-12-06: `aligned_alloc`, `timespec_get` and `quick_exit` pass |
| F4 | newlib has no `<sys/statvfs.h>`, so `fs::space` is unsupported | Medium | High (configure's log) | step 2; console 2026-12-06: `fs::space` equals `statvfs` |
| F5 | newlib has no `<uchar.h>`, so `<cuchar>` is empty | Low | High (compiled) | step 2: done on the PC, six functions in src/uchar.c; console 2026-12-06: the six `<cuchar>` checks pass (F21) |
| F6 | `std::random_device`: configure found `getentropy` and `arc4random`; it links (step 1), a run is left | Low | Medium | console run |
| F7 | `lstat`, `utimensat` and `realpath` are not used by libstdc++ as built, so nothing is missing at link time | Low | High (`c++config.h`) | settled |
| F8 | `hardware_concurrency()` goes through `sysconf(_SC_NPROCESSORS_ONLN)` | Low | High (`c++config.h`), Low (value) | console check |
| F9 | `std::fstream` seeks through 32-bit `lseek`, not just `std::filesystem` | Medium | High | step 2 |
| F10 | A 64-bit `off_t` on 32-bit newlib is a path newlib's own code rarely takes; the spike builds and links, the run is left | Medium | Medium (builds), High (POSIX and stdio calls past 2 GiB) | console 2026-12-06: `probe_large_file` passes all 32 checks; 2026-12-07: `std::fstream` past 2 GiB (`probe_cpp_files`) |
| F11 | One toolchain rebuild takes over an hour and the last stage is all-or-nothing | Medium | High | step 2: build split done; a full rebuild took 29 min, and libgcc, libstdc++ and the checks after the compiler 4 |
| F12 | The ABI marker has one bit, so a version needs a design | Low | High | step 2 |
| F13 | The draft's timing checks are tighter than the console's sleeps | Low | High | edit |
| F14 | Waits that timed out early on the console are unexplained | Medium | Low | step 1 probe |
| F15 | Xenia can check none of this, so every step costs console runs | Medium | High | planning |
| F16 | `temp_directory_path` is `/tmp`, a device path to the kernel | Low | Medium | decision 4 |
| F17 | `stat` wraps `st_size` silently past 2 GiB instead of failing, and `file_size` follows | High | High (code), Medium (client) | step 2; console 2026-12-06: `stat` and `fstat` give 3 GiB; 2026-12-07: `fs::file_size` too (`probe_cpp_files`); the client's `size_of` not run past 2 GiB |
| F18 | `<mdspan>` isn't in GCC 15.3's libstdc++, and the target has no `float16_t`, `bfloat16_t`, `float128_t` | Medium | High (header absent, status page, macros) | decision 9 |
| F19 | `std::stacktrace` compiles but doesn't link: it needs `-lstdc++exp`, which no xsdk build line passes; "addresses only" was never run | Medium | High (link), High (console 2026-12-07) | step 6: `-lstdc++exp` added; console 2026-12-07: addresses right, names empty, and with `XSDK_STACKTRACE=elf` function, file and line from the DWARF |
| F20 | `fs::last_write_time(path, time)` fails with `function_not_supported`: newlib's `<utime.h>` declares no `utime`, so configure leaves `_GLIBCXX_USE_UTIME` off | Medium | High (configure's test, `c++config.h`, fs_ops.cc:1102-1113) | step 2: done on the PC (`_GLIBCXX_USE_UTIME` set); console 2026-12-06: `last_write_time` sets a time and reads it back within 2 s |
| F21 | newlib is built without multibyte support (`_MB_CAPABLE` off, `_MB_LEN_MAX` 1), so `setlocale(LC_CTYPE, "C.UTF-8")` returns NULL on the console and `<cuchar>`'s six functions, which the milestone wrote for a UTF-8 locale, went unchecked | Medium | High (console log, `newlib.h`) | fixed (`--enable-newlib-mb`); console 2026-12-06: `C.UTF-8` and the six `<cuchar>` checks pass |
| F22 | newlib's `fgetpos` and `fsetpos` go through `ftell` and `fseek`, which take a `long`, so they fail past 2 GiB with a 64-bit `fpos_t`; the spike said they reached `lseek` with 64 bits | Medium | High (newlib stdio/fgetpos.c, fsetpos.c; console `large_file` 2026-12-06: 3 of 32 checks) | fixed in newlib-xsdk.patch (`_ftello_r`, `_fseeko_r`); console 2026-12-06: `large_file` all 32 checks pass |
| F23 | `std::shared_mutex` and `std::pmr::synchronized_pool_resource` leaked 112 bytes each: libstdc++'s `~__shared_mutex_pthread` is `= default` when `PTHREAD_RWLOCK_INITIALIZER` exists, so `pthread_rwlock_destroy` never ran, and xsdk's rwlock allocated two condition variables on first use | Medium | High (console heap counts: 112 bytes a lock) | fixed in src/pthread.c (the lock holds its state, as the mutex does); console 2026-12-07: `library_check` 57 of 57 |
| F24 | `pthread_once` ran every routine under one lock all `once`s shared, so `std::async(...).get()` deadlocked: `get` joins inside `call_once`, and the task's thread needed another `once` | High | High (console: `probe_thread_local` permutations 62 and 63 hung; log gone, table quoted below) | fixed in src/pthread.c (a state per `once`); console 2026-12-07: `library_check` async checks pass |
| F25 | A thread's key destructors ran oldest key first, so emutls freed the storage of `thread_local` objects before libstdc++ destroyed them; two threads ending together then crashed the title | High | Medium (inferred from libgcc/libstdc++ source and the console pattern, no stack) | fixed in src/pthread.c (newest key first); console 2026-12-07: 9 of 9 crashes gone, `library_check` 68 of 68 |
| F26 | A record-form instruction (`mr.`, `or.`, `add.`...) sets CR0 from the register's low word only on the console, but GCC uses them on 64-bit values: `truncate`'s `length_bytes < 0` was `mr. r30,r4; blt`, so 2.25 GiB looked negative and `fs::resize_file` failed with `EINVAL` past 2 GiB | High | High (console: `or.` of 0x90000000 gives CR0 8, of 0x100000000 gives 2; `truncate` fails and `ftruncate` doesn't) | `truncate` fixed in src/path.c; the other record forms on 64-bit values are not checked, and whether the compiler should stop making them is open (TODO.md) |
| F27 | A deleted file keeps its name, listed and openable, until its last handle closes, so `std::filesystem::remove_all` over a folder with an open file never returned: 128,000 `unlinkat` calls on one file in 5 s | High | High (console: counted by a wrapped `unlinkat`) | fixed in src/path.c (`unlinkat` moves a held file into `.xsdk_trash/` on its volume); console 2026-12-07: `remove_all` returns in 50 ms, `xsdk_test` 786 and `library_check` 68 of 68 |

## F1. The time zone decision doesn't hold

Draft decision 5 maps XAM's zone to an IANA name through CLDR's windowsZones, which is keyed by Windows names such as
"Eastern Standard Time". XAM's `GetTimeZoneInformation` gave "EST" and "EDT" with US Eastern set, bias 300, and the
rule dates (docs/hardware/xam-the-guide-and-drives.md:220-229), so there is no Windows name to look up. xsdk already turns that into the
POSIX `TZ` `<EST>5:00<EDT>4:00,M3.2.0/2:00:00,M11.1.0/2:00:00` for newlib, so `TZ` can't carry an IANA name as well.

- **Consequence:** the mapping has to go by the rule (bias, standard and daylight abbreviations, the two change
  rules), to a small table of one representative IANA zone per distinct rule, and a fixed `Etc/GMT±n` where none
  matches. That's a table of a few dozen entries; which zones the console's dashboard offers isn't known here.
- **Known since 2026-12-07:** a console set to Berlin writes "WEST" and "WEDT", neither IANA's "CET" and "CEST" nor
  Windows' zone name, with bias -60 and the European change days
  (results/2026-12-07-milestone-79-library-checks/time-zone-unset-and-berlin.log).
- **Edit:** decision 5 and step 5 in 79-cpp-library.md are changed to say this.

## F2. `current_zone()` falls back to UTC without saying so

libstdc++ finds the zone by `readlink("/etc/localtime")`, then three files (`/etc/timezone`, `/var/db/zoneinfo`,
`/etc/sysconfig/clock`), and ends on UTC (gcc:libstdc++-v3/src/c++20/tzdb.cc:1764-1915). `$TZ` is read only under
`_AIX`. xsdk's `readlink` exists (src/path.c:547) but knows no `/etc/localtime`, so a title on a Berlin console gets
UTC from `current_zone()` and no error, while `localtime` gives Berlin time.

- **Fix:** `readlink("/etc/localtime")` answers `/usr/share/zoneinfo/<IANA name>` from the table of F1, a synthetic
  link no file backs. The name after the last slash is all libstdc++ reads.
- **Good news:** the library already embeds tzdata 2026b (`tzdata.zi` begins `# version 2026b`), because the
  default `--with-libstdcxx-zoneinfo=yes` embeds it on any target with 32-bit pointers or more
  (acinclude.m4:5686-5712), so step 5 needs no configure change. Its leap seconds are a list in the code, last
  1 Jan 2017 and "valid until at least 2026-12-28" (tzdb.cc:1224), which `utc_clock` uses where no `leapseconds`
  file is found.

## F3. libstdc++'s newlib branch detects little

With `--with-newlib` and a cross compiler, configure.ac takes a branch that hard-codes what it knows
(configure.ac:308-396 in the source tree). The long list of `HAVE_*` it defines sits under `*-rtems*` only. What the
native branch looks up with `AC_CHECK_FUNCS` (`timespec_get`, `sockatmark`, `uselocale`, configure.ac:296-307) is
not looked up at all, and `HAVE_ALIGNED_ALLOC`, `HAVE_QUICK_EXIT`, `HAVE_AT_QUICK_EXIT` and `HAVE_STRERROR_L` are
defined for RTEMS alone. newlib does declare all of them (stdlib.h, time.h, locale.h, string.h), so the names exist
and libstdc++ doesn't use them.

- **Likely effect:** `std::aligned_alloc`, `std::quick_exit`, `std::at_quick_exit` and `std::timespec_get` (all
  C++17) are missing from namespace `std` in `<cstdlib>` and `<ctime>`, and `from_chars` for `long double` runs
  without `uselocale` (floating_from_chars.cc:599-617: the "C" locale guard drops out).
- **Seen (step 1, results/2026-12-06-milestone-79-step-1/):** `c++config.h` of the built toolchain defines none of
  `_GLIBCXX_HAVE_ALIGNED_ALLOC`, `_QUICK_EXIT`, `_AT_QUICK_EXIT`, `_TIMESPEC_GET`, `_USELOCALE` and `_STRERROR_L`.
  Compiled with `-std=c++23`, `::aligned_alloc`, `::quick_exit`, `::timespec_get` and `::uselocale` are fine in the
  global namespace, and `std::aligned_alloc`, `std::quick_exit`, `std::at_quick_exit` and `std::timespec_get` fail.
  So four C++17 library functions are missing today, and `from_chars` for `long double` has no locale guard.
- **Fix:** a hunk in gcc-xsdk.patch adding the defines to that branch for this target (or the cache variables
  passed to libstdc++'s configure), then libstdc++ rebuilt (F11).
- **Found while writing it (2026-12-06):** newlib's *header* declares `timespec_get`, but its *library* hasn't the
  function (`nm libc.a`: `aligned_alloc`, `quick_exit`, `at_quick_exit`, `uselocale`, `strerror_l` are there,
  `timespec_get` isn't). Defining `HAVE_TIMESPEC_GET` alone would have broken the link, so libxsdk gets it
  (src/time.c, `TIME_UTC` only). `uselocale` and `strerror_l` are left off on purpose: the SDK has the "C" and
  "C.UTF-8" locales, whose decimal point is the one `from_chars` wants, so the guard would change nothing (the console
  has only "C": F21; the decimal point is the same).
- **Console (2026-12-06, results/2026-12-06-milestone-79-step-3-probe/xsdk_test-usb0-fat32.log):** `std::aligned_alloc`
  gives a 256-byte aligned block, `std::timespec_get` gives `TIME_UTC` and refuses another base, and `std::quick_exit`
  and `std::at_quick_exit` link.

## F4. No `<sys/statvfs.h>` in newlib

newlib 4.6's include directory has no `sys/statvfs.h` (configure's log: "checking for sys/statvfs.h ... no"; the
macro `_GLIBCXX_HAVE_SYS_STATVFS_H` is absent from the built `c++config.h`), so `fs::space` returns
`ENOTSUP` (gcc:libstdc++-v3/src/c++17/fs_ops.cc:50-52). XbStore's client works around it
(xex-client/src/files.cpp:65-76). xsdk has the header (include/sys/statvfs.h) and the function (src/path.c:483).
Step 2's "libstdc++ sees xsdk's POSIX layer" covers it: the header goes into the sysroot before libstdc++ configures.

## F5. No `<uchar.h>`

newlib has no `uchar.h` (TODO.md says as much for C code), so `_GLIBCXX_USE_C11_UCHAR_CXX11` stays off and
`<cuchar>` declares nothing: `mbrtoc16`, `c16rtomb`, `mbrtoc32`, `c32rtomb`, and C++20/23's `mbrtoc8`, `c8rtomb`.
`std::codecvt<char16_t, ...>` is libstdc++'s own and unaffected.

- **Decision needed:** write the four functions into libxsdk with the header (small: UTF-8 is a fixed rule), or list
  `<cuchar>` as left out. Proposed: write them, as the milestone's goal is all of C++17 to C++23 and the cost is a
  few hundred lines.

## F6. `std::random_device` rests on one configure check

`random_device` uses, in order, hardware instructions of x86 and of POWER9 (`__powerpc64__`, not defined for this
32-bit target), `getentropy`, `arc4random` and `/dev/urandom`; with none, its constructor throws
(gcc:libstdc++-v3/src/c++11/random.cc:66-75, 348-372). newlib declares `getentropy` under `__BSD_VISIBLE`
(sys/unistd.h:111-112), which g++'s `_GNU_SOURCE` turns on, and xsdk's `getentropy` calls `XeCryptRandom`
(src/entropy.c), which Xenia stubs with 0xFD bytes (so Xenia can't judge the quality). If configure finds it, it works;
the draft's check ("1,000 draws not all equal") is the test. **Step 1:** `_GLIBCXX_HAVE_GETENTROPY` and
`_GLIBCXX_HAVE_ARC4RANDOM` are both set in the built `c++config.h`; newlib's `arc4random` is built on `getentropy`.
What's left is a link of a `random_device` program against libxsdk and a run, which waits for libxsdk (the
provisioning builds it after glslang).

## F7. No link risk from `lstat` and `utimensat`; the draft's step 4 changes

The worry was that libstdc++ references `lstat` and `utimensat`, which docs/GUIDE.md says don't link. The built
`c++config.h` settles it: `_GLIBCXX_USE_LSTAT`, `_GLIBCXX_USE_UTIMENSAT` and `_GLIBCXX_USE_REALPATH` are not
defined. configure's own probes failed because newlib declares `lstat` only for SPU, RTEMS and Cygwin
(sys/stat.h:160-161), `UTIME_OMIT` isn't visible to a plain compile, and `_XOPEN_VERSION` and `PATH_MAX` are not
defined for the `realpath` check. So libstdc++ takes its fallbacks: `symlink_status` through `stat`,
`last_write_time(p, t)` through `utime` (`_GLIBCXX_HAVE_UTIME_H` is set and xsdk has `utime`), `canonical` through its
own path walk. That is why xsdk_test's `std::filesystem` check links.

- **Consequence for the draft:** step 4's bullets on `lstat`, `utimensat` and `futimens` aren't needed for the
  library to work (there are no links, so `lstat` equals `stat` anyway) and are removed. `realpath` stays as it is.
- **What does reference xsdk:** `symlink`, `readlink`, `link` (set by configure, answered `ENOSYS` by xsdk),
  `truncate`, `fchmod`, `fchmodat`, `fdopendir`, `dirfd`, `openat`, `unlinkat`, which libxsdk has (the check links).

## F8. `hardware_concurrency()`

It reads `_GLIBCXX_NPROCS`, defined from `get_nprocs`, `pthread_num_processors_np`, `sysctl` or `sysconf`,
whichever configure found (gcc:libstdc++-v3/src/c++11/thread.cc:19-46); with none it returns 0. The build set
`_GLIBCXX_USE_SC_NPROCESSORS_ONLN`, so it calls `sysconf(_SC_NPROCESSORS_ONLN)`, which xsdk has (src/sysconf.c).
What it answers on the console (6 expected) is one line in the milestone's check.

## F9. `std::fstream` too

`basic_filebuf` seeks with `lseek(fd, off, way)` where `off` is 64 bits and `lseek` takes the 32-bit `off_t`
(gcc:libstdc++-v3/config/io/basic_file_stdio.cc:401, 431), so `seekg` and `tellg` past 2 GiB give wrong results too,
on any stream, not only through `std::filesystem`. The 64-bit `off_t` of step 2 closes it; the verification's large
file check should read it through an `fstream` as well.

## F10. 64-bit `off_t` on a 32-bit newlib

newlib lets a target override the type (`__machine_off_t_defined`, sys/_types.h:45), and a 64-bit `_off64_t` exists
beside it, but the only 32-bit target that makes `__off_t` 64 bits in that header is Cygwin (sys/_types.h:99-103).
newlib's own stdio, `_lseek_r` and `struct stat` have likely seldom been built this way for a bare-metal target.

- **Risk:** a silent mismatch inside newlib (a `long` where an `off_t` goes), found late.
- **Mitigation:** a spike first: the newlib hunk, a rebuild of newlib alone (a minute, per the build log), and a
  test title that writes and reads past 4 GiB through `lseek`, `fseeko` and `fstream`. Cheap and decisive.
- **Spike, 2026-12-06 (results/2026-12-06-milestone-79-step-2-spike/):** the hunk is eight lines in
  `sys/_types.h`. newlib alone rebuilt with no warnings, libxsdk builds against it with none of its sources
  changed, and a title using `lseek`, `pread`, `fstat`, `ftruncate`, `fseeko`, `ftello`, `fgetpos` and `fsetpos`
  compiles, links and packs. `struct stat` stays 88 bytes (`st_size` takes padding); `FILE` grows from 104 to 112
  bytes. newlib's `__sseek` reaches libxsdk's `lseek` through `_lseek_r`, so stdio gets 64 bits. What's left is the run
  (build/spike/probe_large_file.xex: 3 GiB on `hdd:`), and `fstream`, which needs libstdc++ rebuilt and so waits for
  the full rebuild. Risk lower, confidence in "builds and links" high, in "behaves" still low until the run.
- **Console (2026-12-06, large_file-hdd-after-fgetpos-fix.log):** `sizeof(off_t)` 8, `sizeof(struct stat)` 88; 32 of 32
  checks pass: `ftruncate`, `fstat`, `stat`, `lseek`, `pread`, `fseeko`, `ftello`, `fgetpos` and `fsetpos` at 3 GiB
  (`fgetpos` and `fsetpos` after F22's fix). Not run: `std::fstream` and `fs::file_size` past 2 GiB.

## F11. The rebuild's cost and shape

This session's build, from tools/toolchain/build.sh in a WSL instance: binutils 6 min, GCC stage 1 30 min, newlib about
1 min, the final GCC stage (compiler and libstdc++ together, `configure_and_make gcc ... all install`) started 10:49
and was still running at 11:02. A change to libstdc++'s configuration rebuilds the compiler too, because they are one
stage.

- **Done on 2026-12-06 (tools/toolchain/build.sh):** the last stage is now `gcc-compiler` (`all-gcc`), `gcc-libgcc`,
  `gcc-libstdc++` and a closing `make all`, each with a stamp. A stamp holds a key, a hash of the stage's patch, its
  configure options and the keys of what it builds on, so a changed patch rebuilds that stage and what depends on it.
  Measured on the existing instance (8 jobs): a run with nothing changed took 2 min (compiler 18 s, libgcc 10 s,
  libstdc++ 1 min 51 s); after a change to newlib-xsdk.patch (a comment line, then reverted) newlib 37 s, the compiler
  skipped, libgcc 12 s, libstdc++ about 3 min and the closing `make all` 1 min, 5 minutes in all, against more than
  half an hour with the compiler. A change to gcc-xsdk.patch still rebuilds everything from stage 1 on, as it must.
  Stamps an older build.sh left count as built once.
- **What's left of the cost:** the compiler's own 28 minutes, once, for `__clear_cache` (gcc-xsdk.patch).

## F12. The ABI marker

`EF_PPC_XSDK` is one bit (0x100, binutils-xsdk.patch:9) that the linker compares between objects. A version number
needs either a second bit (0x200 meaning "ABI 2") with the pair refused when they differ, or a note section. A second
bit is a few lines in the same hunk and enough for one break; a later break takes the next bit. Low risk.

## F13. Timing checks in the draft

The draft's verification has `try_lock_for` timing out "within 2 ms of its limit". The console's sleeps are coarse: a
1 ms sleep took about 2 ms (docs/PARITY.md:78), so 2 ms fails a correct implementation. Changed to 10 ms in
79-cpp-library.md.

## F14. Early timeouts, unexplained

xsdk_test's audio checks saw `NtWaitForSingleObjectEx` with a 5 s relative timeout return `STATUS_TIMEOUT` after
0.5 to 12.6 ms, once on a thread that had ended 76 ms before (TODO.md, "Questions the console hasn't answered";
docs/HARDWARE.md, "Audio's feeding, milestone 58"). `timed_mutex`, `condition_variable::wait_for` and
`counting_semaphore::try_acquire_for` wait the same way. If the cause is general, those checks fail for a reason that
isn't ours. Step 1 adds a probe of these waits on their own before they become milestone checks.

## F15. Xenia can't stand in

xsdk's CLAUDE.md lists what Xenia gets wrong: share access ignored, renames that do nothing, `wait-all` always 0,
`MmQueryStatistics` guesses, a stubbed `XNetDnsLookup`. Of this milestone's checks, `remove_all` (share delete), large
files, `rename`, timed waits and the heap check can't be judged there, so each step ends in a console run the user
makes. The plan should group them: one build per step, one run, one log.

## F16. `temp_directory_path`

It reads `TMPDIR` and falls back to `/tmp`, which xsdk's path layer passes to the kernel as a device path, so
`exists` is false and the call throws `filesystem_error` (draft step 4, decision 4: xsdk sets `TMPDIR`).
Confidence medium because the throw is read from libstdc++'s code, not seen.

## F17. `stat` wraps `st_size` without an error

TODO.md says `stat` "stops at 2 GiB". In the code it doesn't stop: `info->st_size = (off_t)information->end_of_file;`
(src/file.c:277) cuts the kernel's 64-bit size to newlib's 32-bit signed `off_t` and reports success. A 3 GiB file
reads as -1 GiB, and a 4.5 GiB one as 0.5 GiB. POSIX has `EOVERFLOW` for this and xsdk doesn't use it.

- **Reaches C++:** libstdc++'s `file_size` returns `static_cast<uintmax_t>(st.st_size)`, so a 3 GiB file gives about
  1.8e19, not an error, and `directory_entry::file_size`, `last_write_time` ordering of big files and `copy_file`'s
  size check read the same field.
- **Reaches XbStore's client (medium confidence):** `files::size_of` (xex-client/src/files.cpp:24-31) casts that to
  `int64_t`. A part file between 2 and 4 GiB then reads negative, which the callers may take for "missing", and one
  past 4 GiB reads as its size modulo 4 GiB, a resume offset that is wrong but nonzero. The final MD5 would catch a
  corrupt result; the callers weren't read for this finding. Only xex mode can reach it, as GOD parts are far below
  2 GiB.
- **Until step 2, no interim fix is safe.** I tried the obvious one on 2026-12-06 (`xsdk_file_stat` returns
  `EOVERFLOW` where the size doesn't fit, `stat` and `fstat` fail with it) and backed it out. `stat` is also what
  `access` (src/path.c:367), `realpath` (path.c:296), `chdir` (path.c:243) and libstdc++'s `status()` use, and none of
  them needs the size. With the change, `fs::exists`, `is_regular_file` and so `remove_all` fail on every file over
  2 GiB, so a download that can be deleted today (the kernel deletes it fine) would stop being deletable, and the
  client's `remove_tree` (xex-client/src/files.cpp:84-91) would return false for it. A wrong `file_size` is bad; a file
  that can't be removed or seen is worse. The fix that doesn't trade one for the other is the 64-bit `off_t` of step 2,
  where `stat` succeeds and carries the whole size. If a guard for 32-bit `off_t` callers is wanted after that, it
  belongs in `file_size`-style callers, not in `stat`.
- **Console (2026-12-06, large_file-hdd-after-fgetpos-fix.log):** with the 64-bit `off_t`, `stat` and `fstat` give 3 GiB
  and 3 GiB and a page on a file that size, and `ftell` refuses 3 GiB with `EOVERFLOW` as POSIX says for a `long`. Left:
  `fs::file_size` and `directory_entry::file_size` past 2 GiB, and the client's `files::size_of` on a part file that big.

## F18. What GCC 15.3 and this target can't give

Step 1's inventory (results/2026-12-06-milestone-79-step-1/inventory.txt) compiled each feature alone. Of 71, 61 pass
at the syntax level; of the 10 that fail, F3 and F5 account for 5, a test of mine (`spanstream`, a vexing parse)
passes once written right, and four are neither xsdk's nor newlib's:
- **`<mdspan>` doesn't exist.** The header is not in the installed library or the source tree, and libstdc++'s own
  status page for C++23 lists `mdspan` (P0009R18) with no GCC version
  (gcc:libstdc++-v3/doc/xml/manual/status_cxx2023.xml:662-670). SCOPE.md section 2.5 and the draft counted it among
  the header-only features, which was wrong for this GCC.
- **`std::float16_t`, `bfloat16_t` and `float128_t` aren't defined:** the compiler defines `__STDCPP_FLOAT32_T__` and
  `__STDCPP_FLOAT64_T__` only. The standard makes the others optional, and this CPU has none of them.
- **Options for `mdspan`:** leave it out, listed (proposed); vendor a reference implementation, a header-only
  library with its own licence to check; or move the toolchain to a GCC that ships it, a larger step (the
  patches must apply, everything is rebuilt, and I haven't checked which release has it).

## F19. `std::stacktrace` doesn't link as xsdk builds titles

The link-level run of step 1 (results/2026-12-06-milestone-79-step-1/link-inventory.txt) linked each feature that
compiles: 59 of 61 link. The two that don't are the `<stacktrace>` programs, with undefined references to
`std::__stacktrace_impl::_S_current` and `std::stacktrace_entry::_Info::_M_populate`.
- **Cause:** GCC 15 keeps those in `libstdc++exp.a` (1.4 MB in the toolchain's `lib/`, which defines both), not in
  `libstdc++.a`. The Makefile's `LIBS` line is `-Wl,--start-group -lstdc++ ... -Wl,--end-group` with no
  `-lstdc++exp`, and nothing under `tests/`, `src/` or `include/` uses `std::stacktrace`. With `-lstdc++exp` added, a
  test program (`std::stacktrace::current()` and `description()`) linked.
- **What I read, not ran:** `__glibcxx_backtrace_simple` walks the stack with `_Unwind_Backtrace`, which xsdk has a
  test for (tests/test_cpp_unwind.cpp), so addresses are likely. `description()` goes through
  `backtrace_create_state(nullptr, 1, ...)` (gcc:libstdc++-v3/src/c++23/stacktrace.cc:93), and libbacktrace then
  looks for the running executable by `/proc/self/exe` and the like (gcc:libbacktrace/fileline.c:292-297), which a
  console title has none of, and a `.xex` in memory has no ELF symbol table to give anyway. So `description()` most
  likely returns an empty string and `source_file()` the same. Medium confidence, unrun; Xenia isn't on this machine
  (the path in CLAUDE.md is another user's), so the run is the user's console. The claim "gives addresses only" in
  docs/PARITY.md:39 and SCOPE.md section 2.5 would then be right in effect, but for a reason nobody tested.
- **Consequence for step 6:** it starts from adding `-lstdc++exp` to the Makefile and `cmake/xsdk.cmake`, then a run on
  the console of what `current()` and `description()` return unchanged, before `.sym` is built on top. `description()`
  may need replacing rather than feeding.
- **Console, 2026-12-07** (`probe_stacktrace`, results/2026-12-07-milestone-79-library-checks/stacktrace-1-*.log and -2-*.log):
  - **As linked with `-lstdc++exp`:** `current()` gives 6 entries three calls deep and 8 in a `std::thread`, `current(1, 2)` gives
    2, and every address resolves with `addr2line` on the title's `.elf` (`innermost`, `middle`, `outer`, `main`,
    `xsdk_start`; in the thread `execute_native_thread_routine`, `thread_main`, `xsdk_thread_run`): the `.xex` loads at the ELF's
    own addresses. The last frame is in the kernel (0x8007B0B3, 0x80075E5B) and has no symbol. `description()`,
    `source_file()` and `source_line()` are empty and 0, and `to_string` gives 7 bytes an entry: as read above, no
    executable to open. "Addresses only" is right, and now measured.
  - **With the ELF:** `src/stacktrace_elf.c` answers `open("/proc/self/exe")` (path.c asks it) with the `.xex`'s own path
    ending in `.elf`, and the title links it by name (`-Wl,-u,xsdk_stacktrace_elf_path`, `XSDK_STACKTRACE=elf`). With the
    11.7 MB `.elf` beside the `.xex`, libbacktrace read the PowerPC ELF's DWARF on the first try: `description()` gives the
    function, `source_file()` the file, `source_line()` the line (`innermost`, `tests/probe_stacktrace.cpp`, 41), inlined
    frames included, `to_string` gives "0# innermost at tests/probe_stacktrace.cpp:41". Frames outside the `.xex` stay empty.
    Paths are as the build gave them: relative for the title's own sources, the build machine's for libstdc++'s.
  - **The first name's cost** (`stacktrace-3-first-name-time-and-heap.log`, the 11.7 MB `.elf` of a small title): the first
    `description()` took 756 ms and left 2.6 MB on the heap, which libbacktrace keeps as its state; the second, for
    another frame, took under 0.1 ms. So a title pays about three quarters of a second and 2.6 MB once, on the first name it asks
    for, and nothing for `current()` alone. A title with more code has a bigger DWARF and pays more of both; unmeasured.
  - **Not measured:** a title without the `.elf` beside it (expected: empty, as `open` fails with `ENOENT`).

## F20. `fs::last_write_time(path, time)` isn't supported

libstdc++ sets a file's time with `utimensat` (off here, F7) or else `utime` (fs_ops.cc:1102-1113), and its configure
decides on `utime` by compiling `struct utimbuf t = { 1, 1 }; int i = utime("path", &t);` against `<utime.h>`
(acinclude.m4:5114-5126). newlib's `<utime.h>` only includes a dummy `<sys/utime.h>` with the struct: the comment in it
says the function is "defined in libc/sys/<arch>/sys if it exists". So the check fails, `_GLIBCXX_USE_UTIME` stays off
(`c++config.h`: `/* #undef _GLIBCXX_USE_UTIME */`) and setting a time returns `function_not_supported`. Reading works.
- **Not seen before:** step 1's inventory only compiled the call, and `last_write_time` set is in step 4's list as
  "libstdc++ does through `utime` as built", which it doesn't.
- **Fix:** xsdk's own `include/utime.h` (it declares `utime`; src/path.c has it) goes into the sysroot over newlib's,
  before libstdc++ configures (tools/toolchain/build.sh, `SYSROOT_HEADERS`). The same holds for `<sys/statvfs.h>` (F4)
  and `<uchar.h>` (F5).
- **Console (2026-12-06, xsdk_test-usb0-fat32.log):** `last_write_time` sets a time and reads it back within 2 s; `utime`
  and `utimes` set a file's times as `stat` reads them.

## F21. No multibyte locale

xsdk_test's `library: the C.UTF-8 locale is there` failed on the console (2026-12-06,
results/2026-12-06-milestone-79-step-3-probe/xsdk_test-hdd-before-step-3.log): `std::setlocale(LC_CTYPE, "C.UTF-8")`
returned NULL, so the six `<cuchar>` checks after it never ran. The installed `newlib.h` has `/* #undef _MB_CAPABLE */`
and `_MB_LEN_MAX 1`: tools/toolchain/build.sh configures newlib without `--enable-newlib-mb`, and then newlib knows only
the "C" locale. F3's line that the SDK "has the C and C.UTF-8 locales" and decision 8 assumed otherwise.
- **Options:** configure newlib with `--enable-newlib-mb`; or write `src/uchar.c` for UTF-8 alone, no locale, and have
  the check call the functions without `setlocale`; or list `<cuchar>` as C locale only.
- **What multibyte changes** (newlib 4.6.0.20260123 source): `_MB_CAPABLE` on and `_MB_LEN_MAX` 8 (newlib's
  configure.ac:481-486); the locale code in libc/locale/locale.c that knows UTF-8 and the other charsets, and the wide
  `isw*`/`tow*` and printf/scanf paths; a 224-byte `_getlocalename_l_buf` in the per-thread misc block
  (libc/include/sys/reent.h). It does not change `mbstate_t` (libc/include/sys/_types.h:169-179 has no condition);
  an earlier version of this note said it did, and that was wrong.
- **Decided 2026-12-06 (user): `--enable-newlib-mb`.** tools/toolchain/build.sh passes it; newlib, libgcc and
  libstdc++ rebuilt (the keyed stamps), `newlib.h` now has `_MB_CAPABLE 1` and `_MB_LEN_MAX 8`. Console (2026-12-06,
  results/2026-12-06-milestone-79-step-3-probe/xsdk_test-hdd-with-remove_all.log): `C.UTF-8` is there and the `<cuchar>` checks pass.
  A first rebuild did not hold: `tools/wsl-provision.sh` builds the toolchain from the committed xsdk, which had no
  `--enable-newlib-mb` yet, and put newlib back; `libc.a` has `__utf8_mbtowc` only with the option.

## F22. `fgetpos` and `fsetpos` past 2 GiB

probe_large_file on the console (2026-12-06, results/2026-12-06-milestone-79-step-3-probe/large_file-hdd-before-fgetpos-fix.log): 29 of 32
checks passed, `lseek`, `pread`, `fstat`, `stat`, `ftruncate`, `fseeko` and `ftello` among them past 2 GiB, and three
failed: `fgetpos`, `fsetpos back` and `ftell refuses 3 GiB with EOVERFLOW`.
- **Cause** (newlib 4.6.0.20260123, libc/stdio): `_fgetpos_r` is `*pos = _ftell_r (ptr, fp)` and `_ftell_r` returns a `long`,
  so it fails with `EOVERFLOW` past 2 GiB; `_fsetpos_r` is `_fseek_r (ptr, iop, *pos, SEEK_SET)`, whose offset is a
  `long`. `fpos_t` is 64 bits since the `_types.h` hunk, which doesn't help them. The third failure follows: the failed
  `fgetpos` leaves -1 in the position, `fsetpos` can't restore it, and `ftell` then finds the file at 0, not at 3 GiB.
- **The spike was wrong:** it said `fgetpos` and `fsetpos` reach `lseek` with 64 bits (F10; results/2026-12-06-milestone-79-step-2-spike/README.md),
  from `__sseek` calling `_lseek_r`. That holds for `fseeko` and `ftello`; the two position functions don't use it. It
  was read off a build that compiled and linked, not off the source.
- **Fix:** newlib-xsdk.patch makes `_fgetpos_r` call `_ftello_r` and `_fsetpos_r` call `_fseeko_r`. `ftell` itself keeps
  newlib's behaviour, `EOVERFLOW` past `LONG_MAX`, which is POSIX's for a `long` that can't hold the offset.
- **Console after the fix** (2026-12-06, large_file-hdd-after-fgetpos-fix.log): `probe_large_file: all passed, 0 failed`:
  `fgetpos`, `fsetpos back` and `ftell refuses 3 GiB with EOVERFLOW` pass with the other 29.

## F23. `shared_mutex` and the pool resource leaked 112 bytes

`library_check` on the console (2026-12-07, results/2026-12-07-milestone-79-library-checks/library_check-1-first-run-pool-leak.log):
every check passed but "a `synchronized_pool_resource` gives its heap back when it goes": the heap held 112 bytes more
after it. Checks of each primitive alone (`-2-shared_mutex-leaks-112-bytes.log`) put them on `std::shared_mutex`:
1,000 of them locked and shared-locked left the heap 112,000 bytes larger, and a mutex, a timed mutex, a recursive mutex, a
condition variable, a thread, a latch, a barrier and a semaphore left none.
- **Cause:** with `PTHREAD_RWLOCK_INITIALIZER` defined, libstdc++'s `__shared_mutex_pthread` has `~__shared_mutex_pthread() = default`
  and never calls `pthread_rwlock_destroy`, the same trap `std::mutex` had. xsdk's rwlock made two condition
  variables on first use and freed them in `pthread_rwlock_destroy`, so a `shared_mutex` leaked them; the pool resource
  holds one. The old PARITY row said "None known" and the mutex check passed, so only the heap check found it.
- **Fix:** `pthread_rwlock_t` is now 128 bytes in newlib-xsdk.patch (`_pthreadtypes.h`, `__XSDK__`), and `ReadWriteLock` in
  src/pthread.c holds its state, a mutex and two `Condition` queues inline, set up on first use through the same
  three-state word as the mutex (zeroed memory is an unlocked lock). Nothing is allocated, so nothing can leak, and the
  init and destroy calls only zero it. A toolchain rebuild carried the header change; the ABI marker was not bumped.
- **Console after the fix:** `library_check-3-after-rwlock-fix-57-of-57.log`: 57 of 57.

## F24. `pthread_once` under one lock: `std::async` hung

`probe_thread_local` (tests/probe_thread_local.cpp, `thread_local` run 1, 2026-12-07): permutations 62 and 63,
"`thread_local` with a `std::string` or a destructor in a `std::async` task", ended in a black screen with no
"threads done" line; the other 71 of that run's 73 gave a result. No other title had run `std::async`.
- **Cause:** `pthread_once` took one critical section for all `once`s while it ran the routine. libstdc++'s
  `_Async_state_impl::_M_complete_async` does `call_once(_M_once, &thread::join, &_M_thread)`: `get()` joins the task's thread
  inside the routine. The task's thread, at its first `thread_local` (libgcc's emutls and libstdc++'s `__cxa_thread_atexit`
  each start with a `__gthread_once`), needs the same lock and waits for the main thread, which waits for it.
- **Fix:** each `once` carries its own state (not run, running, done); a caller that finds it running polls every
  millisecond. A routine that waits for another thread no longer blocks another `once`. POSIX leaves a `once` that
  waits for itself undefined, as before.
- **Checks:** `library_check`'s step "async, futures and call_once": `std::async` with a value, with a
  `thread_local std::string`, with an exception out of `get()`, a `call_once` that waits for a thread running another
  `call_once`, eight threads on one `once_flag`, a `shared_future` for four threads, a `packaged_task`. All pass
  (`library_check-4-68-of-68.log`).
- **A delay that wasn't one (probably):** in the run after the fix the first `std::async` checks showed 0.8 to 1.8 s
  between their log lines. `probe_async_timing` (results/.../async_timing-all-0.1-ms.log) timed twelve pieces ten times each
  by the console's clock: `std::async` with a value, a `thread_local`, an exception, `call_once` joining `call_once`, a condition
  variable round trip and a `packaged_task` all take 0.1 ms, the first exception thrown in a task 0.9 ms. The server stamps
  a line when its datagram arrives, and lines of one run often carry the same millisecond, so the gaps look like the
  UDP log arriving late, not the title waiting. `library_check` now logs the console's own time for a gap of 20 ms or more
  between checks; the run with it (`library_check-5-console-clock-68-of-68.log`) shows it was the log.

## F25. Key destructors in the wrong order crashed `thread_local` objects

The question: `xsdk_test` crashed twice at the first thread that used a `thread_local std::string` (results/
2026-12-07-milestone-79-library-checks/xsdk_test-crash-*.log), not in `library_check`. `probe_thread_local` runs each
permutation of what ran before, what a thread does and how it is made in its own process, so a crash ends one.
- **Run 1** (73 permutations): 67 ok, 6 did not finish: one `std::string` in a `join`ed thread after a
  `thread_local std::string` on the main thread (35, never again), the two `std::async` hangs (F24), and three with two or eight
  threads at once (a `std::string` at two, a `std::string` and a destructor object at eight).
- **Run 2** (96 permutations, with 25 rounds of two and eight threads and the heap, `call_once` and a plain key
  taken apart): 86 ok, 9 crashed, all `thread_local` objects with a destructor (`std::string`, a namespace-scope
  `std::string`, a type with a destructor) at two or eight threads; `thread_local int`, a local `std::string`,
  `call_once` and a key with a destructor in 25 rounds of two and eight threads did not crash
  (`thread_local-2-tail-of-run-with-9-crashes.log` ends with that table). One failure was the test's own (a key never made).
  None of the setups (exceptions, 100 threads, every slot taken, `mallinfo`, `pthread_exit` with a key destructor,
  locks, heap churn, the status screen open or closed, or what `library_check` runs before) made a single-thread
  permutation fail.
- **Cause, inferred:** `run_key_destructors` went through the 64 slots from 0 up. libgcc's emutls makes its key when the
  first `thread_local` is touched, before the object is built, and libstdc++'s `__cxa_thread_atexit` makes the key for the
  list of destructors when the first object registers one: emutls's key is always the older. emutls's destructor frees
  each thread's storage, the objects included, and the list then calls `~string` on freed blocks. With one thread allocating,
  `free` writes only the block's first word and the object survives; with two, the other thread's `malloc` can take
  the block in between. This fits what ran, and nothing else was found; no stack or trace shows it.
- **Fix:** `run_key_destructors` (src/pthread.c) runs newest key first. Checks in `library_check`: a thread's two
  keys end newest first, and four threads at once, 50 rounds, each with `thread_local` objects that have destructors (the
  crash on the console). Both pass; `probe_thread_local` gives 95 of 96 (the test's own failure) and then 96 of 96, with no
  crash and no hang (`thread_local-3-...`, `-4-...`).
- **A user key made before libgcc's** that touches a `thread_local` in its destructor now runs after emutls freed it:
  the storage is made again on the touch and freed in the next round (`DESTRUCTOR_ROUNDS` is 4). Untried.

## F26. Record forms see the low word of a 64-bit register

The question: `fs::resize_file` to 2.25 GiB and to 2.5 GiB gave `EINVAL` on the console, with no line from the SDK's
`truncate`, which logs every failing kernel call (results/2026-12-07-milestone-79-library-checks/cpp_files-1-...).
- **Console:** `truncate(path, 2415919104)` returned -1 with `errno` 22, and `ftruncate(fd, 2415919104)` on the same file
  returned 0 and left it at that size. `truncate`'s code, read from the title's ELF, starts `mr. r30,r4; blt`, which is
  `if (length_bytes < 0)` with the move and the test in one instruction; `ftruncate` tests the value another way.
- **The measurement** (results/2026-12-07-milestone-79-library-checks/cpp_files-2-...): `or.` of 0x90000000 left CR0 at 8 (less than), of 0x100000000 at 2 (equal).
  Both are positive as 64 bits. CR0 of a record form saw the low word, as a PowerPC does in 32-bit mode (MSR[SF] clear;
  inferred, the register isn't read). The title runs with 64-bit registers and 64-bit loads and stores, and `cmpdi` and
  `cmpld` compare all of them; only the record forms don't.
- **Why GCC makes them:** with `-m32 -mpowerpc64` the toolchain's `word_mode` is DImode (gcc-xsdk.patch), and
  rs6000.md's record-form patterns (`*mov<mode>_internal2`, which prints `mr.`) take any `WORD`. Nothing there knows the
  console's CR0 is 32 bits wide.
- **Fix, `truncate` only:** the sign bit comes out of an `srdi` in an asm (src/path.c), since a shift or an unsigned
  compare that GCC can see turns back into `< 0`. `truncate` returns 0 and `resize_file` down and up across 2 GiB passes
  (results/2026-12-07-milestone-79-library-checks/cpp_files-3-...); the title's code has `srdi`, `cmpwi`, `bne` there.
- **Which record forms were wrong** (rs6000.md of GCC 15.3, read pattern by pattern): nearly all of them require
  `<MODE>mode == Pmode`, which is 32 bits here, or a mask no larger than 0x7fffffff. Two groups did not: `mr.`
  (`*mov<mode>_internal2` and the two peepholes that make it), whose mode iterator is DImode under `-mpowerpc64`, so
  every `mr.` GCC made tested a 64-bit value; and `rldicl.` of a zero extension from 32 bits
  (`*zero_extendsi<mode>2_dot`, `_dot2`). The inline string compares that build record forms in C++ need `cmpb` or
  `popcntd`, which `-mcpu=cell` has not.
- **What it had reached:** before the fix 2 `mr.` in newlib's `libc.a` (one of them `funseeker`'s test of a 64-bit file
  position; the other is `longjmp`'s own assembly, on an `int`), 9 in `libxsdk.a` and 10 in the client's `libcurl.a`.
- **Fix, in the compiler** (gcc-xsdk.patch, 2026-12-07): those patterns apply only where the mode is `Pmode`, so a
  64-bit value is moved and compared with `cmpdi`. build.sh checks it. After the rebuild `libc.a`, `libm.a`,
  `libstdc++.a`, `libgcc.a`, `libxsdk.a` and the client's libraries hold no `mr.` but `longjmp`'s, and `truncate` is
  `if (length_bytes < 0)` again. Anything built before must be rebuilt to get it; the ABI did not change, so an old
  object still links.
- **Check:** "library: a long long is tested whole, at 2^31 and at plus and minus 2^32" (tests/test_cpp_library.cpp),
  broken by tests/breaks/library_record_forms.patch.
- **Console 2026-12-07:** `xsdk_test` 787 of 0 and `library_check` 68 of 68 with the new compiler; the broken build
  counts none of two positive values as positive and fails the check
  (results/2026-12-07-milestone-79-library-checks/library_breaks-5-...). Of the 316 objects of `xsdk_test` and the
  SDK, the fix changed the code of 7: `exfat.o`, `path.o`, three of the shader compiler's, `test_hiz.o` and
  `test_cpp_stdlib.o`, where `std::chrono`'s leap second lookup had one.
  `probe_cpp_files` has 0 failures with the plain `truncate` (`cpp_files-4-...`).

## F27. A deleted name that is still held stays in its folder

The question: `remove_all` on a tree with a file open never returned (results/2026-12-07-milestone-79-library-checks/cpp_files-1-...).
- **Console:** libstdc++'s `remove_all` lists a folder, calls `unlinkat` on what it finds and goes on. The kernel marks
  a file deleted and keeps its name until its last handle closes; here the name stayed in the listing and `unlinkat`'s
  open of it succeeded again: `unlinkat` ran 128,283 times in 5 s, 128,279 of them on `held.txt`, none failed. Closing
  the handle ended it. On a POSIX system the name goes at once; on Windows an open of a file in that state fails.
- **Probe:** an open file can be renamed into another folder (return 0), still reads through its handle, can be marked
  for deletion there, and the folder it came from can be removed while the handle is open (results/2026-12-07-milestone-79-library-checks/cpp_files-1-...).
- **Fix:** after `unlinkat` has marked a file and closed its handle, it opens the name once more. When that fails the
  file is gone, the usual case and the only cost. When it opens, something holds the file: it is renamed into
  `.xsdk_trash/` at the root of its volume under a counter, marked again, and goes at its last close. A move that fails
  is logged and leaves the file where it was. `remove_all` then returns in 50 ms and removes 6 entries, with no error
  (results/2026-12-07-milestone-79-library-checks/cpp_files-3-...); `xsdk_test` 786 of 0 and `library_check` 68 of 68 after it
  (results/2026-12-07-milestone-79-library-checks/xsdk_test-786-passed-0-failed-after-unlinkat-and-truncate.log, `library_check-6-...`).
- **What stays:** the empty `.xsdk_trash/` folder, made once on a volume where a held file was deleted, and a file left in
  it by a title that ends before its handle closes (the kernel closes handles then, so the file goes with them; after a
  crash or a reset it stays). Nothing cleans up either, on purpose: a sweep at start would be one more thing to go wrong.

## Checked and fine

- `_POSIX_TIMEOUTS`, `_POSIX_TIMERS` and `_POSIX_READER_WRITER_LOCKS` are defined by newlib's features.h, so
  `timed_mutex` and `shared_mutex` take libstdc++'s pthread paths (gcc:libgcc/gthr-posix.h:38-43); xsdk has
  `pthread_mutex_timedlock` and the `pthread_rwlock_*` set (src/pthread.c).
- `std::from_chars` for `float` and `double` uses the bundled fast_float and needs neither `uselocale` nor `strtod`
  (floating_from_chars.cc:79-86, 1232-1250).
- Exception globals use pthread keys because `HAVE_TLS` is off (libsupc++/eh_globals.cc:44-77), as `--disable-tls`
  intends.
- The tzdata copy in the library is newer than today's date and needs no file on the console.
