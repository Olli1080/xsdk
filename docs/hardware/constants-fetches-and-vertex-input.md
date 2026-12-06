# Hardware results: Constants, fetches and vertex input

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Fetch constants go in whole groups (2026-10-10)

`tests/probe_triangle.c` drew the triangle the SDK's way with one of libxenon's ways of setting the vertex fetch
constant at a time, each followed by libxenon's whole frame as a check (log:
`results/2026-10-10-probe-triangle-4/xsdk.log`).

- **The SDK's draw drew the triangle, all 86160 pixels, when fetch constant 95 went with the two before it,** the six
  dwords from `0x48BA`, or with every fetch constant. libxenon writes fetch constants in such groups of three
  (libxenon:drivers/xenos/xe.c:1334-1355), and the resolve writes fetch constant 0 with its group.
- **Written alone, its two dwords from `0x48BE` drew nothing:** with its data on 16 bytes in the ring, with 0x00025000
  in `SHADER_CONSTANT_FLUSH_FETCH_1`, with its size in bytes, without the vertex cache invalidate, with the target set
  after it, and as the SDK drew.
- **Lone writes broke drawing in threes.** After the first, no resolve wrote anything and libxenon's frame drew nothing,
  until the third, whose own triangle didn't draw but whose resolve wrote; libxenon's frame drew again after it. It
  went the same way twice, and the whole-group writes in between, libxenon's frame with the SDK's five settings among
  them, didn't change it. So the GPU seems to take fetch constants six dwords at a time, whatever their address.
- **That fits the earlier runs:** the previous one's single lone write, last, left the resolve writing nothing and
  Aurora frozen, and in the one before (`results/2026-10-10-probe-triangle-2/xsdk.log`) it fits five of the six
  resolves; the first wrote though it came after a lone write.

## Shader constants: partial writes hang the GPU, libxenon's whole blocks don't (2026-10-10)

`build/xsdk_test.xex` ran milestone 11's `test_constants` twice. Each time it set three float constants per stage,
one boolean word and one loop constant per draw with the first `xsdk_gpu_set_*_constants`, and each time a fence never
landed and the GPU was kept. The user sent the end of each log (`results/2026-10-10-milestone-11/`). The second
showed the SDK's constant split read back as set and no checked frame wrong, but not which frame hung.

`tests/probe_constants.c` then stepped through the features one draw at a time, each with its own fence (log:
`results/2026-10-10-probe-constants/xsdk.log`, with the whole paste in `paste.txt`).

- **XAM leaves the constant split the SDK sets:** `SQ_VS_CONST` 0x000FF000 and `SQ_PS_CONST` 0x000FF100, vertex
  shaders' 256 constants from 0 and pixel shaders' from 256, as libxenon's setters assume (xe.c:2013-2029).
- **Every shader feature works on constants written libxenon's way.** That means aligned whole blocks: 16 float
  constants at a time, and all 40 boolean and loop dwords at once (xe.c:1217-1221, 1320-1369). The vertex shader read
  c2 and placed a quad with `mad oPos, r1, c0, c1`, two constants in one instruction. The pixel shader read c0.
  `cexec b128` skipped its block with the boolean clear and ran it with it set. `loop i0` ran 0, 1 and 3 passes as
  loop constant 0 said. Each centre held the expected colour. test_constants's six quads, every kind of constant set
  per draw, drew right for 30 frames.
- **Writing only what changed hung on the first frame,** still aligned. That was three float constants per stage, a
  lone boolean word and a lone loop dword. After the hang the command processor had read everything (read pointer =
  write pointer = 0x1016) and `RBBM_STATUS` read busy, so the hang is in the pipeline, not in fetching the packets.
- **Which of the partial writes hangs isn't shown,** the float constants or the lone boolean or loop word, nor whether
  whole blocks need the alignment. The SDK now writes exactly as the passing step did: it keeps a copy of every
  constant, rewrites each 16-constant block a change touches, and rewrites all 40 boolean and loop dwords for any
  change, each packet aligned as libxenon aligns it.
- **The boolean and loop results are the first hardware proof** of those xost encodings: its feature notes list
  boolean constants as unproven (xenos-toolchain/docs/feature-tests.md).

## Shader constants, milestone 11 (2026-10-10)

