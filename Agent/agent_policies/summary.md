# Agent policies

What an agent has to respect in this repository. **[CLAUDE.md](../../CLAUDE.md) is authoritative** (working rules and
Xenia's known blind spots), then [CODE_GUIDELINES.md](../../CODE_GUIDELINES.md) (code) and [SCOPE.md](../../SCOPE.md)
(agreed scope). These files collect the rules an agent could otherwise miss, each with its source. Where a file here and
`CLAUDE.md` differ, follow `CLAUDE.md` and tell the user. No difference is known at the time of writing. The GCC cache-flush
rule and milestone 79 are reconciled in `CLAUDE.md` itself ([toolchain-and-environment.md](toolchain-and-environment.md), item 7).

| File | What it covers |
|---|---|
| [scope-and-milestones.md](scope-and-milestones.md) | Agree scope first, build only that, the milestone workflow (scope doc, results, HARDWARE.md), no silent scope cuts |
| [evidence-and-sources.md](evidence-and-sources.md) | Evidence for kernel/XEX/Xenos claims, citation prefixes, forbidden sources, what is not on disk here |
| [code-and-formatting.md](code-and-formatting.md) | `-Wall -Wextra -Werror`, clang-format, naming, comments, GPU-memory stores, LR, tail calls |
| [git-and-artifacts.md](git-and-artifacts.md) | Commit/push only on request, no `git add -A`, commit style, what is never committed, the fork's branches |
| [testing-and-hardware.md](testing-and-hardware.md) | Console is the truth, Xenia for smoke only, hardware runs on the user's RGH console, breaks, logs |
| [toolchain-and-environment.md](toolchain-and-environment.md) | WSL from PowerShell, instance `xbox360-dev`, keyed build stamps, do not build under another session |

## The rules in one list

1. Follow `CODE_GUIDELINES.md`; if a request conflicts with it, say so **before** writing code.
2. Agree scope first; build only what was agreed; don't build ahead; don't silently drop an item.
3. Claims about the kernel, the XEX format or Xenos need evidence (Xenia, libxenon, xost, other public reverse
   engineering, or a hardware result) and the code or commit says which. No Microsoft tooling, leaked SDK material or
   OpenXeChain.
4. Hardware runs are the user's, on the RGH console; ask only when needed. Xenia is for crash and smoke checks only.
5. C builds with `-Wall -Wextra -Werror`; run `clang-format` on every changed file; tabs, 120 columns.
6. Never commit build output, Microsoft binaries, retail executables, firmware, keys, microcode, or
   `xenos-toolchain/reference/`.
7. Commit and push only when the user asks; no `git add -A` or `commit -a` over work in progress.
8. The toolchain builds in WSL; keyed stamps rebuild only what a changed patch affects; don't build while another
   session does.
9. Write documents, comments and commit messages in English. (The user writes German; the repository is English.)

## Before you start / before you finish

- **Start:** read `CLAUDE.md`; read [../project_state/current-work.md](../project_state/current-work.md) (is a session
  editing the tree?); `git status`; find the milestone and scope document for the area
  ([../project_state/milestones.md](../project_state/milestones.md)).
- **Finish:** formatted, warning-free, a test and a break for the feature, `docs/HARDWARE.md`/`GUIDE.md`/`PARITY.md`/`TODO.md`
  updated where the change makes them stale, results recorded; nothing committed unless asked; say what you could not
  verify (console runs, Xenia limits).
