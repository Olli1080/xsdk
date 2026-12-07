# Milestone 79: the C++17 to C++23 library, whole

Drafted on 2026-12-06, at the user's request: every library feature of C++17, C++20 and C++23 that libstdc++ (GCC
15.3) has, working on the console or failing as the standard allows. Agreed with the user on 2026-12-06, decisions 1 to 9 as listed
below. Breaking xsdk's ABI is accepted (the user, 2026-12-06): a title links only against libraries built with the same toolchain, so the break reaches
xsdk's own libraries and the ports, not the kernel or the XEX format.

## Why

Milestone 3 and docs/PARITY.md cover exceptions, RTTI, threads, atomics, `chrono`, `filesystem` and `format`, each
checked by tests/test_cpp_*.cpp. `std::filesystem`'s check covers paths, `create_directory(ies)`, `directory_iterator`,
`absolute`, `weakly_canonical`, `rename`, `exists`, `remove` and `remove_all` on a flat folder. What's known missing
or broken:
- **`off_t` is 32 bits** (TODO.md): `lseek`, `pread`, `pwrite`, `ftruncate`, `truncate` and `stat` stop at 2 GiB, and
  with them `std::filesystem::file_size`, `resize_file`, `fseeko`, `ftello` and `seekg` on a `std::fstream`. xsdk
  itself already keeps positions and sizes in 64 bits (src/file.c, `FileSlot::position`, `query_size`,
  `xsdk_file_set_size`); only the POSIX signatures cut them. FATX holds files to just under 4 GiB, exFAT
  (milestone 77) far larger.
- **`remove_all` fails on a folder holding folders** (docs/GUIDE.md, "Files and paths"; TODO.md): `open` doesn't share
  deleting, so the kernel refuses to delete a folder libstdc++ still holds open (gcc:libstdc++-v3/src/c++17/fs_dir.cc).
- **`std::filesystem::space` has nothing behind it.** XbStore's client calls `statvfs` itself for that reason. The
  likely cause, unverified until step 1: tools/toolchain/build.sh configures libstdc++ in its last GCC stage against
  newlib's headers alone, before libxsdk exists, so configure's checks for `statvfs`, `getentropy`, `realpath`,
  `lstat`, `utimensat`, `fchmodat`, `truncate` and the rest don't see what xsdk provides, and libstdc++ compiles those
  features as unsupported.
- **`std::mutex` leaks its critical section,** and a mutex locked after its memory is freed corrupts the heap
  (TODO.md, "Mutexes holding their critical section").
- **`__builtin___clear_cache` does nothing** for this target (TODO.md, "Toolchain").
- **`std::stacktrace` gives addresses only** (SCOPE.md section 2.5; TODO.md): never run. It doesn't even link as titles
  are built today, as `-lstdc++exp` isn't passed (docs/scope/79-findings.md, F19).
- **Never checked:** most of C++17's and C++20's platform-dependent library beyond the list above (step 1).

## What it takes

