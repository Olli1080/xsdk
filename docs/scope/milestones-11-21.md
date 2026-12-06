# Milestones 11 to 21

Split out of [SCOPE.md](../../SCOPE.md) section 4, unchanged: the milestone numbers stay, as other documents
cite them.

### GPU milestones before a Vulkan translation layer

Agreed after item 10, in this order, on 2026-10-10.

**Why these are needed.** The GPU layer's pipeline is fixed today:
- one 32-bit colour target, with no depth, blending or culling;
- non-indexed triangle lists from one stream of float vertices;
- point-sampled, clamped 32-bit textures with no mips;
- no way to set shader constants.

A Vulkan-style layer needs that state settable.

**The order** follows what such a layer would hit first. All eight come before the layer is scoped: 16 to 18 were to
run alongside its early work, and were moved ahead of it on 2026-10-11, after milestone 15.

**How state is built.** Each piece of state is a precomputed block of register writes, so a pipeline can build its
state once and apply it when bound. These are not more convenience calls (the GPU layer stays low-level, as agreed).

**When each is done.** On a clean hardware run of tests whose variants are distinguishable on a capture, and which fail
when broken on purpose.

11. **Shader constants.** Done when:
    - a title sets vertex and pixel shader float constants per draw (`SHADER_CONSTANT_000_X` from 0x4000,
      xenia:src/xenia/gpu/register_table.inc:648);
    - it sets boolean and loop constants (from 0x4900 and 0x4908, register_table.inc:2890, 2899);
    - a test draws several quads in one frame from the same shaders, each placed and coloured only by its constants,
      checked by pixel;
    - the test also takes one quad down a path chosen by a boolean constant, which xost hasn't proven on hardware
      (xost:README.md:89-91).
12. **Indexed draws and topologies.** Done when:
    - titles draw from 16- and 32-bit index buffers in memory (`PM4_DRAW_INDX` with `VGT_DMA_BASE` and `VGT_DMA_SIZE`,
      xenia:src/xenia/gpu/command_processor.cc:1401-1415, register_table.inc:531-532; `IndexFormat`,
      xenia:src/xenia/gpu/xenos.h:209);
    - they draw triangle strips, line lists and strips, and point lists (`PrimitiveType`, xenos.h:44);
    - a test draws the same shape each way side by side, each in its own colour, checked by pixel.
13. **Depth and stencil.** Done when:
    - the target can carry a 24-bit depth, 8-bit stencil buffer in eDRAM (`RB_DEPTH_INFO`,
      xenia:src/xenia/gpu/registers.h:835; `DepthRenderTargetFormat`, xenos.h:367), cleared to a value;
    - depth test and write and the stencil test are set per draw (`RB_DEPTHCONTROL` and `RB_STENCILREFMASK`,
      registers.h:799-834);
    - a test draws overlapping shapes back to front and front to back, and a shape masked by stencil, checked by pixel;
    - the same draws with the depth test off fail the depth check.
14. **Raster and blend state.** Done when:
    - each of these is set per draw from a state block:
      - blend factors and operations (`RB_BLENDCONTROL0`, registers.h:780; `BlendFactor`, xenos.h:708);
      - the colour write mask (`RB_COLOR_MASK`, register_table.inc:505);
      - culling and front face (`PA_SU_SC_MODE_CNTL`, registers.h:456);
      - the scissor (`PA_SC_WINDOW_SCISSOR_TL` and `_BR`, registers.h:622);
      - the viewport (`PA_CL_VPORT_*` from 0x210F);
      - depth bias (`PA_SU_POLY_OFFSET_*` from 0x2380, register_table.inc:615);
    - a test draws one variant of each side by side, checked by pixel against values worked out on the CPU.
15. **Sampling and mipmaps.** Done when:
    - textures carry mip levels (the mip address and packed mips in the fetch constant, xenos.h:1184-1285);
    - samplers choose point or linear filtering for magnification, minification and mips (`TextureFilter`,
      xenos.h:131);
    - they choose wrap, mirror or clamp addressing (`ClampMode`, xenos.h:104);
    - a test draws the same quad under each setting side by side, each mip level its own colour, checked by pixel.

    Anisotropic filtering waits.
