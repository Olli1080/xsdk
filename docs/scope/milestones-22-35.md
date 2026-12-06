# Milestones 22 to 35

Split out of [SCOPE.md](../../SCOPE.md) section 4, unchanged: the milestone numbers stay, as other documents
cite them.

### The console's calling convention

Agreed on 2026-10-12, after the SDL3 port. The user chose on 2026-10-11 to keep GCC's struct layout, so code ported
meanwhile needn't change (TODO.md), and allowed the Xbox 360 SDK's compiler for the probe's MSVC half throughout.

**Why.** The kernel, XAM and any library built with the console's compiler call by MSVC's convention, and the SDK's
GCC by 32-bit SysV: on the console, 27 of 36 cases failed between them (docs/HARDWARE.md, "Calls between xsdk's GCC
and the console's MSVC"). The SDK keeps today's calls inside where they agree:
- the import stubs move arguments past the 8th into the kernel's slots;
- `XSDK_KERNEL_ENTRY` saves r14-r31 whole around the kernel's calls into a title;
- `-ffixed-v14` to `-ffixed-v19` keep GCC off vector registers the kernel's code keeps;
- `gen_imports.py` refuses the rest.

Two kernel callbacks run unwrapped all the same and lose r14-r31's high halves (src/present.c:57, src/gpu.c:107). A
GCC that calls as MSVC does lets an import take its natural declaration, and the kernel call a title's code directly.

**The convention,** as the console showed it, settled by step 1 (docs/HARDWARE.md, "Calls between xsdk's GCC and
the console's MSVC" and "The console's calling convention, register by register"):
- **Arguments:** one 8-byte slot each, r3 to r10, then the stack from 0x50(r1). The GPRs are counted apart from the
  slots: a struct of more than 8 bytes starts on a 16-byte boundary, an even slot, while its GPRs, and those of what
  follows, come from the GPR count, which that padding doesn't move (step 2, docs/HARDWARE.md).
  - A 32-bit value goes in its slot's low word, its high half carrying nothing: the receiver widens it.
  - 64-bit integers go whole.
  - `float` and `double` go in f1 to f13, each also taking a slot whose register is left alone; from the 14th, in
    their slots, a `float` as single precision in the low word.
  - Structs go as their bytes: 1, 2 and 4 bytes right-justified, other sizes from the first slot's high byte on.
- **Returns:** 64-bit integers, and structs of 1, 2, 4 and 8 bytes, in r3; `float` and `double` in f1; other structs
  through a pointer in r3, which comes back in r3.
- **Extension:** whoever receives a `char`, `short` or `int` widens it.
- **Varargs:** each in its own slot, doubles as their bits, also copied into f1 on by the caller. `va_list` is a
  pointer that walks the 8-byte slots; the callee spills the GPRs left into the slots after its named arguments,
  which are the 64 bytes at 0x10(r1) that its caller always leaves unless a padded struct came before.
- **Registers kept:** r14-r31 whole, f14-f31 and v14-v31 (and VMX128's v64-v127, which GCC can't reach); no CR field.
- **Frames:** LR goes at -8(r1) through r12, and saved registers go below the caller's r1 before `stwu`; nothing is kept
  at 4-15(r1). The 1348 bytes below r1 are the code's: the console's own writes there start below them.

Layout stays GCC's: `ms_struct` and `char16_t` where code shares structs or text with MSVC code.

**How.** An option in GCC's PowerPC backend, on the 32-bit target the SDK has, not a 64-bit one. Under
`-m32 -mpowerpc64` GCC already works in 8-byte words and keeps a `long long` in one register
(gcc:config/rs6000/rs6000.h:646, rs6000.cc:1837-1856); only the calling convention is 4 bytes wide. The option,
`-mcall-xsdk`, becomes the toolchain's default. It sits on the SysV ABI the target has (no TOC, r13 the processor
control region) and takes the paths GCC's AIX ABI already has for one slot per argument, f1 to f13 doubling integer
slots and structs by value (rs6000-call.cc:1245-1261, 1781-1869). On top of those paths:
- argument slots of 8 bytes, and a parameter area at 0x10 with its 64 bytes always left (rs6000-call.cc:890-903,
  rs6000.h:698, 1257-1259);
- no 64-bit value split across two registers, as an argument or a return (rs6000-call.cc:1478-1521,
  rs6000.cc:23994-24006), and 8-byte structs returned whole in r3;
- no extending by the sender (rs6000-call.cc:693-704);
- r14-r31 saved 64 bits wide, so GCC may keep 64-bit values in them across calls (rs6000.cc:2016-2023,
  rs6000-logue.cc:2997-2998);
- v14-v31 kept (rs6000.cc:10232, rs6000-logue.cc:167-170), which retires `-ffixed-v14` to `-ffixed-v19`;
- MSVC's frame, with LR at -8(r1);
- an unwinder that restores 8-byte registers, so a C++ exception gives them back whole (`rs6000_dwarf_frame_reg_mode`
  in tools/toolchain/gcc-xsdk.patch; libgcc's unwind-dw2.c);
- objects flagged by the assembler, `EF_PPC_XSDK`, which the linker refuses to mix with objects built for another
  convention (tools/toolchain/binutils-xsdk.patch; binutils:bfd/elf32-ppc.c, `ppc_elf_merge_private_bfd_data`).

Not chosen: 32-bit pointers on GCC's 64-bit mode.
- Its objects are ELF64, which the SDK's ELF32 link and `elf2xex` don't take.
- It means auditing some 640 uses of the pointer mode.
- Nothing in GCC does it; AIX's port refuses outright (gcc:config/rs6000/aix73.h:39-42).

The runtime follows:
- libgcc's out-of-line save and restore routines take MSVC's shape;
- newlib's `setjmp` saves r14-r31 whole and v14-v31, in a larger `jmp_buf`.

So does the SDK:
- the import stubs become their thunks, and `check_abi` goes;
- `XSDK_KERNEL_ENTRY` goes, with its trampolines in crt0, threads, the audio tests and SDL's audio driver.

22. **The console's calling convention.** In three steps, each run on the console:
    1. **What the probe left open.** The probe gains the cases its first run didn't have:
       - structs of 2 to 23 bytes, as arguments and returns, and the arguments after them;
       - `float` and `double` returned;
       - floating-point arguments past the 13th;
       - varargs with `float`s, and past 8 slots;
       - 32-bit arguments with their high halves set;
       - the CR fields MSVC's callers keep across a call;
       - what MSVC keeps at 4 to 15(r1), and how far below r1 it writes;
       - MSVC code that keeps f14-f31 and v14-v31.

       Its MSVC half is built with the Xbox 360 SDK's compiler, which the user allowed for it; its output stays in
       `local/`, out of git. The answers go into docs/HARDWARE.md and settle the convention above.
    2. **The compiler, and the SDK on it.** The option, libgcc and newlib are built into a prefix of their own,
       `~/xsdk-gcc-next`. Meanwhile `~/xsdk-gcc` keeps the SysV toolchain, which Dusklight's port builds with.
       - On a branch, the SDK's pieces that must change with the compiler: the import stubs, `XSDK_KERNEL_ENTRY` and
         its users, and the kernel-entry test. That test then checks that GCC code called directly keeps r14-r31
         whole, f14-f31 and v14-v31.
       - Objects built for the two conventions don't link together unnoticed.
    3. **The switch.** `~/xsdk-gcc` becomes the new toolchain, with the old one kept beside it. SDL drops its audio
       trampoline, and SDL, vulkan4xenon, Aurora and Dusklight are rebuilt.

    Done when, on the console:
    - the probe built with the new compiler passes every case, the first run's 36 and step 1's, in both directions;
    - xsdk_test passes in full, with new checks:
      - a C++ exception thrown through frames that hold 64-bit values in r14-r31, and values in f14-f31 and v14-v31,
        gives them back;
      - `setjmp` and `longjmp` keep them;
      - `KeQueryPerformanceFrequency`, declared with its natural 64-bit return, reads 50 MHz;
    - sdl_check, vulkan4xenon_test and vkbench pass in full;
    - Dusklight's port passes its latest step again.

23. **Floating point at any address.** Dusklight found it on the console (docs/HARDWARE.md, "Dusklight runs the title
    scene"): a float load from an address that isn't a multiple of 4 raised an alignment exception, 0x80000002, where
    integer loads from the same stream ran. Xenia doesn't check alignment. GCC puts float-register loads and stores on
    unaligned memory under both of xsdk's toolchains, the SysV one and `-mcall-xsdk`'s:
    - `memcpy` into a `float` or `double`, or into an integer that `std::bit_cast` then turns into one, becomes `lfs`
      or `lfd` at the source: GCC's `combine` folds the integer load and the conversion into one float load that still
      records the source's byte alignment;
    - a `double` stored to a packed struct becomes `stfd` at its offset: the expander stores it as a 64-bit integer,
      and the register allocator keeps that integer in a float register.

    `-mstrict-align` stops them, but it also makes every unaligned integer access go byte by byte through the stack,
    where today one `lwz` reads it and the console takes it.

    So on xsdk's target, GCC moves a `float` or `double` between a float register and memory only where it knows the
    memory is aligned to the value's size; any other goes through the integer registers, which take unaligned
    addresses as they do now. In rs6000: a memory constraint on the float-register alternatives of the move and
    conversion patterns, and `rs6000_legitimate_combined_insn` refusing what `combine` folds otherwise.

    Done when:
    - an option that makes each such access a compile error finds none in xsdk, SDL, vulkan4xenon, Aurora and
      Dusklight;
    - xsdk_test writes floats and doubles to every offset from 0 to 7 and reads them back, through `memcpy`,
      `std::bit_cast` and packed structs, and gets every value on the console; built with today's compiler, the same
      check faults there;
    - xsdk_test, sdl_check, vulkan4xenon_test, vkbench and Dusklight's title scene pass on the console, with vkbench's
      times within the noise of milestone 22's run.

24. **Pixel shaders past 16 registers.** A pixel shader that uses r16 or above hangs the GPU, so xost stops at 16
    (xost:xasm/program.py:453-457, "r16 hangs, r15 runs"), and Dusklight's title scene has a program that needs 18,
    left out of its shader pack (vulkan4xenon:docs/ROADMAP.md, milestone 10). The 16 is xsdk's set-up, not the GPU:
    - `SQ_GPR_MANAGEMENT` splits the shader unit's registers between the two kinds of shader, pixel shaders' share in
      bits 4-11 and vertex shaders' in bits 12-19 (Linux:drivers/gpu/drm/msm/registers/adreno/a2xx.xml:1231-1235,
      Adreno 2xx's register file, which has it at Xenos's 0x0D00, xenia:src/xenia/gpu/register_table.inc:139);
    - the kernel leaves it at 0x00040400, 64 and 64, and xsdk's set-up, libxenon's, steps it from 0x10 to 0x70 and
      ends at 0x00070100: 16 for pixel shaders and 112 for vertex shaders (docs/HARDWARE.md, "libxenon's set-up makes
      the resolves work"; libxenon:drivers/xenos/xe.c:443-452, 527-528).

    So:
    - xsdk's set-up steps the split as libxenon does, since which part of the set-up makes the resolves work isn't
      isolated, but stops at the kernel's 64 and 64 (src/gpu_setup.c, `put_register_split`);
    - xost takes each kind of shader's register budget as an option, defaulting to libxenon's 16 and 112 for its own
      apps, and refuses a shader over it, where today it only warns that a pixel shader will hang; xsdk's and
      vulkan4xenon's shader builds pass 64 and 64;
    - Dusklight's shader pack is rebuilt with the program it left out (Dusklight's fork,
      `platforms/xenon/glsl_pack.c`).

    Done when:
    - xsdk_test draws with pixel shaders that use 18 and 64 registers and a vertex shader that uses 64, each carrying
      a value through every register it uses into the colour, and reads back the right colours on the console; built
      with libxenon's split, the same check fails there, the 18-register draw's fence never landing;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console, with vkbench's GPU times compared with milestone
      23's run, as the split changes how the shader unit shares its registers;
    - Dusklight's pack holds all 69 programs recorded, and its title scene runs on the console without leaving a
      program out for its registers.

25. **Shaders' microcode shares pages.** `xsdk_gpu_alloc` gives every allocation 64 KiB pages of its own (src/gpu.c,
    `allocate`), and `xsdk_shader_load` takes one for each shader's microcode (src/shader.c), which vulkan4xenon loads
    again for each pipeline (vulkan4xenon:src/pipeline.c, `load_shaders`). Counted in Xenia on 2026-10-12, Dusklight's
    boot screens and a minute of its title scene made 87 GPU allocations, 73 of them under a page and 70 of those 24 to
    1,440 bytes, shaders' microcode: about 85 KB in 73 pages, 4.6 MB (`results/2026-10-12-gpu-allocations/`). The
    title scene ends with 9 MB free, and vulkan4xenon's milestone 11 adds about 60 pipelines, 7.5 MB more at a page a
    shader. Decided with the user on 2026-10-12: microcode only, as the other small allocations would save a few pages.

    So:
    - a shader's microcode comes from shared 64 KiB pages in 256-byte blocks, the alignment libxenon gives it
      (libxenon:drivers/xenos/xe.c:943); `xsdk_shader_free` gives its blocks back, and a page goes back to the kernel
      with its last block;
    - under a lock, as Aurora loads shaders from two threads; loading a shader isn't on the hot path.

    Done when:
    - xsdk_test loads 200 small shaders, which take a few pages where they took 200 by the kernel's count, and draws
      with each right on the console; broken on purpose, two shaders handed overlapping blocks, the check fails;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console;
    - Dusklight's title scene ends with about 4 MB more free than at vulkan4xenon's milestone 11, step 2.

26. **Threads on all six hardware threads.** A thread the SDK starts stays on its creator's hardware thread. On the
    console on 2026-10-13 (`results/2026-10-13-threads-probe/`, tests/probe_threads.c), a title's main thread ran on
    hardware thread 0 and so did every thread it started: two busy ones got half of one thread's work done each, six
    about a fifth. Dusklight starts about twenty, all on that one hardware thread, and its title scene ran at 17 to 22
    fps (vulkan4xenon:docs/ROADMAP.md, milestone 11, step 5). Placed, they run apart: `KeSetAffinityThread` moved a
    running thread and `ExCreateThread`'s processor bits started one where asked; two busy threads on two cores got 100%
    and 93% done, and on one core's two hardware threads half each. Decided with the user on 2026-10-13: the kernel's
    placement stays the default, and a title places the threads it knows of.

    So:
    - xsdk starts a thread on a given hardware thread (`ExCreateThread`'s processor bits,
      xenia:src/xenia/kernel/xthread.cc:355-356), moves the calling thread to one (`KeSetAffinityThread`,
      xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_threading.cc:240-256), and says which one a thread runs on (the
      processor control region at r13, xenia:src/xenia/kernel/xthread.h:81-83);
    - Aurora places its threads by name, from a list a game can change, and Dusklight places its own. To begin with:
      the game thread on hardware thread 0; the GPU waiter, audio and the game's threads on 1; the render worker on 2;
      texture preconversion and pipeline compiles on 3; the FIFO processor on 4; the decode helper on 5.

    Done when:
    - xsdk_test starts a thread on each hardware thread and moves one to each, and finds it there; an unplaced thread
      runs where its creator does; two busy threads on two cores each get at least 80% of one's work done, and on one
      hardware thread at most 60%; broken on purpose, with the placement ignored, those checks fail;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console;
    - Dusklight's title scene runs on the console with each placed thread where the list puts it, and its frame rate is
      measured against step 5's 17 to 22 fps.

27. **The log, read while the title runs.** xsdk opens a title's log with no share access (src/log.c), so on the
    console nothing else can open it until the title ends: opened for reading meanwhile, it fails with a sharing
    violation. A tool following a title's log as it runs needs that. Decided with the user on 2026-10-13.

    So:
    - xsdk opens the log shared for reading (`NtCreateFile`'s share access; the values are NT's, and Xenia ignores it,
      xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_io.cc:102-145);
    - `xsdk_log_path` says where the log is.

    Done when:
    - xsdk_test opens its own log for reading while it's open and finds its first line; broken on purpose, with the
      log opened unshared, the check fails on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

28. **32-bit float textures.** Dusklight's range fog works out, for every pixel, a factor that depends only on the
    pixel's column: about 2.4 ms of the title's logo shot's 22 ms of GPU time a frame, measured with it taken out
    (vulkan4xenon:docs/ROADMAP.md, milestone 11). A row of 32-bit floats, one a column, holds it exactly, read with
    one fetch; xsdk's formats stop at half floats. Decided with the user on 2026-10-13, as step 2 of the shader work.

    So:
    - `XSDK_FORMAT_R32F`, the TextureFormat `k_32_FLOAT` (xenia:src/xenia/gpu/xenos.h:512), 32-bit units swapped
      8-in-32 like the other 32-bit formats, read as red with green and blue 0 and alpha 1.

    Done when:
    - xsdk_test draws an R32F texture, linear and tiled, and reads back the values written, 0 to 1 in eighths and
      past both ends clamped; broken on purpose, with its units unswapped, the check fails on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

29. **Uploads in runs, and channel swizzles.** Dusklight's attract demo plays its movie at 7.5 fps: each frame's three
    textures, 1.6 MB, take vulkan4xenon's copies 114 ms, and xsdk_texture_upload works out each texel's tiled offset
    on its own and merges a texel under 4 bytes into its word by reading the word back from write-combined memory
    (vulkan4xenon:docs/ROADMAP.md, "Then the memory for the attract demo"). The movie's 8-bit textures, expanded to
    32 bits now, are to stay 8-bit and sample as intensity, which needs a texture's channels picked. Decided with the
    user on 2026-10-13, with vulkan4xenon's milestone 12 and Aurora's side.

    So:
    - `xsdk_texture_upload` writes runs of blocks that sit together in memory with one offset each, as whole words:
      in Xenos's tiled layout 16 bytes or 8 texels of a byte (xsdk_tiled_2d), a linear level's whole row. Blocks a
      run doesn't cover, at a packed mip level's edges, go as now.
    - `xsdk_texture_swizzle` sets which of the format's channels, or 0 or 1, the GPU returns as red, green, blue and
      alpha: the fetch constant's swizzle (xenia:src/xenia/gpu/xenos.h:1015-1030), composed with the format's own.
    - Found on the way, by vulkan4xenon's milestone 12 test and probe_mip_tail with thin shapes: the console reads a 2x1
      texture's packed base at (16, 0), as a square's, where xsdk, after Xenia, put it at (0, 16); 4x1 and wider are
      laid out as Xenia has them. xsdk places 2x1 as the console reads it.

    Done when:
    - xsdk_test's formats check passes with the uploads in runs, every format linear and tiled and every mipped level
      as before, and draws R8 swizzled to red in every channel and R8G8 to red, red, red then green, every pixel as the
      CPU decodes it; broken on purpose, a swizzle left at the format's, that check fails;
    - xsdk_test times a 512x512 R8 tiled upload from cached memory, which must take under 4 ms; broken on purpose, the
      blocks written one at a time as before, it fails on the console;
    - probe_mip_tail reads 2x1, 4x1 and 1x2 textures where xsdk puts them, and vulkan4xenon_test's 2x1 R8 image draws
      its texels;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

Milestones 30 to 35 come from measuring what the console does through xsdk, CPU, memory and GPU, against the published
figures for the hardware (500 MHz, 8 pixels and 16 bilinear samples a clock). Decided with the user on 2026-10-13: each
gap that something running on xsdk meets becomes a milestone; the rest wait (after 35).

30. **Hierarchical depth.** xsdk keeps hierarchical depth off (`RB_HIZCONTROL` 0, src/gpu_setup.c), and a pixel
    behind others costs what a drawn one does: full-screen quads behind a near one, through a 64 multiply-add pixel
    shader, ran at 0.363 Gpixel/s, the rate the same shader draws at. Xenia says Xbox 360 titles never set an early
    depth bit (xenia:src/xenia/gpu/registers.h:805), so hierarchical depth is the console's only rejection ahead of
    the pixel shader. Dusklight draws a great deal that ends up behind other things. Xenia names `RB_HIZCONTROL`
    (0x2203), `RB_HIZ_CLEAR` (0x231C; xenia:src/xenia/gpu/register_table.inc:539, 599) and `RB_SURFACE_INFO`'s HiZ
    pitch (registers.h:676), which libxenon sets (libxenon:drivers/xenos/xe.c:1019, 1033), but not `RB_HIZCONTROL`'s
    fields.

    So:
    - The fields, and what keeps the hierarchical buffer right through depth clears and depth writes, from public
      reverse engineering where it has them and probes on the console where it doesn't.
    - xsdk turns it on for draws that test depth, and keeps it right across resolves that clear depth, depth writes
      and compare changes, with no call from the title; where a setting can't use it, xsdk leaves it off.

    Done when:
    - a probe times hidden pixels, quads behind a near one through a long pixel shader, with hierarchical depth on and
      off, and on is many times faster;
    - xsdk_test's depth checks pass with it on, and a check draws near and far geometry in both orders, across depth
      clears, every pixel as the CPU works it out; broken on purpose, the hierarchical buffer left uncleared when depth
      clears, that check fails on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console, and Dusklight's logo shot draws as before.

31. **The pixel rate.** A full-screen quad through a one-instruction pixel shader with no registers fills 2.0
    Gpixel/s through xsdk, 4 pixels a clock, opaque, blended and depth-only alike; small triangles of 8 pixels reach
    166 million a second. The pixel ALUs reach their published peak (186 GFLOPS of 192 for 4-lane multiply-adds), so
    the shader isn't it: some part of the draw state xsdk takes from libxenon holds the pixel rate to half of 8 a
    clock. Point and bilinear sampling, 4 samples a pixel, reach 2.6 Gtexel/s, a third of 16 a clock; xost's sampling
    shader holds 12 registers, which xost's own work takes on (xost:ROADMAP.md), and this milestone's answer may be
    part of that too. Every title's pixels go through this.

    So:
    - A probe that times a fill, a sampled fill and a resolve while it changes one piece of xsdk's draw state at a
      time: the shader register split, the sequencer's thread and export set-up, the surface, mode and colour
      registers, the scan converter's set-up; each change backed by Xenia or libxenon.
    - xsdk sets what holds the rate back the way that doesn't, and HARDWARE.md records what each change did.

    Done when:
    - the probe's fill rate with xsdk's state is near 8 pixels a clock, or HARDWARE.md records each piece tried and
      that none moved it;
    - with what's found reverted on purpose, the probe's rate falls back, on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console, and Dusklight's logo shot draws as before, its GPU
      time measured.

32. **Multisampled targets.** Dusklight has an anti-aliasing setting, and Aurora's vulkan4xenon backend draws with one
    sample whatever it's set to (aurora-xenon:lib/vulkan4xenon/backend.cpp:401-402): xsdk has no multisampling. Xenos
    takes 2 or 4 samples a pixel in eDRAM (`RB_SURFACE_INFO`'s samples, xenia:src/xenia/gpu/registers.h:675;
    xenos.h:288-292; `PA_SC_AA_CONFIG`, `PA_SC_AA_MASK`, register_table.inc:572, 589), and a resolve picks samples or
    averages them (`RB_COPY_CONTROL`'s sample select, registers.h:858; xenos.h:1000-1008), laid out as Xenia's
    draw_util.cc:718-779 has it.

    So:
    - `xsdk_gpu_set_target` and `xsdk_gpu_set_target_at` take 1, 2 or 4 samples; `xsdk_gpu_target_tiles` counts them.
    - Resolves of a multisampled target average its samples into the texture.

    Done when:
    - xsdk_test draws triangles with edges at 1, 2 and 4 samples and resolves each: at 1 the edge pixels are one colour
      or the other, at 2 and 4 they blend in steps of a half and a quarter, every pixel off the edges as at 1;
      broken on purpose, a resolve copying one sample, the check fails on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

    vulkan4xenon's multisampled images and Aurora's setting are vulkan4xenon's milestone after this.

33. **Anisotropic filtering.** Aurora asks for 16 times anisotropic filtering by default
    (aurora-xenon:lib/aurora.cpp:75-76), and vulkan4xenon refuses it (vulkan4xenon:src/sampler.c:46-47): xsdk's
    samplers have none. The fetch constant has an anisotropy field (`aniso_filter`, xenia:src/xenia/gpu/xenos.h:140-148,
    1259).

    So:
    - `XsdkSampler` takes the most anisotropy, 1 to 16.

    Done when:
    - xsdk_test draws a texture of thin vertical stripes on a quad squeezed 8 to 1 down the stripes: sampled with
      16 times anisotropy the stripes keep their contrast, and sampled without, the level the GPU picks greys them;
      broken on purpose, the field left out, the check fails on the console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

34. **Fence waits, and drawing after a resolve.** `xsdk_gpu_wait` sleeps a millisecond between looks at the fence
    (src/gpu.c:444-449), so a wait ends up to a millisecond or more after the GPU passes it: a benchmark's every batch
    came out a whole number of milliseconds. vulkan4xenon waits on fences every frame. And a draw after a resolve,
    without setting the target again, hung the GPU: a resolve leaves eDRAM copying, the viewport transform off. The
    header says a resolve undoes `xsdk_gpu_set_target`, not that it undoes `xsdk_gpu_set_target_at` too.

    So:
    - `xsdk_gpu_wait` looks at the fence without sleeping for a short while first, then sleeps as now.
    - A draw after a resolve without the target set again is caught with an `assert`, and the header says so.

    Done when:
    - xsdk_test waits on a fence after a short GPU job and the wait returns within 100 us of the fence passing, as
      the GPU's own time stamps show; broken on purpose, sleeping first, the check fails on the console;
    - the assert holds through every test, and a title that draws after a resolve stops at it with a log line, on the
      console;
    - xsdk_test, vulkan4xenon_test and vkbench pass on the console.

    Looking first slowed Dusklight's frames 5%, its main thread sharing a core with Aurora's GPU waiter, so on
    2026-10-14 waits went back to sleeping between looks unless a title asks to look first
    (`xsdk_gpu_set_wait_spin`); xsdk_test's check asks (HARDWARE.md, "Milestones 30 to 35 together, and fence waits
    that sleep again").

35. **Loop unrolling.** GCC at -O2 keeps a loop of 8 independent multiply-add chains rolled, 8 multiply-adds to a
    branch, and a thread does 3.6 GFLOPS of double multiply-adds through it, 0.56 multiply-adds a clock at 3.2 GHz.
    Whether unrolling gets more out of the in-order core, and costs Dusklight nothing, is to be measured. The
    toolchain's default is what every title and port gets.

    So:
    - Dusklight's title scene and logo shot, and a CPU benchmark, with `-funroll-loops` and without, the GPU and
      CPU times of each part from the diagnostics build.
    - If Dusklight's frame doesn't get slower and its code grows by an amount it can carry, the toolchain's specs
      turn it on for -O2 and above (tools/toolchain).

    Done when:
    - HARDWARE.md records the numbers, on the console;
    - if it's turned on, xsdk_test, vulkan4xenon_test, vkbench and Dusklight pass on the console with the rebuilt
      titles; if not, the record says why.
