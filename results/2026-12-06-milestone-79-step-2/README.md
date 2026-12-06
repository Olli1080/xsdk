# Milestone 79, step 2: the toolchain rebuilt with the second ABI

Scope: [docs/scope/79-cpp-library.md](../../docs/scope/79-cpp-library.md), step 2. Findings: [79-findings.md](../../docs/scope/79-findings.md).
Everything here ran on the PC (WSL Debian, GCC 15.3.0 cross, newlib 4.6.0.20260123, binutils 2.47). **Nothing ran on
the console yet**; the console checks are built and listed below.

## What was built

One rebuild of `tools/toolchain/build.sh` carries every change of the step:

- **newlib-xsdk.patch:** 64-bit `off_t` and `fpos_t` (`FILE` 104 to 112 bytes, `struct stat` stays 88 bytes), and
  `pthread_mutex_t` as a state word plus the kernel's 28-byte critical section, all zeros unlocked.
- **binutils-xsdk.patch:** the ABI version in the ELF flags (`EF_PPC_XSDK_ABI2` 0x200), refused by the linker for
  objects of another version.
- **gcc-xsdk.patch:** `CLEAR_INSN_CACHE` in `rs6000/xsdk.h`, so `__builtin___clear_cache` calls libgcc's
  `__clear_cache`, which flushes; and the `*-xsdk*` arm of libstdc++'s `--with-newlib` branch, in both `configure.ac`
  and the generated `configure`.
- **The SDK:** `src/pthread.c` (mutex without `malloc`), `src/time.c` (`timespec_get`), `src/uchar.c` and
  `include/uchar.h` (`<uchar.h>`'s six functions).

### The first rebuild missed the generated `configure`

The first rebuild (29 minutes, all of build.sh's checks passed) left `c++config.h` without `_GLIBCXX_HAVE_QUICK_EXIT`,
`_GLIBCXX_HAVE_AT_QUICK_EXIT`, `_GLIBCXX_HAVE_ALIGNED_ALLOC`, `_GLIBCXX_HAVE_TIMESPEC_GET` and `_GLIBCXX_USE_UTIME`.
The cause was in the patch generator, not in the toolchain: the arm was added to `libstdc++-v3/configure.ac` only,
because the edit's "already applied" marker (`HAVE_TIMESPEC_GET 1`) also occurs elsewhere in the generated `configure`.
`xsdk_test` caught it: `std::quick_exit` and `std::at_quick_exit` did not exist. The patch now carries the arm in
`configure` too, with `_GLIBCXX_USE_UTIME` added for F20 (`last_write_time` through `utime`), and the toolchain was
rebuilt again (`gcc-stage1` to the end). [c++config.h](c++config.h) is the result: the five macros above are all
`#define`d, `_GLIBCXX_USE_UTIMENSAT` stays off (newlib has no `utimensat`).

build.sh's own checks pass after both rebuilds: the linker refuses an object of another calling convention and of
another ABI version, no float register load at memory not known to be aligned, and `__builtin___clear_cache` compiles
to the flushing sequence.

## The inventory again

The same 71 cases as step 1, against the rebuilt toolchain and this step's libxsdk:

| | Step 1 | Step 2 |
|---|---|---|
| Compiles alone ([inventory.txt](inventory.txt)) | 61 of 71 | **66 of 71** |
| Compiles and links ([link-inventory.txt](link-inventory.txt)) | 59 of 71 | **64 of 71** |

The five that now compile are exactly the ones step 1 traced to F3 and F5: `std::aligned_alloc`, `std::quick_exit`,
`std::at_quick_exit`, `std::timespec_get` and `<cuchar>`'s `mbrtoc16`. What is left, each with its reason:

| Case | Why | Where it goes |
|---|---|---|
| `mdspan` | GCC 15.3's libstdc++ has no `<mdspan>` | Decision 9: not now; a GCC change later |
| `stdfloat` (`float16_t`, `bfloat16_t`, `float128_t`) | the compiler rejects the literal suffixes for this target | not in scope |
| `spanstream` | a test of mine: `std::ospanstream(std::span...)` parsed as a declaration (F-note in step 1) | not a library gap |
| `stacktrace: current`, `description` (compile, don't link) | `-lstdc++exp` and libbacktrace aren't linked yet | Step 6, decision 6: `XSDK_STACKTRACE` |

## The console checks, built

All 59 titles build against the rebuilt toolchain with `-Werror`, no warnings (`make all` exit 0). Two are for the
console, copied to `build/m79/` (gitignored):

- **`xsdk_test.xex`** now calls `test_cpp_library` ([tests/test_cpp_library.cpp](../../tests/test_cpp_library.cpp)),
  after `test_cpp_filesystem`:
  - 10,000 `std::mutex` locked and let go leave `mallinfo().uordblks` unchanged;
  - zeroed memory is a mutex that locks twice and unlocks twice, and `PTHREAD_MUTEX_INITIALIZER` is all zeros;
  - six threads racing a mutex's first use count whole, 100 rounds;
  - `std::aligned_alloc`, `std::timespec_get` (TIME_UTC and a time after 2020, a refusal for another base),
    `std::quick_exit` and `std::at_quick_exit` link;
  - code written into the `.jit` pool and flushed with `__builtin___clear_cache` returns 42, then 99, and a range
    across two cache lines flushes too;
  - `<cuchar>` in `C.UTF-8`: `c32rtomb`, `mbrtoc32`, `mbrtoc16` (D83D, then DE00 with `(size_t)-3`), `c16rtomb`,
    `mbrtoc8` (E2, then 82 and AC), `c8rtomb`, and the refusals;
  - `last_write_time` sets and reads a time within 2 seconds, `fs::space` has what `statvfs` has.
- **`probe_large_file.xex`:** writes and reads 3 GiB on `hdd:`, past the 2 GiB where a 32-bit `off_t` ends. FATX files
  top out near 4 GiB, so 3 GiB is the largest test that fits.

## The breaks

Each new check has a break patch in [tests/breaks/](../../tests/breaks/), listed in tests/breaks/build.sh. All five
build (`make` exit 0, no warnings), into `build/m79/breaks/`:

| Break | Fails | Notes |
|---|---|---|
| `library_mutex_leak` | "10,000 std::mutex locked and let go leave the heap whole" | alone |
| `library_mutex_race` | "six threads racing a mutex's first use count whole" | by chance over 100 rounds, so it can pass once |
| `library_timespec_get_zero` | "std::timespec_get gives TIME_UTC and a time after 2020" | alone |
| `library_uchar_nolow` | "mbrtoc16 gives U+1F600 as D83D, then DE00 with (size_t)-3" | alone |
| `library_noflush` | the two rewritten-code checks | **not a sure failure on the console**: the milestone 55 probe saw rewritten code run its new instructions without a flush. build.sh's check of the compiled sequence is the deterministic one |

These builds prove the patches apply and compile. **Which checks fail with which break is a console result, not
yet seen.**

## Not done in this step

- **The console run** of `xsdk_test.xex` and `probe_large_file.xex`, and of the breaks. The user copies the files over;
  the logs come back as `results/<date>-milestone-79-step-2-console/`.
- **A test of `remove_all`'s share access and the rest of the filesystem** (steps 3 and 4).
- **The libraries ported onto xsdk** (curl-xenon, mbedtls-xenon, imgui-xenon, SDL3 and the rest) built anew; they live
  in their own repositories.
- **Xenia** isn't on this machine, so no smoke run of the new titles.
