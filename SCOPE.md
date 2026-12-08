# Xbox 360 SDK: scope of the SDK layer and the Xenos GPU layer

**Goal.** A from-scratch Xbox 360 homebrew SDK that builds `.xex` executables that the retail kernel and dashboard
launch, on a modded console (RGH/JTAG). On top of it comes a GPU layer that drives Xenos directly. A Vulkan
translation layer comes later and is out of this scope. So are games.

**Constraints.**
- No Microsoft tooling and no leaked SDK material.
- No OpenXeChain.
- Public reverse-engineering, mainly the Xenia emulator's source, is the reference, and every fact below cites it.

**Sources.**
- **Xenia.** Xenia's own copy is in `xenos-toolchain.zip` under `xenos-toolchain/reference/xenia` (commit `95a5c3e`).
  It's cited below as `xenia:<path>:<line>`, paths relative to `reference/xenia/`.
- **libxenon.** Its copy is in the same zip, cited as `libxenon:<path>:<line>`, relative to
  `reference/libxenon/libxenon/`.
- **The user's toolchain** is cited as `xost:<path>:<line>`, relative to `xenos-toolchain/`. It's been part of xsdk since
  2026-10-14; its commits before then are cited by the hashes of its own repository, xenosworks/xenos-toolchain.
- **Unverified.** Where something isn't settled by these sources, it's marked unverified.

## 1. What already exists: the user's shader toolchain ("xost")

- **What it is:** an open shader toolchain for Xenos with no Microsoft tooling, verified on a real RGH console through
  libxenon (xost:README.md:6-8, 32-41).
- **Its parts** (xost:README.md:48-78, docs/HANDOFF.md:9-24):
  - `xdis`, a microcode disassembler. Its ISA tables are transcribed from Xenia's `ucode.h` under BSD-3.
  - `xasm`, encoders, a program builder, and a 16-register allocator.
  - `xsc`, a GLSL to SPIR-V to Xenos compiler. It handles loops, branch-free if/else and about 35 builtins
    (xost:docs/xsc.md:17-74).
  - `xcomb`, a C99 combiner generator that runs on the console.
- **Its output** is libxenon's shader container, which `Xe_LoadShaderFromMemory` loads (xost:docs/container.md:1-37).
  The container's shader record carries the values for `SQ_PROGRAM_CNTL` and `SQ_CONTEXT_MISC`
  (xost:docs/container.md:34-35). Vertex shaders contain template vertex fetches that libxenon patches at load time
  to the live vertex format (xost:docs/container.md:48-55).
- **Still open:**
  - Some ISA features are unproven on hardware: boolean constants, scalar co-issue, predication, ubyte4 vertex formats,
    depth export and multiple render targets (xost:README.md:89-91).
  - Its licence is xsdk's, MIT (LICENSE), chosen by the user on 2026-10-15.
  - The test corpus is XDK compiler output of disputed provenance; the toolchain only reads it, as test vectors
    (xost:docs/license-audit.md:89-133).
- **What changes for a dashboard `.xex`:** nothing in the shader path; Xenos runs the same microcode however the
  program was launched. What libxenon did around it must now be done by the SDK's own GPU layer (section 3):
  - loading the container;
  - patching the vertex fetches;
  - setting the program-control registers.

## 2. The SDK layer

The text is in [docs/scope/sdk-layer.md](docs/scope/sdk-layer.md); the numbers below are its subsections, and the
rest of this repository cites them as "SCOPE.md section 2.x".

- 2.1 Toolchain
- 2.2 The executable: XEX2
- 2.3 Imports by ordinal
- 2.4 Runtime and startup
- 2.5 The C++23 runtime
- 2.6 Deploying and testing

## 3. The Xenos GPU layer

The text is in [docs/scope/gpu-layer.md](docs/scope/gpu-layer.md); the numbers below are its subsections.

- 3.1 How a title drives Xenos under the retail kernel
- 3.2 The command processor microcode: a decision for the user
- 3.3 Packets
- 3.4 Render targets, eDRAM and resolves
- 3.5 Textures, vertices and constants
- 3.6 Shaders under the SDK

## 4. Milestones

Each is proven on the user's console, as xost's milestones were. Milestones 1 to 35 are written out in the three
files below; from 36 on, each has a file of its own in docs/scope/, listed after them.

**Milestones 1 to 10:** [docs/scope/milestones-01-10.md](docs/scope/milestones-01-10.md)

1. A `.xex` that runs from the dashboard.
2. The runtime.
3. The C++23 runtime
4. The command processor.
5. A cleared screen.
6. A triangle.
7. A textured quad.
8. Render to texture.
9. Frame pacing.
10. 720p

**Milestones 11 to 21:** [docs/scope/milestones-11-21.md](docs/scope/milestones-11-21.md)

