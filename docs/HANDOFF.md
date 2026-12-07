# Handoff: xsdk and milestone 79 (state of 2026-12-07)

Written for the move to a new, much faster PC, and for whoever (a person or an agent) picks the work up there. Read
[CLAUDE.md](../CLAUDE.md) and [AGENTS.md](../AGENTS.md) first; this file adds what they don't say: where the work
stands, what exists only on the old machine, and how to get running again.

## 1. In one paragraph

xsdk is the user's Xbox 360 SDK (fork `Olli1080/xsdk`, branch `xbstore`, a submodule of `Olli1080/xbox360_games` at
`tools/xsdk`). The current work is **milestone 79: the whole C++17 to C++23 library on the console**
([docs/scope/79-cpp-library.md](scope/79-cpp-library.md)). Step 1 (inventory) and step 2 (one toolchain rebuild with the
second ABI: 64-bit `off_t`, a mutex that holds its critical section, a flushing `__clear_cache`, libstdc++ told what
newlib has, `<uchar.h>`) are done, **and step 2 has run on the console** (2026-12-06: `xsdk_test` 718 passed, 0 failed;
`probe_large_file` 32 of 32). Step 3 (`remove_all` and sharing) is done on `hdd:` and on a console-formatted FAT32 stick;
a FATX stick and exFAT are deferred indefinitely (the owner, 2026-12-07: exFAT does not work on the console, and there
is no FATX stick). Steps 4 (the rest of `std::filesystem`), 5 (time zones) and 6 (`std::stacktrace` names) are built and
have run; step 7 needs no code. Section 4 says what has run.

## 2. What is where

### Git

| Repository | Branch | State |
|---|---|---|
| `Olli1080/xsdk` (`tools/xsdk`) | `xbstore` | What is only local: `git status` and `git log --oneline origin/xbstore..HEAD` |
| `Olli1080/xbox360_games` (parent) | `main` | What is only local: `git log --oneline origin/main..HEAD`; the submodule pointer: `git ls-tree HEAD tools/xsdk` |

**Push the parent after the fork**, never before, or the pointer names a commit GitHub does not have. Nobody pushes
or moves the pointer without being asked.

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

## 4. What has run on the console, and what is left

**Run on the owner's RGH console (2026-12-06), results in
[results/2026-12-06-milestone-79-step-3-probe/](../results/2026-12-06-milestone-79-step-3-probe/):**

- **`xsdk_test`:** 714 passed on `hdd:`, then 718 passed, 0 failed with a FAT32 stick in `usb0:` (`xsdk_test-usb0-fat32.log`).
  Its `library:` checks: 10,000 `std::mutex` leave the heap whole, zeroed memory is a mutex, `aligned_alloc`,
  `timespec_get`, `quick_exit`, `__builtin___clear_cache`, `<cuchar>`'s six functions under `C.UTF-8`, `last_write_time`
  set and read back, `fs::space` against `statvfs`, and a real `fs::remove_all` on a tree three folders deep.
- **`probe_large_file`:** 32 of 32 with the `fgetpos` and `fsetpos` patch (F22); 3 of 32 failed without it.
- **`remove_open`** (the step 3 probe, `tests/test_remove_open.c`): on `hdd:` and on `usb0:` (FAT32) a delete or rename
  needs `FILE_SHARE_DELETE` on both opens; with it both go through while handles are open. Same answers on both drives.
- **The launch round trip** (`launch_check`, `launch_target`, from beside and from outside the folder through `launch:`):
  5 of 5; `launch_from_store` started from the XbStore client's Start button returns to the client.
