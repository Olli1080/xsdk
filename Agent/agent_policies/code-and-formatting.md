# Code and formatting rules an agent can miss

[CODE_GUIDELINES.md](../../CODE_GUIDELINES.md) is the authority and is 188 lines: read all of it before writing
code. This file lists only what is easy to miss, each with its source. Ports (Dusklight, Aurora and other forks) follow
their own language and layout rules (CODE_GUIDELINES §14).

## Build and warnings

- Console code is **C17 with GNU extensions** (`-std=gnu17`); **C++23** only in the C++ runtime tests and samples. The
  Makefile builds with `-mcpu=cell -fno-pic -O2 -g -Wall -Wextra -Werror`. Zero warnings. (CODE_GUIDELINES §2; Makefile
  lines 15-20)
- Assembly only where C cannot do it (entry point, import stubs, callback trampolines), in `.S` files through the
  preprocessor. **Assembly never writes `r2` or `r13`** (`r13` holds the processor control region).
  (CODE_GUIDELINES §2)
- Host tools: Python 3.11+, **standard library only**, working on Windows and in WSL. Exceptions: xost's compiler is the
  SDK's own C (`src/xsc_*.c`) built as `build/host/libxsc.so` in WSL and called through `ctypes`; M55 (agreed
  2026-10-20) lets C host tests use SDK C with kernel mocks; M71 (agreed 2026-11-02) lets the GameCube recompiler's host
  tools be C++ built in WSL. (CODE_GUIDELINES §2)
- Dependencies are the xenon toolchain only (GCC, binutils, newlib). No libxenon in titles. Adding a library needs a
  reason in the commit message. (CODE_GUIDELINES §2)

## Formatting

- Run `clang-format -i <files>` on **every changed C/C++ file** before committing. On this machine it is
  `C:\Program Files\LLVM\bin\clang-format.exe` (the path CLAUDE.md gives; it exists here, checked 2026-12-06).
  `.clang-format`: tabs, 4-wide, 120 columns, function braces on their own line, wrapped lines indented one tab, never
  aligned.
- Never write `// clang-format off`. If the formatter wraps awkwardly, restructure the code.
- Python: PEP 8, 4 spaces, 120 columns. Assembly: one instruction per line, tab-indented, `//` comments.
- `.gitattributes` is `* text=auto eol=lf` (`*.bin`, `*.xex` binary): keep **LF** line endings when editing on
  Windows. (`XSC_VERSION` in the Makefile hashes the compiler sources "line endings aside".)
- Formatting-only changes get their own commit (CODE_GUIDELINES §13).

## Naming and structure

- Every non-`static` symbol starts with `xsdk_` then the module (`xsdk_log_write` in `log.c`). Kernel and XAM exports use
  their exact export names; GPU registers and PM4 opcodes use Xenia's names. (CODE_GUIDELINES §4)
- One concern per `.c` file; its `.h` declares only what other files use. Include guards `XSDK_LOG_H`; include order:
  own header, `<system>`, `"project"`, each group sorted. No mutable state shared between files. (§5)
- Units in names (`size_bytes`, `timeout_ms`); no abbreviations beyond `gpu cp pcr tls xex pe fb idx`. (§4)
- Macros only for constants, include guards and trivial expressions; no control flow in macros. (§7)

## Comments, errors, memory

- **Comments are rare, one line, simple.** No paragraphs, no blocks, no commented-out code; comment *why*. A TODO is one
  line. Longer reasoning goes in the commit message. (§11)
- Check every call that can fail; log the call and the status as `0x%08X`. SDK wrappers return the kernel's `NTSTATUS`;
  the newlib and POSIX layers set the closest `errno` and return what POSIX says. One `goto fail` label per function is
  the only allowed `goto`. Cast ignored results to `(void)`. (§8)
- **Hot path** (PM4 building, submission, present): no locks, no logging except on error, no heap allocation. (§9)
- Every allocation has a matching free; objects with memory have a destroy function in reverse order. Documented
  exceptions: the ring and write-back page while the GPU is wedged, and audio's frames (§9).

## Hardware-driven rules (from CLAUDE.md; they are not in CODE_GUIDELINES)

- **GPU-visible memory** (write-combined or uncached) is written through `volatile` 32-bit stores. GCC merges plain stores
  into 64-bit `std`, and one that is not 8-byte aligned raises an alignment exception on the console. The exception is
  VMX `vec_st` to an address checked 16-byte aligned (`src/gpu_constants.c`). Sources: docs/HARDWARE.md, "A ring
  without VdInitializeEngines" and "Copies into write-combined and cached memory".
- **Don't hold data in LR**, in assembly or C: the console keeps only LR's low word across an interrupt, so the
  toolchain's GCC keeps LR to 32-bit values (`gcc-xsdk.patch`). Source: docs/HARDWARE.md, "The console keeps only LR's low
  word across an interrupt".
- **No tail calls, no hot/cold splitting, import stubs first in `src/xsdk.ld`:** Xenia finds a function's end by scanning
  and a forward `b` makes it take everything up to the target as one function. The toolchain turns these off; keep it that
  way. Also `-ffixed-cr2..cr7`, `-fno-gcse` (GCC 15.3's RTL PRE miscompiles 32-bit code with `-mpowerpc64`); all in
  `tools/toolchain/build.sh`, SPECS. The calling convention is `-mcall-xsdk`, the target's default (SCOPE.md, "The
  console's calling convention"; docs/HARDWARE.md, "The switch to the console's calling convention").
- `xsc` sources build with `-ffp-contract=off`; `src/copy.c` with `-fno-builtin -fno-tree-loop-distribute-patterns`
  (Makefile lines 296-299). Don't change those flags without reading the comments there.
- Every `.xex` link runs `tools/xenia_scan.py`, which lists instructions Xenia skips (`mcrf`, `rldic`); treat any Xenia
  result through those functions as unreliable (CLAUDE.md).