16. **Texture formats.** Done when:
    - textures upload and sample, linear and tiled, in DXT1, DXT2/3 and DXT4/5 (Vulkan's BC1 to BC3), 5-6-5, 4-4-4-4,
      1-5-5-5, 8, 8-8, 2-10-10-10 and 16-bit float (`TextureFormat`, xenos.h:450);
    - each format has its own endian swap;
    - a test shows one quad per format, each a distinct pattern, checked by pixel against a decode on the CPU.
17. **Vertex input.** Done when:
    - a draw takes several vertex streams with their own strides (vertex fetch constants, xenos.h:1113-1127);
    - attributes come in byte, short, normalised and half-float formats as well as float (`VertexFormat`, xenos.h:602),
      through the vertex-fetch patch;
    - a test draws one shape per format, each in its own colour, checked by pixel.

    Byte (ubyte4) formats are unproven on hardware (xost:README.md:89-91).
18. **Recorded command buffers.** Done when:
    - packets can be recorded into memory ahead of time and run from the ring with `PM4_INDIRECT_BUFFER` (section 3.3;
      command_processor.cc:731-733);
    - a buffer can run more than once, and several can run in a frame;
    - a test records a frame's draws once and replays them for many frames, paced, under milestone 9's checks.

**Left out of these, for when the layer needs them:**
- multiple render targets, unproven in xost;
- float render targets and multisampling;
- predicated tiling, for targets larger than eDRAM;
- cube and 3D textures, and anisotropic filtering;
- occlusion queries;
- depth resolves, and resolving part of a target.

### Draw throughput, after vulkan4xenon's benchmark

Agreed on 2026-10-11, after vulkan4xenon's milestone 5 measured the GPU layer on the console
(vulkan4xenon:results/2026-10-11-milestone-5/vkbench_run1.log).

**Why.** A cube drawn with a matrix and a tint cost 37.6 us through the GPU layer, and 4000 of them took 151 ms a
frame. The GPU finished each frame's last commands and its resolve 0.3 ms after the submit, so it sat idle; the CPU
waited for room in the ring.
- A draw writes 156 dwords: each constant write sends the whole block of 16 registers around it, and each indexed draw
  carries a coherency request. The 32 KB ring fills every 52 draws.
- Once full, the ring is kicked and the CPU sleeps in 1 ms steps, which come to about 2 ms on the console.
- libxenon records into a 4 MB buffer through the CPU's cache, flushes it, and kicks every 4 KB of it from the ring
  with `PM4_INDIRECT_BUFFER` (libxenon:drivers/xenos/xe.c:21-23, 52-75, 108-147). It invalidates the GPU's caches when
  the CPU unlocks a buffer, not at every draw (xe.c:750-761).

19. **Draw throughput.** In three steps, each run on the console:
    1. **Measure.** The ring counts what it writes, its kicks, its waits for room and the time they take, and a title
       reads them. vkbench logs them for each scene, with a 1 ms sleep timed and the CPU's write speed into
       write-combined memory against cached memory it then flushes.
    2. **Record ahead of the GPU.** Commands go into a large buffer, which the ring runs in segments with
       `PM4_INDIRECT_BUFFER` as they fill, as libxenon does, so the GPU works while the CPU records. When the GPU is
       behind, the CPU waits without 1 ms sleeps. Step 1's numbers choose between cached and write-combined memory.
    3. **Fewer dwords a draw.** Constants go in smaller groups than 16 registers, where the console takes them: each
       group size gets its own hardware test, as three float constants alone hung the GPU (src/gpu_constants.c).
       Coherency requests cover only memory the CPU wrote, which the title declares.

    Done when, on the console:
    - vkbench's `draws_1000` through the GPU layer fits a 60 Hz frame: draw and submit in under 16 ms, under 16 us a
      draw;
    - `draws_4000` is recorded, with the counters showing where its time goes;
    - xsdk_test and vulkan4xenon_test pass in full, and vkbench's two backends still draw the same pictures.

### Memory copies, after milestone 19

Agreed on 2026-10-11, after milestone 19's probes timed the CPU's writes on the console (docs/HARDWARE.md).

**Why.** newlib's `memcpy` wrote 1 MB into write-combined memory at 185 MB/s, where volatile 32-bit stores in order
wrote it at 3603 MB/s. As the toolchain builds it, its loop copies 16 bytes with four 32-bit loads and stores, the
stores scheduled out of order, and it copies data that isn't 4-byte aligned a byte at a time. Vertex streams and the
GPU layer's uploads go through it into write-combined memory, and so do Vulkan apps filling mapped memory.

20. **Memory copies.** In two steps, each run on the console:
    1. **Probe.** vkbench times 1 MB copied into write-combined memory with newlib's `memcpy`, in-order 32-bit stores,
       aligned 64-bit stores and VMX 128-bit stores, and between cached buffers with VMX and `dcbt`.
    2. **The SDK's own `memcpy` and `memmove`,** which titles link ahead of newlib's: stores in order, in the width step
       1 found fastest, and unaligned copies without a byte loop. No `dcbz`, which works only in cached memory, so they
       are safe on any memory.

    Done when, on the console:
    - `memcpy` writes write-combined memory at 3 GB/s or more;
    - vkbench's `stream_8000` draw time falls to match, from 5.5 ms;
    - xsdk_test, vulkan4xenon_test and vkbench pass in full.

### What Dusklight needs from the platform

Agreed on 2026-10-11 with vulkan4xenon's milestone 9, Dusklight on Aurora's null backend
(vulkan4xenon:docs/ROADMAP.md).

**Why.** Dusklight and encounter's Aurora build with CMake, and reach the console through SDL3, which gets an xsdk
platform for the port. What they need of the SDK beyond what it has:
- a way to build with CMake: Aurora and Dusklight are CMake projects, and the SDK builds titles only with its Makefile;
- a heap past 256 MB: the game asks for 280 MB of GameCube memory and ARAM before Aurora's pools
  (dusklight:src/m_Do/m_Do_main.cpp:705-706), and `sbrk` reserves 256 MB (src/sbrk.c);
- what SDL3's threads and the game's ask of pthreads beyond the SDK's today, settled as SDL's thread backend is built
  against it: stack sizes, priority and affinity, semaphores.

21. **The platform for Dusklight.** Each piece as the port reaches it, each with a test in xsdk_test:
    - **A CMake toolchain file** that builds and links a title as the Makefile does: `-fno-pic`, `-static`, `src/xsdk.ld`,
      `libxsdk.a` (and `crt0.o`, until milestone 22 retired it), and `elf2xex` after the link;
    - **the heap's reservation** sized from what the console leaves a title, measured first;
    - **the pthread pieces** SDL3 and the game use.

    Done when, on the console:
    - Dusklight's `.xex` built through the toolchain file starts, and reaches milestone 9's steps;
    - xsdk_test passes in full, with a test for each piece.
