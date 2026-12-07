# `docs/HARDWARE.md` and `docs/hardware/`: where each topic is

[docs/HARDWARE.md](../../docs/HARDWARE.md) is the index of the project's record of what the retail kernel and the RGH console
actually did: **218 sections** (counted 2026-12-06), one per console result, each with a date. The text moved on 2026-12-06 from
one 5,447-line file into the topic files of `docs/hardware/`, each under 400 lines, sections in the order they were run. The
index lists every section title under its file. **Do not summarise or copy the results; search them.** Find a section with
`Select-String -Path docs\hardware\*.md -Pattern '^## <title words>'`. A new result goes at the end of the file whose topic it
fits, with its line added to the index.

Reading rules: the console beats Xenia and beats earlier sections; a later section may overturn an earlier one (for example "The
packed clear shows red" follows "A resolve keeps colours"). Read to the end of a topic's run of sections. Entries cite
`results/<date>-<name>/` for logs.

| File in `docs/hardware/` | Sections | What it holds |
|---|---|---|
| [xex-and-runtime.md](../../docs/hardware/xex-and-runtime.md) (202 lines) | 11 | Loading a XEX, the checks the kernel enforces, the first runtime, the C++23 runtime, log files, the clocks. |
| [threads-memory-and-faults.md](../../docs/hardware/threads-memory-and-faults.md) (356 lines) | 12 | Windows-style objects and executable memory (milestone 55), hardware threads, the heap and malloc, what the kernel leaves a title, the kernel handing a title its faults, LR across an interrupt. |
| [xam-the-guide-and-drives.md](../../docs/hardware/xam-the-guide-and-drives.md) (260 lines) | 7 | The Guide through VdSwap, saves and profiles, drives, time zones and Xbox Home, folders on FAT32, FATX, renamed files. |
| [network-audio-and-the-store.md](../../docs/hardware/network-audio-and-the-store.md) (321 lines) | 14 | Sockets and TLS, the log over the network, XAM sockets, audio, and the homebrew store. |
| [command-processor-and-frame-pacing.md](../../docs/hardware/command-processor-and-frame-pacing.md) (349 lines) | 16 | Taking the GPU from XAM, the ring and its microcode, fences, VdSwap and the vblank callback, frame pacing, the splash. |
| [display-and-scaler.md](../../docs/hardware/display-and-scaler.md) (368 lines) | 20 | Putting a surface on screen, VdSetDisplayMode, the scaler, 720p and letterboxing. |
| [resolves-and-the-first-triangle.md](../../docs/hardware/resolves-and-the-first-triangle.md) (335 lines) | 22 | Resolves and their quirks, milestones 5 to 8, the first triangle, render to texture, depth resolves. |
| [constants-fetches-and-vertex-input.md](../../docs/hardware/constants-fetches-and-vertex-input.md) (246 lines) | 11 | Shader and float constants, fetch constants, serialized fetches, indexed draws, vertex input. |
| [textures-and-formats.md](../../docs/hardware/textures-and-formats.md) (316 lines) | 14 | Textured quads, mips, formats, 32-bit float textures, uploads, anisotropic filtering, LODs, cube and 3D textures. |
| [depth-raster-and-targets.md](../../docs/hardware/depth-raster-and-targets.md) (325 lines) | 11 | Depth and stencil, raster and blend state, hierarchical depth, depth clamp, float and 10-bit targets. |
| [tiling-and-multisampling.md](../../docs/hardware/tiling-and-multisampling.md) (239 lines) | 9 | Predicated tiling, passes past eDRAM, multisampled targets, alpha to coverage, multisampling's cost. |
| [fences-queries-and-fill-rates.md](../../docs/hardware/fences-queries-and-fill-rates.md) (348 lines) | 8 | The GPU's clock, fence waits, occlusion queries and events, the pixel and texel rates. |
| [draw-cost.md](../../docs/hardware/draw-cost.md) (211 lines) | 5 | What a draw costs the CPU and the GPU, and recorded command buffers. |
| [shader-registers-and-a0.md](../../docs/hardware/shader-registers-and-a0.md) (286 lines) | 7 | Pixel shaders past 16 registers, reads at a0, microcode pages, slow fetches across execs. |
| [xost-compilers-and-hlsl.md](../../docs/hardware/xost-compilers-and-hlsl.md) (251 lines) | 8 | xost's code quality, the scalar unit, glslang and xost's compiler on the console, shaders compiled as a game asks, HLSL. |
| [loops-and-instancing.md](../../docs/hardware/loops-and-instancing.md) (371 lines) | 15 | Hardware loops and their breaks, nesting, samples in a pass, branches, instancing and long strips. |
| [calling-convention-and-dusklight.md](../../docs/hardware/calling-convention-and-dusklight.md) (282 lines) | 9 | GCC against MSVC, the calling convention register by register, the switch to it, floats at any address, Dusklight's first runs. |
| [cpu-copies-and-compiled-code.md](../../docs/hardware/cpu-copies-and-compiled-code.md) (219 lines) | 9 | Write-combined streams, copies, the SDK's memcpy, byte-reversed loads, loop unrolling, counted loops. |
| [ports-fast3d-and-starship.md](../../docs/hardware/ports-fast3d-and-starship.md) (232 lines) | 11 | Milestones 61 and 64: Fast3D draws, Starship's audio, assets and saves, Torch; text in two colours. |
