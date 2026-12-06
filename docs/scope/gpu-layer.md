# The Xenos GPU layer

Split out of [SCOPE.md](../../SCOPE.md), section 3, unchanged: the section and milestone numbers stay, as other
documents cite them.

## 3. The Xenos GPU layer

### 3.1 How a title drives Xenos under the retail kernel

The kernel doesn't provide a graphics driver. A title's own user-mode library writes PM4 command packets into a ring
buffer and uses the kernel's `Vd*` exports for setup, interrupts and the swap.

1. **Memory.** Allocate the ring buffer and all GPU resources with `MmAllocatePhysicalMemoryEx` (0x0BA). The comment
   at xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_video.cc:236-238 says the ring is write-combined physical memory, and
   write-combine is a protection bit (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_memory.cc:37-38). Get the GPU address
   with `MmGetPhysicalAddress` (0x0BE).
2. **Engines.** `VdInitializeEngines` (0x1C2) takes a callback, its argument, and pointers to **PFP and ME microcode**
   for the command processor (xboxkrnl_video.cc:193-201; Xenia stubs it). Section 3.2 has the answer: the SDK passes
   no microcode.
3. **Ring buffer.** `VdInitializeRingBuffer` (0x1C3) takes the ring's physical address and log2 of its size
   (xboxkrnl_video.cc:235-241). `VdEnableRingBufferRPtrWriteBack` (0x1B6) takes a memory location for the read
   pointer and a block size, usually log2 6 (xboxkrnl_video.cc:244-249).
4. **Submitting.**
   - GPU registers are memory-mapped at `0x7FC80000` (xenia:src/xenia/gpu/graphics_system.cc:92-95).
   - The title advances the ring by writing `CP_RB_WPTR`, register 0x01C5, at `0x7FC80000 + 0x1C5 * 4`
     (graphics_system.cc:208-213).
   - Progress is read back from the read-pointer write-back location.
5. **Interrupts.** `VdSetGraphicsInterruptCallback` (0x1D5) installs a callback with two arguments
   (xboxkrnl_video.cc:225-233). The command stream raises interrupts with `PM4_INTERRUPT`.
6. **Display.**
   - `VdGetCurrentDisplayInformation` (0x1BA) and `VdQueryVideoMode` (0x1CA) give the mode.
   - `VdSwap` (0x25B) presents (xboxkrnl_video.cc:352-420). Its arguments: a pointer to 64 dwords the caller reserved
     in the ring for it, the front buffer's texture fetch constant as a D3D-style texture header keeps it, a write-back
     pointer, the system command buffer from `VdGetSystemCommandBuffer` (0x1BD), the front buffer's address, format
     (`k_8_8_8_8` or a 2-10-10-10 format), colour space, width and height.
   - Xenia fills the reserved region itself (xboxkrnl_video.cc:405-420). On the user's console the kernel writes only a
     fence there and doesn't flip. The SDK presents by setting the display controller's surface registers and filling
     its LUT instead (docs/HARDWARE.md).
   - Other `Vd*` calls appear at engine setup in titles: `VdSetSystemCommandBufferGpuIdentifierAddress` (0x1D9),
     `VdInitializeScalerCommandBuffer` (0x1C5), `VdRetrainEDRAM` (0x269), `VdShutdownEngines` (0x1DC). Milestone 4
     needed only `VdShutdownEngines` of these: `VdInitializeEngines`, the two ring calls and `VdShutdownEngines` are
     enough to submit packets and fences (docs/HARDWARE.md).

### 3.2 The command processor microcode: a decision for the user

- **What a title passes:** `VdInitializeEngines` takes the command processor's PFP and ME microcode from the title.
  Retail titles carry it in Microsoft's D3D library.
- **What libxenon does:** it embeds its own copy, `xenos_ucode0` (0x120 words) and `xenos_ucode1` (0x900 words), and
  writes it into the CP itself on bare metal (libxenon:drivers/xenos/ucode.c, drivers/xenos/xe.c:224-252, 336-366).
- **The problem:** this is firmware that can't be written from scratch, and libxenon's copy has the same disputed
  provenance as xost's corpus.
- **The options:**
  1. **Call `VdInitializeEngines` with microcode read back from the GPU at run time.** The dashboard has already
     loaded it, and libxenon's verify loop shows the ME RAM can be read back through register 0x07E8
     (xe.c:240-247). Whether a title can read that register under the retail kernel is unverified.
  2. **Skip `VdInitializeEngines`** and use the command processor as the dashboard left it. Whether the kernel lets
     a title do that is unverified.
  3. **Ship libxenon's copy.** This is legally the same question as the corpus.
- **Recommendation:** try option 1 at milestone 4, then option 2, and decide on 3 only if both fail.
- **Answer (milestone 4, docs/HARDWARE.md):** option 1 fails: the PFP microcode doesn't read back, and reading either
  microcode RAM hangs the GPU. Option 2 works in a different form. XAM's own D3D device uses the command processor
  while a title runs, and `VdInitializeEngines` is what makes it give the GPU up. Called with no microcode, it leaves a
  command processor that runs the title's packets, and `VdShutdownEngines` hands the GPU back to XAM. The SDK
  supplies no microcode.

### 3.3 Packets

