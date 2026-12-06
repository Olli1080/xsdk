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
| F3 | libstdc++'s newlib branch skips detecting `aligned_alloc`, `quick_exit`, `timespec_get` and more | Medium | Medium | `c++config.h` |
| F4 | newlib has no `<sys/statvfs.h>`, so `fs::space` is unsupported | Medium | High | step 2 |
| F5 | newlib has no `<uchar.h>`, so `<cuchar>` is empty | Low | High | decision |
| F6 | `std::random_device` works only if configure found `getentropy` | Medium | Medium | `c++config.h` |
| F7 | `lstat` and `utimensat` may be referenced by libstdc++ and missing from libxsdk | Medium | Low | `nm` |
| F8 | `hardware_concurrency()` may return 0 | Low | Low | `c++config.h` |
| F9 | `std::fstream` seeks through 32-bit `lseek`, not just `std::filesystem` | Medium | High | step 2 |
| F10 | A 64-bit `off_t` on 32-bit newlib is a path newlib's own code rarely takes | Medium | Low | a spike |
| F11 | One toolchain rebuild takes over an hour and the last stage is all-or-nothing | Medium | High | step 2 |
| F12 | The ABI marker has one bit, so a version needs a design | Low | High | step 2 |
| F13 | The draft's timing checks are tighter than the console's sleeps | Low | High | edit |
| F14 | Waits that timed out early on the console are unexplained | Medium | Low | step 1 probe |
| F15 | Xenia can check none of this, so every step costs console runs | Medium | High | planning |
| F16 | `temp_directory_path` is `/tmp`, a device path to the kernel | Low | Medium | decision 4 |

## F1. The time zone decision doesn't hold

Draft decision 5 maps XAM's zone to an IANA name through CLDR's windowsZones, which is keyed by Windows names such as
"Eastern Standard Time". XAM's `GetTimeZoneInformation` gave "EST" and "EDT" with US Eastern set, bias 300, and the
rule dates (docs/HARDWARE.md:4645-4654), so there is no Windows name to look up. xsdk already turns that into the
POSIX `TZ` `<EST>5:00<EDT>4:00,M3.2.0/2:00:00,M11.1.0/2:00:00` for newlib, so `TZ` can't carry an IANA name as well.

- **Consequence:** the mapping has to go by the rule (bias, standard and daylight abbreviations, the two change
  rules), to a small table of one representative IANA zone per distinct rule, and a fixed `Etc/GMT±n` where none
  matches. That's a table of a few dozen entries; which zones the console's dashboard offers isn't known here.
- **Not known:** what a German console writes for its abbreviations ("CET" and "CEST", or the dashboard's own).
  One console probe settles it, with the console set to Berlin.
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
- **Not yet seen:** this is from the source; `c++config.h` of the finished build says which macros are really set.
- **Fix, if confirmed:** a hunk in gcc-xsdk.patch adding the defines to that branch for this target, or the cache
  variables passed to libstdc++'s configure.

## F4. No `<sys/statvfs.h>` in newlib

newlib 4.6's include directory has no `sys/statvfs.h`, so configure's header check fails and `fs::space` returns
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
the draft's check ("1,000 draws not all equal") is the test.

## F7. Possible link errors in the filesystem code

docs/GUIDE.md says `lstat` and `utimensat` don't link, newlib declares both (sys/stat.h), and libstdc++'s configure
only compiles its checks when it can't link, so `_GLIBCXX_USE_LSTAT` and `_GLIBCXX_USE_UTIMENSAT` are probably
defined, and `fs_ops.o` then references both. Yet xsdk_test's `std::filesystem` check links today.
Something in this doesn't fit; `nm` on the built `libstdc++.a` and `libxsdk.a` settles it. If `fs_ops.o` does
reference them, the milestone's `lstat`, `utimensat` and `futimens` step has to land before the first build of the
new libstdc++, not after.

## F8. `hardware_concurrency()`

It reads `_GLIBCXX_NPROCS`, defined from `get_nprocs`, `pthread_num_processors_np`, `sysctl` or `sysconf`,
whichever configure found (gcc:libstdc++-v3/src/c++11/thread.cc:19-46); with none it returns 0. xsdk's `sysconf`
exists (src/sysconf.c). Probably fine; one line in the check says.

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

## F11. The rebuild's cost and shape

This session's build, from tools/toolchain/build.sh in a WSL instance: binutils 6 min, GCC stage 1 30 min, newlib about
1 min, the final GCC stage (compiler and libstdc++ together, `configure_and_make gcc ... all install`) started 10:49
and was still running at 11:02. A change to libstdc++'s configuration rebuilds the compiler too, because they are one
stage.

- **Proposed:** split the last stage into `all-gcc` and `all-target-libstdc++-v3` stamps, so changes to newlib or to
  libstdc++'s configuration redo only newlib and libstdc++ (minutes), and the compiler is rebuilt only when
  gcc-xsdk.patch changes (`__clear_cache`). That makes the several rebuilds this milestone needs affordable.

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
`exists` is false and the call throws `filesystem_error` (draft step 4, proposed decision 4: xsdk sets `TMPDIR`).
Confidence medium because the throw is read from libstdc++'s code, not seen.

## Checked and fine

- `_POSIX_TIMEOUTS`, `_POSIX_TIMERS` and `_POSIX_READER_WRITER_LOCKS` are defined by newlib's features.h, so
  `timed_mutex` and `shared_mutex` take libstdc++'s pthread paths (gcc:libgcc/gthr-posix.h:38-43); xsdk has
  `pthread_mutex_timedlock` and the `pthread_rwlock_*` set (src/pthread.c).
- `std::from_chars` for `float` and `double` uses the bundled fast_float and needs neither `uselocale` nor `strtod`
  (floating_from_chars.cc:79-86, 1232-1250).
- Exception globals use pthread keys because `HAVE_TLS` is off (libsupc++/eh_globals.cc:44-77), as `--disable-tls`
  intends.
- The tzdata copy in the library is newer than today's date and needs no file on the console.
