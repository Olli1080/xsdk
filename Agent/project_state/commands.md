# Build and run commands

Taken from `CLAUDE.md`, `Makefile`, `tools/toolchain/build.sh`, `README.md` and `docs/GETTING_STARTED.md`. **None was run to
write this** (2026-12-06; the checkout was being edited by another session). The commands are shown for this machine, with the
author's form from CLAUDE.md beside the first. If one fails, trust the error, the Makefile and CLAUDE.md over this file.

**Before running anything that writes** (`make`, `build.sh`, `make clean`, the break builds) check
[current-work.md](current-work.md): another session may be editing the tree and rebuilding the toolchain.

## Shell rules

- Use **PowerShell** and call WSL as `wsl.exe -d <instance> --exec bash -c '...'`. Git Bash rewrites absolute paths given to
  `wsl.exe`. (CLAUDE.md)
- Instance: `xbox360-dev` here (CLAUDE.md says `Debian`, the author's). The default WSL instance on this machine is `Ubuntu`,
  so always pass `-d`. The checkout is `/mnt/c/Code/xbox360_games/tools/xsdk` in WSL.
- `--exec bash -c` does not read `~/.bashrc`; the Makefile's `TOOLCHAIN ?= $(HOME)/xsdk-gcc/bin/powerpc-xsdk-elf-` finds the
  toolchain without a `PATH` change. As the instance's default user is root (per the parent notes) `$HOME` is `/root`.

## 1. The toolchain (GCC 15.3, binutils 2.47, newlib 4.6 for `powerpc-xsdk-elf`)

```powershell
wsl.exe -d xbox360-dev --exec bash -c 'JOBS=32 /mnt/c/Code/xbox360_games/tools/xsdk/tools/toolchain/build.sh'
```

- Installs to `$PREFIX` (default `~/xsdk-gcc`), works in `$WORK` (default `~/xsdk-gcc-work`); logs in `$WORK/logs/`. Needs the
  Debian packages from docs/GETTING_STARTED.md §1 and network access (downloads three archives, SHA-256 checked).
- Stages with keyed stamps: `binutils`, `gcc-stage1`, `newlib`, `xsdk-headers`, `gcc-compiler` (about 28 min), `gcc-libgcc`,
  `gcc-libstdc++`, `gcc` (see [../agent_policies/toolchain-and-environment.md](../agent_policies/toolchain-and-environment.md)).
  A rerun skips built stages and rebuilds those whose patch or options changed.
- It ends with checks (calling convention, ABI version, float alignment, `__builtin___clear_cache`) and
  prints `done: <prefix>/bin/powerpc-xsdk-elf-gcc`.
- **Do not run it while another toolchain rebuild is running** (two builds into one `$WORK` corrupt each other). The
  milestone 79 rebuilds are done; the new machine's first run is `JOBS=<cores> bash tools/xsdk/tools/toolchain/build.sh`.

## 2. The SDK, the test title and the probes

CLAUDE.md's form:

```powershell
wsl.exe -d Debian --exec bash -c 'cd /mnt/z/Xbox-360-SDK && make'
```

Here:

```powershell
wsl.exe -d xbox360-dev --exec bash -c 'cd /mnt/c/Code/xbox360_games/tools/xsdk && make'
```

`make` (target `all`) builds into `build/`: `libxsdk.a`, `libxsdk_plugin.a`, `build/host/libxsc.so`, **`build/xsdk_test.xex`**,
`m55_check.xex`, `audio_check`, `pacing_test`, `guide_check`, `save_check` (+`_t2`), `terminate_check`, `launch_check`,
`launch_target`, every probe in `PROBES`, `exfat.xex` and the exFAT titles. The C and C++ builds use `-Wall -Wextra -Werror`.
Add `-j` for speed. `make clean` deletes `build/`.

| Want | Command (inside `bash -c 'cd <checkout> && ...'`) |
|---|---|
| one title | `make build/xsdk_test.xex` (`build/probe_<name>.xex` the same way; `.xex` rule packs the `.elf` with `tools/elf2xex.py`) |
| samples, built as a title's CMake project is | `make samples` (`SDL3_DIR=<SDL-xenon build>` adds the SDL3 sample); `make sample_breaks` |
| the CMake toolchain check | `make cmake_check`; `make cmake_check_break` |
| probe groups | `make occlusion_tries tiles_probe loop_break_probes instancing_probes cpu_probes xam_probes launch_probes store_probes hiz_pass_probes msaa_probes skin_probe drive_probes system_probes` |
| plugin patch | `make exfat_patch` |
| host checks | `make m55_host_check m55_flush_check m55_heap_check exfat_check store_catalogue_check` |
| deliberate breaks | `sh tests/breaks/build.sh` (builds `build/breaks/<title>_<break>.xex`; takes each patch back out) |

`make` also generates `build/imports/*.S` from `imports/imports.txt` (`tools/gen_imports.py`) and shader headers from
`tools/gen_*.py` where a rule says so. Titles link `src/xsdk.ld` and `build/libxsdk.a`; CMake projects use
`-DCMAKE_TOOLCHAIN_FILE=<xsdk>/cmake/xsdk.cmake` with `xsdk_add_xex(<target>)` and `xsdk_add_shaders(<target> <files>)`.

## 3. Formatting

```powershell
& 'C:\Program Files\LLVM\bin\clang-format.exe' -i <changed .c/.h/.cpp files>
```

## 4. Running on the console (the user's part)

The user copies the `.xex` to the console over FTP (docs/GETTING_STARTED.md §6), launches it from the dashboard, and sends back
`<name>.log` from beside the `.xex`. For network checks put `net_host.txt` beside the `.xex` ("192.168.0.125 7370": the PC's
address and port) and run on the PC:

```powershell
python tools\net_echo.py --port 7370
python tools\net_log.py --port 7371
```

(`net_echo.py` defaults to port 7370, `net_log.py` to 7371; `--seconds` stops them. `net_log.py` receives the log from titles that
have a `net_log.txt` beside the `.xex`.) `tools/net_http.py` is the PC side of `curl_check` (milestone 56).

## 5. Xenia (smoke check)

Not available on this machine (CLAUDE.md's path is absent). If the user provides one, follow
[../agent_policies/testing-and-hardware.md](../agent_policies/testing-and-hardware.md): launch with the `.xex` path, stop it
after a few seconds, read `cache\<name>.log`; GPU tests add `--readback_resolve=full --async_shader_compilation=false`.

## 6. xost's tests

In WSL, one file at a time: `python3 xenos-toolchain/tests/test_xsc_lower.py` (needs xsdk built there for `libxsc.so`; some
tests need the untracked glslang).
