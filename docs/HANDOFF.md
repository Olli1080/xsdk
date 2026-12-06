# Handoff: xsdk and milestone 79 (state of 2026-12-06)

Written for the move to a new, much faster PC, and for whoever (a person or an agent) picks the work up there. Read
[CLAUDE.md](../CLAUDE.md) and [AGENTS.md](../AGENTS.md) first; this file adds what they don't say: where the work
stands, what exists only on the old machine, and how to get running again.

## 1. In one paragraph

xsdk is the user's Xbox 360 SDK (fork `Olli1080/xsdk`, branch `xbstore`, a submodule of `Olli1080/xbox360_games` at
`tools/xsdk`). The current work is **milestone 79: the whole C++17 to C++23 library on the console**
([docs/scope/79-cpp-library.md](scope/79-cpp-library.md)). Step 1 (inventory) and step 2 (one toolchain rebuild with the
second ABI: 64-bit `off_t`, a mutex that holds its critical section, a flushing `__clear_cache`, libstdc++ told what
newlib has, `<uchar.h>`) are **done and built on the PC, and nothing of step 2 has run on the console**. Steps 3 to 7
are not started. The next thing that moves the work is the user running two titles on the console (section 4).

## 2. What is where

### Git

| Repository | Branch | State |
|---|---|---|
| `Olli1080/xsdk` (`tools/xsdk`) | `xbstore` | Everything is committed. **Pushed by the user through `683053d`** (the pointer's commit); only this page's own last correction is local: `git log --oneline origin/xbstore..HEAD` |
| `Olli1080/xbox360_games` (parent) | `main` | **Not pushed**: `git log --oneline origin/main..HEAD` (`df8a565` wsl-provision, `c64e1d2` agent docs, `265a46d` hand-off note, `b4f648f` the submodule pointer, and the note's correction) |

The submodule pointer was moved in `b4f648f` (the user's decision) to the fork's `683053d`, one documentation commit behind
the fork's tip; the code is the same. Because the fork is on GitHub up to that commit, `git submodule update --init` works
once the parent is pushed too. **Push the parent after the fork**, never before.

**The new PC gets from git only what is pushed** (or what is moved another way, such as `git bundle`). Nobody pushes
without being asked. The xsdk commits of this work, oldest first: `28ef67f` propose 79; `a416214` findings;
`73536b4` step 1; `0acc062` scope agreed (decisions 1 to 9); `86c930c` step 2 spike; `170972a` build.sh split;
`e577c92` and `8910a77` agent documentation; `574ae61` SCOPE.md split; `b83e5e8` HARDWARE.md split; `d60cfa7` **step 2**;
`683053d` this hand-off; then the correction of the state above.

### Only on the old machine (not in git)

| What | Where | Matters? |
|---|---|---|
| The built toolchain | WSL `xbox360-dev`: `/root/xsdk-gcc` (work: `/root/xsdk-gcc-work`) | Rebuildable: about 29 min here with `JOBS=8` (section 3) |
| The M79 build copy | `/root/m79x` (a synced copy of the checkout), `/root/xsdk` (a clone, updated to `d60cfa7`, its `build/` holds 394 objects of the old toolchain: `make clean` before use) | No |
| The titles for the console | `tools/xsdk/build/m79/` (gitignored): `xsdk_test.xex`, `probe_large_file.xex`, `breaks/*.xex` | **Copy them to the console now, or rebuild on the new PC** |
| Scripts used | copied to [results/2026-12-06-milestone-79-step-2/scripts/](../results/2026-12-06-milestone-79-step-2/scripts/) | Read-only reference, paths of the old machine |
| The assistant's memory | `C:\Users\olive\.claude\projects\C--Code-xbox360-games\memory\` | Not in the repo. Its two rules are in AGENTS.md (commit and push only when asked; no silent scope cuts), so little is lost without it |
| The console, its FTP and Aurora | the user's RGH console | Unchanged by the move, except the PC's address (section 5) |
| Xenia Canary | not installed on the old machine either | CLAUDE.md's path `C:\Users\Mena\...` is the original author's |

## 3. Getting running on the new PC

1. **Get the code.** After the user pushes (the fork first): clone `Olli1080/xbox360_games` and
   `git submodule update --init tools/xsdk`. The submodule pointer names `683053d`, so this checks out the milestone 79
   state; `git -C tools/xsdk checkout xbstore && git -C tools/xsdk pull` moves to the branch's tip. **`tools/wsl-provision.sh`
   builds the commit the submodule has checked out**: an older commit gives the older toolchain.
2. **The WSL instance:** `powershell -ExecutionPolicy Bypass -File tools\wsl-setup.ps1` creates `xbox360-dev` (Debian 13)
   and provisions it: packages, xsdk, its toolchain, glslang-xenon, imgui-xenon, libxsdk, vcpkg. It resumes with
   `-Provision` and skips what is built. Builds go in the instance's own file system; under `/mnt/c` they are several
   times slower.
3. **The toolchain alone:** `JOBS=32 bash tools/xsdk/tools/toolchain/build.sh` (default `JOBS=$(nproc)`; it needs the
   Debian packages of docs/GETTING_STARTED.md section 1 and network for three archives, SHA-256 checked). Its stages
   are keyed (a changed patch or option rebuilds that stage and the ones after it), so a rerun after an interruption
   continues. On the old laptop: `gcc-stage1` about 10 min, `gcc-compiler` about 21, `gcc-libgcc` plus
   `gcc-libstdc++` plus the checks about 4. It ends with four checks and `done: .../powerpc-xsdk-elf-gcc`.
4. **Build and test titles:** in the instance, from a clone of the repo (`git fetch` from the Windows checkout works, as
   the old `/root/xsdk` does): `make -j32 all` (59 titles, `-Werror`), or one target such as `build/xsdk_test.xex`.
   CLAUDE.md's `wsl.exe -d Debian ... /mnt/z/Xbox-360-SDK` is the original author's layout; use
   `wsl.exe -d xbox360-dev` and your own path.
5. **Calling WSL from the tools here:** from PowerShell, run a **script file** (`wsl.exe -d xbox360-dev --exec bash
   script.sh`), not `bash -c '...'` with double quotes or `\|` in it (PowerShell strips the quotes). Git Bash rewrites
   absolute paths in `wsl.exe` arguments (`/mnt/c/...` becomes `C:/Program Files/Git/mnt/c/...`), so use PowerShell
   for that call. Windows Python wants `C:/...` paths, not Git Bash's `/c/...`.
6. **A laptop that sleeps stops WSL**, and a build in it stops with it; the keyed stamps make a restart cheap. A
   desktop does not have this problem.

## 4. What the user has to do on the console

Copy to the console (from `build/m79/`, or rebuilt: `make build/xsdk_test.xex build/probe_large_file.xex`):

- **`xsdk_test.xex`**, with `net_host.txt` beside it (the PC's address and the port, "192.168.0.125 7370", and
  `tools/net_echo.py` running on the PC, or the network checks fail as always). Its new checks, all in
  [tests/test_cpp_library.cpp](../tests/test_cpp_library.cpp), have the prefix `library:`: 10,000 `std::mutex` leave
  the heap whole; zeroed memory is a mutex; six threads racing first use; `aligned_alloc`, `timespec_get`,
  `quick_exit`; `__builtin___clear_cache` returns 42, 99 and across two cache lines; `<cuchar>`'s six functions;
  `last_write_time` set and read back; `fs::space` against `statvfs`. The log is `cache\xsdk_test.log` beside the
  title. **Send back the log**; any `library:` line that says FAIL is the finding.
- **`probe_large_file.xex`**: writes and reads 3 GiB on `hdd:` (FATX files top out near 4 GiB) and logs `file_size`,
  `lseek`, `stat`. This is F10's console run: it shows whether newlib's 64-bit path really works. A `.log` named after
  the `.xex` comes back.
- **Optionally the five `breaks/xsdk_test_library_*.xex`**: each should fail the check
  [tests/breaks/build.sh](../tests/breaks/build.sh) names for it and no other. `library_mutex_race` can pass once by
  chance; `library_noflush` is **no sure failure** on the console (milestone 55's probe saw rewritten code run
  without a flush), the deterministic check of `__clear_cache` is build.sh's compiled-sequence test.

Results go into `results/<date>-milestone-79-step-2-console/` with a README, and F3, F5, F10, F17, F20 in
[79-findings.md](scope/79-findings.md) get their console state. Only then are `TODO.md` ("Mutexes holding their critical
section", "`__builtin___clear_cache`...do nothing"), `docs/GUIDE.md` and `docs/PARITY.md` changed, as 79's "Done when"
says. **Everything that links libxsdk must be rebuilt** (ABI break accepted): samples, `xsdk_test`, and the ports
(curl-xenon, mbedtls-xenon, imgui-xenon, SDL3 and the rest, in their own repositories); the linker refuses an old object
(`EF_PPC_XSDK_ABI2`).

## 5. The new PC changes these

- **`net_host.txt`** holds the PC's address; the new PC has another.
- **FTP and the firewall:** the console's FTP and `net_echo.py`'s port need to be reachable from the new PC.
- **clang-format** is expected at `C:\Program Files\LLVM\bin\clang-format.exe` (CLAUDE.md); install LLVM or change the call.
- **WSL's disk image** lives in `.dev\wsl` under the repo (gitignored), made by `wsl-setup.ps1`; it is not copied by git.
- `wsl-provision.sh` fetches glslang-xenon, imgui-xenon (commit `66f7e03`) and vcpkg (at Velocity-Next's submodule
  commit) at fixed commits, so the new instance gets the same versions.


## 6. Milestone 79: state by step

| Step | State |
|---|---|
| 1. The inventory | **Done on the PC**: 71 cases, 61 compile, 59 link (`results/2026-12-06-milestone-79-step-1/`) |
| 2. The rebuild | **Done on the PC**: [results/2026-12-06-milestone-79-step-2/](../results/2026-12-06-milestone-79-step-2/); inventory now 66 compile, 64 link; 59 titles build; five break patches build. **Console run left** |
| 3. `remove_all` and `FILE_SHARE_DELETE` | Not started: a console probe first (FATX, FATX USB, exFAT; Xenia ignores share access) |
| 4. The rest of `std::filesystem` | Not started (`space`, `resize_file` past 4 GiB, permissions, links as `ENOTSUP`, `TMPDIR` on `hdd:` per title ID) |
| 5. Time zones | Not started (`current_zone()` through a synthetic `readlink("/etc/localtime")` and a rule table) |
| 6. `XSDK_STACKTRACE=off\|elf` | Not started; first `-lstdc++exp` and a console run of `current()` and `description()` (F19) |
| 7. Serial execution policies | Not started (oneTBB is a later milestone of its own) |

The nine decisions of 2026-12-06 are in [79-cpp-library.md](scope/79-cpp-library.md), "Decisions". Left out on purpose:
`<mdspan>` (until the toolchain moves to a GCC that has it), `float16_t`, `bfloat16_t`, `float128_t`, named locales
beyond "C" and "C.UTF-8", parallel execution policies, `uselocale` and `strerror_l`.

### Things learned that are not obvious from the code

- **Generated files:** libstdc++'s `configure` is *generated* and shipped in the tarball. A change to `configure.ac`
  alone does nothing: `patchgen.py` has to edit both (the first step 2 rebuild missed this; `xsdk_test` caught it).
- **The `--with-newlib` branch** of libstdc++'s configure is a hard-coded list; xsdk's arm (`*-xsdk*`) defines
  `HAVE_ALIGNED_ALLOC`, `HAVE_AT_QUICK_EXIT`, `HAVE_QUICK_EXIT`, `HAVE_TIMESPEC_GET` and `_GLIBCXX_USE_UTIME`.
  `timespec_get` is in `src/time.c` because newlib's library lacks it; `<utime.h>`, `<sys/statvfs.h>` and `<uchar.h>`
  are copied from `include/` into the sysroot by build.sh.
- **ABI marks:** `EF_PPC_XSDK` 0x100 is the calling convention, `EF_PPC_XSDK_ABI2` 0x200 this milestone's. A big-endian
  object that reads `st_size` at offset 16 reads the *high* word under a 64-bit `off_t`, hence the linker's refusal.
- **`stat` past 2 GiB (F17):** the SDK's `stat` wrapped `st_size` silently under a 32-bit `off_t`, and an interim
  fix was found unsafe (it breaks `exists`, `access` and `remove_all` on big files). The 64-bit `off_t` is expected to
  remove the wrap; **`probe_large_file.xex` is what shows it**, nothing on the console has yet.
- **Clock:** the old laptop's WSL showed 43 minutes while the wall clock showed several hours after sleep: log times in
  `build-abi3.log`-style output are wall time, `ps` ages are not.
- **`std::mutex`** has no destructor with a static initializer; before this milestone each locked mutex leaked 28
  bytes. After it, a zeroed 32-byte `pthread_mutex_t` is an unlocked mutex and the critical section is set up on first
  use, race-free through a three-state word (`src/pthread.c`).
- **Xenia** cannot judge most of this: it ignores share access, its `icbi` is a no-op, it has no real
  `statvfs`. Console results beat Xenia results (CLAUDE.md lists the known differences).

## 7. Documents that changed shape today

`SCOPE.md` is now an index; the text moved to `docs/scope/sdk-layer.md`, `gpu-layer.md` and
`milestones-01-10.md`, `-11-21.md`, `-22-35.md`, with the same section and milestone numbers. `docs/HARDWARE.md` is an
index; its 218 sections are in 19 topic files under `docs/hardware/`. Both are cited by title and number as before.
`Agent/` is the agent documentation tree (start at `Agent/summary.md`); `Agent/project_state/current-work.md` follows this
file. CLAUDE.md no longer reserves GCC's patch and rebuild for the user: milestone 79 lifts it, nothing else does.

## 8. If the user says "go on" before the console result

The work that does not need it: step 3's probe (`tests/probe_*.c` as the pattern; build it, hand it over), step 6's
Makefile and `cmake/xsdk.cmake` change (`-lstdc++exp`), the `readlink` rule table of step 5, and reading F-numbers
that are still open. Each of them needs the user's go first: AGENTS.md says to agree scope before building. Do not touch
`tools/xsdk` in the parent as a submodule pointer, and do not run `build.sh` while another toolchain rebuild is running.
