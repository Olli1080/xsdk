# What each top-level area does

By reading file lists, headers, the Makefile and `README.md` (2026-12-06). One line each; the code is the detail. Untracked or
modified files belonging to milestone 79 are marked *(WIP)*.

## `src/` (95 files): the SDK library, built as `build/libxsdk.a`

| Group | Files | Does |
|---|---|---|
| Start, exit, heap | `start.c`, `exit.c`, `terminate.c`, `sbrk.c`, `memalign.c`, `reent.c`, `lock.c` | entry point `xsdk_start` (C runtime set-up, static constructors, `main`), leaving the title and launching another, the title-terminate hook, the heap (`sbrk`, reserved from the kernel; milestone 21's reservation), aligned allocation, per-thread newlib state, locks |
| Threads and memory | `thread.c`, `pthread.c` *(WIP)*, `semaphore.c`, `mman.c`, `jit.c` | kernel threads on the six hardware threads, POSIX threads over critical sections and events, semaphores, `mmap`/`mprotect`, the executable `.jit` pool and `xsdk_code_flush` |
| Time, system | `time.c` *(WIP)*, `sysconf.c`, `entropy.c`, `system.c`, `system_ui.c`, `uchar.c` *(WIP, untracked)* | clocks on the 49.875 MHz time base, time zone and language, `sysconf`, `getentropy`, console settings, message boxes and keyboard, `<uchar.h>` functions |
| Files | `file.c`, `path.c`, `dir.c`, `libgen.c`, `fnmatch.c`, `exfat.c`, `exfat_format.c` (+ private headers) | POSIX files and directories on `Nt*File`, drive names (`game:`, `hdd:`, `usb:`), exFAT core and formatter (milestones 77/78) |
| Network | `socket.c`, `netdb.c`, `net.c` | BSD sockets over XAM's `NetDll_*`, `getaddrinfo`, link and address |
| XAM, launch | `xam.c`, `save.c`, `launch.c`, `plugin.c`, `log.c` | XAM wrappers (input, async calls), saves and profiles, launching a `.xex` with data, the plugin runtime, the per-title log (readable while running, optional UDP) |
| GPU layer | `gpu.c`, `gpu_setup.c`, `gpu_resolve.c`, `gpu_draw.c`, `gpu_constants.c`, `gpu_tiles.c`, `gpu_private.h` | allocation and the ring, engine and state set-up, resolves, draws and state blocks, float constants, predicated tiling |
| Display, textures, shaders | `display.c`, `present.c`, `splash.c`, `texture.c`, `texture_layout.c`, `tiled.c`, `shader.c`, `microcode.c`, `text.c` (+ `text_font.h`, `text.vert/.frag`, shader headers) | display controller and scaler, paced present, the boot logo, textures and tiling, shader loading and vertex-fetch patching (from libxenon's `xe.c`), the GPU set-up microcode handling (none passed), bitmap-font text |
| Audio | `audio.c` | 6 channels at 48 kHz through the kernel's render driver |
| Copies | `copy.c` | the SDK's own `memcpy`/`memmove` with VMX, in-order stores |
| xost's compiler | `xsc_*.c`, `xsc_private.h`, `xsc_lower.h` (22 files in the Makefile's `XSC_SOURCES`) | SPIR-V to Xenos microcode in C: spirv reader, lowering, SSA, optimize, unroll, encode, container; also built for the PC as `libxsc.so`; `XSC_VERSION` hashes the sources |
| Linker scripts | `xsdk.ld`, `xsdk_plugin.ld` | title layout (import stubs first, `.jit` section) and plugin layout |

## `include/`

`include/xsdk/*.h` (19 headers: `gpu.h`, `texture.h`, `shader.h`, `present.h`, `display.h`, `text.h`, `splash.h`, `xsc.h`, `thread.h`,
`kernel.h` (Nt/Ke/Mm/Vd declarations as the console's code calls them), `system.h`, `xam.h`, `terminate.h`, `net.h`, `audio.h`, `log.h`,
`jit.h`, `plugin.h`, `exfat.h`) are the SDK's public C API, one line per call. The rest of `include/` adds POSIX headers newlib lacks
(`poll.h`, `semaphore.h`, `netdb.h`, `ifaddrs.h`, `utime.h`, `sys/{mman,socket,statvfs,utsname}.h`, `arpa/`, `net/`, `netinet/`) and
`uchar.h` *(WIP, untracked)*.

## `imports/`

`imports.txt`: 183 lines, one kernel or XAM import each (library, ordinal, export name), ordinals from Xenia's tables.
`tools/gen_imports.py` turns each into an assembly stub at build time; it refuses signatures the calling convention cannot carry.

## `tests/`

The test title, probes, check titles, host checks and `breaks/` ([../knowledge_base/tests-probes-and-breaks.md](../knowledge_base/tests-probes-and-breaks.md)).
Also `cmake/` (a C++ title through the CMake toolchain), `exfat_host/` (exFAT core on the host).

## `tools/`

| Tool | Does |
|---|---|
| `elf2xex.py` | packs a title ELF (or a plugin DLL with `--dll`) into an unencrypted XEX2: imports by ordinal, TLS, entry point, zero pages left out; `--title-id`, `--title-name`, `--version`, `--stack-size` |
| `gen_*.py` (27) | generate committed headers: imports, shaders for tests and the GPU set-up, the font, the splash, probe cases |
| `build_shaders.py` | compile a title's GLSL/HLSL to a C header (`xsdk_add_shaders`) |
| `net_echo.py`, `net_log.py`, `net_http.py` | PC sides of the network checks, the network log and `curl_check` |
| `store_catalogue.py` | signing key, package and signature for the homebrew store (milestone 63) |
| `check_plugin.py`, `exfat_patch.py` | reject FP/VMX in plugin code; build the kernel patch that loads the exFAT module at boot |
| `xenia_scan.py` | list instructions Xenia skips, from `objdump -d` |
| `toolchain/` | `build.sh` and the three patches ([../knowledge_base/xenos-toolchain-and-reference.md](../knowledge_base/xenos-toolchain-and-reference.md)) |

## Other folders

| Folder | Does |
|---|---|
| `plugins/exfat/` | the kernel-resident exFAT driver module (`exfat_module.c`, `kernel_patch.S`, `kernel_io.h`) and `kernel_seam.md` (the kernel's FS seam from disassembly). A "plugin" is a system DLL loaded at boot, linked with `libxsdk_plugin.a`, with no float or VMX code |
| `samples/` | `hello`, `triangle`, `cube`, `sound`, `sdl3`, `template`: CMake projects built by `make samples`; `template/` is a new title's start and carries its own `AGENTS.md`/`CLAUDE.md` for title authors |
| `cmake/` | `xsdk.cmake` (toolchain file; `xsdk_add_xex`, `xsdk_add_shaders`, `xsdk_add_plugin`) and `xsdk_rules.cmake` |
| `docs/` | [../knowledge_base/docs-map.md](../knowledge_base/docs-map.md) |
| `results/` | [../knowledge_base/results-folder.md](../knowledge_base/results-folder.md) |
| `assets/` | `xsdk.png/.svg`, `vulkan4xenon.png` (splash source), `fonts/10x20.bdf` (text font source) |
| `xenos-toolchain/` | xost, the shader toolchain, tracked; its reference clones are not ([../knowledge_base/xenos-toolchain-and-reference.md](../knowledge_base/xenos-toolchain-and-reference.md)) |
| `build/` | build output; git-ignored |
