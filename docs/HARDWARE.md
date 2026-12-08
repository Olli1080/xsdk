# Hardware results

Facts the user's RGH console has settled. Each entry says what ran, what happened, and when.

This file is the index. The results are in docs/hardware/, grouped by topic, each file under 400 lines, the
sections within a file in the order they were run. A section is cited by its title, as HARDWARE.md, "The texel
rate, milestone 36", and the list below says which file holds it. A new result goes at the end of the file whose
topic it belongs to, or in a new file once that one nears 400 lines, and gets its line in the list here.

### [The XEX and the runtime](hardware/xex-and-runtime.md)

Loading a XEX, the checks the kernel enforces, the first runtime, the C++23 runtime, log files, the clocks.

- XEX loading (2026-10-09)
- XEX checks the kernel enforces (2026-10-09)
- Runtime (2026-10-09)
- Runtime, milestone 2 (2026-10-09)
- C++23 runtime, milestone 3 (2026-10-10)
- Logs cut off at the previous run's length (2026-10-10)
- The time base runs at 49.875 MHz (2026-10-11)
- SDL's drivers and the fixed clocks on the console (2026-10-11)
- Each title's log is named after its .xex (2026-10-12)
- The log, read while it's open, milestone 27 (2026-10-13)
- The log's file grows a unit at a time, milestone 61 (2026-10-25)

### [Threads, memory and faults](hardware/threads-memory-and-faults.md)

Windows-style objects and executable memory (milestone 55), hardware threads, the heap and malloc, what the kernel leaves a title, the kernel handing a title its faults, LR across an interrupt.

- What the kernel leaves a title (2026-10-12)
- The heap reserves the title's free memory (2026-10-12)
- Threads on all six hardware threads, milestone 26 (2026-10-13)
- The console keeps only LR's low word across an interrupt (2026-10-14)
- How the kernel hands a title its faults, milestone 40's probe (2026-10-15)
- Windows-style objects and executable image memory, milestone 55 (2026-10-20)
- M55 acceptance failures (2026-10-21)
- M55 diagnostics v2 (2026-10-21)
- M55 diagnostics v3 (2026-10-21)
- M55 acceptance (2026-10-21)
- newlib's large blocks go back to the kernel (2026-11-06)
- malloc's blocks are 16-byte aligned (2026-11-16)

### [XAM: the Guide, saves, drives](hardware/xam-the-guide-and-drives.md)

The Guide through VdSwap, saves and profiles, drives, time zones and Xbox Home, folders on FAT32, FATX, renamed files.

- Files renamed on the console (2026-10-14)
- The Guide shows through VdSwap (2026-10-15)
- The Guide, milestone 37 (2026-10-15)
- Listing a folder on a FAT32 USB stick (2026-10-17)
- XAM's saves, profiles and asynchronous calls, milestone 51 (2026-10-19)
- Drives, time zones and Xbox Home, milestone 54 (2026-10-20)
- FATX keeps no read-only attribute, milestone 70 (2026-10-31)

### [Network, audio and the store](hardware/network-audio-and-the-store.md)

Sockets and TLS, the log over the network, XAM sockets, audio, and the homebrew store.

- Sockets reach the LAN and the internet when marked insecure (2026-10-14)
- Sockets in xsdk (2026-10-14)
- TLS 1.2 through Mbed TLS (2026-10-14)
- The log over the network, milestone 53 (2026-10-20)
- XAM's sockets and loader, milestone 56 (2026-10-21)
- Milestone 56 on the console (2026-10-21)
- Milestone 57 on the console (2026-10-21)
- Audio's feeding, milestone 58 (2026-10-21)
- Milestone 58 on the console (2026-10-21)
- Zero runs in a .xex, milestone 63 (2026-10-24)
- A store's update and its downloads, milestone 63 (2026-10-24)
- The store's catalogue and screenshots, milestone 63 (2026-10-24)
- Installing, updating and removing, milestone 63 (2026-10-24)
- Launching, and the store updating itself, milestone 63 (2026-10-24)

### [The command processor and frame pacing](hardware/command-processor-and-frame-pacing.md)

Taking the GPU from XAM, the ring and its microcode, fences, VdSwap and the vblank callback, frame pacing, the splash.

