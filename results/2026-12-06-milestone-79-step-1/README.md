# Milestone 79, step 1: what libstdc++'s configure decided

Taken on 2026-12-06 from the toolchain `tools/toolchain/build.sh` built that day (GCC 15.3.0, newlib 4.6.0.20260123,
xsdk at `a416214`, in the WSL instance `xbox360-dev`). Nothing here ran on the console; it is the compiler's,
configure's and the linker's view.

- `c++config.h`: the installed `bits/c++config.h` of libstdc++, as the toolchain left it.
- `macros-and-clear-cache.txt`: each `_GLIBCXX_*` macro the milestone's findings turn on, defined or not, and the
  assembly of `__builtin___clear_cache` (`flush: blr`, nothing between).
- `std-names-and-headers.txt`: small compile tests (`-std=c++23 -fsyntax-only`): `::aligned_alloc`, `::quick_exit`,
  `::timespec_get` and `::uselocale` compile in the global namespace, so newlib declares them; the `std::` forms fail
  (run in the same session, listed in docs/scope/79-findings.md, F3); `uchar.h` doesn't exist; and newlib's `lstat`
  and `utimensat` declarations.
- `inventory.txt`: 71 library features of C++17, C++20 and C++23, each compiled alone (`-fsyntax-only`): 61 pass,
  10 fail (one failure is my test's: `spanstream`'s was a vexing parse, rerun right at the end of the file; the three
  `<stdfloat>` ones are the target's, shown by the `__STDCPP_*` macros listed there, and `<mdspan>` isn't in GCC
  15.3). Syntax level only.
- `link-inventory.txt`: the same features, each linked against the built libxsdk (`libstdc++`, `libxsdk.a`, `libc`,
  `libm`, `libgcc`, as the Makefile's `LIBS`): 59 link, the 10 that don't compile are skipped, and the two
  `<stacktrace>` programs fail with undefined references that `-lstdc++exp` resolves (findings F19). Linked only,
  nothing ran.
- `configure-probes.txt`: the lines of configure's log for `sys/statvfs.h`, `utime.h`, `lstat`, `utimensat` and
  `realpath`.

Read with docs/scope/79-findings.md and docs/scope/79-cpp-library.md.
