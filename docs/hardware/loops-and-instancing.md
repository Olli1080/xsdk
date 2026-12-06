# Hardware results: Loops, branches and instancing

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Branches, vulkan4xenon milestone 21 (2026-10-16)

xost's milestone 21 lowering on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-21/`;
vulkan4xenon:results/2026-10-16-milestone-21/):
- **An if/else on data merged by selects** drew right in vertex shaders, nested and with an `&&`, in an unrolled loop's
  body, and around `gl_FragDepth`, compiled on the PC and on the console.
- **Execs on the predicate hung the GPU in a vertex shader.** An if/else on a push constant, its arms in a `setp`'s
  `(p0)` and `(!p0)` execs as Xenia describes them (xenia:src/xenia/gpu/ucode.h:114-130), placed its first frame's
  quads wrong and then the GPU didn't go idle (0xC00000B5); every check after failed, and the title hung as it ended
  (`vulkan4xenon_test_vertex_predicate_hang.log`). The same lowering in a pixel shader, an if/else on a push constant
  inside an unrolled loop's body, drew right. Xenia gives no difference between the stages, so the cause isn't known;
  xost keeps a vertex shader's if/else on a uniform as selects, as on data.
- **Hardware loops a block counts:** a pixel shader's loop counted by a push constant ran 0, 1, 3 and 6 passes, 300
  as 255 and -5 as none, clamped by vulkan4xenon; one counted by a uniform buffer broke where its if/else on data
  said; a vertex shader's counted by a dynamic uniform buffer ran its count at each draw's offset; and a vertex and a
  pixel shader each ran their own count at once, the vertex shader's loop constant 0 and the pixel shader's 16.
  Writing all 40 boolean and loop words between draws, where a count changed, didn't hang.

## Instances and long strips, vulkan4xenon milestone 24 (2026-10-16)

vulkan4xenon_test on the zero-fuse console (vulkan4xenon:results/2026-10-16-milestone-24/), each instance a draw of
its own:
- **A vertex fetch with a stride of 0** read the same element for every vertex: attributes at the instance's rate,
  their stream pointed at the instance's element before each draw, coloured and placed every instance of `vkCmdDraw`,
  `vkCmdDrawIndexed` and both indirect draws, `firstInstance` included.
- **Fetch constants and float constants written between back-to-back draws** took effect on the next draw: each
  instance took its own element and its own `gl_InstanceIndex`, the float constant xost lowers it to, and a shader
  without it was placed by its attributes alone, so no vertex shader's results carried over from the draw before.
- **Triangle strips wind as Vulkan's do,** and a strip's parity starts again with each draw packet: a strip of 70,000
  vertices, back faces culled, drawn in pieces of 65,534 sharing their last two vertices, the pieces an even number
  on, showed its first quad, the quad over the split and its last; from 32-bit indices too. A line strip's pieces,
  sharing a vertex, drew the lines over the split and its last two, their ends clipped past clip space.
- **Broken on purpose,** instance streams fetched at their real stride, the index never written, an odd step, pieces
  sharing nothing and the first piece alone each failed the checks they aim at.

## Loops on the console, milestone 46 step 1 (2026-10-18)

`tests/probe_loop_break.c` on the console, its pixel cases in order and each vertex case alone from a fresh boot
(docs/scope/46-loops.md, step 1). Logs: `results/2026-10-18-milestone-46-step-1/`. Every shader ran a hardware loop
whose LOOP_END broke on the predicate; no exec ran on it. Over 128 by 72 quads of 10 pixels, each pixel left at pass
B = px + 10 py + base, its place in its quad and the quad's own base, 1 to 200, so the pixels of a group disagreed.
- **A group of pixels loops until every pixel in it has left.** An ungated pass counter held each pixel's own B in
  14,864 of 921,600 pixels and more in the rest, never fewer (case 1), as Xenia's comment on the break has it, "if the
  predicate in all 64 invocations matches" (xenia:src/xenia/gpu/ucode.h:372-373), though its translator breaks each
  pixel alone (xenia:src/xenia/gpu/spirv_shader_translator.cc:986-990).
