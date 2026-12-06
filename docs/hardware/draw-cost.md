# Hardware results: The cost of a draw

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Recorded command buffers, milestone 18 (2026-10-11)

`build/xsdk_test.xex` ran with `test_replay` (log: `results/2026-10-11-milestone-18/xsdk.log`). All 193 checks
passed, and the console went back to Aurora.

- **The GPU ran packets from memory with `PM4_INDIRECT_BUFFER`,** two dwords after the header: the buffer's GPU
  address, then its length in dwords, as Xenia reads them (xenia:src/xenia/gpu/command_processor.cc:943-953).
- **The recordings:**
  - **A background of 86 dwords:** the target, the shaders, stream 0 and a draw of four squares, recorded once.
  - **A bar of 6 dwords:** one draw, recorded once.
- **Each of 120 frames ran the background once and the bar twice.** Before each bar, the ring pointed stream 0 at a
  different moving bar.
  - So one buffer ran more than once in a frame, and several ran in a frame.
  - State set on the ring between runs carried into the recorded draws.
- **Every frame came back with both bars where its frame put them, and all four squares.** None of the reused buffers
  held the wrong frame.
- **Milestone 9's checks held through the present path,** with 2 buffers flipping every vblank. The 120 frames took
  120 flips over 120 vblanks, with none missed and none late, and the longest wait was 17,948 us.
- **The recordings' padded constant writes still aligned,** as the buffers are page-aligned like the ring.
- **A recording that outgrew its 4-dword buffer** failed with `STATUS_BUFFER_TOO_SMALL` and left the buffer empty.
- **Not covered:**
  - running a buffer from inside another;
  - `PM4_INDIRECT_BUFFER_PFD`;
  - buffers large enough to take long to run.

With that, milestone 18 is done, and so are all of milestones 11 to 18.

## The cost of a draw (2026-10-15)

`build/probe_draw_cost.xex` (`tests/probe_draw_cost.c`) times vkbench's cube a call at a time, for milestone 38 (logs:
`results/2026-10-15-milestone-38/`): the matrix, 4 vertex constants; the tint, 1 pixel constant; the indexed draw.
Each variant runs 4,000 cubes a round for 9 rounds, and the best round is reported in CPU clocks a cube (the time base
ticks every 64). Variants are recorded into a command buffer the GPU never runs, so only the CPU's work counts and any
layout is safe to time; those marked "through the stream" run with the GPU open, writing only constants and NOP
packets.

At xsdk `608c29f` (`probe_draw_cost_before.log`):

| Variant | Clocks a cube | us |
|---|---|---|
| The vertex constants (20 dwords with the alignment) | 594 | 0.186 |
| The pixel constants (20 dwords) | 466 | 0.146 |
| The indexed draw (9 dwords) | 384 | 0.120 |
| A cube: all three | 1,587 | 0.497 |
| 49 dwords stored straight into one reservation | 369 | 0.115 |
| The same, built on the stack and copied in | 618 | 0.194 |
| The two constants' sets through the stream | 1,200 | 0.376 |

- **Reading back what was just stored costs about 5 clocks a dword:** 249 clocks over the 49 a cube built on the
  stack and copied in, as every draw and state call did. Each constant set copied its values into the stage's kept
  copy, then read the group back out of it to write the packet.
- **A kick costs the CPU 1.1 to 1.3 us,** 3,500 to 4,100 clocks: the stream's constants cost 145 clocks a cube more
  than recording them, over 154 kicks a round, with segments of 1,024 dwords (`probe_draw_cost_in_place.log` and
  `probe_draw_cost_candidates.log` came out at 3,500 and 4,100).
- **Writing constants** (`probe_draw_cost_candidates.log`), the two sets a cube with the packets as the layer lays
  them: 32-bit stores keeping nothing 525 clocks, keeping the new values 759, and 16-byte VMX stores keeping them 511.
  The layer's own took 828 then. Each group's values start on 16 bytes, so VMX stores fit them, and they land in
  write-combined memory (see "Copies into write-combined and cached memory").
- **Each reservation through `xsdk_gpu_reserve` costs 86 clocks recording,** about 110 through the stream: the same 49
  dwords in three reservations, as a cube's three calls make them, took 544 clocks against 372 in one, and 650
  through the stream (`probe_draw_cost_reservations.log`).
- **A mistake of mine hung the console.** The three-reservation variant's first run through the stream stored
  arbitrary dwords there, which the GPU ran as packets; the console stopped answering over the network and the user
  restarted it, with no log. Every variant now writes one NOP packet, its payload after it.

## The cost of a draw, milestone 38 (2026-10-15)

docs/scope/38-draw-cost.md. What changed, from the probe's findings above:
- **Packets written in place.** The calls that run per draw reserve their exact size and write their packets into it
  (`gpu_reserve_packets`), not built on the stack and copied in: the draws, shaders, vertices, texture, blend, depth,
  raster, scissor, viewport, the cache invalidation and the stream's segments.