`build/xsdk_test.xex` ran with the SDK writing constants in whole aligned blocks (log:
`results/2026-10-10-milestone-11-2/xsdk.log`, with the xbWatson lines from the launch and the user's capture). All 124
checks passed, and the console went back to Aurora.

- **test_constants passed:** 6 quads in each of 60 frames, each placed and coloured only by its constants. Every
  checked point was right in all 59 checked frames: the centre and 4 points inside each quad, and 2 outside.
- **Each quad's centre in the capture matches its colour** within a few units of the capture's conversion: BA0201 for
  C00000, 02BE01 for 00C000, 42FD03 for 40FF00 (the boolean), 3F3F3F for 404040 (one loop pass), 0001B9 for 0000C0
  (three), FA817F for FF8080 (all of them). The background reads 202020.
- **The vertex/pixel constant split read XAM's 0x000FF000 and 0x000FF100** before the test and the same after.

With that, milestone 11 is done. Titles set float, boolean and loop constants per draw. Each kind drives a quad on
the console, read back by pixel and seen on a capture, and the test fails when any kind is written wrong.

## Indexed draws and topologies, milestone 12 (2026-10-10)

`build/xsdk_test.xex` ran with `test_indexed`, which draws one rectangle eight ways from index buffers (log:
`results/2026-10-10-milestone-12/xsdk.log`, with the user's screenshot of the last frame at 1280x720). All 133 checks
passed, and the console went back to Aurora.

- **Every way drew its shape in its cell in all 59 checked frames:**
  - triangle lists and strips on 16- and 32-bit indices, filled to their edges and not past them;
  - the outline as a line list on 16-bit indices and as a line strip on 32-bit, each edge found within 2 pixels and
    the inside clear;
  - the corners and centre as a point list, each point within 2 pixels and nothing between them;
  - a triangle list on 32-bit indices past 65535.
- **The vertices were stored out of order,** so each shape needed its indices followed. The past-65535 list's
  16-bit truncation would have landed on degenerate vertices and drawn nothing, so the console reads all 32 bits.
- **The screenshot shows each shape:** the filled rectangles, single-pixel outlines with clear insides, and white
  single-pixel points at the corners and centre of the seventh cell. Its colours are further from the targets than
  earlier captures (CC3141 for E04040, EC7A06 for FF8000), which the log's exact pixel checks rule out as a drawing
  fault.
- **Indices go to the GPU as libxenon sends them** (xe.c:191-200). The size is in 16-bit words with an 8-in-16 swap,
  which 32-bit indices shift to 8-in-32. The vertex cache is invalidated over the indices first.

With that, milestone 12 is done.

## Vertex input, milestone 17 (2026-10-11)

`build/xsdk_test.xex` ran with `test_vertex` (log: `results/2026-10-11-milestone-17/xsdk.log`, with the user's
screenshot of the last frame). All 183 checks passed, and the console went back to Aurora.

- **All 59 checked frames held all 115 points, and every pixel of the last frame was right:** 100,188 pixels across 23
  cells and the ring of clear pixels around each.
- **Every vertex format read right as a colour,** each square within 1 of the CPU's decode, alpha included:
  - float1 to float4;
  - half2 and half4;
  - byte4, short2 and short4, unsigned and signed, normalised and whole numbers.
- **Sign and scale came out right.**
  - Each signed format's negative clamped to 0 in the 8-bit target.
  - Each whole-number format's 2 clamped to 255, where a normalised read would have given nearly 0.
  - So the fetch's sign and number-format bits sit where the SDK writes them. This is the first hardware result for
    byte vertex formats, which xost lists as unproven (xost:README.md:89-91).
- **Components a format lacks read 0, and w read 1, as libxenon patches them** (xe.c:900-916).
  - float1, float2, float3, half2 and the short2 formats drew alpha 255 as colours.
  - Positions in half2, short2n, float2 and float3 drew in place, which needs w to be 1.
- **Streams 0 to 6 and 15 worked, each fetch reading the constant 95 minus its stream.** They span fetch constant
  groups 31, 30, 29 and 26.
  - Positions came from streams 0, 3 or 15 and colours from 1, 2 or 4, with strides from 4 to 28 bytes and offsets of
    0 or 4.
  - Writing a stream sent its whole group from a kept copy, and the other streams in that group stayed intact.
  - One cell read position and colour from a single stream, 24 bytes a vertex.
- **The screenshot shows each cell's four squares,** the formats without blue and alpha in reds and greens.

With that, milestone 17 is done.

## Float constants go in groups of 4 (2026-10-11)

`build/probe_constants.xex`, with the steps added at `af68195` (log:
`results/2026-10-11-milestone-19-constant-groups/xsdk.log`), for milestone 19's third step. Its first 11 steps
passed as before. Then test_constants's six quads, each stage's c0 to c2 written per draw and the integers kept one
whole block, for 30 frames each:

- **In groups of 4, from c0:** every frame landed and every centre was right, as aligned type-0 packets and through
  `SET_CONSTANT` with its values aligned the same way.
- **One constant at a time** hung on the first frame, each packet aligned. The command processor had read everything
  (read pointer = write pointer = 0x1017) and `RBBM_STATUS` read busy, as in milestone 11's hang. So the lone float
  constants, at least, hung that run; whether its lone boolean and loop words would too isn't shown.
- **One at a time through `SET_CONSTANT`, and groups of 3,** didn't run after the hang.

So the SDK writes float constants in groups of 4, from a multiple of 4, rather than libxenon's 16.

## Fewer dwords a draw, milestone 19 (2026-10-11)

Three runs at xsdk `63fd069` and vulkan4xenon `bf60e98` (logs: `results/2026-10-11-milestone-19-step-3/`, with the
tails the user sent for the two test titles). Float constants went in groups of 4, and titles invalidated the GPU's
caches after writing memory, not every draw.

- **`build/xsdk_test.xex`** (`xsdk_test-tail.log`): all 201 checks passed, and the title exited with status 0. Among
  them are the tests that reuse memory for new vertices, the pacing modes and the recorded buffers' moving bars, which
  showed stale vertices when the vertex cache wasn't invalidated (see "The splash stays up until present's first
  frame"). So every write the tests make is invalidated where it needs to be.
- **vulkan4xenon's test title** (`vulkan4xenon_test-tail.log`): all 58 checks passed, and it exited with status 0,
  invalidating all memory once a submit.
- **vkbench** (`vkbench.log` and its CSVs): all 14 checks passed, both backends drawing the same picture in every
  scene, with no waits.
  - A cube draw wrote 49.1 dwords through xsdk, from 156.4, and 87.1 through vulkan4xenon, from 200.3.
  - Drawing and submitting `draws_1000` took 626 us through xsdk, from 1,210, so 0.63 us a cube; `draws_4000` took
    2,487 us, from 4,823; `states_1000` 1,022 us, from 2,145.
  - Through vulkan4xenon, `draws_1000` took 1,503 us, from 2,878; `draws_4000` 6,218 us, from 11,752;
    `uniforms_1000` 5,309 us, 3.8 us a draw more than `draws_1000` for reading its uniform buffers.
  - In xsdk's `states` scenes the GPU now finished 0.8 ms after the submit, from 0.3: the CPU writes a texture and
    shader change faster than the GPU runs it. The frame's draw, submit and GPU time still fell, 1.8 ms from 2.4.

With that, milestone 19 is done. `draws_1000` draws and submits in 626 us through the GPU layer, 0.63 us a cube, where
the milestone asked for under 16 ms and started at 37,590 us; `draws_4000` is recorded with its counts; and every test
passes.

## Constants loaded from memory go in groups of 4 too (2026-10-11)

`build/probe_constants.xex` at `d3d50a5` (log: `results/2026-10-11-constant-loads/xsdk.log`), for vulkan4xenon's
milestone 6. Its first 13 steps passed as before; then test_constants's six quads, each stage's c0 to c2 loaded with
`PM4_LOAD_ALU_CONSTANT` from the quad's own write-combined memory (address, then type 0 and the index, then the
dwords), for 30 frames each:

- **In groups of 4, from c0:** every frame landed and every centre was right. So the command processor loads float
  constants from memory, big-endian words as the CPU wrote them.
- **In groups of 3** hung on the first frame, read pointer = write pointer = 0x1017 and `RBBM_STATUS` busy, as one
  constant at a time did written as registers.
- **One at a time through `LOAD_ALU_CONSTANT` or `SET_CONSTANT`, and groups of 3 written as registers,** didn't run.

So every route tried writes float constants in whole groups of 4: type-0 packets, `SET_CONSTANT` and
`LOAD_ALU_CONSTANT`.

## Constants loaded from memory, for titles and vulkan4xenon (2026-10-11)

Runs at xsdk `5d4bda6`, with xost at `b9b38e9` (logs: `results/2026-10-11-constant-loading/` and
vulkan4xenon:results/2026-10-11-milestone-7/):
- **`build/xsdk_test.xex`** (`xsdk_test-tail.log`): all 203 checks passed, and the title exited with status 0. Among
  them, test_constants drew its six quads for 60 frames with each stage's float constants loaded from memory through
  `xsdk_gpu_load_vertex_constants` and `xsdk_gpu_load_pixel_constants`, a group of 4 from c0 out of a 64-byte slot
  each, and every checked point was right.
- **vulkan4xenon's test title and vkbench** loaded every uniform block with them, at the registers xost now gives
  uniform blocks: whole groups of 4 to each. The title passed all 58 checks and vkbench all 14, both backends drawing
  the same pictures. vkbench's `uniforms_1000` drew and submitted through the layer in 717 us, from 2,091, with no
  uniform data read by the CPU.

So the GPU loads float constants from memory for titles, in whole groups of 4 from a multiple of 4.

## Serialized fetches (2026-10-15)

Within an exec, a pixel shader's ALU instructions and its fetches run apart on the console, and an instruction waits
for the other's results only when its serialize bit is set, the second of its two bits in the exec's sequence
(xenia:src/xenia/gpu/ucode.h:231). xost set none. Aurora's palette conversion for Ordon's minimap (vulkan4xenon's
milestone 14) fetches an index, works out the palette's coordinate from it and fetches there; laid out
(`palette_unserialized.txt`), the ALU instruction reading the index came right after its fetch, in the same exec. The
console drew noise, and Xenia, which runs each instruction to its end in turn, drew the map, from the same containers:
the 41 shaders the console compiled were Xenia's byte for byte. Logs and dumps: `results/2026-10-15-serialized-fetches/`,
the variants in `variants.txt`, each the conversion's target dumped from memory.
- **Before** (`variants_a_unserialized.png`): the palette at the interpolated uv and the index as grey came out right;
  the conversion, and a fetch from the copy at coordinates worked out from its own index, came out as noise.
- **Fetches serialized** where they read a temp the ALU wrote in the exec (`variants_a_fetches_serialized.png`,
  `variants_b_fetches_serialized.png`): no change. The fragment's push constants read right (set b's V0, grey), and so
  did a fetch at coordinates the ALU worked out from them (V2); the conversion with its scale as literals didn't (V1).