- **A group holds the 2x2 pixel quads of about one triangle,** not a tile of the screen: the first quad's top-left
  triangle all held 92, the largest B among the pixel quads it touches, and its other triangle 100 (the counts over
  pixels 0 to 39 in `probe_loop_break.log`). 86% of aligned 2x2 tiles held one count, 25% of 4x4 and no 8x8.
- **Gating holds each pixel's own values.** The scope's design, i and w kept by `cndgt` on 1.0 or 0.0 flags and the
  break on no pixel alive, left i at B and w at B + 49 in every pixel, with the groups held back as in case 1 (case
  2a), and with every pass of 255 run (case 2b).
- **Leaving early costs nothing past the passes run.** A full-screen loop of count 255 that every pixel left at pass 1
  took 593.2 us, the same as a loop of count 1 at 592.9 us (cases 3a and 3b). 128 passes took 20.7 ms and 255 took
  40.8 ms, 158 us a pass (3c, 3d). With half the pixels of every quad leaving at pass 1 and the rest never, it took
  40.8 ms, as if none left (3e). Thin triangles of about 8 pixels, 74,000 pixels in all, took 85 us leaving at pass 1
  and 4.1 ms running all 255 (3f, 3g), against 3.2 ms for as many pixels in full groups at 3d's rate.
- **Loops nest 4 deep,** each level's count from its own loop constant, and a break in the inner of two loops left only
  the inner (cases 4a to 4d).
- **a0 survives LOOP_START and LOOP_END:** loaded before the loop and read in each pass, loaded in the pass and read
  after it, and both in the pass, every pixel read the row it loaded (cases 5a to 5d). Nothing allocated between.
- **Vertex shaders' loops ran and didn't hang,** each from a fresh boot: a break all vertices agree on (6a), the gated
  design with a break each quad's vertices took at their own pass (6b), most of them run past it as pixels are, and
  loops nested 2 and 4 deep (6c, 6d).
- **A sample at the computed LOD in each of 4 passes took each pass's level** (case 7b).
- **A wait between a setter and its fetch lets another pixel group's state in.** The LOD `setTexLOD` sets and the
  gradients' setters' are kept per lane and shared between the pixel groups in flight. Each case sets a level that
  differs between groups, a quad's base mod 4 or a pass's index:
  - With the setter serialized and the fetch after it not, as xost emits them, every pixel took its level: one sample
    (7f), the two alone in an exec after the one working the LOD out (7g), `setGradientH` serialized and
    `setGradientV` and the fetch not (7i), and a sample in each of a loop's 4 passes (7j).
  - With the fetch serialized as well, a level per quad was right in 21% of pixels, about chance among 4 (7c). A level
    per pixel, its column mod 4, was right in 59%, and each of the 4 wrong pixels logged held the level of a pixel in
    the same place in another quad, 2 for 0, 3 for 1, 0 for 2 and 1 for 3, never a neighbour's in its own (7d). In a
    loop, 4% took levels 0 to 3 and the rest 1, 2, 3 and 3, each pass the level of the pass after it, on a base-4
    count of the levels taken (7e, 7a). `setGradientV` serialized after `setGradientH` was right in 50% (7h).
  - xost emitted the sequence that holds only as its inputs happened to fall: a setter whose input was written before
    the last wait went out unserialized ahead of a fetch that waited, and fetch grouping could take a setter a round
    ahead of the work its fetch read, as `xenos-toolchain/xsc/testdata/vk_lod_dependent.frag` showed. A run of setters
    now goes only with its fetch, once all of it is ready, and waits at its first setter if any of it would
    (src/xsc_program.c, `run_end` and `run_waits`); `xenos-toolchain/tests/test_dependent_fetch.py` checks every
    run in the testdata, and fails with the library before. None of the 792 programs of milestone 45's corpus
    compiles differently, and xsdk_test passed 409 of 411 with it, the two controller checks failing with no pad in.
    Milestone 22's bands, each one LOD, couldn't show any of it.
- **Break builds.** Gating removed failed 2a and 2b; the break's condition inverted failed case 1 and 2a; the nested
  loops' constants swapped failed 4a to 4d; the sample taken once before the loop failed 7b and 7j; a0 never loaded
  failed 5a.

## Breaks and continues on data in unrolled loops, milestone 46 step 2 (2026-10-18)