- Command processor at title start (2026-10-10)
- A ring without VdInitializeEngines (2026-10-10)
- XAM's D3D device shares the command processor (2026-10-10)
- A title's interrupt callback stops XAM's device (2026-10-10)
- Aurora takes the GPU from XAM in VdInitializeEngines (2026-10-10)
- VdInitializeEngines without microcode (2026-10-10)
- Giving the GPU back with VdShutdownEngines (2026-10-10)
- An EVENT_WRITE fence (2026-10-10)
- The command processor, milestone 4 (2026-10-10)
- VdSwap writes only a fence (2026-10-10)
- The vblank callback, flips and giving the callback back (2026-10-10)
- The pacing modes pace, but small vertex invalidates don't take (2026-10-10)
- Whole-page invalidates keep vertices fresh (2026-10-10)
- Ten minutes of paced frames, milestone 9 (2026-10-10)
- Frame pacing, milestone 9 (2026-10-10)
- The splash stays up until present's first frame (2026-10-11)

### [The display and the scaler](hardware/display-and-scaler.md)

Putting a surface on screen, VdSetDisplayMode, the scaler, 720p and letterboxing.

- The kernel doesn't flip on VdSwap (2026-10-10)
- The display takes a title's surface but stays black (2026-10-10)
- VdSetDisplayMode doesn't change the display (2026-10-10)
- How XAM switches the display (2026-10-10)
- XAM's display registers don't show a title's buffer either (2026-10-10)
- A title can't move the display while XAM has the GPU (2026-10-10)
- What XAM writes to show the Guide (2026-10-10)
- A title's buffer on screen (2026-10-10)
- The console outputs 1920 pixels wide; a 1280x720 surface shows 1:1 (2026-10-10)
- Scaling 1280x720 by hand scrambles it (2026-10-10)
- The kernel's scaler packets name the registers but carry zeros (2026-10-10)
- 0x65BC isn't it, and calling the kernel's scaler builder breaks the way back (2026-10-10)
- What AMD's code says about the scaler (2026-10-10)
- The built-in 2-tap filter scales 1280x720 to 1920x1080 whole (2026-10-10)
- 720p in the test title: one late flip at the first vblank (2026-10-10)
- 720p at 1080p output passes clean, after waiting for the scaler (2026-10-10)
- The kernel's mode through the SDK, at 1080p output (2026-10-10)
- 720p at 720p output, and 720p done, item 10 (2026-10-10)
- Ten minutes of paced frames at 720p (2026-10-10)
- Letterboxing, milestone 54 step 5 (2026-10-20)
- A 1920x1080 front buffer shows one to one (2026-12-07)

### [Resolves, the cleared screen and the first triangle](hardware/resolves-and-the-first-triangle.md)

Resolves and their quirks, milestones 5 to 8, the first triangle, render to texture, depth resolves.

- A first resolve runs but copies only parts (2026-10-10)
- The resolve's tile map (2026-10-10)
- Only the third resolve writes (2026-10-10)
- Every third resolve writes (2026-10-10)
- libxenon's set-up makes the resolves work (2026-10-10)
- The SDK resolves every frame; the display's size is the viewport (2026-10-10)
- A cleared screen, milestone 5 (2026-10-10)
- A resolve keeps colours; the clear colour is packed red-low (2026-10-10)
- The packed clear shows red (2026-10-10)
- Milestone 5 with a red and blue fade (2026-10-10)
- The first triangle draws nothing (2026-10-10)
- The triangle doesn't draw however its shaders load (2026-10-10)
- No single draw setting makes the triangle draw (2026-10-10)
- libxenon's frame draws the triangle (2026-10-10)
- The triangle draws (2026-10-10)
- Resolves without draws miss the last pixel (2026-10-10)
- A resolve needs multisampling off (2026-10-10)
- A triangle, milestone 6 (2026-10-10)
- Render to texture, milestone 8 (2026-10-10)
- Placed targets, resolves that clear less, and byte-order resolves, through vulkan4xenon (2026-10-11)
- Depth resolves (2026-10-15)
- Resolving part of a target, vulkan4xenon milestone 27 (2026-10-17)

### [Constants, fetches and vertex input](hardware/constants-fetches-and-vertex-input.md)

Shader and float constants, fetch constants, serialized fetches, indexed draws, vertex input.

- Fetch constants go in whole groups (2026-10-10)
- Shader constants: partial writes hang the GPU, libxenon's whole blocks don't (2026-10-10)
- Shader constants, milestone 11 (2026-10-10)
- Indexed draws and topologies, milestone 12 (2026-10-10)
- Vertex input, milestone 17 (2026-10-11)
- Float constants go in groups of 4 (2026-10-11)
- Fewer dwords a draw, milestone 19 (2026-10-11)
- Constants loaded from memory go in groups of 4 too (2026-10-11)
- Constants loaded from memory, for titles and vulkan4xenon (2026-10-11)
- Serialized fetches (2026-10-15)
- A fifth vertex fetch (2026-10-16)

### [Textures and formats](hardware/textures-and-formats.md)

