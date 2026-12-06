# Milestones and how far they got

Sources: `SCOPE.md` §4 (milestones 1 to 61 and the standing scopes), `docs/scope/` (36 to 79), `README.md` ("every milestone ... up to
58 has passed on the console as of 2026-10-21, but for 40 ... and 42"), `git log --grep`, and the results folders. **Status below
is what those documents say; I did not re-verify any console result.** Where a document is silent the cell says so. Numbers
**43, 59, 60, 62, 74, 75, 76** have no documents in the repository, and their status is unknown (the user does not know either).

**Unconfirmed:** the state of milestones 65 to 67, 71 to 73, 77 and 78 below is derived from their scope documents and `git log` only; the
user could not confirm it (2026-12-06). Treat each as "unconfirmed".

Legend: *done* = the document or SCOPE.md says "done" or records a console run; *scoped* = agreed or proposed, no console result recorded in the
document; evidence column gives the HARDWARE.md section or results folder to read.

## 1 to 10: the base (SCOPE.md §4, items 1 to 10)

| # | What | Status |
|---|---|---|
| 1 | A `.xex` that runs from the dashboard (`elf2xex`) | done (HARDWARE.md "XEX loading", "XEX checks the kernel enforces") |
| 2 | The runtime: threads, files, input, audio | done ("Runtime, milestone 2") |
| 3 | The C++23 runtime | done ("C++23 runtime, milestone 3") |
| 4 | The command processor | done (microcode question answered: pass none) |
| 5 | A cleared screen | done |
| 6 to 8 | Triangle; textured quad; render to texture | done |
| 9 | Frame pacing (10-minute run) | done |
| 10 | 720p | done |

## 11 to 35: GPU layer and platform for ports (SCOPE.md)

| # | What | Evidence |
|---|---|---|
| 11 to 18 | Shader constants; indexed draws; depth/stencil; raster and blend; sampling and mips; texture formats; vertex input; recorded command buffers | HARDWARE.md "GPU state milestones" ([hardware index](../knowledge_base/hardware-md-index.md)) |
| 19, 20 | Draw throughput; memory copies | "Fewer dwords a draw, milestone 19", "The SDK's memcpy, milestone 20" |
| 21 | The platform for Dusklight (CMake toolchain file, heap reservation, pthread pieces) | "What the kernel leaves a title", "The heap reserves the title's free memory" |
| 22 | The console's calling convention | "Calls between xsdk's GCC and the console's MSVC", "The switch to the console's calling convention" |
| 23 to 29 | Floats at any address; pixel shaders past 16 registers; shared microcode pages; threads on all six hardware threads; the log read while open; 32-bit float textures; uploads in runs and swizzles | HARDWARE.md sections named by number |
| 30 to 35 | Hierarchical depth; pixel rate; multisampling; anisotropy; fence waits; loop unrolling | same |

## 36 to 58, 61: each has a document in `docs/scope/`

| # | Document | Status as recorded |
|---|---|---|
| 36 to 39 | `36-texel-rate`, `37-guide`, `38-draw-cost`, `39-gpu-draw-cost` | "Agreed and done" 2026-10-14/15 |
| 40 | `40-fault-handler` | **paused** 2026-10-15 after its probe |
| 41 | `41-docs-and-samples` | done 2026-10-19 |
| 42 | `42-target-formats` | **proposed, not agreed** in SCOPE.md; README says its formats came with vulkan4xenon's milestone 25 |
| 44 | `44-tiling-and-msaa` | done 2026-10-20 (steps 1 to 5; `results/*milestone-44-step-N`) |
| 45 to 50 | xost quality (45, 48), loops (46), instancing (47), depth-clear pass (49), HLSL (50) | done 2026-10-17 to 20 |
| 51 to 53 | saves and profiles; compiled CPU code; the log over the network | done 2026-10-19/20 |
| 54, 55 | porters' files and system; Windows-style threads and memory | done; 55 passed with diagnostics v4 on 2026-10-21 (`results/2026-10-21-milestone-55-acceptance/`) |
| 56 to 58 | store networking; text and UI; audio | done 2026-10-21 |
| 61 | `61-fast3d`: Fast3D backend for libultraship, depth clamp | agreed 2026-10-22; HARDWARE.md sections to 2026-10-25; 26 commits |

Standing scopes with their own documents: `networking` (done 2026-10-14) and `shader-compiling` (agreed in outline 2026-10-14).

## 63 to 79: store, ports, hardware add-ons

| # | Document | State (from the document and git) |
|---|---|---|
| 63 | `63-homebrew-store` | HARDWARE.md sections "Zero runs in a .xex" to "Launching, and the store updating itself" (2026-10-24) |
| 64 | `64-starship-rom-extraction` | recorded on the console 2026-10-25 (commit "Record milestone 64 on the console") |
| 65, 66, 67 | RetroArch/XMB; PPSSPP; Flycast with PowerPC recompilers | **unconfirmed**; scoped 2026-10-25/26; each has one scoping commit here; the work is in other repositories |
| 68 | `68-gamecube` | agreed 2026-10-26; GameCube machine and recompiler |
| 69 | `69-usb-ethernet` | agreed 2026-10-28; a USB Ethernet adapter, in the end as a plugin that DashLaunch loads |
| 70 | `70-mono` | agreed 2026-10-30; console run recorded (commit "Record milestone 70's console run") |
| 71 | `71-gamecube-static-recompiler` | **unconfirmed**; agreed 2026-11-02; **paused** (milestone 73's text) |
| 72 | `72-thp-movies` | **unconfirmed**; proposed 2026-11-03 |
| 73 | `73-colosseum-native` | **unconfirmed**; proposed and agreed as proposed 2026-11-03 |
| 77 | `77-exfat` | **unconfirmed**; agreed 2026-11-13; steps 1 to 4 committed (module from the NAND at boot, 2026-11-14); formatter step in `exfat_format` |
| 78 | `78-exfat-hdd` | **unconfirmed**; agreed 2026-11-15; step 1 and 2 committed 2026-11-16 (content partition mounted exFAT; format from a title) |
| **79** | `79-cpp-library` | **in progress**: [current-work.md](current-work.md) |

For how far 65 to 73 and 77/78 actually got, read their documents and `git log --grep='milestone NN'`; the "recorded on the
console" commits are the evidence markers. Nothing about 69, 71 to 73, 77, 78 is in HARDWARE.md as a section of its own.

## Not milestones

`TODO.md` ([../knowledge_base/known-issues.md](../knowledge_base/known-issues.md)) lists unscoped leftovers; `docs/PARITY.md` ranks the
gaps toward XDK parity and "where each stands".