xost gates a break or continue on data in an unrolled loop as docs/scope/46-loops.md designs it, with stopped copies
selected by `cnd` on 1.0 and 0.0 flags (src/xsc_unroll.c, `stop_pass`), the shape step 1's case 2 proved. Logs:
`results/2026-10-18-milestone-46-step-2/`.
- **Every pixel left at its own pass.** xsdk_test's raster grid, `vk_loop_grid.frag` compiled on the console, 80 cells
  of 10 by 10 pixels, each pixel's place picking a break on data in arms of an if/else, a continue on data and a break
  the unroller folds: 0 of 472,000 pixels wrong over 59 frames. The console's compiles of it, `vk_loop_if_break.frag`
  and `vk_vertex_loop_break.vert` matched the PC's.
- **Break builds:** the folded break ignored got all 472,000 wrong, and a continue lowered as a break 202,960.
- **Nothing else moved:** no other program of milestone 45's corpus compiles differently, Dusklight's pack among them;
  vulkan4xenon_test passed 439 of 439 twice, vkbench 14 of 14, and Dusklight's title scene ran at its frame rates
  before.

## Breaks and continues on data in hardware loops, milestone 46 step 3 (2026-10-18)

xost gates a break or continue on data in a hardware loop as step 2 gates one in an unrolled loop, with `alive` a flag
the loop carries from 1: a `setp_eq` on it at the pass's end sets p0 where the pixel has left, and LOOP_END breaks on
p0, so a group leaves once none of its pixels is left (src/xsc_unroll.c, `carry_alive`; src/xsc_lower_flow.c,
`emit_loop`). The counter adds `alive`, so after the loop it holds the pass a pixel broke at. Logs:
`results/2026-10-18-milestone-46-step-3/`.
- **Every pixel left at its own pass.** xsdk_test's raster grid, `vk_loop_count_grid.frag` compiled on the console, one
  quad of 112 cells of 10 by 10 pixels, the pixels of each 2x2 quad and each group of 64 leaving at different passes on
  a continue on data, a break on data in an arm of an if/else and one ending the pass, the counter after the loop added
  to red: 0 of 660,800 pixels wrong over 59 frames. The console's compiles of it, `vk_loop_break_data.frag`,
  `vk_loop_count_stop.frag` and `vk_vertex_loop_count_break.vert` matched the PC's.
- **Leaving early costs nothing.** The same shader over the whole 1280x720 target, every pixel leaving at the first
  pass, the best of 4 draws each: 1,444,291 GPU clocks under a count of 255 against 1,444,310 under a count of 1, about
  2.9 ms at 498.75 MHz.
- **Break builds:**
  - gating off in the hardware loop: 554,718 of the grid's 660,800 pixels wrong, the early exit timed as before;
  - the predicated LOOP_END dropped: every pixel right, and 226,244,322 clocks under a count of 255, about 454 ms, 157
    times a count of 1.

  In both, the console's compiles of the four gated shaders differed from the PC's.
- **Nothing else moved:** of milestone 45's corpus, only `vk_loop_break_data.frag`, refused before, and step 3's new
  testdata compile differently; Dusklight's pack is the same byte for byte. vulkan4xenon_test passed 439 of 439 twice,
  vkbench 14 of 14, and Dusklight's title scene ran at its frame rates before.

## Loops whose count is data, milestone 46 step 4 (2026-10-18)

xost runs a loop whose count is data as a hardware loop of 255 passes, the most a loop constant counts
(xenia:src/xenia/gpu/xenos.h:1086-1097), its condition a gated break at the top of the pass, or at the end for a
`do`/`while`, so a group leaves once every pixel's condition has (src/xsc_unroll.c, `expand_data_loop`,
`top_of_pass`, `end_of_pass`). The runtime sets that loop constant from the new `XSDK_XSC_FIXED_LOOP` need; the layer
carries it as `V4X_RESOURCE_FIXED_LOOP`. Logs: `results/2026-10-18-milestone-46-step-4/`.
- **Every pixel ran its own counts.** xsdk_test's raster grid, `vk_loop_data_grid.frag` compiled on the console, one
  quad of 128 cells of 10 by 10 pixels, each pixel's place giving its counts, 0 to 321, to a `for` loop on a float, a
  `while` left on data too and a `do`/`while` continued past on data, each loop's counter after it a colour: 0 of
  755,200 pixels wrong over 59 frames, the counts past 255 stopping at 255. The console's compiles of it,
  `vk_loop_float_count.frag`, `vk_loop_data_count.frag`, `vk_loop_while.frag`, `vk_loop_count_skip.frag` and
  `vk_vertex_loop_data.vert` matched the PC's.