- **So the ALU read the index too soon.** In each program that drew right, an ALU instruction read a fetch's result in
  a later exec, as the grey variant's does and as a vertex shader reads its vertex fetches. That the exec boundary was
  the wait was wrong: a slow fetch's result read in the next exec came too soon as well ("Slow fetches across execs",
  2026-10-17).
- **xost then** (src/xsc_program.c, exec_entry) serialized an ALU instruction that read or wrote a temp a fetch in its
  exec wrote since the exec's last serialized instruction, and a fetch that read a temp the ALU wrote there
  (`palette_serialized.txt`); it now does so across execs ("Slow fetches across execs"). All four of set b drew right
  (`variants_b_serialized.png`), the conversion among them, and Ordon's minimap draws as on the PC (vulkan4xenon's
  `results/2026-10-15-milestone-14/`). The fetch's half is a precaution, not tried without: V2's fetch was serialized
  and drew right.
- **What it changes:** 2 of the 145 programs in Dusklight's pack (`820f98f280587ea8.frag`, `ca44599827bbdb23.frag`),
  besides the conversion's two. The logo shot took 17.6 ms of GPU time a frame as before, its end frame the same byte
  for byte (`dusklight_logo.log`). xsdk_test passed 300 of 300, vulkan4xenon_test 100 of 100 and vkbench 14 of 14, its
  draw and submit times within 0.6% of the run before.