Textured quads, mips, formats, 32-bit float textures, uploads, anisotropic filtering, LODs, cube and 3D textures.

- A textured quad, milestone 7 (2026-10-10)
- Linear and tiled textures side by side (2026-10-10)
- A small texture's mips share its base's tail (2026-10-10)
- Sampling and mipmaps, milestone 15 (2026-10-10)
- Texture formats, milestone 16 (2026-10-11)
- Textures in memory the caller owns, and byte-order RGBA (2026-10-11)
- 32-bit float textures, milestone 28 (2026-10-13)
- A 2x1 texture's tail (2026-10-13)
- Uploads in runs, and channel swizzles, milestone 29 (2026-10-13)
- Anisotropic filtering, milestone 33 (2026-10-13)
- Texture and vertex formats, vulkan4xenon milestone 20 (2026-10-16)
- LODs, facing and vertex textures, vulkan4xenon milestone 22 (2026-10-16)
- Cube and 3D textures and the rest of addressing, vulkan4xenon milestone 23 (2026-10-16)
- A small base with packed mips off, vulkan4xenon milestone 31 (2026-10-21)

### [Depth, raster state and render targets](hardware/depth-raster-and-targets.md)

Depth and stencil, raster and blend state, hierarchical depth, depth clamp, float and 10-bit targets.

- Depth and stencil, milestone 13 (2026-10-10)
- Raster and blend state, milestone 14 (2026-10-10)
- Triangle fans, and raster facts through vulkan4xenon (2026-10-11)
- Hierarchical depth, milestone 30 (2026-10-13)
- A pixel shader's depth, vulkan4xenon milestone 18's step 3 (2026-10-16)
- Blend constants, vulkan4xenon milestone 19's step 3 (2026-10-16)
- Float, 10-bit and 64-bit targets and four at once, vulkan4xenon milestone 25 (2026-10-16)
- Raster state, vulkan4xenon milestone 26 (2026-10-16)
- The pass after a depth clear, milestone 49 (2026-10-20)
- Depth clamp, milestone 61 (2026-10-22)
- Hierarchical depth on surfaces narrower than their pitch, milestone 67 (2026-10-27)

### [Tiling and multisampling](hardware/tiling-and-multisampling.md)

Predicated tiling, passes past eDRAM, multisampled targets, alpha to coverage, multisampling's cost.

- Multisampled targets, milestone 32 (2026-10-13)
- Milestones 33 and 34 on top of milestone 32 (2026-10-13)
- Tiling's registers and packets, milestone 44 step 1 (2026-10-17)
- Tiled passes at one sample, milestone 44 step 2 (2026-10-17)
- Render passes past eDRAM in the layer, milestone 44 (2026-10-18)
- Multisampled formats and targets, milestone 44 step 3 (2026-10-20)
- Alpha to coverage, milestone 44 step 4 (2026-10-20)
- A band's depth clear goes on a colour resolve, milestone 44 step 5 (2026-10-20)
- Multisampling's cost, and Dusklight at 2 and 4 samples, milestone 44 step 5 (2026-10-20)

### [Fences, queries and fill rates](hardware/fences-queries-and-fill-rates.md)

The GPU's clock, fence waits, occlusion queries and events, the pixel and texel rates.

- A clock the GPU and the CPU both read (2026-10-13)
- Looking at a fence costs the GPU (2026-10-13)
- Fence waits, and drawing after a resolve, milestone 34 (2026-10-13)
- The pixel rate, milestone 31 (2026-10-13)
- Milestones 30 to 35 together, and fence waits that sleep again (2026-10-14)
- The texel rate, milestone 36 (2026-10-14)
- Queries and events, vulkan4xenon milestone 19's step 6 (2026-10-16)
- Occlusion queries, vulkan4xenon milestone 28 (2026-10-17)

### [The cost of a draw](hardware/draw-cost.md)

What a draw costs the CPU and the GPU, and recorded command buffers.

- Recorded command buffers, milestone 18 (2026-10-11)
- The cost of a draw (2026-10-15)
- The cost of a draw, milestone 38 (2026-10-15)
- The GPU's cost of a draw (2026-10-15)
- The GPU's cost of a draw, milestone 39 (2026-10-15)

### [Shader registers and a0](hardware/shader-registers-and-a0.md)

Pixel shaders past 16 registers, reads at a0, microcode pages, slow fetches across execs.

- Pixel shaders past 16 registers, milestone 24 (2026-10-12)
- Reads at a0, and the pixel position (2026-10-12)
- Shaders' microcode in shared pages, milestone 25 (2026-10-12)
- a0 doesn't survive an alloc (2026-10-17)
- a0 through fetch grouping (2026-10-17)
- a0 and the predicate's execs (2026-10-17)
- Slow fetches across execs (2026-10-17)

