# AGENTS.md

**xsdk**: a from-scratch homebrew SDK for the Xbox 360 (RGH/JTAG consoles). It builds `.xex` titles for the retail kernel and
dashboard with its own cross toolchain (`powerpc-xsdk-elf`: GCC 15.3, binutils, newlib; `tools/toolchain/build.sh`), a C runtime and
POSIX layer on the kernel's imports (`src/`), a GPU layer that drives Xenos directly, a shader compiler (`src/xsc_*.c`, xost), a test
title and probes (`tests/`), samples, plugins and Python host tools. C17 (GNU) and C++23 for console code, PowerPC assembly, Python
3.11+ (standard library only). This is the user's fork (branch `xbstore`), the `tools/xsdk` submodule of the XbStore project.

**Start here:** [Agent/summary.md](Agent/summary.md) (policies, knowledge base, project state, plans), and [docs/HANDOFF.md](docs/HANDOFF.md) for the state of 2026-12-06 and getting running on a new machine. **[CLAUDE.md](CLAUDE.md) holds
the working rules and is authoritative**; [CODE_GUIDELINES.md](CODE_GUIDELINES.md) the code rules; [SCOPE.md](SCOPE.md) the agreed scope.

The rules that matter most (details in [Agent/agent_policies/summary.md](Agent/agent_policies/summary.md)):

1. **Agree the scope first and build only what was agreed** (SCOPE.md, `docs/scope/NN-*.md`). Don't silently drop a scope item.
2. **Claims about the kernel, the XEX format or Xenos need evidence** (Xenia, libxenon, xost, other public reverse engineering, or a
   console result) and the code or commit says which. No Microsoft tooling, leaked SDK material or OpenXeChain. Hardware runs are
   on the user's RGH console; Xenia is for crash and smoke checks only.
3. **C builds with `-Wall -Wextra -Werror`; run `clang-format` on every changed file** (tabs, 120 columns). Never commit build output,
   Microsoft binaries, keys, or the reference clones in `xenos-toolchain/reference/`.
4. **Commit and push only when the user asks; no `git add -A` / `commit -a`.** Another session may be editing this tree (milestone 79
   is in progress): check `git status` and [Agent/project_state/current-work.md](Agent/project_state/current-work.md) before building
   or touching `src/`, `tests/`, `tools/toolchain/` or `docs/scope/79-*`.

Builds run in WSL, called from PowerShell (`wsl.exe -d xbox360-dev --exec bash -c '...'`):
[Agent/project_state/commands.md](Agent/project_state/commands.md). The user writes German; the repository's documents, code comments and
commit messages are English.