1. **The inventory.** The current toolchain's `bits/c++config.h` dumped and kept in results/, and a table in this file
   of every C++17, C++20 and C++23 library feature that needs the platform, each with what it needs, libstdc++'s
   configure macro, and its state before and after. At least:
   - C++17: `std::filesystem`'s every operation; `<memory_resource>` (`synchronized_pool_resource` takes a
     `shared_mutex`); `shared_mutex`, `shared_timed_mutex`, `timed_mutex`, `recursive_timed_mutex`; `std::async` with
     `launch::async`; `<charconv>` for integers and `float`, `double` and `long double`; `std::random_device`;
     over-aligned `new`; `hardware_destructive_interference_size`; `uncaught_exceptions`; the special maths functions;
     the execution policies;
   - C++20: `barrier`, `latch`, `counting_semaphore`; `osyncstream`; `chrono`'s calendar, time zones (tzdb),
     `utc_clock`, `tai_clock`, `gps_clock` and `file_clock`; `atomic_ref`, `atomic<shared_ptr>`; `source_location`;
   - C++23: `std::print` to a `FILE*` and to stdout; `<stacktrace>`; `<spanstream>`; `<stdfloat>`;
     `move_only_function`, `std::generator`, `out_ptr`; formatting ranges.
   Header-only features (`optional`, `variant`, `any`, `span`, `ranges`, `expected`, `flat_map`, `bit`) get one
   compile-and-run line each in the same check, as GCC's code for this target has been wrong before (`-fno-gcse`,
   tools/toolchain/build.sh). What GCC 15.3 or the target lacks (`mdspan`, `float16_t`, `bfloat16_t`, `float128_t`;
   docs/scope/79-findings.md, F18) is listed for the user to decide, not built.

   **Done on 2026-12-06 at the syntax level** (results/2026-12-06-milestone-79-step-1/): 71 features compiled
   alone with the built toolchain, 61 pass. Then each of the 61 linked against the built libxsdk
   (link-inventory.txt): 59 link; the two `<stacktrace>` programs need `-lstdc++exp` (F19). Nothing was run.

   | Fails at the syntax level | Cause | Where it's handled |
   |---|---|---|
   | `std::aligned_alloc`, `std::quick_exit`, `std::at_quick_exit`, `std::timespec_get` (C++17) | libstdc++ skips detecting them for a newlib target (F3) | step 2 |
   | `<cuchar>`: `mbrtoc16`, `c16rtomb`, `mbrtoc32`, `c32rtomb`, `mbrtoc8`, `c8rtomb` | newlib has no `<uchar.h>` (F5) | step 2, decision 8 |
   | `<mdspan>` (C++23) | not in GCC 15.3 (F18) | decision 9 |
   | `float16_t`, `bfloat16_t`, `float128_t` (C++23) | the target has none (F18) | left out, to confirm |

   Everything else compiled, including all of `<filesystem>` (`space`, `canonical`, `copy_file`, `resize_file`,
   `last_write_time`, links, `temp_directory_path`, `permissions`), `<memory_resource>`, `shared_mutex`, the timed
   mutexes, `std::async`, `<charconv>` with `long double`, `random_device`, the execution policies, the whole of
   C++20's `<chrono>` (calendar, `zoned_time`, `utc_clock`, `tai_clock`, `gps_clock`, `file_clock`, `get_tzdb`),
   `barrier`, `latch`, `counting_semaphore`, `osyncstream`, `atomic_ref`, `atomic<shared_ptr>`, `<print>`,
   `<stacktrace>`, `<expected>`, `<flat_map>`, `<generator>`, `<spanstream>`, `move_only_function` and `ranges::to`.
   That a name compiles says nothing of what it does: `fs::space` compiles and returns `ENOTSUP` (F4).