- **Formats.**
  - Type-0 packets write consecutive registers (`MakePacketType0`, xenia:src/xenia/gpu/xenos.h:1637).
  - Type-3 packets carry an opcode (`MakePacketType3`, xenos.h:1657).
- **The opcodes a minimal driver needs** (xenos.h:1573-1622):
  - `ME_INIT` 0x48, `NOP` 0x10, `INDIRECT_BUFFER` 0x3F;
  - `WAIT_FOR_IDLE` 0x26, `WAIT_REG_MEM` 0x3C, `REG_RMW` 0x21;
  - `EVENT_WRITE` 0x46, `EVENT_WRITE_SHD` 0x58: fences that write to memory;
  - `DRAW_INDX` 0x22, `DRAW_INDX_2` 0x36: indices in memory or in the packet;
  - `SET_CONSTANT` 0x2D, `LOAD_ALU_CONSTANT` 0x2F, `SET_SHADER_CONSTANTS` 0x56;
  - `IM_LOAD` 0x27, `IM_LOAD_IMMEDIATE` 0x2B: shader microcode by pointer or inline;
  - `INTERRUPT` 0x54.
- **Not hardware:** `PM4_XE_SWAP` (0x64) is Xenia's own (xenos.h:1624). The driver must not use it.
- **Indirect buffers:** the ring can stay small with indirect buffers, with per-frame command buffers in physical
  memory, as D3D does.

### 3.4 Render targets, eDRAM and resolves

- **Drawing into eDRAM.** Xenos draws into 10 MB of eDRAM. The surface and the colour and depth targets are set by
  `RB_SURFACE_INFO` 0x2000, `RB_COLOR_INFO` 0x2001 and `RB_DEPTH_INFO` 0x2002
  (xenia:src/xenia/gpu/register_table.inc:480-482), plus `RB_MODECONTROL` 0x2208, `RB_COLOR_MASK` 0x2104,
  `RB_DEPTHCONTROL` 0x2200, `RB_BLENDCONTROL0` 0x2201, the window scissor 0x2081-0x2082, the viewport from 0x210F and
  `PA_SU_SC_MODE_CNTL` 0x2205 (register_table.inc:498-544).
- **Resolving to memory.** A "resolve" copies eDRAM to memory, optionally clearing it, under `RB_COPY_CONTROL` 0x2318
  and `RB_COPY_DEST_BASE`, `_PITCH` and `_INFO` 0x2319-0x231B (register_table.inc:595-598). Xenia derives a resolve
  from these in `GetResolveInfo` (xenia:src/xenia/gpu/draw_util.h:481, 599-604), the reference for the exact
  register values.
- **Presenting.** The front buffer the display controller shows is such a resolve target in memory, in the
  display's 32x32 tile layout (docs/HARDWARE.md).
- **The tiling decision:** whether the frame fits in eDRAM at once or needs Xenos's predicated tiling decides early
  complexity.
  - 1280x720 with 32-bit colour and 32-bit depth, no MSAA, is about 7 MB and fits.
  - Recommendation: no MSAA and no tiling in the first milestones.

### 3.5 Textures, vertices and constants

- **Texture fetch constants:**
  - 6 dwords each (`xe_gpu_texture_fetch_t`, xenia:src/xenia/gpu/xenos.h:1184-1285): base address, format,
    dimensions, swizzles, endian mode, tiling and mip address;
  - formats are the `TextureFormat` enum (xenos.h:450);
  - they live in the fetch-constant registers from 0x4800 (register_table.inc:2697).
- **Tiled textures** use Xenos's own address swizzle (`Tiled2D`, `Tiled3D`,
  xenia:src/xenia/gpu/texture_address.h:174-237). The SDK needs a tiling routine for uploads. Linear textures are
  allowed and simpler for a first textured quad.
- **Vertex fetch constants** are 2 dwords (`xe_gpu_vertex_fetch_t`, xenos.h:1113-1127), in the same fetch-constant
  space.
- **Float shader constants** start at 0x4000 (`SHADER_CONSTANT_000_X`, register_table.inc:648). They're set by type-0
  packets or `SET_CONSTANT`, or loaded from memory with `LOAD_ALU_CONSTANT`.

### 3.6 Shaders under the SDK

- **Loading.** The driver loads a vertex and a pixel program with `IM_LOAD`. The first dword is the physical address
  with the shader type in its low 2 bits; the second is the start (0) and the size in dwords
  (xenia:src/xenia/gpu/command_processor.cc:1528-1556).
- **Setup.** It writes `SQ_PROGRAM_CNTL` 0x2180 and `SQ_CONTEXT_MISC` 0x2181 (register_table.inc:523-524), from the
  values xost's container already carries (xost:docs/container.md:28-37).
- **Two pieces xost lacks for this target:**
  - A loader that takes a xost container, places its microcode in physical memory, and returns the register values.
    That's what libxenon's `Xe_LoadShaderFromMemory` did.
  - The vertex-fetch patch: rewriting the template `vfetch` instructions for the bound vertex format, as
    `Xe_ShaderApplyVFetchPatches` did (xost:docs/container.md:48-55). Alternatively, xost could emit vertex shaders
    already specialised to a vertex format, so no patching is needed.
- **The 16-register ceiling still applies:** too many registers silently hangs the console, as it did under libxenon
  (xost:docs/HANDOFF.md:31-36).