### [xost's compilers and HLSL](hardware/xost-compilers-and-hlsl.md)

xost's code quality, the scalar unit, glslang and xost's compiler on the console, shaders compiled as a game asks, HLSL.

- glslang on the console (2026-10-14)
- Containers name xost as their creator (2026-10-14)
- xost's compiler in C on the console (2026-10-14)
- Shaders compiled as the game asks (2026-10-14)
- xost's code quality, milestone 45 (2026-10-17)
- The scalar unit's constant forms, milestone 48 step 5 (2026-10-19)
- Exports through the scalar unit, milestone 48 step 7 (2026-10-20)
- HLSL on the console, milestone 50 (2026-10-20)

### [Loops, branches and instancing](hardware/loops-and-instancing.md)

Hardware loops and their breaks, nesting, samples in a pass, branches, instancing and long strips.

- Branches, vulkan4xenon milestone 21 (2026-10-16)
- Instances and long strips, vulkan4xenon milestone 24 (2026-10-16)
- Loops on the console, milestone 46 step 1 (2026-10-18)
- Breaks and continues on data in unrolled loops, milestone 46 step 2 (2026-10-18)
- Breaks and continues on data in hardware loops, milestone 46 step 3 (2026-10-18)
- Loops whose count is data, milestone 46 step 4 (2026-10-18)
- Nested loops, milestone 46 step 5 (2026-10-18)
- A block loop's passes from its start and step, milestone 46 (2026-10-18)
- Samples in a loop's pass, milestone 46 step 6 (2026-10-18)
- Loops through the layer, milestone 46 step 7 (2026-10-18)
- Instancing on the console, milestone 47 step 1 (2026-10-18)
- Instanced vertex shaders in xost, milestone 47 step 2 (2026-10-18)
- Instanced draws in xsdk, milestone 47 step 3 (2026-10-18)
- Instanced draws through the layer, milestone 47 step 4 (2026-10-19)
- Instancing measured, milestone 47 step 5 (2026-10-19)

### [The console's calling convention and Dusklight](hardware/calling-convention-and-dusklight.md)

GCC against MSVC, the calling convention register by register, the switch to it, floats at any address, Dusklight's first runs.

- Calls between xsdk's GCC and the console's MSVC (2026-10-11)
- The kernel's calls into a title keep its registers (2026-10-11)
- The console's calling convention, register by register (2026-10-12)
- Calls between GCC and MSVC, with GCC calling as MSVC does (2026-10-12)
- Dusklight's first step on the console's calling convention (2026-10-12)
- The switch to the console's calling convention (2026-10-12)
- Dusklight runs up to the disc (2026-10-12)
- Dusklight runs the title scene (2026-10-12)
- Floats at any address, milestone 23 (2026-10-12)

### [CPU: copies, streams and compiled code](hardware/cpu-copies-and-compiled-code.md)

Write-combined streams, copies, the SDK's memcpy, byte-reversed loads, loop unrolling, counted loops.

- Sleeps, write speeds, and a set-up that wouldn't run from a cached stream (2026-10-11)
- A write-combined stream ran its first segment and hung on the next (2026-10-11)
- Segments on 128-byte lines run, and the waiting is gone (2026-10-11)
- Every test passes on the stream (2026-10-11)
- Copies into write-combined and cached memory (2026-10-11)
- The SDK's memcpy, milestone 20 (2026-10-11)
- Loop unrolling, milestone 35 (2026-10-13)
- Counted loops end in bdnz, milestone 52 (2026-10-19)
- Byte-reversed loads and stores cost what plain ones do (2026-10-23)

### [Ports: Fast3D and Starship](hardware/ports-fast3d-and-starship.md)

Milestones 61 and 64: Fast3D draws, Starship's audio, assets and saves, Torch.

- Vertices written after an invalidate, milestone 61 (2026-10-22)
- Cached vertex pointers below 1 MB, milestone 61 (2026-10-22)
- Starship's audio follows its updates, milestone 61 (2026-10-25)
- A Fast3D draw's parts, milestone 61 (2026-10-25)
- Corneria at the game's own 30, milestone 61 (2026-10-25)
- The map at 30: recording only what's replayed, milestone 61 (2026-10-25)
- Starship's assets from memory, milestone 61 (2026-10-25)
- Starship's saves, milestone 61 (2026-10-25)
- Torch on the console, milestone 64 (2026-10-25)
- Starship's first run, milestone 64 (2026-10-25)
- Text in two colours drew whole (2026-12-07)