- **Broken on purpose,** the bit never set, xost's test (`tests/test_dependent_fetch.py`) fails, and on the console the
  conversion drew noise, as set a did.

## A fifth vertex fetch (2026-10-16)

Melee's fighters drew with spikes on the console. Two frames were dumped from a diagnostic build, each GX draw as the
GPU got it: its decoded vertices, indices, uniform pieces and GLSL. Off the console, the vertices transformed as the
GLSL says, and xost's microcode run on its simulator, put every vertex where it belonged. Replayed through vulkan4xenon
alone, each draw white over black on the console, the draws out of place were the ones whose vertex shader fetched
five attributes in one exec: 96 of the 99 that drew, against none of the 68 with four or fewer
(`results/2026-10-16-fifth-vertex-fetch/replay_dump1_before.log`, `replay_dump2_before.log`).
- **The exec's vertex cache bits.** An exec has six bits Xenia calls "vertex cache?", four in vc_hi at the top of its
  first word and two in vc_lo at the bottom of its second (xenia:src/xenia/gpu/ucode.h:243-246). xost set a mask of
  its fetch count capped at four, and vc_lo 0, so a fifth or sixth fetch went unmarked. In these programs the fifth
  fetch was the position.
- **Marked, the fetch is right.** With the mask over all six bits, the fifth and sixth fetch in vc_lo's bits 0 and 1,
  every draw of both frames that drew stayed in place (`replay_dump1_after.log`, `replay_dump2_after.log`), and
  Melee's fighters drew whole (`melee.log`). Which instruction each bit stands for in other orders, with fetches after
  ALU instructions, isn't known; xost's vertex shaders fetch first.
- **Xenos draws past a viewport as far as the scissor.** One draw, a backdrop across the camera, filled all 1280
  columns of the replay's target where its viewport was 1168 wide (`replay_dump1_layer_before.log`). vulkan4xenon now
  stops its scissor at the viewport (vulkan4xenon:docs/SUPPORT.md, Pipelines), and the draw covered exactly the 840960
  pixels its triangles clipped to the viewport do (`replay_dump1_layer_after.log`).
- **xsdk_test passed 316 of 316** with the mask over all six bits (`xsdk_test.log`).