- **Float constants as 16-byte VMX stores,** each from the caller's values or the stage's kept copy, which takes the
  new values by the same stores and is never read back for them. The alignment assert stands guard, as `stvx` drops an
  address's low 4 bits.
- **Reservations inline.** While there's room before the segment's or block's end, or the recording's, a call takes it
  with a pointer and a compare (`gpu_reserve`); the rest go through `xsdk_gpu_reserve`. The ring's dword count is
  taken as segments go to the ring.
- **Fewer kicks.** The first segment after a fence is 1,024 dwords, as before, so the GPU starts on a frame early; each
  next is twice the last, up to 8,192.

The probe across the steps, clocks a cube (`probe_draw_cost_before.log`, `_in_place.log`, `_vmx.log`, and
`probe_draw_cost.log` at the end):

| Variant | Before | In place | VMX constants, 8,192-dword segments | Inline reservations |
|---|---|---|---|---|
| The vertex constants | 594 | 442 | 376 | 339 |
| The pixel constants | 466 | 391 | 317 | 271 |
| The indexed draw | 384 | 160 | 160 | 154 |
| A cube | 1,587 | 1,066 | 852 | 757 |
| The constants through the stream | 1,200 | 959 | 724 | 570 |
| Kicks a round, through the stream | 154 | 154 | 19 | 21 |

On the console, with xsdk at this milestone and vulkan4xenon `c1e3aaa` rebuilt on it:
- **vkbench passed 14 of 14** (`vkbench.log`), both backends drawing the same pictures. Draw and submit, us, against
  milestone 37's run (vulkan4xenon:results/2026-10-15-guide/vkbench_after_1.log):

  | Scene | xsdk before | xsdk now | vulkan4xenon before | vulkan4xenon now |
  |---|---|---|---|---|
  | draws_250 | 159 | 79 | 324 | 225 |
  | draws_1000 | 615 | 296 | 1,263 | 858 |
  | draws_4000 | 2,440 | 1,162 | 5,285 | 3,628 |
  | states_250 | 255 | 121 | 518 | 325 |
  | states_1000 | 1,003 | 463 | 2,048 | 1,271 |
  | uniforms_1000 | 613 | 295 | 715 | 570 |
  | stream_8000 | 521 | 528 | 541 | 545 |

  A cube costs the layer 0.29 us, from 0.61, still 49.1 dwords; `draws_4000` kicks 29 times a frame, from 193. The
  fill scenes' times didn't move.
- **The GPU is now behind the CPU** in the cube scenes, so more of a frame's GPU work comes after the submit:
  `draws_1000`'s 698 us from 380, `draws_4000`'s 821 from 329, `states_1000`'s 1,228 from 653. From the frame's start
  to its fence, `draws_250` takes 709 us against 714, `draws_1000` 994 against 995, `uniforms_1000` 995 against 996,
  `draws_4000` 1,983 against 2,769, and `states_1000` 1,691 against 1,656. With every segment 8,192 dwords
  (`vkbench_segments_8192.log`) the GPU started each frame later and those times ran 35 to 45 us longer; a first
  segment of 1,024 dwords took that back. The GPU's own work for a cube, `draws_1000`'s time to the fence less
  `draws_250`'s over the 750 cubes between, is about 0.38 us, more than the CPU's now (TODO.md).
- **xsdk_test passed 313 of 313** (`xsdk_test.log`). Its check that a long write runs in segments before its fence now
  follows the new sizes: 25,604 dwords ran as 5 segments. The run before failed that check, still counting on 1,024
  dwords a segment, and the controller's two, the controller not yet reconnected after the restart above
  (`xsdk_test_first.log`).
- **Broken on purpose,** each new constant written from the kept copy before it takes the new one, so every set sends
  the last one's: 303 of 313 (`xsdk_test_break_stale.log`). The 10 that failed are the tests that draw with constants
  (constants, indexed, depth, hierarchical depth, raster and microcode), and no other.
- **vulkan4xenon_test passed 112 of 112** (`vulkan4xenon_test.log`).
- **Dusklight wasn't run:** the user didn't need it played, today's goal being xsdk's own improvements.

## The GPU's cost of a draw (2026-10-15)

`build/probe_gpu_draw_cost.xex` (`tests/probe_gpu_draw_cost.c`), for milestone 39 (logs:
`results/2026-10-15-milestone-39/`). It times only the GPU.
- **The shaders** are vkbench's pair, built by `tools/gen_draw_cost_shaders.py` through xost's glslang and compiler at
  xsdk's register split: a matrix from push constants placing the cube, and the texture times a tint.
- **The batches.** Each variant's draws are recorded once, 500 cubes and 2,500. Each batch runs after a resolve has
  cleared eDRAM and the frame's state is set, and is timed from its kick to its fence, the best of 5. The difference
  over the 2,000 cubes between is a cube's cost.
- **The cubes** are 4 pixels across, one to each of a grid's cells, so pixel work stays small. After the cubes' large
  batch, 100 of the first 100 cells showed their cube in every run.