- **The layer:** vulkan4xenon_test's new scene, `loop_data.frag` from the bundle and compiled on the console, each
  eighth of a strip its own count from `gl_FragCoord`, 15 to 295: every frame and the image on screen right, 255 and
  295 both run as 255. vulkan4xenon_test passed 447 of 447 twice.
- **Break builds:** xsdk_test writing the fixed loop constant as 0 got all 755,200 pixels wrong; the layer writing it
  as 0 failed the scene's four colour checks and nothing else.
- **Nothing else moved:** of milestone 45's corpus, only step 4's new shaders compile differently; Dusklight's pack is
  the same byte for byte. vkbench passed 14 of 14, and Dusklight's title scene ran at its frame rates before.

## Nested loops, milestone 46 step 5 (2026-10-18)

xost nests hardware loops 4 deep, as step 1 found the console does, and keeps one inside an if/else on data or an
unrolled loop: each level its own gating, an inner loop's `alive` starting from the pass it's in, the builder a stack
of open loops (src/xsc_unroll.c, src/xsc_lower_flow.c, src/xsc_program.c). Logs:
`results/2026-10-18-milestone-46-step-5/`.
- **Every pixel took its own passes at each level.** xsdk_test's raster grid, `vk_loop_nest_grid.frag` compiled on the
  console, one quad of 192 cells of 10 by 10 pixels: a loop a push constant counts, continued past on data, around a
  `while` on data, left on data, holding an if/else on data, a checkerboard, with a loop the other push constant
  counts, left on data, in one arm and a `do`/`while` on data in the other: 0 of 1,132,800 pixels wrong over 59 frames.
  The console's compiles of it, `vk_loop_nest2.frag`, `vk_loop_nest4.frag`, `vk_loop_in_data_if.frag`,
  `vk_loop_in_uniform_if.frag`, `vk_loop_in_unrolled.frag` and `vk_vertex_loop_nest.vert` matched the PC's.
- **Nested loops can share a loop constant.** The grid's `while` and the `do`/`while` inside it both run from loop
  constant 17, at 255 passes; each level kept its own count of passes.
- **Break build:** the outer and inner loops' constants swapped got 996,864 of the 1,132,800 pixels wrong, the count
  xost's simulator gives, and nothing else.
- **Nothing else moved:** of milestone 45's corpus, only step 5's new shaders compile differently; Dusklight's pack is
  the same byte for byte. vulkan4xenon_test passed 447 of 447 twice, vkbench 14 of 14, and Dusklight's title scene
  ran at its frame rates before.

## A block loop's passes from its start and step, milestone 46 (2026-10-18)

A loop a block's n counts, from a start by a step, runs ceil((n - start) / step) passes, 0 to 255, as Shader Model 3's
`loop` takes its count from an integer constant the CPU sets: xost's need carries the start and step, and xsdk_test
and the layer write `xsdk_xsc_loop_passes` into the loop constant (xenia:src/xenia/gpu/xenos.h:1086-1097). This
replaces step 4's skipped passes, which ran n passes and stopped at 255 of n rather than of the loop's own. Logs:
`results/2026-10-18-milestone-46-pass-counts/`.
- **xsdk_test:** `vk_loop_step_grid.frag` compiled on the console, a loop from 100 and one by 2 to a push constant's
  300, each its passes and counter after as colours: 200 and 150 passes, 0 of 283,200 pixels wrong over 59 frames.
  The console's compiles of it and of `vk_loop_count_skip.frag`, from -3 and by 2, matched the PC's.
- **The layer:** vulkan4xenon_test's new scene, quads at counts 0 to 600 from the bundle and compiled on the console,
  each loop's passes as worked out: 400 by 2 ran 200 passes and 600 ran 255. vulkan4xenon_test passed 455 of 455
  twice.
