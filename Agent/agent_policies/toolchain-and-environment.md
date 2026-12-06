# Toolchain, WSL and the shared checkout

## Rules

1. **Build in WSL, call it from PowerShell.** The toolchain runs in Linux (Debian: GCC 15.3, binutils 2.47, newlib
   4.6.0.20260123 for `powerpc-xsdk-elf`). From Windows call it as `wsl.exe -d <instance> --exec bash -c '...'` **from
   PowerShell**; Git Bash rewrites absolute paths. (CLAUDE.md "Build"; docs/GETTING_STARTED.md §1)
2. **Which instance:** CLAUDE.md says `-d Debian` and `/mnt/z/Xbox-360-SDK` (the author's machine). **Here the instance is
   `xbox360-dev`** (listed by `wsl -l -v` on 2026-12-06, stopped) and the checkout is
   `C:\Code\xbox360_games\tools\xsdk` = `/mnt/c/Code/xbox360_games/tools/xsdk`. The parent project's notes say the instance
   keeps a clone at `/root/xsdk`, the toolchain at `/root/xsdk-gcc` and the work folder at `/root/xsdk-gcc-work`; A read-only look
   on 2026-12-06 confirmed it, and found `/root/xsdk` at an older commit than this checkout
   ([../project_state/environment.md](../project_state/environment.md)); that clone stays at `28ef67f`, and does not build this tree, until it is updated after the milestone 79 rebuild. Read-only means `ls`, `--version`, `grep`; the toolchain
   rebuild running there must not be disturbed. Where CLAUDE.md
   and this differ, CLAUDE.md is the rule, and this is the translation for this machine.
3. **Don't build while another session builds.** Two builds in one tree, or a toolchain rebuild under a running `make`,
   corrupt each other. Milestone 79 step 2 changes `tools/toolchain/*.patch` and `build.sh` and rebuilds the toolchain in
   the instance; check with the user (or `list_sessions`) before running `make`, `build.sh` or anything that writes to
   `build/`, `~/xsdk-gcc` or the work folder.
4. **Don't change the toolchain casually.** Its specs and patches (`tools/toolchain/*.patch`, `build.sh`) say what differs
   from a stock build. Never edit the unpacked sources in the work folder; change the patch. Never delete the work
   folder or install folder to "start clean" without asking: the GCC compiler stage takes about 28 minutes.
5. **Stamps are keyed.** `build.sh` keeps a stamp per stage (`binutils`, `gcc-stage1`, `newlib`, `xsdk-headers`,
   `gcc-compiler`, `gcc-libgcc`, `gcc-libstdc++`, `gcc`) holding a hash of the stage's patch, configure options and the keys of
   the stages it builds on. **A changed patch rebuilds only what depends on it** (a `newlib-xsdk.patch` change rebuilds
   newlib, libgcc and libstdc++ in about 5 minutes and skips the compiler; commit `170972a`, `docs/scope/79-findings.md`
   F11). Stamps an older script left, empty, count as built once and get a key. `JOBS=32 tools/toolchain/build.sh` uses all
   cores; `PREFIX` and `WORK` default to `~/xsdk-gcc` and `~/xsdk-gcc-work`.
6. **ABI changes need everything rebuilt.** The linker refuses objects of another calling convention (`EF_PPC_XSDK`) and,
   in the working tree of milestone 79, of another SDK ABI version. After a toolchain change rebuild `libxsdk.a`, the tests,
   the samples and every port that links against it (curl-xenon, mbedtls-xenon, imgui-xenon, SDL3, ...).
7. **Patch or rebuild the toolchain only when asked, except for milestone 79.** CLAUDE.md: GCC's builtin/libgcc cache-flush work was
   reserved for the user in milestone 55 (2026-10-20); milestone 79 (agreed 2026-12-06, `docs/scope/79-cpp-library.md`) lifts that:
   `__clear_cache` flushes through `CLEAR_INSN_CACHE` in `gcc-xsdk.patch`, and one toolchain rebuild (`tools/toolchain/build.sh`)
   carries it with the other ABI changes. Outside milestone 79, patch or rebuild the toolchain only when the user asks. (CLAUDE.md
   was reworded on 2026-12-06 to say this; an earlier version said "do not patch or rebuild GCC here".)
8. **Host tools are standard-library Python 3.11+** and run on Windows and in WSL. xost's compiler tools run in WSL
   (`build/host/libxsc.so`; xost's Windows glslang runs from WSL; `tools/glslang` and the reference clones are not tracked).
9. **Windows-only paths in docs are the author's** (`C:\Users\Mena\...`, `Z:\vulkan4xenon`, `/mnt/z/...`). Do not "fix" them
   in committed docs and do not create those folders.

## Facts about this machine (checked 2026-12-06)

| Thing | State |
|---|---|
| `C:\Program Files\LLVM\bin\clang-format.exe` | exists |
| `C:\Users\Mena\Downloads\xenia_canary\xenia_canary.exe` | does not exist |
| `xenos-toolchain/reference/`, `xenos-toolchain.zip` | do not exist |
| WSL instances | `xbox360-dev` (Debian-based, per the parent notes) among others; default is `Ubuntu`, so always pass `-d` |
| `.claude/` in the checkout | none |
