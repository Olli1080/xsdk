# Current work: milestone 79 (the C++17 to C++23 library, whole)

Snapshot from **2026-12-06, evening** (branch `xbstore`, step 2 at `d60cfa7`, working tree clean, the fork pushed through `683053d`, the parent not: see [../../docs/HANDOFF.md](../../docs/HANDOFF.md), section 2). The
full hand-off, including how to get running on a new PC, is [../../docs/HANDOFF.md](../../docs/HANDOFF.md); this page is
the short form.

## What milestone 79 is

Every C++17, C++20 and C++23 library feature that libstdc++ (GCC 15.3) has, working on the console or failing as the
standard allows. **Agreed with the user on 2026-12-06 (decisions 1 to 9),** ABI break accepted. Documents (all in `docs/scope/`):

| Document | Holds |
|---|---|
| [79-cpp-library.md](../../docs/scope/79-cpp-library.md) | The plan: Why, What it takes (steps 1 to 7), Verification, Done when, Decisions |
| [79-findings.md](../../docs/scope/79-findings.md) | F1 to F20: problems found by reading libstdc++, newlib and xsdk, with their state |
| [79-todo-check.md](../../docs/scope/79-todo-check.md) | Each TODO.md claim set against the source (step 1) |

The decisions: 64-bit `off_t` everywhere in newlib; one toolchain rebuild carries every ABI change with an ABI version the
linker checks; execution policies serial; `TMPDIR` on `hdd:` per title ID; `current_zone()` from the console's rule;
`XSDK_STACKTRACE=off|elf`; links fail with `ENOTSUP`; `<cuchar>` filled in; `<mdspan>` and the 16/128-bit floats left out.

## Where it stands

| Step | State |
|---|---|
| 1. Inventory | Done on the PC (`73536b4`): 71 cases, 61 compile, 59 link |
| 2. The toolchain rebuild | **Built on the PC, not run on the console** (`d60cfa7`, `results/2026-12-06-milestone-79-step-2/`): 66 compile, 64 link, 59 titles build with `-Werror`, five break patches build |
| 3 to 7 | Not started: `remove_all` probe, rest of `std::filesystem`, time zones, `XSDK_STACKTRACE`, serial policies |

Console runs the user owes: `build/m79/xsdk_test.xex` (its `library:` checks), `build/m79/probe_large_file.xex` (3 GiB on
`hdd:`), optionally the five breaks in `build/m79/breaks/`. Until their logs are in, F3, F5, F10, F17 and F20 stay "done
on the PC, console check left", and `TODO.md`, `docs/GUIDE.md` and `docs/PARITY.md` are not changed.

## What an agent should do about it

- The git state is not pushed: do not assume the new PC has these commits. The user pushes.
- Rebuild everything that links libxsdk (ABI break accepted): samples, `xsdk_test`, and the ports, which are in their own
  repositories.
- Do not edit `tools/toolchain/`, `src/pthread.c`, `src/time.c`, `src/uchar.c`, `src/file.c` or `src/path.c` without the
  user's go; steps 3 and 4 will touch the last two.
- `docs/PARITY.md`, `docs/GUIDE.md` and `TODO.md` follow 79's "Done when", after the console result.