- **Break builds:** xsdk_test writing the plain n got all 283,200 pixels wrong; the layer writing it failed the new
  scene's four colour checks and nothing else.
- **Nothing else moved:** every loop from 0 by 1 compiles as before, and Dusklight's pack is the same but for the two
  fields each resource gained. vkbench passed 14 of 14, and Dusklight's title scene ran at its frame rates before.

## Samples in a loop's pass, milestone 46 step 6 (2026-10-18)

xost lowers a sample or derivative of what a hardware loop's pass works out inside the pass, after its inputs, its
fetches serialized and grouped there as elsewhere, a setter run whole (src/xsc_lower.c, `mark_pass_work`). Logs:
`results/2026-10-18-milestone-46-step-6/`.
- **A LOD from register gradients is one per 2x2 quad.** A fetch at the gradients `setGradientH` and `setGradientV` set
  takes its LOD from its quad's first pixel inside the triangle drawn, top left, top right, bottom left then bottom
  right, not each pixel's own; a LOD `setTexLOD` sets is each pixel's own. The first grid,
  `vk_loop_sample_grid_first.frag`, sampled at gradients that differed within a quad, and got 148,680 of 283,200
  pixels wrong, the same in every frame of two runs. Its model with this rule and the next, `first_grid_model.py`, gives
  every pixel of a frame as the console drew it, 0 of 4,800 unlike; without either, 1,200 or 1,888. In a gated loop a
  pixel that left holds its counter, so gradients worked out from it go on steering its quad's LOD.
  - xost keeps the hardware's rule. Gradients the same across a quad take the same LOD either way, as derivatives of
    a value linear across the quad are, parallax occlusion's among them; a LOD per pixel would mean working it out in
    the ALU from the texture's size through `setTexLOD`, losing anisotropic filtering. Whether the console's
    derivatives are a quad's or a row's is still unknown: the grid's are of linear values, alike either way.
- **rcp lands a hair under a third and a fifth.** `mod(x, 3.0)` at x = 3 and `mod(x, 5.0)` at 5, 10 and 15, which xost
  works out as x - y * floor(x * rcp(y)), gave y, not 0. GLSL's precision for a division allows it; xost keeps it, and
  the tests take such a mod of a value half past a whole.
- **Every pixel took its samples in its passes.** xsdk_test's raster grid, `vk_loop_sample_grid.frag` compiled on the
  console, 48 cells of 10 by 10 pixels: a march along a height map left at the pass the height it samples reaches its
  ray, so a group's pixels leave apart, sampling a mip chain of flat levels at a LOD each pixel and pass gives and at
  gradients the same across a quad, and reading a tint at the counter through a0; then a loop whose passes are the
  same across a quad, sampling at gradients each pass works out, at the GPU's LOD, and taking a derivative: 0 of
  283,200 pixels wrong over 59 frames. The console's compiles of it, `vk_loop_sample_lod.frag`,
  `vk_loop_sample_grad.frag`, `vk_loop_sample_computed.frag`, `vk_loop_derivative.frag`, `vk_loop_parallax.frag` and
  `vk_vertex_loop_sample.vert` matched the PC's.
- **A scalar input is spread over its register before it's read.** Its interpolant or attribute fills x alone, and
  xost had read the whole register, so a loop counted by `int(v_count)` gated each component on its own lane; the
  console's compiles of `vk_scalar_input_loop.frag`, `vk_scalar_input.frag` and `vk_vertex_scalar_input.vert` matched
  the PC's.
- **Break build:** samples in a pass gathered before the loop got all 283,200 pixels wrong, and the seven shaders
  sampling in a pass compiled unlike the PC's.
- **Nothing else moved:** of milestone 45's corpus, only step 6's new shaders and three vertex shaders reading `int()`
  of a float attribute, one copy longer each, compile differently; Dusklight's pack is the same. vulkan4xenon_test
  passed 455 of 455 twice, vkbench 14 of 14, and Dusklight's title scene ran at its frame rates before.

## Loops through the layer, milestone 46 step 7 (2026-10-18)

