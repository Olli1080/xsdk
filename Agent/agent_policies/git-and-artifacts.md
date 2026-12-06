# Git, commits and what never goes in git

## Rules for the agent

- **Commit and push only when the user asks.** (User rule; CLAUDE.md's general working rules and the parent project's
  [AGENTS.md](../../../../AGENTS.md).) Creating a branch, pushing and opening a pull request are the same: ask first.
- **Never `git add -A`, `git add .` or `git commit -a` while the working tree holds work in progress.** Another session
  may be editing the same checkout (on 2026-12-06 it was: milestone 79 step 2). Stage exact paths, and check
  `git status` and `git diff --cached` first. Do not stash, reset, checkout or revert files you did not change.
- **Don't update the submodule pointer** in the parent repository (`tools/xsdk`) unless asked; it often shows as
  modified there.
- One logical change per commit; formatting-only changes get their own commit; **every commit builds**.
  (CODE_GUIDELINES §13)
- Message: an imperative summary under 72 characters, then a body that explains *why*; include console numbers for
  performance changes. Recent commits show the style: "Milestone 79 step 2 spike: a 64-bit off_t builds and links",
  "Split build.sh's last GCC stage and key every stage's stamp". Commits made by Claude in this fork end with a
  `Co-Authored-By:` trailer (see `git log -3`).
- A rule change goes in `CODE_GUIDELINES.md` in **its own commit**, before the code that breaks it.
- Update `docs/HARDWARE.md` in the same commit as code that depends on a console result (CODE_GUIDELINES §10).

## What lives where

| Item | Value |
|---|---|
| Branch | `xbstore` (the user's fork); `main` is the other long-lived branch (`origin/HEAD` points at `origin/main`) |
| Remotes | `origin` = `https://github.com/Olli1080/xsdk` (the fork); `upstream` = `https://github.com/xenosworks/xsdk.git`; also `hv-msr-le-probe` branches on both |
| Fork-only commits | the nine commits `main..xbstore` (2026-12-04 and 2026-12-06): three small SDK changes (`XamResetInactivity`, `xsdk.cmake` find root path, black screen until first surface) and milestone 79's six |
| History | 868 commits at the time of writing; 859 by the upstream author, 9 by the fork's owner |
| Parent | submodule `tools/xsdk` of `C:\Code\xbox360_games` (`.gitmodules` says URL `Olli1080/xsdk`, branch `xbstore`) |

(All checked with `git log`/`git remote -v` on 2026-12-06; commit counts will move on.)

## Never commit

From CODE_GUIDELINES §2 and the ignore files:

- build output (`build/` is ignored), `__pycache__/`, `local/` (files that must stay out of git), `.claude/worktrees/`,
  `/xenos-toolchain.zip` (root `.gitignore`);
- **the reference clones in `xenos-toolchain/reference/`** (Xenia, libxenon, XenosRecomp, mupen64-360), plus
  `xenos-toolchain/tools/glslang/`, `xsc/testdata/*.bin|*.hlsl|_*`, `xsc/samples/*.spv` and
  `tests/xcomb_parity/build/`: ignored by **`xenos-toolchain/.gitignore`**, not by the root one. Don't remove that file
  and don't `git add -f` anything it hides;
- Microsoft binaries, retail executables, firmware or kernel dumps, keys, the command processor microcode, XDK compiler
  output.

`results/` **is** committed (logs, captures, patches, READMEs); it is the evidence record. A new result folder is
added with the commit that records its run.

## Line endings and binaries

`.gitattributes`: `* text=auto eol=lf`; `*.bin` and `*.xex` binary. Don't convert files to CRLF.
