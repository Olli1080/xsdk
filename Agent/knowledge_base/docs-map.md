# Map of the repository's own documents

xsdk documents itself heavily. **Link to these; don't copy them.** Paths are relative to `tools/xsdk/`. Sizes are lines on
2026-12-06.

## Root files

| File | Lines | What it holds |
|---|---|---|
| [CLAUDE.md](../../CLAUDE.md) | 85 | Working rules and Xenia's known blind spots. **Authoritative for agents** |
| [CODE_GUIDELINES.md](../../CODE_GUIDELINES.md) | 188 | Code rules: principles, build, formatting, naming, errors, hot path, comments, testing, commits, ports |
| [SCOPE.md](../../SCOPE.md) | 285 | Goal, constraints, sources, §1 xost, then an index: §2 SDK layer and §3 Xenos layer (subsections, text in `docs/scope/sdk-layer.md`, `gpu-layer.md`), §4 milestones (1 to 35 in `docs/scope/milestones-*.md`, 36 on one file each), questions, risks, references. Section and milestone numbers are unchanged, so "SCOPE.md section 2.3" still resolves |
| [docs/HANDOFF.md](../../docs/HANDOFF.md) | 154 | State of 2026-12-06: git state (unpushed), what exists only on the old machine, getting running on a new PC, the console runs owed, milestone 79 by step |
| [TODO.md](../../TODO.md) | 255 | Items left over or put off; "none is scoped or started; each needs agreeing before work begins". Sections: Runtime and display, Toolchain, GPU features left out of 11 to 18, GPU gaps, Costs measured but not chased, Tried and reverted, Questions the console hasn't answered |
| [README.md](../../README.md) | 116 | What xsdk is, status, features, build/test in short, layout, related projects (vulkan4xenon, ported libraries) |
| [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md) | 102 | BSD-3 notices for libxenon/Xenia code in every title, and the toolchain's licences |
| [Makefile](../../Makefile) | 567 | The SDK and test build ([../project_state/commands.md](../project_state/commands.md)) |
| `.clang-format`, `.gitattributes`, `.gitignore`, `LICENSE` | | MIT licence, copyright Mena |

## `docs/`

| File | Lines | Use it for |
|---|---|---|
| [docs/GETTING_STARTED.md](../../docs/GETTING_STARTED.md) | 394 | PC and RGH console to a title running: WSL Debian, xsdk, toolchain, glslang, building, running on the console, reading the log, a title of your own, Xenia as a smoke check, macOS |
| [docs/GUIDE.md](../../docs/GUIDE.md) | 660 | The calls by task, with the sample for each: a title's life, GPU memory, shaders, textures and targets, recordings, text, threads, JIT pages, files, sockets, downloading, launching, input/audio, saves and XAM, settings, plugins, porting POSIX calls |
| [docs/PITFALLS.md](../../docs/PITFALLS.md) | 143 | What breaks on the console and not on a PC or Xenia: big-endian data, plain stores to GPU memory, constants in groups of four, 64 KiB GPU allocations, mutex after free, sleeps twice as long, open files can't be removed, absolute POSIX paths, floats at unaligned addresses, LR, stack overflows, ending under the Guide |
| [docs/PARITY.md](../../docs/PARITY.md) | 275 | What a title gets today vs the XDK, area by area, with the test that proves it. "Where it and SCOPE.md/TODO.md disagree, they win" |
| [docs/HARDWARE.md](../../docs/HARDWARE.md) | 322 | Index of the console results, 218 sections; the text is in `docs/hardware/` (19 files, each under 400 lines): see [hardware-md-index.md](hardware-md-index.md) |
| `docs/scope/` | 46 files | The text of SCOPE.md sections 2 and 3 (`sdk-layer.md`, `gpu-layer.md`) and milestones 1 to 35 (`milestones-*.md`), one document per milestone from 36 on, plus standing scopes (below) |

## `docs/scope/`: milestone documents

Milestones **1 to 35** are only in `SCOPE.md` §4. These files exist (checked 2026-12-06); numbers **43, 59, 60, 62, 74, 75, 76 have
no document in the repository, and their status is unknown** (the user does not know either; not "never created"). Do not invent them. Status is as each document and `SCOPE.md` record it; see
[../project_state/milestones.md](../project_state/milestones.md).

| Group | Files |
|---|---|
| GPU costs and measurements | `36-texel-rate`, `38-draw-cost`, `39-gpu-draw-cost` |
| Platform and docs | `37-guide`, `40-fault-handler` (paused after its probe), `41-docs-and-samples`, `51-saves-and-profiles`, `52-compiled-cpu-code`, `53-network-log`, `54-porters-files-and-system`, `55-windows-threads-and-memory`, `56-store-networking`, `57-text-and-ui`, `58-audio` |
| GPU features | `42-target-formats` (proposed, not agreed), `44-tiling-and-msaa`, `46-loops`, `47-instancing`, `49-hiz-clear-pass`, `61-fast3d` |
| Shader toolchain (xost) | `45-xost-code-quality`, `48-xost-code-quality-2`, `50-hlsl`, standing scope `shader-compiling` |
| Store and ports | `63-homebrew-store`, `64-starship-rom-extraction`, `65-retroarch`, `66-ppsspp`, `67-flycast`, `68-gamecube`, `70-mono`, `71-gamecube-static-recompiler` (paused), `72-thp-movies`, `73-colosseum-native` |
| Hardware add-ons | `69-usb-ethernet`, `77-exfat`, `78-exfat-hdd` |
| **Current** | `79-cpp-library`, `79-findings`, `79-todo-check` ([../project_state/current-work.md](../project_state/current-work.md)) |
| Standing scope | `networking` (sockets, TLS 1.2 in the title's code; agreed and done 2026-10-14) |

## Other documents worth knowing

- `plugins/exfat/kernel_seam.md`: the kernel's file-system seam from disassembly (unverified on a console).
- `xenos-toolchain/README.md` and `xenos-toolchain/docs/` (`xsc.md`, `container.md`, `textasm.md`, `builtin-lowering.md`,
  `xenosrecomp-oracle.md`): xost ([xenos-toolchain-and-reference.md](xenos-toolchain-and-reference.md)).
- `samples/template/AGENTS.md` and `CLAUDE.md`: instructions for agents working on a *title built with xsdk*, copied into new
  titles from the template. They are **not** this repository's agent instructions.
- Per-result `README.md` files in `results/` ([results-folder.md](results-folder.md)).