vulkan4xenon_test draws milestone 46's loop shapes through the layer, each shader from the bundle and again compiled on
the console, each a strip whose pixels take their passes from their place: breaks and continues on data in an unrolled
loop (`loop_break.frag`) and in a hardware loop, its counter after it (`loop_count_break.frag`); loops nested 3 deep,
two in an if/else on data (`loop_nest.frag`); and samples in a pass, at a LOD each pixel works out and at gradients
the same across a quad, left on the level sampled, its count from data to 297 (`loop_sample.frag`). Logs:
`results/2026-10-18-milestone-46-step-7/`.
- **Every scene drew as worked out:** vulkan4xenon_test passed 487 of 487 twice, its 32 new checks among them, and the
  shader cache kept the 14 shaders compiled on the console.
- **Break build:** the layer writing the loop constant of loops whose count is data one pass short failed the samples
  scene's four colour checks and nothing else.
- **Nothing else moved:** xsdk_test passed 447 of 449, the 2 the controller checks with no pad; vkbench 14 of 14; and
  Dusklight's title scene ran at its frame rates before, its pack the same.
- **Milestone 46 is done:** each of docs/scope/46-loops.md's "Done when" holds, vulkan4xenon's PARITY.md has its Loops
  row Yes for xost and the layer, and a `discard` or `return` in a loop is still refused, as the scope left it.

## Instancing on the console, milestone 47 step 1 (2026-10-18)

`tests/probe_instancing.c`, its shaders packed by `tools/gen_instancing_probe.py` with xost's encoders, run on the
console through the console agent: every case passed, as docs/scope/47-instancing.md's design needs. Logs:
`results/2026-10-18-milestone-47-step-1/`.
- **A vertex fetch at a register an earlier exec of ALU alone wrote** reads where that register says: 64 quads, r0.x
  copied into r1 in the first exec and their positions and colours fetched at r1.x in the next, the fetches leading
  their exec with a vertex-cache bit each and the first of them serialized (case 1).
- **The design's prologue draws instances,** `k = floor(r0.x * c.x + c.y)`, `t.x = r0.x - c.z * k`, `t.y = k + c.w`,
  the vertex's attributes fetched at t.x and the instance's at t.y: 64 instances of a 6-vertex quad auto-indexed, and
  64 copies of a 4-vertex quad's 6 indices moved on by 4, from instance 5, every cell right (case 2).
- **The division holds at the counts that leave it the least room,** 1/V worked out on the CPU: a point a vertex, at V
  3, 7, 255, 257, 4,369, 21,845 and 65,535 auto-indexed and in copies moved on by 2 to 2^23, 32-bit indices up to
  16,646,148 among them, each point on its pixel, 14 of 14 counts (case 3). No rcp is involved.
- **What an instance costs,** GPU time from kick to fence over 2,000 instances' difference, and CPU time recorded:

  | An instance of | as the layer draws one now | a draw, the group between | one draw | copies of 8 | of 64 | of 512 |
  |---|---|---|---|---|---|---|
  | vkbench's 4-pixel cube, GPU | 0.289 us | 0.290 | 0.144, auto-indexed | 0.096 | 0.097 | 0.096 |
  | a 6-vertex quad, GPU | 0.273 us | 0.231 | 0.025 | 0.051 | 0.033 | 0.027 |
  | either, CPU | 692 to 728 clocks | 464 | 0 | 79 | 10 | 1 |

  The cube's 36 corners auto-indexed cost twice its 24 vertices indexed, as the copies keep a mesh's shared vertices.
  Copies of 64 meet the scope's "Done when": the cube at a third of the layer's GPU time, the quad at an eighth, and
  the CPU at a seventieth.
- **Write-combined memory reads at 21 MB/s with 32-bit loads and 80 MB/s with `vec_ld`,** 64 KB the best of 8 (case
  5): 0.8 ms a 64 KB index buffer, which the layer repeating an app's indices pays once a mesh, not a draw.
- **Break builds** each failed what they aim at and nothing else: the prologue without its floor case 2, 13 of the 14
  counts and the drawn check of the 12 ways the instanced shader draws; instances fetched at the vertex all 14; and
  copies not moved on the indexed half of case 2, the 7 indexed counts and the copies of 8 and up.
