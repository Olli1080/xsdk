# `docs/HARDWARE.md`: where each topic is

[docs/HARDWARE.md](../../docs/HARDWARE.md) is **5,447 lines, 218 sections** (counted 2026-12-06), one section per console result,
in the order the results came in, each with a date. It is the project's record of what the retail kernel and the RGH console
actually did. **Do not summarise or copy it; search it.** This index groups the sections by topic, with the starting line
numbers at the time of writing. The file grows at the end and lines move: find a section with
`Select-String -Path docs\HARDWARE.md -Pattern '^## <title words>'`.

Reading rules: the console beats Xenia and beats earlier sections; a later section may overturn an earlier one
(for example "The packed clear shows red" follows "A resolve keeps colours"). Read to the end of a topic's run of sections.
Entries cite `results/<date>-<name>/` for logs.

| Topic | Starts at (line) | Sections' titles begin with |
|---|---|---|
| **Loader, XEX, first runtime** | 5 | XEX loading; XEX checks the kernel enforces; Runtime; Runtime, milestone 2; C++23 runtime, milestone 3 (to 108) |
| **Command processor, ring, engines** (milestone 4) | 109 | Command processor at title start; A ring without VdInitializeEngines; XAM's D3D device shares the command processor; A title's interrupt callback; Aurora takes the GPU; VdInitializeEngines without microcode; Giving the GPU back; An EVENT_WRITE fence; The command processor, milestone 4 (to 344) |
| **VdSwap, display, the title's buffer on screen** | 345 | VdSwap writes only a fence; Logs cut off; The kernel doesn't flip on VdSwap; The display takes a title's surface; VdSetDisplayMode; How XAM switches the display; What XAM writes to show the Guide; A title's buffer on screen (to 480) |
| **Resolves and eDRAM** | 481 | A first resolve; The resolve's tile map; Only the third resolve writes; libxenon's set-up makes the resolves work; The SDK resolves every frame (to 568) |
| **Cleared screen (M5), triangle (M6), quad (M7), render to texture (M8)** | 569 | A cleared screen; A resolve keeps colours; The first triangle draws nothing; Fetch constants go in whole groups; The triangle draws; Resolves without draws miss the last pixel; A resolve needs multisampling off; A textured quad; Linear and tiled textures; Render to texture (to 786) |
| **Frame pacing (M9)** | 787 | The vblank callback; The pacing modes pace; Whole-page invalidates; Ten minutes of paced frames; Frame pacing, milestone 9 (to 858) |
| **720p and the display scaler (M10)** | 859 | The console outputs 1920 pixels wide; Scaling 1280x720 by hand; The kernel's scaler packets; What AMD's code says about the scaler; The built-in 2-tap filter; 720p ... (to 1077) |
| **GPU state milestones 11 to 18** | 1078 | Shader constants (11); Indexed draws and topologies (12); Depth and stencil (13); Raster and blend state (14); A small texture's mips; Sampling and mipmaps (15); Texture formats (16); Vertex input (17); Recorded command buffers (18) (to 1351) |
| **Splash, uploads, results from vulkan4xenon's first uses** | 1352 | The splash stays up; Textures in memory the caller owns; Triangle fans; Placed targets; Sleeps, write speeds (to 1437) |
| **Write-combined streams, copies, throughput (M19, M20)** | 1438 | A write-combined stream ran its first segment and hung; Segments on 128-byte lines; Copies into write-combined and cached memory; The SDK's memcpy, milestone 20; Float constants go in groups of 4; Fewer dwords a draw, milestone 19; Constants loaded from memory (to 1612) |
| **The calling convention, kernel entry, clocks (M22)** | 1613 | Calls between xsdk's GCC and the console's MSVC; The kernel's calls into a title keep its registers; The time base runs at 49.875 MHz; SDL's drivers and the fixed clocks; The console's calling convention, register by register; What the kernel leaves a title; The heap reserves the title's free memory; Dusklight's first step; The switch to the console's calling convention; Dusklight runs up to the disc / the title scene (to 1932) |
| **Floats, shaders' limits, threads, textures (M23 to M29)** | 1933 | Floats at any address (23); Pixel shaders past 16 registers (24); Each title's log is named after its .xex; Reads at a0; Shaders' microcode in shared pages (25); Threads on all six hardware threads (26); The log, read while it's open (27); 32-bit float textures (28); Uploads in runs, and channel swizzles (29) (to 2159) |
| **Multisampling, anisotropy, fences, pixel rate, unrolling, hierarchical depth (M30 to M35)** | 2160 | Multisampled targets (32); Anisotropic filtering (33); A clock the GPU and the CPU both read; Looking at a fence costs the GPU; Fence waits, and drawing after a resolve (34); The pixel rate (31); Loop unrolling (35); Hierarchical depth (30); Milestones 30 to 35 together (to 2594) |
| **Sockets, LR, TLS** | 2595 | Sockets reach the LAN and the internet when marked insecure; Sockets in xsdk; **The console keeps only LR's low word across an interrupt**; TLS 1.2 through Mbed TLS (to 2724) |
| **Texel rate (M36); xost, glslang and shader compiling on the console** | 2725 | The texel rate; glslang on the console; Containers name xost as their creator; xost's compiler in C on the console; Files renamed on the console; Shaders compiled as the game asks (to 2912) |
| **Fetches, depth resolves, the Guide (M37), draw cost (M38, M39), faults (M40)** | 2913 | Serialized fetches; Depth resolves; The Guide shows through VdSwap; The Guide, milestone 37; The cost of a draw (38); The GPU's cost of a draw (39); How the kernel hands a title its faults (to 3319) |
| **Facts found through vulkan4xenon's milestones 18 to 28** | 3320 | A pixel shader's depth; A fifth vertex fetch; Blend constants; Queries and events; Texture and vertex formats; Branches; LODs, facing and vertex textures; Cube and 3D; Instances and long strips; Float, 10-bit and 64-bit targets; Raster state; Resolving part of a target; Occlusion queries (to 3637) |
| **`a0`, predication, xost quality (M45), slow fetches, FAT32 listing** | 3638 | a0 doesn't survive an alloc; a0 through fetch grouping; a0 and the predicate's execs; xost's code quality; Slow fetches across execs; Listing a folder on a FAT32 USB stick |
| **Tiling and multisample passes (M44)** | 3917 | Tiling's registers and packets; Tiled passes at one sample; Render passes past eDRAM in the layer (3917-4019); later parts at 4500-4609 |
| **Loops (M46), instancing (M47)** | 4020 | Loops on the console (steps 1 to 7); Instancing on the console (steps 1 to 5) (to 4352) |
| **Scalar unit (M48), compiled loops (M52), saves and profiles (M51), depth-clear pass (M49)** | 4353 | The scalar unit's constant forms; Counted loops end in bdnz; XAM's saves, profiles and asynchronous calls; Exports through the scalar unit; The pass after a depth clear (to 4499) |
| **MSAA formats, alpha to coverage, HLSL (M50), network log (M53)** | 4500 | Multisampled formats and targets; Alpha to coverage; HLSL on the console; A band's depth clear; Multisampling's cost; The log over the network (to 4620) |
| **Drives, time zones, Xbox Home, letterbox (M54)** | 4621 | Drives, time zones and Xbox Home; Letterboxing (to 4702) |
| **Windows-style threads and memory (M55)** | 4703 | Windows-style objects and executable image memory; M55 acceptance failures; M55 diagnostics v2, v3; M55 acceptance (to 4845) |
| **Store networking (M56), text (M57), audio (M58)** | 4846 | XAM's sockets and loader; Milestone 56 on the console; Milestone 57 on the console; Audio's feeding; Milestone 58 on the console (to 4981) |
| **Later facts: packed mips, byte-reversed loads, the store (M63), Fast3D and Starship (M61, M64), HiZ pitch, FATX, malloc** | 4982 | A small base with packed mips off; Byte-reversed loads and stores; Zero runs in a .xex; A store's update and its downloads; The store's catalogue; Installing, updating and removing; Launching, and the store updating itself; Depth clamp (61); Vertices written after an invalidate; Cached vertex pointers below 1 MB; Starship's audio, assets, saves; Torch on the console; Starship's first run; Hierarchical depth on surfaces narrower than their pitch; FATX keeps no read-only attribute (70); newlib's large blocks go back to the kernel; malloc's blocks are 16-byte aligned (to 5447) |

## Notes

- Nothing from **milestones 69, 71 to 73, 77, 78 or 79** has a HARDWARE.md section yet (grep: none of those titles appear);
  their evidence is in their scope documents and `results/` folders.
- The four sections that agents quote most: "A ring without VdInitializeEngines" (volatile 32-bit stores into GPU memory),
  "The console keeps only LR's low word across an interrupt", "The time base runs at 49.875 MHz", "Calls between xsdk's GCC and
  the console's MSVC". CLAUDE.md and `docs/PITFALLS.md` cite them.
- `docs/PITFALLS.md` is the short, task-shaped version of the parts of this file that bite titles.
