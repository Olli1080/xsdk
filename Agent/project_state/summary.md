# Project state

What xsdk is, how to build it, what each area does, how far the milestones got, and what is being worked on. Facts are as of
**2026-12-06** (HEAD `170972a`, branch `xbstore`); re-check `git status` and `git log` before relying on them.

xsdk is a from-scratch homebrew SDK for the Xbox 360: a cross toolchain (`powerpc-xsdk-elf`: GCC 15.3, binutils 2.47, newlib 4.6, built by
`tools/toolchain/build.sh`), a C runtime and POSIX layer on the retail kernel's imports, a GPU layer that drives Xenos directly, a shader
compiler in C (xost's `src/xsc_*.c`), a test title and probes, samples, plugins, host tools in Python and the XEX packer `tools/elf2xex.py`.
Languages: C17 with GNU extensions (console code), C++23 (runtime tests, samples), PowerPC assembly (`.S`), Python 3.11+ (standard library
only). Licence MIT. It is the user's fork (`Olli1080/xsdk`, branch `xbstore`) of `xenosworks/xsdk`, used as the `tools/xsdk` submodule of
the XbStore project.

| File | What it covers |
|---|---|
| [commands.md](commands.md) | Building the toolchain, the SDK, the test title, samples and probes (PowerShell calling WSL), formatting, console and PC-side tools |
| [environment.md](environment.md) | This machine: WSL instances, what is and is not installed, what the console side needs |
| [source-areas.md](source-areas.md) | One line per source area: `src/`, `include/`, `imports/`, `tests/`, `tools/`, plugins, samples, cmake, assets |
| [milestones.md](milestones.md) | The milestone list 1 to 79, with documents, status as recorded and evidence |
| [current-work.md](current-work.md) | **Milestone 79** (C++17 to C++23 library): where steps 1 to 7 stand, the console runs owed; the full hand-off is [../../docs/HANDOFF.md](../../docs/HANDOFF.md) |

Related: [../knowledge_base/docs-map.md](../knowledge_base/docs-map.md) (the repository's own documents),
[../plans_wip/summary.md](../plans_wip/summary.md), [../plans_done/summary.md](../plans_done/summary.md).