- **The probe's first run drew none of the layer's way,** as its batches were recorded before that way's streams were
  set: `xsdk_gpu_set_vertices` sends a stream's whole fetch-constant group as xsdk keeps it, so the recorded stream 1
  writes carried the stream 0 of the case before. Set first, every cell drew.

## Instanced vertex shaders in xost, milestone 47 step 2 (2026-10-18)

xost lowers a vertex shader that reads `gl_InstanceIndex`, or one compiled with the `instanced` option, with step 1's
prologue in an exec of ALU alone before its fetches, every fetch at t.x and `gl_InstanceIndex` t.y, from the instance
group the runtime writes, `XSDK_XSC_INSTANCE` (src/xsc_lower_vertex.c, `prologue`). Until step 4, vulkan4xenon draws an
instance at a time with the group (0, 0, 0, the instance), so the prologue keeps the vertex's index and gives the
instance. Logs: `results/2026-10-18-milestone-47-step-2/`.
- **The prologue drew through the layer:** vulkan4xenon_test's instancing rows, `instanced.vert` from the bundle
  rebuilt with this xost and its plain shader without `gl_InstanceIndex`, `vkCmdDraw`, `vkCmdDrawIndexed` and both
  indirect draws from instances 1 to 5, every frame right; vulkan4xenon_test passed 487 of 487 twice.
- **Nothing else moved:** xsdk_test passed 447 of 449, the 2 the controller checks with no pad; of milestone 45's
  corpus only the shaders reading `gl_InstanceIndex` compile differently, and of vulkan4xenon's bundles only
  `instanced.vert`; Dusklight's pack is the same. vkbench passed 14 of 14, and Dusklight's title scene ran at its
  frame rates before.
- **Off the console,** `tests/test_instancing.py` ran every vertex of N instances of V and of copies of a quad's
  indices on xost's simulator, and the division for every V to 65,535 and S to 2^23 under three roundings, the least
  room left 0.4854/V; the prologue without its floor failed the simulated draws.

## Instanced draws in xsdk, milestone 47 step 3 (2026-10-18)

`xsdk_gpu_draw_instanced` draws a list's instances in pieces of whole instances up to 65,535 vertices and a strip's or
a fan's an instance a piece, the group written before each piece; `xsdk_gpu_repeat_indices` writes a mesh's indices in
copies moved on by S, the power of two above its largest, 16-bit while they fit, for `xsdk_gpu_draw_indexed_instanced`;
an element marked `per_instance` is fetched at t.y (src/gpu_draw.c, src/shader.c). xsdk_test's `test_instancing.c`, its
shaders compiled by xost on the console, each check its own frame resolved and read back. Logs:
`results/2026-10-18-milestone-47-step-3/`.
- **12,000 instances of a 6-vertex quad in one call,** two pieces from instance 100, each an 8 by 8 cell of 1280 by
  720 placed and coloured by its instance's element and `gl_InstanceIndex`: every cell right, the 2,400 past them
  clear.
- **The same from a 4-vertex quad's indices,** in 64 copies 16-bit moved on by 4, and from a quad at vertices 69,996
  to 69,999 in 128 copies 32-bit moved on by 131,072: every cell right.
- **50 instances of a triangle strip,** an instance a piece: every pixel checked right.
- **A point a vertex at V 255, 257 and 21,845,** as many instances as a packet holds: all 196,605 points on their
  pixels.
- **Break builds** each failed what they aim at and nothing else: instances fetched at the vertex all three grids; 1/S
  taken for S + 1 the auto-indexed and 16-bit grids and the points, the 32-bit copies' indices lying where that floor
  still lands right; pieces after the first without their first instance the two-piece grid; copies not moved on the
  indexed grids; strips drawing their first instance alone the strips.
- **Nothing else moved:** xsdk_test passed 459 of 461, the 2 the controller checks with no pad; vulkan4xenon_test 487
  of 487 twice, vkbench 14 of 14, and Dusklight's title scene ran at its frame rates before.

## Instanced draws through the layer, milestone 47 step 4 (2026-10-19)