- **exFAT stick, no driver loaded:** `\Device\Mass0\` opens with 0xC000014F (`STATUS_UNRECOGNIZED_VOLUME`), mapped to `EIO`.

**Run on the owner's RGH console (2026-12-07), through the XbStore client's tests screen (R3, then A):** logs in
[results/2026-12-07-milestone-79-library-checks/](../results/2026-12-07-milestone-79-library-checks/); how a test goes from
this checkout to the console is the `console-test-cycle` skill and `tools/publish-tests.ps1`.

- **`library_check`** (`tests/library_check.cpp`, `tests/test_cpp_stdlib.cpp`; about a minute): 68 passed, 0 failed.
  Shared and timed mutexes, barrier, latch and semaphores, `osyncstream`, a pool resource, each primitive leaving the
  heap whole, `random_device`, `charconv`, execution policies, header-only features, `print`, time zones and the
  leap second, and the new step "async, futures and call_once" and "thread_local objects in threads that end together".
  Its history is findings F23 (a `shared_mutex` leaked 112 bytes), F24 (`std::async` hung) and F25 (crashes of
  `thread_local` objects with destructors in threads that end together).
- **`probe_thread_local`** (`tests/probe_thread_local.cpp`): 96 permutations of what ran before, what a thread does
  and how it is made, each in a process of its own, a state file `hdd:/probe_thread_local.state` between them; a crash
  ends one process and the next start marks it "crashed". Last run: 96 of 96, no crash, no hang. Start it again after a
  crash; it carries on.
- **`xsdk_test`: 817 passed, 0 failed**, last on 2026-12-07 with steps 4 and 5's checks
  (`xsdk_test-817-passed-0-failed.log`), before the `random_device("getentropy")` check was added. Its network checks
  need `tools/net_echo.py` running on the PC before it starts; without it they fail after 20 s each.
- **`probe_cpp_files`** (`tests/probe_cpp_files.cpp`): `std::fstream`, `fs::file_size`, `seekg` and `resize_file` on a
  3 GiB file, and `remove_all` over a tree with a file open. It found F26 (record forms see the low word) and F27
  (`remove_all` never returned), both fixed.
- **The step 2 checks, each broken on purpose once** (`tests/library_break.cpp`, `tests/breaks/library_*.patch`): one
  test of six processes. All five broken builds fail their own check and only that one, the unchanged one passes 25 of
  25 (`library_breaks-5-record-forms-caught-noflush-crashes.log`, from when `noflush` was still in it).
  `library_noflush` is no longer part of it: it is no sure failure (one run passed everything), and in the three runs
  where its check did fail the title stopped or crashed after its last check. `tests/breaks/build.sh` builds it into
  an `xsdk_test` of its own. The cause of the crash is not established.
- **The on-screen status** (`tests/status_screen.c`): `xsdk_test`, `library_check` and `probe_cpp_files` draw their
  group, a bar, the counts and the failures at 720p, so a title that waits doesn't look hung. The owner saw it; size,
  placement and colours are theirs to say. `status_run` runs the checks on a thread of its own and the title's main
  thread draws a frame every 100 ms from a copy of the state, so the elapsed time runs through a long check. (A
  lowest-priority clock thread drawing next to checks on the main thread did not make the clock move on the console.)
  `xsdk_test` runs `clocks` to `audio` that way; the checks before and the GPU checks after run on the main thread.

**Deferred indefinitely** (the owner, 2026-12-07; don't ask for these runs again): a FATX stick, as the console formats USB
as FAT32 and there is no older one, and exFAT, which does not work on this console. **Left for the console:** a file
another title or the dashboard holds open.

`TODO.md`, `docs/GUIDE.md` and `docs/PARITY.md` say what steps 2 and 3 closed; the rest of their entries change with the
step that closes each. Everything that links libxsdk must be rebuilt (ABI break accepted): samples, `xsdk_test`, and
the ports (curl-xenon, mbedtls-xenon, imgui-xenon, SDL3 and the rest, in their own repositories); the linker refuses an
old object (`EF_PPC_XSDK_ABI2`).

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
| 2. The rebuild | **Done, and run on the console** (2026-12-06): [results/2026-12-06-milestone-79-step-2/](../results/2026-12-06-milestone-79-step-2/); inventory now 66 compile, 64 link; 59 titles build; five break patches build. Console: F3, F4, F5, F10, F17, F20 have their console state in [79-findings.md](scope/79-findings.md); F21 (multibyte) and F22 (`fgetpos`) were found there and fixed |
| 3. `remove_all` and `FILE_SHARE_DELETE` | **Done on `hdd:` and a FAT32 stick**: [results/2026-12-06-milestone-79-step-3-probe/](../results/2026-12-06-milestone-79-step-3-probe/); a FATX stick and exFAT deferred (section 4) |
| Library checks (`<shared_mutex>`, timed mutexes, `std::async`, `<barrier>`, `<latch>`, `<semaphore>`, pool resources, `<charconv>`, execution policies, `<print>`, time zones) | **`library_check` 92 of 92, `xsdk_test` 817 of 0 and `probe_cpp_files` (`remove_all` with a file open, 3 GiB through `fstream`, `resize_file`) on the console** (2026-12-07, after the `unlinkat` and `truncate` fixes, F26 and F27); the five step 2 breaks and the three of `stdlib_breaks` each fail their checks; a FATX stick and exFAT deferred (section 4) |
| 4. The rest of `std::filesystem` | **Built and run on the console** (2026-12-07): links give `ENOTSUP`, the write bit is the one permission (`EPERM` on FATX), `temp_directory_path` is `hdd:/.xsdk_tmp/<title ID>`; `space` and `last_write_time` came with step 2. Past 4 GiB on exFAT deferred (section 4) |
| 5. Time zones | **Run on the console** (2026-12-07): `current_zone()` is `Europe/Berlin` with Berlin set and `Etc/UTC` with none, from a table of 45 (`src/zone.c`). Its three checks pass, in `xsdk_test` too, and their break fails them (`library_breaks`, 0 of 8 not as wanted); US Eastern not rerun |
| 6. `XSDK_STACKTRACE=off\|elf` | **Built and run on the console** (2026-12-07, F19): `-lstdc++exp` in Makefile and `cmake/xsdk.cmake`; `off` gives addresses, `elf` (`src/stacktrace_elf.c`, a weak hook in `path.c`) gives function, file and line from the `.elf` beside the `.xex`; and the same through CMake (`make cmake_stacktrace`, `tests/cmake_stacktrace/`). The first name takes 0.76 s and keeps 2.6 MB of heap (a small title's 11.7 MB ELF), later ones under 0.1 ms |
| 7. Serial execution policies | Nothing to build: libstdc++ runs them serially without TBB, and `library_check`'s `execution::par` check passes (oneTBB is a later milestone of its own) |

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
  fix was found unsafe (it breaks `exists`, `access` and `remove_all` on big files). The 64-bit `off_t` removes the wrap:
  on the console `probe_large_file` has `stat` and `fstat` give 3 GiB, and `probe_cpp_files` has `fs::file_size` right
  past 2 GiB. The XbStore client's `files::size_of` past 2 GiB has not run.
- **Multibyte and `fgetpos`:** `tools/toolchain/build.sh` has `--enable-newlib-mb` and `newlib-xsdk.patch` has the
  `fgetpos.c` and `fsetpos.c` hunks (F21, F22). **`tools/wsl-provision.sh` builds the toolchain from the *committed*
  xsdk**: a toolchain edit that is not committed in `tools/xsdk` is gone after a reprovision.
- **The console's own USB format:** the console formats USB as FAT32 with a hidden `Content` folder and a
  `name.txt` (UTF-16 big-endian, the device name); `usb0:` lists it as `\Device\Mass0\`.
- **Clock:** the old laptop's WSL showed 43 minutes while the wall clock showed several hours after sleep: log times in
  `build-abi3.log`-style output are wall time, `ps` ages are not.
- **`std::mutex`** has no destructor with a static initializer; before this milestone each locked mutex leaked 28
  bytes. After it, a zeroed 32-byte `pthread_mutex_t` is an unlocked mutex and the critical section is set up on first
  use, race-free through a three-state word (`src/pthread.c`).
- **Three `pthread.c` bugs the C++ library found (F23 to F25):** the rwlock allocated what a `shared_mutex` never frees
  (now it holds its state, 128 bytes); `pthread_once` held one lock for all onces, which hung `std::async` (now a state per
  once); key destructors ran oldest first, which broke emulated `thread_local` (now newest first). A test that shows the
  last one needs two threads ending together, as one thread hides it.
- **`probe_thread_local` is the model for a crash that depends on state:** one permutation per process, a state file, and
  the next start marks the crash. Add to its tables (`SETUPS`, `ACTIONS`, `permutations()`); the numbers of the first 96
  stay as they are.
- **Xenia** cannot judge most of this: it ignores share access, its `icbi` is a no-op, it has no real
  `statvfs`. Console results beat Xenia results (CLAUDE.md lists the known differences).

## 7. Documents that changed shape today

`SCOPE.md` is now an index; the text moved to `docs/scope/sdk-layer.md`, `gpu-layer.md` and
`milestones-01-10.md`, `-11-21.md`, `-22-35.md`, with the same section and milestone numbers. `docs/HARDWARE.md` is an
index; its 218 sections are in 19 topic files under `docs/hardware/`. Both are cited by title and number as before.
`Agent/` is the agent documentation tree (start at `Agent/summary.md`); `Agent/project_state/current-work.md` follows this
file. CLAUDE.md no longer reserves GCC's patch and rebuild for the user: milestone 79 lifts it, nothing else does.

## 8. What is open to build

Nothing of the milestone's steps. Anything new needs the user's go
first: AGENTS.md says to agree scope before building. Do not move the `tools/xsdk` pointer in the parent unasked, and do
not run `build.sh` while another toolchain rebuild is running.
