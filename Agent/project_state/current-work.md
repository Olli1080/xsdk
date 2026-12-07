# Current work: milestone 79 (the C++17 to C++23 library, whole)

Snapshot from **2026-12-07** (branch `xbstore`; what is uncommitted or unpushed: `git status`).
The full hand-off is [../../docs/HANDOFF.md](../../docs/HANDOFF.md); this page is the short form.

## What milestone 79 is

Every C++17, C++20 and C++23 library feature that libstdc++ (GCC 15.3) has, working on the console or failing as the
standard allows. **Agreed with the user on 2026-12-06 (decisions 1 to 9),** ABI break accepted. Documents (all in `docs/scope/`):

| Document | Holds |
|---|---|
| [79-cpp-library.md](../../docs/scope/79-cpp-library.md) | The plan: Why, What it takes (steps 1 to 7), Verification, Done when, Decisions |
| [79-findings.md](../../docs/scope/79-findings.md) | F1 to F27: problems found by reading libstdc++, newlib and xsdk and on the console, with their state |
| [79-todo-check.md](../../docs/scope/79-todo-check.md) | Each TODO.md claim set against the source (step 1) |

The decisions: 64-bit `off_t` everywhere in newlib; one toolchain rebuild carries every ABI change with an ABI version the
linker checks; execution policies serial; `TMPDIR` on `hdd:` per title ID; `current_zone()` from the console's rule;
`XSDK_STACKTRACE=off|elf`; links fail with `ENOTSUP`; `<cuchar>` filled in; `<mdspan>` and the 16/128-bit floats left out.

## Where it stands

| Step | State |
|---|---|
| 1. Inventory | Done on the PC (`73536b4`): 71 cases, 61 compile, 59 link |
| 2. The toolchain rebuild | **Done, and run on the console** (`d60cfa7`, `results/2026-12-06-milestone-79-step-2/`): 66 compile, 64 link, 59 titles build with `-Werror`, five break patches build; console 2026-12-06: `xsdk_test` 718 passed, 0 failed, `probe_large_file` 32 of 32 |
| 3. `remove_all` and sharing | **Done on `hdd:` and a console-formatted FAT32 stick**, with a file held open too (F27). A FATX stick and exFAT are deferred indefinitely (2026-12-07) |
| Library checks | Console 2026-12-07: `library_check` 92 of 92, `xsdk_test` 817 of 0, the five step 2 breaks and the three of `stdlib_breaks` each fail their checks; record forms fixed in the compiler (F26) |
| 6. `XSDK_STACKTRACE=off\|elf` | Built and run on the console (F19), through CMake too (`make cmake_stacktrace`) |
| 4. The rest of `std::filesystem` | Built and run on the console (links `ENOTSUP`, permissions, `TMPDIR`); past 4 GiB on exFAT deferred |
| 5. Time zones | Run on the console (`src/zone.c`), its checks and break too. 7 (serial policies) needs no code |

## What an agent should do about it

- Rebuild everything that links libxsdk (ABI break accepted): samples, `xsdk_test`, and the ports, which are in their
  own repositories.
- Do not edit `tools/toolchain/`, `src/pthread.c`, `src/time.c`, `src/uchar.c`, `src/file.c` or `src/path.c` without the
  user's go.
- `docs/PARITY.md`, `docs/GUIDE.md` and `TODO.md` follow 79's "Done when", after the console result.