A vulkan4xenon pipeline with a binding at the instance's rate takes its vertex shader's instanced variant, from the
bundle or compiled on the console; its lists draw in one `xsdk_gpu_draw_instanced`, and its indexed lists of more
than one instance from the app's indices repeated into 64 copies, read from mapped memory 16 bytes a load; strips,
fans and draws past a packet go an instance at a time (vulkan4xenon:src/queue.c, src/transfer.c). Logs:
`results/2026-10-19-milestone-47-step-4/`.
- **Every instanced row drew as worked out,** vulkan4xenon_test passing 492 of 492 twice: `vkCmdDraw`,
  `vkCmdDrawIndexed` from index 8, both indirect draws, a shader without `gl_InstanceIndex` through its instanced
  variant, a strip instanced, and a list of 7 vertices an instance with its 7th never drawn.
- **1,000 instances in one `vkCmdDraw` added 22 dwords to the stream,** each in its cell in its colour.
- **Break builds** each failed what they aim at: `firstInstance` left out of the group the 7 rows that start past
  instance 0; copies from the index buffer's start the two indexed rows; the 7-vertex list concatenated whole its row;
  a draw an instance for lists the 1,000 instances' dwords alone. The plain variant where the shader lacks
  `gl_InstanceIndex` failed its row, the 7-vertex list's, the variant's count and the shader cache's, and also the
  indirect rows and the strip's: its attributes at the instance's rate, fetched at each vertex's index with their
  stream's stride, stretch its triangles over theirs.
- **Nothing else moved:** xsdk_test passed 459 of 461, the 2 the controller checks with no pad; vkbench 14 of 14;
  Dusklight's title scene ran at its frame rates before, its pack the same, and the layer takes the copies' memory
  only at the first draw that needs it.

## Instancing measured, milestone 47 step 5 (2026-10-19)

The probe's cost case through the milestone's own code, case 6 of `tests/probe_instancing.c` (xost's
`vk_instance_rate.vert` plain and instanced, `xsdk_gpu_draw_instanced` and `xsdk_gpu_draw_indexed_instanced` with 64
copies), and vkbench's `instances_4000`: `draws_4000`'s cubes, each one's matrix and tint at the instance's rate, in
one indexed draw through each backend. Logs: `results/2026-10-19-milestone-47-step-5/`.
- **What an instance costs**, against a draw an instance as the layer drew one before the milestone:

  | | as the layer drew one | milestone 47 | of it | Done when |
  |---|---|---|---|---|
  | the 4-pixel cube, GPU | 0.285 us | 0.072, indexed in 64 copies | 0.25 | at most 0.5 |
  | the 6-vertex quad, GPU | 0.273 us | 0.026, auto-indexed | 0.09 | at most 0.2 |
  | the cube, CPU recorded | 689 clocks | 10 | 0.015 | at most 0.1 |
  | the quad, CPU recorded | 735 clocks | 0 | 0.0006 | at most 0.1 |

- **vkbench's 4,000 cubes in one draw drew `draws_4000`'s picture** through both backends, 0 of 2,304 points apart,
  and vkbench passed 17 of 17. The medians, a frame:

  | | draw+submit | from submit to the fence | the fence from the first draw |
  |---|---|---|---|
  | xsdk, `draws_4000` | 1,162 us | 806 | 1,968 |
  | xsdk, `instances_4000` | 85 | 991 | 1,076 |
  | vulkan4xenon, `draws_4000` | 3,857 | 371 | 4,228 |
  | vulkan4xenon, `instances_4000` | 150 | 989 | 1,139 |

  vkbench's gpu figure runs from the submit's end to the fence, and `draws_4000`'s GPU works through its long submit,
  so that figure alone is larger for `instances_4000`; its fence lands sooner by the frame, at 0.55 and 0.27 of
  `draws_4000`'s. A frame's stream fell from 180,416 and 244,454 dwords to 1,848 and 1,865.
- **Nothing else moved:** xsdk_test passed 459 of 461, the 2 the controller checks with no pad; vulkan4xenon_test
  492 of 492 twice; Dusklight's title scene ran at its frame rates before.
- **Milestone 47 is done:** each of docs/scope/47-instancing.md's "Done when" holds; lists draw in one draw, indexed or
  not, and strips, fans and draws past a packet go an instance at a time, as the scope left them.
