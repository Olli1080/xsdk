# Current work: milestone 79 (the C++17 to C++23 library, whole)

Snapshot from **2026-12-06** (HEAD `170972a`, branch `xbstore`). Written from the committed documents and `git log`; the
working-tree changes were only looked at through `git status` and `git diff --stat`, not described as final.
**Re-run `git status` and read the 79 documents before relying on this**: another session is editing right now.

## What milestone 79 is

Every C++17, C++20 and C++23 library feature that libstdc++ (GCC 15.3) has, working on the console or failing as the
standard allows. **Agreed with the user on 2026-12-06 (decisions 1 to 9),** ABI break accepted. Documents (all in `docs/scope/`):

| Document | Lines | Holds |
|---|---|---|
| [79-cpp-library.md](../../docs/scope/79-cpp-library.md) | 194 | The plan: Why, What it takes (steps 1 to 7), Verification, Done when, Decisions |
| [79-findings.md](../../docs/scope/79-findings.md) | 298 | F1 to F20: problems found by reading libstdc++, newlib and xsdk (time zone, configure macros, `<uchar.h>`, `off_t` spike, rebuild cost, ABI marker, `std::stacktrace` link...) |
| [79-todo-check.md](../../docs/scope/79-todo-check.md) | 116 | Each TODO.md claim set against the source (step 1) |

The decisions (79-cpp-library.md): 64-bit `off_t` everywhere in newlib; one toolchain rebuild carries every ABI change with an
ABI version the linker checks; execution policies serial; `TMPDIR` on `hdd:` per title ID; `current_zone()` from the console's rule;
`XSDK_STACKTRACE=off|elf`; links fail with `ENOTSUP`; `<cuchar>` filled in; `<mdspan>` and the 16/128-bit floats left out.

## Where it stands in git (committed)

| Commit | What |
|---|---|
| `28ef67f` | Propose milestone 79 |
| `a416214` | Findings; time zone and timing decisions fixed |
| `73536b4` | **Step 1 done at the syntax and link level:** inventory of 71 features (61 compile, 59 link; the `<stacktrace>` pair needs `-lstdc++exp`), TODO check; `results/2026-12-06-milestone-79-step-1/`. Nothing ran on the console |
| `0acc062` | Scope agreed: decisions 1 to 9 |
| `86c930c` | **Step 2 spike:** a 64-bit `off_t` builds and links (`results/2026-12-06-milestone-79-step-2-spike/`, `tests/probe_large_file.c`); its console run is left |
| `170972a` | `build.sh`'s last GCC stage split into `gcc-compiler`, `gcc-libgcc`, `gcc-libstdc++`, every stage's stamp keyed; a newlib patch change rebuilds in about 5 minutes |

Steps 3 to 7 (the `remove_all` probe, the rest of `std::filesystem`, time zones, `std::stacktrace` option, serial policies) are
not started in the committed state, as far as the documents say.

## Uncommitted work in progress (another session's)

`git status` showed (2026-12-06, and growing while I wrote): modified `Makefile`, `docs/scope/79-cpp-library.md`,
`docs/scope/79-findings.md`, `src/pthread.c`, `src/time.c`, `tests/main.c`, `tests/tests.h`, `tools/toolchain/{binutils,gcc,newlib}-xsdk.patch`
and `build.sh`; untracked `include/uchar.h`, `src/uchar.c`, `tests/test_cpp_library.cpp`. That is step 2's toolchain and libxsdk
changes and the first tests for it. **Treat them as that session's, unfinished.** Do not stage, revert, reformat or
"fix" them. A rebuild of the toolchain in the WSL instance may be running.

## What an agent should do about it

- Touching `src/pthread.c`, `src/time.c`, `src/file.c`, `src/path.c`, `tools/toolchain/`, `tests/main.c`, the Makefile's source lists, or the 79
  documents: ask the user or the owning session first.
- Work that depends on milestone 79's result (the XbStore client's `statvfs` workaround, files over 2 GiB, `remove_all`,
  `std::filesystem::space`) must wait for step 2 to land and be rebuilt everywhere.
- After step 2 lands, **everything that links libxsdk must be rebuilt** (ABI break accepted): samples, `xsdk_test`, and the ports.
- `docs/PARITY.md`, `docs/GUIDE.md` and `TODO.md` are to be updated by 79's "Done when"; don't pre-empt it.