2. **The toolchain, rebuilt once with every ABI change** (tools/toolchain/build.sh, its patches):
   - **`off_t` of 64 bits:** newlib-xsdk.patch makes `_off_t` and `_fpos_t` `long long` for this target, so
     `struct stat`'s `st_size` and every offset are 64 bits; libxsdk's `lseek`, `pread`, `pwrite`, `ftruncate`,
     `truncate`, `stat`, `fstat` and `statvfs` pass them whole. `size_t` and pointers stay 32 bits.
   - **libstdc++ sees xsdk's POSIX layer:** build.sh copies the SDK's `include/sys/statvfs.h`, `utime.h` and `uchar.h`
     into the sysroot over newlib's, after each newlib install and before libstdc++ configures (F4, F5, F20). A cross
     configure only compiles its checks, so the declarations are enough; libxsdk links in at each title's link as now.
   - **`pthread_mutex_t` holds its critical section** (TODO.md): newlib-xsdk.patch makes the type a state word and the
     kernel's 28 bytes, `PTHREAD_MUTEX_INITIALIZER` all zeros, and src/pthread.c starts the critical section on first
     use and `malloc`s nothing, so a mutex that goes away leaves nothing behind.
   - **`__clear_cache` flushes** through `dcbst`/`sync`/`icbi`/`sync`/`isync`, as `xsdk_code_flush` does: gcc-xsdk.patch
     defines `CLEAR_INSN_CACHE` in `rs6000/xsdk.h`, which makes `__builtin___clear_cache` call libgcc's `__clear_cache`
     and gives that function its body (docs/scope/55-windows-threads-and-memory.md, decision 4).
   - **What libstdc++ skips for a newlib target:** its configure defines nothing for `aligned_alloc`, `quick_exit` and
     `at_quick_exit` there, though newlib has them, and `timespec_get`, which newlib's header declares and its library
     lacks (docs/scope/79-findings.md, F3); gcc-xsdk.patch defines the first three for this target and libxsdk
     provides `timespec_get` (src/time.c). `uselocale` and `strerror_l` stay off on purpose (F3).
   - **`<uchar.h>` and its six functions** (`mbrtoc16`, `c16rtomb`, `mbrtoc32`, `c32rtomb`, and `mbrtoc8`, `c8rtomb`
     for C++20) in libxsdk (src/uchar.c), so `<cuchar>` isn't empty (F5; decision 8).
   - **The build is split** so libstdc++'s configuration and newlib rebuild in minutes, not with the compiler: the
     last stage of tools/toolchain/build.sh is now `gcc-compiler`, `gcc-libgcc` and `gcc-libstdc++` with a stamp each,
     keyed by what they're made of (F11; done, about 5 minutes after a newlib change). A spike went first: the `off_t`
     hunk, newlib alone, and a title that writes and reads past 4 GiB (F10; ran on the console 2026-12-06, `probe_large_file`).
   - **A stale object can't link:** the ABI version goes into the ELF flags as a second bit beside `EF_PPC_XSDK`
     (0x100; the new one 0x200), and the linker
     refuses an object of another version, as it refuses another calling convention (binutils-xsdk.patch;
     tools/toolchain/build.sh's check). An object built before this milestone would otherwise link and read a
     32-bit `st_size` where the library writes 64.
   - **Everything built anew:** libxsdk, the samples, xsdk_test and every library ported onto xsdk
     (curl-xenon, mbedtls-xenon, imgui-xenon, SDL3 and the rest), wherever it's built.
3. **`remove_all`:** a console probe first, as Xenia ignores share access (xenia:src/xenia/kernel/xboxkrnl/
   xboxkrnl_io.cc:102-145): on `hdd:` (FATX), a FATX USB stick and an exFAT one (milestone 77), open a folder, delete
   a file in it, then delete the folder while a handle is still open, with and without `FILE_SHARE_DELETE`. If the
   kernel takes it, src/file.c opens with all three shares and src/path.c's removing, renaming and `unlinkat` too, as
   a POSIX title expects (TODO.md, "A folder removed while it's open"). If not, `unlinkat` and `rmdir` close the
   folder's handle in xsdk's directory streams first; which, the probe decides.
   Console 2026-12-07: the kernel takes it with `FILE_SHARE_DELETE`, and a file still held when it is deleted
   keeps its name, which made `remove_all` loop; `unlinkat` moves such a file out of the way (F27).
4. **The rest of `std::filesystem`,** each behind its configure macro from step 1:
   - `last_write_time` setting times, which libstdc++ does through `utime` once the sysroot has xsdk's `<utime.h>`
     (F20; `lstat`, `utimensat` and `futimens` aren't used, F7), in FATX's 2-second steps (docs/HARDWARE.md, "FATX keeps
     no read-only attribute, milestone 70");
   - `space` through `statvfs`; `resize_file`, `file_size` and `copy_file` past 4 GiB on exFAT;
   - `permissions` as the owner's write bit, `EPERM` on FATX as `chmod` gives now;
   - links (`create_symlink`, `create_hard_link`, `read_symlink`, `hard_link_count` 1): an `error_code` with
     `ENOTSUP`, and the throwing forms throw `filesystem_error`, as the standard allows a file system without them;
   - `temp_directory_path`: xsdk sets `TMPDIR` at start-up to a folder on `hdd:` named by the title ID, made on first
     use (decision 4).
   Built and run on the console on 2026-12-07 (results/2026-12-07-milestone-79-library-checks/): the folder is `hdd:/.xsdk_tmp/<title ID>`, made by xsdk's `getenv`
   when `TMPDIR` is asked for (src/system.c). `read_symlink` of a file gives `EINVAL`, not `ENOTSUP`: libstdc++ answers
   that itself for what is no link, as a Linux does, without calling `readlink` (gcc:libstdc++-v3/src/c++17/fs_ops.cc).
   `resize_file`, `file_size` and `copy_file` past 4 GiB on exFAT are deferred indefinitely: exFAT
   does not work on the owner's console (2026-12-07).
5. **Time zones:** libstdc++ already embeds the IANA data (tzdata 2026b, by its default configure; docs/scope/
   79-findings.md, F2), so `locate_zone`, `zoned_time` and `utc_clock`'s leap seconds work with no file on the
   console. `current_zone()` is the open part: libstdc++ reads `readlink("/etc/localtime")` and gives UTC where that
   fails, so xsdk's `readlink` answers `/usr/share/zoneinfo/<name>` for it. XAM's `GetTimeZoneInformation`
   (milestone 54) gives abbreviations ("EST", "EDT"), not Windows zone names, so the name comes from the rule: a table
   of one IANA zone per distinct pair of bias and change rules, a fixed `Etc/GMT±n` where none matches (decision 5; F1).
   Built on 2026-12-07 (src/zone.c, 45 zones, each held against tzdata on the PC and by a check). On the console the
   same day, `current_zone()` gave `Europe/Berlin` with Berlin set and `Etc/UTC` with none, at newlib's time. Not run
   with US Eastern, whose values milestone 54 read. The three checks passed with Berlin set, 45 of 45 zones keeping
   their rule, and their break failed all three.
6. **Names, files and lines in `std::stacktrace`, as a build option** (`XSDK_STACKTRACE`, decision 6): first
   `-lstdc++exp` in the Makefile and `cmake/xsdk.cmake`, and a console run of what `current()` and `description()` return
   as they are (F19). Then `off` (the default) leaves a title as it is today: addresses and an empty `description()`, with
   `-lstdc++exp` linked in every title (it adds nothing to one that doesn't use `std::stacktrace`). `elf` links libxsdk's one small object that makes `open("/proc/self/exe")` open
   `<title>.elf` beside the `.xex`, and the build copies the title's `.elf` there; libbacktrace then reads its DWARF,
   which gives function, file and line, inlined frames included. A title built with `-g` is the user's to choose. A
   third value, `sym` (a compact table written by `elf2xex`, small at run time), is left out until `elf`'s memory use
   on the console says it's needed.
7. **The execution policies run their algorithms serially,** as libstdc++ does without TBB, which the standard allows
   (decision 3). A oneTBB port for parallel ones on the 6 hardware threads is its own milestone, if the user
   wants it.

Left out, for the user to confirm: named locales beyond "C" and "C.UTF-8" (newlib's generic model; `std::locale
("de_DE.UTF-8")` throws `runtime_error`); parallel execution policies (step 7); a native TLS model, which is speed, not
a missing feature (TODO.md); a `sym` table for stack traces; and whatever step 1 finds the target can't have.

## The inventory, feature by feature

Console, 2026-12-07. `stdlib` is tests/test_cpp_stdlib.cpp (`library_check`, 92 of 92,
results/2026-12-07-milestone-79-library-checks/library_check-10-92-of-92.log), `library` tests/test_cpp_library.cpp.

| Features | Needs of the platform | Checked by |
|---|---|---|
| `filesystem`: `recursive_directory_iterator`, `copy_file`, `copy`, `canonical`, `equivalent`, `current_path`, `relative`, `space` | `openat`, `stat`, `chdir`, `realpath`, `<sys/statvfs.h>` | `stdlib` |
| `filesystem`: `last_write_time`, links, `permissions`, `temp_directory_path` | `utime` (`_GLIBCXX_USE_UTIME`), `fchmod`, `TMPDIR` | `library` |
| `filesystem`: `file_size`, `resize_file`, `remove_all` | 64-bit `off_t`, `truncate`, `unlinkat` | `probe_cpp_files`; past 4 GiB on exFAT deferred |
| `shared_mutex`, `shared_timed_mutex`, the timed mutexes, `async`, `barrier`, `latch`, semaphores, `osyncstream`, `synchronized_pool_resource` | pthreads (`_GLIBCXX_HAS_GTHREADS`) | `stdlib` |
| `atomic` wait and notify, `jthread` | pthreads | tests/test_cpp_atomics.cpp, test_cpp_threads.cpp |
| `atomic_ref`, `atomic<shared_ptr>`, `random_device`, `charconv`, execution policies (serial) | `getentropy` | `stdlib` |
| calendar, `locate_zone`, `zoned_time`, `utc_clock`, `tai_clock`, `gps_clock`, `file_clock` | tzdata in libstdc++ (`_GLIBCXX_STATIC_TZDATA`) | `stdlib` |
| `current_zone` | `readlink("/etc/localtime")` | `library` |
| `print` to a `FILE*`; to stdout | stdio | `stdlib`; tests/test_cpp_format.cpp |
| `stacktrace` | `-lstdc++exp`, the title's `.elf` for names | `probe_stacktrace`'s five checks; run without the `.elf`, three fail |
| `aligned_alloc`, `quick_exit`, `at_quick_exit`, `timespec_get`, `<cuchar>` | toolchain patches, src/uchar.c | `library` |
| `float32_t`, `float64_t`, interference size, `uncaught_exceptions`, special maths, over-aligned `new`, `source_location` | the compiler | `stdlib` |
| `optional`, `variant`, `any`, `span`, `bit`, `ranges::to`, `expected`, `flat_map`, `generator`, `move_only_function`, `out_ptr`, `spanstream`, formatting ranges | header-only | `stdlib` |
| `monotonic_buffer_resource`, `scoped_lock`, `stop_token`, `clamp`, `gcd`, `sample`, `numbers`, `flat_set`, `inout_ptr`, `to_underlying`, `unreachable` | the compiler, pthreads | `stdlib` |
| `mdspan`, `float16_t`, `bfloat16_t`, `float128_t` | not in GCC 15.3 or the target | left out (decision 9; F18) |

### What has been broken on purpose

- **`library_breaks`** (tests/library_break.cpp): a mutex leaking and racing, `timespec_get`, `mbrtoc16`, record forms,
  links, permissions and the temporary folder, and the zones. All fail their checks on the console.
- **`stdlib_breaks`** (tests/stdlib_break.cpp): one reader at a time and late timeouts (`shared_mutex`, the timed
  mutexes), `getentropy` giving zeros (`random_device`), and one identity for every file, `chdir` and `utime` doing
  nothing and a fixed free space (`equivalent`, `current_path`, `last_write_time`, `space`). All fail their checks on
  the console. The `getentropy` break does so only with the check that draws from it directly
  (`random_device("getentropy")`): the default `random_device` is newlib's `arc4random`, which it only seeds.
- **`std::stacktrace`:** without its `.elf` the three checks on names and lines fail.
- **Seen failing before a fix:** the heap checks (results/2026-12-07-milestone-79-library-checks/library_check-1 and -2).
- **No break:** the checks that rest on the compiler and libstdc++ alone, with nothing of xsdk's to change. Nor for
  those over the other thread primitives (barriers, latches, futures, `call_once`, `thread_local`, `osyncstream`),
  where a broken primitive is likelier to hang or crash the title than to fail a check, nor for folder listing and
  `canonical`. These fall short of "each broken on purpose once" below.

## Verification

On the console, each check its own line in xsdk_test, each broken on purpose once:
- **The inventory's table:** every feature in it has a check, or a line saying why it's left out.
- **Large files:** a 4.5 GiB file on an exFAT stick and a 3.9 GiB one on `hdd:` written, then `file_size`, `seekg` to
  near the end and a read there, `resize_file` down and up, the bytes added zero; `lseek` and `stat` give the same
  sizes.
- **`remove_all`:** a tree three folders deep with files at each level removed on `hdd:` and on a USB stick, nothing
  left; a file another handle holds open still behaves as step 3's probe found.
- **`space`** equals `statvfs`'s free bytes, and goes down by a written file's size.
- **The rest of `filesystem`:** `last_write_time` set and read back to 2 s; `permissions` read-only gives `EPERM` on
  FATX; `create_symlink` gives `ENOTSUP`; `copy_file` of a 5 GiB file on exFAT compares equal;
  `temp_directory_path` exists and is writable.
- **Threads:** two readers inside a `shared_mutex` at once and a writer alone; `timed_mutex::try_lock_for` times out
  within 2 ms of its limit; `barrier`, `latch` and `counting_semaphore` across 6 threads; `osyncstream`'s lines from
  6 threads never interleave; `synchronized_pool_resource` from 6 threads, the heap whole after.
- **Mutexes:** 10,000 `std::mutex` created, locked and destroyed leave the heap's in-use bytes where they were.
- **`random_device`:** 1,000 draws not all equal, from `getentropy`.
- **`charconv`:** `to_chars` then `from_chars` round-trips 10,000 `double`s and `float`s exactly, shortest form.
- **Time zones:** `Europe/Berlin` at a summer and a winter instant gives +2 h and +1 h; `current_zone()` gives the
  zone for the console's setting (run once with the console on US Eastern, once on Berlin) and its offset equals
  `localtime`'s; `utc_clock` counts the leap second at the end of 2016.
- **`std::stacktrace`:** a trace taken in a known function names it, and the caller below it.
- **Timing limits are loose:** the console's short sleeps run about 2 ms long (docs/PARITY.md), so a timed wait
  passes when it returns within 10 ms of its limit and never early.
- **`__builtin___clear_cache`:** code written into `.jit`, flushed with it, returns the new value.
- **The linker refuses** an object built before step 2 (tools/toolchain/build.sh's check).

vulkan4xenon_test and vkbench unchanged; each port's own check passes after its rebuild.

## Done when

Each item above works on the console and its check passes, its break failing; docs/GUIDE.md and docs/PARITY.md say
what's there, and TODO.md loses the items this milestone closes.

## Decisions

Agreed with the user on 2026-12-06:
1. **`off_t` 64 bits everywhere,** in newlib, not `_LARGEFILE64` variants beside a 32-bit one: the toolchain is
   rebuilt anyway, and C code would otherwise keep stopping at 2 GiB.
2. **One toolchain rebuild** carries every ABI change (`off_t`, libstdc++ seeing xsdk, the mutex, `__clear_cache`),
   with an ABI version the linker checks.
3. **Execution policies serial**; oneTBB follows as a milestone of its own, later.
4. **`TMPDIR` on `hdd:`, per title ID**. `game:` may be a disc, and `/tmp` reaches the kernel as a device path
   (src/path.c).
5. **`current_zone()` from the console's rule,** through a synthetic `readlink("/etc/localtime")` and a table of one
   IANA zone per bias-and-rules pair, a fixed-offset zone where none matches (CLDR's names can't be used: XAM gives
   abbreviations).
6. **Stack traces named on the console, chosen when the title is built:** `XSDK_STACKTRACE=off` (default, no cost) or
   `elf` (the title's `.elf` beside the `.xex`; function, file, line); a `sym` table only if `elf`'s memory use needs it.
7. **Links fail with `ENOTSUP`,** rather than xsdk emulating them on file systems that have none.
8. **`<cuchar>` is filled in:** libxsdk gets `uchar.h` and its functions, rather than leaving the header empty.
9. **`<mdspan>` and the 16- and 128-bit floats are left out for now,** listed as not available.
   `mdspan` comes with a later move of the toolchain to a GCC that ships it (which release isn't checked); the
   16- and 128-bit floats stay out, as the CPU has none.

Findings that shaped this draft, with severity and confidence, are in docs/scope/79-findings.md.