Before the milestone, at xsdk `f360ee3` (`probe_gpu_draw_cost_first.log`, `_indices.log`, `_shaders.log`,
`_front_end.log` and `_before.log` add variants in turn, each repeating the last's to within 0.001 us):

| Variant | us a cube |
|---|---|
| A cube as the layer draws it: both constant groups and the indexed draw | 0.317 |
| The draw alone | 0.293 |
| The draw alone: one triangle; one with no area; one point | 0.202; 0.203; 0.210 |
| The draw alone: its 36 corners without indices; the indices twice over | 0.293; 0.411 |
| The draw alone: no texture in the pixel shader; no texture coordinates either | 0.293; 0.293 |
| The draw alone: no depth test; no colour written | 0.293; 0.293 |
| Both constant groups, no draw | 0.112 |
| Both constant groups loaded from memory, and the draw | 0.355 |
| A cube, without the two register writes before its draw | 0.285 |
| A cube and a texture change; without the fetch constant flush | 0.381; 0.351 |
| A cube and its program set again, unchanged; and a program change | 0.427; 0.677 |
| A cube, only the pixel shader loaded again; a pixel shader change so | 0.359; 0.609 |
| vkbench's states: a texture change every draw, a program change every second, blending every fourth | 0.702 |

- **Every draw cost about 0.2 us before anything was drawn.** A point and a triangle with no area cost what a triangle
  did; the shaders' work, the indices, depth and colour cost nothing a draw. Each index added about 1.6 GPU clocks.
- **`xsdk_gpu_set_shaders` loaded both shaders every time.** Setting the program again cost 0.11 us a draw; loading
  only the pixel shader 0.07 us less than loading both.
- **The fetch constant flush after a texture isn't needed here.** Without it, cubes alternating between two textures
  every draw each showed its own (100 of the first 100 cells, `probe_gpu_draw_cost_before.log`), and a change cost
  0.03 us less.

## The GPU's cost of a draw, milestone 39 (2026-10-15)

docs/scope/39-gpu-draw-cost.md. What changed, from the probe:
- **`COHER_DEST_BASE_1` and `VGT_INDX_OFFSET` are written once, with the target,** not 0 before every draw.
- **`xsdk_gpu_set_shaders` loads only a shader that isn't loaded,** and writes nothing when neither changed. What's
  loaded is forgotten after the set-up, a resolve, a recording and a recorded buffer's execution, XAM's commands (the
  set-up again), and a shader freed or patched.
- **`xsdk_gpu_set_texture` writes no fetch constant flush.** `xsdk_gpu_set_vertices` still writes its own, untried.

The probe after (`probe_gpu_draw_cost.log`):

| Variant | Before | After |
|---|---|---|
| A cube as the layer draws it | 0.317 | 0.285 |
| The draw alone | 0.293 | 0.118 |
| The draw alone, one triangle | 0.202 | 0.048 |
| A cube and a texture change | 0.381 | 0.295 |
| A cube and its shaders set again, not their literals | | 0.285 |
| A cube and a program change | 0.677 | 0.608 |
| vkbench's states | 0.702 | 0.484 |

- **The 0.2 us a draw was the two register writes before it.** Without them the draw alone costs 0.118 us and a
  triangle 0.048: writing either register between draws held each draw until the one before had finished.
- **Constant groups between draws do the same.** A cube costs 0.285 us, where its draw alone costs 0.118 and its
  two constant groups alone 0.112. With the probe's 4-pixel cubes the wait is short; with bigger ones each draw waits
  out the last one's pixels.
- **A program change through the layer now loads only the pixel shader.** It costs 0.608 us against the raw pixel-only
  load's 0.552; the 0.056 between is the vertex shader's literal group, which vkbench's pattern, and the probe's,
  writes again at every program change.

On the console, with vulkan4xenon `c1e3aaa` rebuilt on it:
- **vkbench passed 14 of 14** (`vkbench.log`), both backends drawing the same pictures. From the frame's start to its
  fence, xsdk's `states_1000` takes 1,630 us, from milestone 38's 1,691, 3.6% less. The milestone asked for 4%; the
  user accepted 3.6% as within noise of what the target was set from. The cube scenes held at their milestone 38
  times: `draws_250` 708 us, `draws_1000` 995, `draws_4000` 1,988, `uniforms_1000` 996. Their GPU time is the
  constant groups' wait above, as their cubes cover the screen between them.
- **Broken on purpose,** `xsdk_gpu_set_shaders` looking only at the vertex shader so a new pixel shader isn't loaded
  under the same vertex shader: the microcode test, which draws each pixel shader's tile under one vertex shader,
  failed (`xsdk_test_break_vertex_only.log`). xsdk_test's other tests with more than one program change the vertex
  shader too, and passed.
- **vulkan4xenon_test passed 112 of 112** (`vulkan4xenon_test.log`).
- **xsdk_test passed 313 of 313** (`xsdk_test.log`), once the user had woken the controller; the run before failed
  only the controller's two checks, the controller asleep (`xsdk_test_controller_asleep.log`).