11. Shader constants.
12. Indexed draws and topologies.
13. Depth and stencil.
14. Raster and blend state.
15. Sampling and mipmaps.
16. Texture formats.
17. Vertex input.
18. Recorded command buffers.
19. Draw throughput.
20. Memory copies.
21. The platform for Dusklight.

**Milestones 22 to 35:** [docs/scope/milestones-22-35.md](docs/scope/milestones-22-35.md)

22. The console's calling convention.
23. Floating point at any address.
24. Pixel shaders past 16 registers.
25. Shaders' microcode shares pages.
26. Threads on all six hardware threads.
27. The log, read while the title runs.
28. 32-bit float textures.
29. Uploads in runs, and channel swizzles.
30. Hierarchical depth.
31. The pixel rate.
32. Multisampled targets.
33. Anisotropic filtering.
34. Fence waits, and drawing after a resolve.
35. Loop unrolling.

36. **The texel rate.** Agreed and done on 2026-10-14: docs/scope/36-texel-rate.md (HARDWARE.md, "The texel rate,
    milestone 36").

37. **The Guide.** Agreed and done on 2026-10-15: docs/scope/37-guide.md (HARDWARE.md, "The Guide, milestone 37").

38. **The cost of a draw.** Agreed and done on 2026-10-15: docs/scope/38-draw-cost.md (HARDWARE.md, "The cost of a
    draw, milestone 38").

39. **The GPU's cost of a draw.** Agreed and done on 2026-10-15: docs/scope/39-gpu-draw-cost.md (HARDWARE.md, "The
    GPU's cost of a draw, milestone 39").

40. **Catching faults.** Agreed on 2026-10-15: docs/scope/40-fault-handler.md, the first of the gaps docs/PARITY.md
    ranks. Paused the same day after its probe (HARDWARE.md, "How the kernel hands a title its faults, milestone
    40's probe").

41. **Docs and samples.** Proposed on 2026-10-15; brought up to date, agreed and done on 2026-10-19:
    docs/scope/41-docs-and-samples.md (results/2026-10-19-milestone-41/).

42. **Render target formats.** Proposed on 2026-10-15, not yet agreed: docs/scope/42-target-formats.md, the first
    of three toward HDR and deferred rendering, before multiple render targets (43) and predicated tiling (44).

44. **Predicated tiling and multisampling.** Agreed on 2026-10-17 and done on 2026-10-20:
    docs/scope/44-tiling-and-msaa.md, in two parts. Tiling at one sample came first of the three toward D3D9 parity
    scoped that day; multisampling last, after 46 and 47 (results/2026-10-17-milestone-44-step-1, -step-2,
    results/2026-10-20-milestone-44-step-3, -step-4, -step-5; HARDWARE.md, from "Tiling's registers and packets,
    milestone 44 step 1" to "Multisampling's cost, and Dusklight at 2 and 4 samples, milestone 44 step 5").

45. **xost's code quality.** Agreed and done on 2026-10-17: docs/scope/45-xost-code-quality.md (HARDWARE.md, "xost's
    code quality, milestone 45").

46. **Loops in shaders.** Agreed on 2026-10-17 and done on 2026-10-18: docs/scope/46-loops.md, after 44's first part
    (HARDWARE.md, from "Loops on the console, milestone 46 step 1" to "Loops through the layer, milestone 46 step 7").

47. **Instancing.** Agreed on 2026-10-17 and done on 2026-10-19: docs/scope/47-instancing.md, after 46 (HARDWARE.md,
    from "Instancing on the console, milestone 47 step 1" to "Instancing measured, milestone 47 step 5").

48. **xost's code quality, second part.** Agreed on 2026-10-19 and done on 2026-10-20:
    docs/scope/48-xost-code-quality-2.md, alongside vulkan4xenon's milestone 29, then 49, then 44's second part
    (results/2026-10-19-milestone-48/; HARDWARE.md, "The scalar unit's constant forms, milestone 48 step 5" and
    "Exports through the scalar unit, milestone 48 step 7").

49. **The pass after a depth clear.** Agreed on 2026-10-19 and done on 2026-10-20: docs/scope/49-hiz-clear-pass.md,
    worth about 29 us a frame, now 1 (results/2026-10-20-milestone-49/; HARDWARE.md, "The pass after a depth clear,
    milestone 49"). vulkan4xenon's submit, the third cost measured that day, is vulkan4xenon's milestone 29
    (vulkan4xenon:docs/ROADMAP.md).

50. **HLSL.** Agreed on 2026-10-19 and done on 2026-10-20: docs/scope/50-hlsl.md, after 48, as both change xost
    (results/2026-10-20-milestone-50/; HARDWARE.md, "HLSL on the console, milestone 50"). glslang-xenon carries
    HLSL's `fmod` and D3D9's `b#` and `i#`.

51. **Saves, profiles and XAM's asynchronous calls.** Agreed on 2026-10-19 and done on 2026-10-20:
    docs/scope/51-saves-and-profiles.md (results/2026-10-19-milestone-51/; HARDWARE.md, "XAM's saves, profiles and
    asynchronous calls, milestone 51").

52. **Compiled CPU code.** Agreed and done on 2026-10-19: docs/scope/52-compiled-cpu-code.md (HARDWARE.md, "Counted
    loops end in bdnz, milestone 52"; what atomics cost in docs/GUIDE.md, "Threads and where they run").

53. **The log over the network.** Agreed and done on 2026-10-20: docs/scope/53-network-log.md, the gap docs/PARITY.md
    ranks after the crash handler, which comes last (results/2026-10-20-milestone-53/; HARDWARE.md, "The log over the
    network, milestone 53").

54. **What porters hit first, files and the system.** Agreed and done on 2026-10-20:
    docs/scope/54-porters-files-and-system.md, the next gap docs/PARITY.md ranks: file calls that don't link, drive
    names, the console's time zone and language, Xbox Home, and letterboxing on 4:3 (results/2026-10-20-milestone-54/;
    HARDWARE.md, "Drives, time zones and Xbox Home, milestone 54").

55. **Windows-style threading and memory.** Agreed on 2026-10-20 and done on 2026-10-21:
    docs/scope/55-windows-threads-and-memory.md, the next gap docs/PARITY.md ranks. Waits on several objects, event
    resets and pulses, owned mutexes, waitable timers and lock-free lists as raw kernel exports; thread priorities, on
    by default, and moving another thread; POSIX semaphores; `mmap`, `munmap`, `mprotect` and a heap that gives its top
    back; and a console probe of whether a title can run code it wrote, each case that may hang the console run only
    with the user's go-ahead. APCs and I/O completion ports left out (results/2026-10-21-milestone-55-acceptance/;
    HARDWARE.md, "M55 acceptance").

56. **A homebrew store's networking.** Agreed on 2026-10-20 and done on 2026-10-21: docs/scope/56-store-networking.md,
    after 54, whose `fsync` and drive names a download uses. What a store needs to list, download and start software: an
    HTTP and HTTPS client, libcurl on xsdk's sockets and mbedtls-xenon in xenosworks/curl-xenon; JSON through cJSON; the
    link status and the console's address; socket timeouts, linger and XAM's socket limits; a measured download rate,
    and downloads written to a part file and renamed into place; and launching another `.xex` with launch data and
    arguments, and being launched back. Launching is tested by a round trip of two titles, no sample store comes with
    it, and the checks use public hosts too. Xbox Live stays out (results/2026-10-21-milestone-56-acceptance/;
    HARDWARE.md, "Milestone 56 on the console").

57. **Text and UI.** Agreed and done on 2026-10-21: docs/scope/57-text-and-ui.md, for debug overlays and homebrew menus.
    Text from xsdk's own calls, X11's public-domain 10x20 bitmap font alone in a glyph atlas drawn through the GPU
    layer; then Dear ImGui through a backend on the GPU layer in a fork, xenosworks/imgui-xenon, driven by the
    controller, its text fields through XAM's keyboard. An overlay of xsdk's own, physical keyboards and ImGui through
    vulkan4xenon left out (results/2026-10-21-milestone-57/; HARDWARE.md, "Milestone 57 on the console").

58. **Audio.** Agreed and done on 2026-10-21: docs/scope/58-audio.md, the agreed "a mixer on the render driver (port
    FAudio), then XMA decoding in hardware". First, Dusklight's crackling measured on the console with nobody listening,
    and fixed where the numbers point. Then an xsdk audio API that feeds the render driver from a title's thread that
    blocks rather than polls, at least 8 frames queued ahead, and counts the frames it misses; SDL-xenon on it; FAudio
    ported in xenosworks/FAudio-xenon, on its own SDL3 layer over SDL-xenon; and the speaker configuration. XMA is a
    milestone of its own, later, as no public encoder makes the data to test it without Microsoft's tools
    (results/2026-10-21-milestone-58/acceptance/; HARDWARE.md, "Milestone 58 on the console").

61. **Fast3D on the GPU layer.** Agreed on 2026-10-22: docs/scope/61-fast3d.md. A Fast3D backend for libultraship on
    xsdk's GPU layer, in xenosworks/libultraship-xenon, brought up on Starship in xenosworks/starship-xenon, so a
    libultraship game pays the GPU layer's cost for a draw rather than vulkan4xenon's; and a depth clamp setting in
    xsdk's raster state, which Fast3D turns on.

**Networking**, a scope of its own rather than a numbered milestone: sockets, and TLS 1.2 in the title's own code.
Agreed and done on 2026-10-14: docs/scope/networking.md.

**Compiling shaders on the console**, a scope of its own: programs a pack doesn't hold compiled the first time a game
asks for them, through glslang and xost's compiler in C, both on the console. Agreed in outline on 2026-10-14:
docs/scope/shader-compiling.md.

**A 1920x1080 display mode**, a scope of its own: `XSDK_DISPLAY_1080P`, shown one to one on a 1080p widescreen output.
Agreed on 2026-12-08, after tests/probe_1080p.c (HARDWARE.md, "A 1920x1080 front buffer shows one to one").

**Waiting for a use** (CODE_GUIDELINES.md 1.2), each a milestone when something running on xsdk needs it, or, since
2026-10-15, as XDK parity with a test that exercises all of it on the console: render targets of 64 bits a pixel and
resolves into other formats (Xenia's ColorRenderTargetFormat); 128-bit textures (`k_32_32_32_32_FLOAT`); clearing eDRAM
without a copy; memory export from shaders, which xost doesn't emit. The CPU's atomic increments cost what GCC's
sequentially consistent default asks, a full barrier each side; xsdk's own locks are the kernel's critical sections and
its atomics ask only the ordering they need, so there's nothing to change in xsdk.

## 5. Questions for the user first

1. **The GCC:** its version (C++23 needs 13 or later for most of it), target triple, ABI and code model, its C
   library and libstdc++ configuration (threads, TLS model), and whether it produces code the retail kernel's ABI
   accepts (sections 2.1, 2.5).
2. **The console:** RGH or JTAG, its kernel and dashboard version, and which XEX checks it is known to skip.
3. **Deploying and logging:** how they get a `.xex` onto the console, launch it, and read a log today.
4. **The microcode:** their preference among the three options in section 3.2.
5. **xost's licence,** and whether the SDK should share it: MIT for both, the user's choice on 2026-10-15 (LICENSE,
   THIRD_PARTY_NOTICES.md).

## 6. Risks

- **The command processor microcode (section 3.2).** If neither run-time option works, the SDK either ships firmware
  of disputed provenance or can't initialise the GPU itself.
- **The retail `Vd*` setup sequence** is only partly documented; Xenia stubs several calls (section 3.1). Milestones 4
  and 5 discover it empirically, and a wrong sequence may hang the console.
- **What the kernel enforces on a XEX** varies by kernel patch (section 2.2). Milestone 1 settles it for the user's
  console only.
- **Silent GPU hangs.** Bad shaders (the 16-register ceiling) and bad packets hang without errors. Every GPU milestone
  needs the smallest possible step between hardware tests.
- **The ABI details** in section 2.1 are unverified, and a mismatch shows up as crashes in kernel calls.
- **C++ exceptions** depend on libgcc's unwinder working under the kernel's own exception handling, which is
  unverified (section 2.5). If it doesn't, the SDK ships `-fno-exceptions` until it's solved.

## 7. References

All are inside `xenos-toolchain.zip`.

**Xenia** (BSD-3), `reference/xenia`, commit `95a5c3e`:
- `src/xenia/kernel/util/xex2_info.h`: XEX2 headers, optional header keys, security info, import libraries, TLS.
- `src/xenia/cpu/xex_module.cc`: PE checks inside the XEX, import records and thunks.
- `third_party/pe/pe_image.h`: PE constants (subsystem, machine).
- `src/xenia/kernel/xboxkrnl/xboxkrnl_table.inc`, `src/xenia/kernel/xam/xam_table.inc`: export ordinals.
- `src/xenia/kernel/xboxkrnl/xboxkrnl_video.cc`, `xboxkrnl_memory.cc`, `xboxkrnl_audio.cc`: the kernel's video,
  memory and audio exports.
- `src/xenia/gpu/graphics_system.cc`: the GPU register window and `CP_RB_WPTR`.
- `src/xenia/gpu/xenos.h`: PM4 opcodes, packet builders, fetch constants, texture formats.
- `src/xenia/gpu/register_table.inc`: register numbers.
- `src/xenia/gpu/command_processor.cc`: packet semantics, including `IM_LOAD`.
- `src/xenia/gpu/draw_util.h`: resolves. `src/xenia/gpu/texture_address.h`: tiling. `src/xenia/gpu/ucode.h`: the
  shader ISA.

**libxenon** (BSD-3), `reference/libxenon/libxenon`:
- `drivers/xenos/xe.c`: bare-metal CP setup and microcode load, and the shader container loader.
- `drivers/xenos/ucode.c`: the embedded CP microcode.

**libxenon's toolchain script:** `reference/libxenon/toolchain/build-xenon-toolchain`.

**xost** (the user's): `README.md`, `ROADMAP.md`, `docs/xsc.md`, `docs/container.md`, `docs/HANDOFF.md`,
`docs/license-audit.md`.
