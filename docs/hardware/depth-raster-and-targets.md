# Hardware results: Depth, raster state and render targets

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Depth and stencil, milestone 13 (2026-10-10)

`build/xsdk_test.xex` ran with `test_depth` (log: `results/2026-10-10-milestone-13/xsdk.log`, with the user's
screenshot of the last depth-tested frame). All 143 checks passed, and the console went back to Aurora.

- **With the depth test on, all 59 checked frames were right.** Each resolve cleared depth to 0.5 and stencil to 0.
  - **Back to front:** the near rectangle covered the far one.
  - **Front to back:** the far rectangle stayed out of the near one's area and showed only beyond it.
  - **Stencil:** a rectangle tested for stencil equal to 1 drew only where a mask had replaced the stencil with 1.
  - **The cleared depth:** a rectangle at 0.75 stayed hidden behind it, and one at 0.25 showed.
- **With the depth test off, all 9 checked frames got exactly the two depth checks wrong:** the far rectangle in the
  front-to-back overlap, and the one behind the cleared depth. Every other check stayed right.
- **The screenshot shows the same at each check point,** with the colour shift of the last capture (3D33D0 for 4040E0
  in the front-to-back overlap). The far rectangle is cut where the near one is, magenta fills only the mask, and the
  rectangle behind the cleared depth doesn't show.
- **Setting the depth and stencil on their own works.** The SDK writes `RB_DEPTHCONTROL` and `RB_STENCILREFMASK` per
  draw by themselves, where libxenon writes `RB_DEPTHCONTROL` within its 9-register control block (xe.c:1372-1376),
  and the GPU took them.

With that, milestone 13 is done.

## Raster and blend state, milestone 14 (2026-10-10)

`build/xsdk_test.xex` ran with `test_raster` (log: `results/2026-10-10-milestone-14/xsdk.log`, with the user's
screenshot of the last frame). All 152 checks passed, and the console went back to Aurora.

- **All 59 checked frames held all 24 points.** Each point was worked out on the CPU, the blends within 2 per channel.
  - **Blends over a base:** alpha (half-transparent orange over blue, 80807F), additive with green clamped (C0FFD0),
    source less destination with green going negative and clamping to 0 (A00060), and max (C0D090).
  - **The write mask:** only the red and blue of a magenta overlay landed on green, giving E0E0E0.
  - **Culling, with front faces clockwise:** culling back drew the clockwise rectangle and dropped the mirrored one,
    and culling front did the reverse.
  - **The scissor:** its top-left and bottom-right pixels drew, and the pixel just left of it and the one just below
    it didn't. The bottom-right corner is exclusive, at least in y; no point checks just right of it.
  - **The viewport:** a draw over all of clip space filled the viewport's rectangle and nothing beside or below it.
  - **Depth bias:** over a base at depth 0.5 under a less-than test, an unbiased rectangle at the same depth stayed
    hidden, and the same rectangle biased by -0.01 showed.
- **The depth clear of 1.0 holds.** The base in the depth bias cell drew, which a depth clear of 0 would have stopped;
  that was the float rounding fixed before the run.
- **The screenshot shows the same at each check point.** The greys and the lighter blends land within a few steps of
  their targets (80807D, C2FFCF, BFD592, E0E0E0, 7E7E7E). Saturated colours shift as in earlier captures (CB3040 for
  E04040, 8D0059 for A00060, EC7A06 for FF8000). The screenshot's edges are only good to a few pixels, after the
  scaler and the crop. The log's checks pin the scissor's edges to the pixel, and the viewport's to within 3 pixels.
- **Setting blend and raster state on their own works.** The SDK writes `RB_BLENDCONTROL0`, `RB_COLOR_MASK`,
  `PA_SU_SC_MODE_CNTL` and the four `PA_SU_POLY_OFFSET` registers per draw, and the scissor and viewport between
  draws. libxenon packs the blend and cull fields into its control block (xe.c:1451-1455, 1505-1511). The GPU took the
  SDK's separate writes mid-frame.
- **The slope term of depth bias isn't tested.** The API takes it, but this run only used the constant term.

With that, milestone 14 is done.

## Triangle fans, and raster facts through vulkan4xenon (2026-10-11)

vulkan4xenon's milestone 3 title ran at xsdk `604bdfb` (log and two captures: `results/2026-10-11-fans-and-raster/`).
All 45 checks passed, and the console went back to Aurora. It drives xsdk's state blocks through Vulkan. Along the
way it settled what xsdk's own tests hadn't:

- **Triangle fans draw.** `XSDK_PRIMITIVE_TRIANGLE_FAN` (Xenos's `kTriangleFan`, xenia:src/xenia/gpu/xenos.h:50), on
  16-bit indices: four indices from the top left filled the quad to its edges.
- **Facing is decided after the viewport.** vulkan4xenon's viewport has a positive y scale, the reverse of xsdk's.
  Culling still followed winding as the triangle looks on screen, clockwise with `front_clockwise` set.
- **Pixel centres sit on whole coordinates under `PIX_CENTER_D3D`.** With the viewport moved half a pixel up and
  left, edges at x = 600.25 and 700.25 covered columns 600 to 699, and the same in y. That's what centres on halves
  give for Vulkan's coordinates, and what Xenia says of `kD3DZero` (xenia:src/xenia/gpu/xenos.h:861-866).
- **The scissor's right edge is exclusive too.** Milestone 14 showed the bottom edge only. Here, a 60 by 50 scissor at
  (280, 510) drew pixel (339, 559), but not (340, 535) or (310, 560).
- **Reverse subtract and min blend** as their names say, within 2 per channel: destination less source, and the
  smaller of each. Milestone 14 had covered alpha, additive, subtract and max.
- **A colour write mask of 0 with stencil replace** wrote the stencil and no colour.
- **Depth bias in depth units:** -0.01 pulled a quad at 0.3 in front of an equal-depth one under less-than, as in
  milestone 14. Here it was given as -0.01 x 2^24 in Vulkan's units and divided back.

## Hierarchical depth, milestone 30 (2026-10-13)

Draws that test depth now skip hidden pixels before the pixel shader, through Xenos's only early rejection, hierarchical
depth (xenia:src/xenia/gpu/xenos.h:893-894). Xenia names `RB_HIZCONTROL`'s bit 0 hiz_write_enable and bit 1 hiz_enable
(xenia-canary:src/xenia/gpu/registers.h:822-831, from its commit `692cd59`), and nothing public had more, so discovery
probes settled the rest. Each drew full-screen and smaller quads, checked every pixel against the CPU's depth test, and
read what the buffer holds back through columns at many depths, with depth itself cleared past them
(`probe_hiz_discovery*.c` and their logs; built from xsdk without the milestone's code and with `xsdk-probe.patch`,
which lets them pick the resolve's `RB_HIZCONTROL` and the extra passes below; runs 1 to 6 on `db55e35`, run 7 on
`079f061`). Logs: `results/2026-10-13-milestone-30/`.
- **Bit 0 writes the buffer and bit 1 tests it.** Eight full-screen quads through a 64 multiply-add pixel shader behind
  a near quad took 20067 us with 0 and with 1, 367 Mpixel/s as drawn ones, and 241 us with 2 and 242 with 3, 30
  Gpixel/s or 61 pixels a clock; with 2 alone they were rejected against what the run with 1 had written
  (`probe_hiz_discovery.log`). XAM leaves 0 in `RB_HIZCONTROL` and 0x00000FFF in `RB_HIZ_CLEAR`.
- **Bit 4 turns the test to greater-than.** With it, less-than draws over a buffer cleared far were all rejected, and
  greater-than draws over one cleared to 0 drew right and their hidden pixels were rejected; without it greater-than
  draws were tested as less-than ones (`probe_hiz_discovery2.log`). Bits 18 to 26 seem to move the buffer: each hid
  pixels it shouldn't at the end of the target, 512 for bit 18 and twice as many for each bit up; bit 27 hid 479232
  and bit 28 819200, from the top. Bits 2, 3, 5 to 17 and 29 to 31 changed nothing seen. xsdk uses bits 0, 1 and 4.
- **The test ignores the depth compare.** A draw with always and bit 1 was rejected behind a nearer quad
  (`probe_hiz_discovery.log`).
- **A resolve clearing depth with bit 0 sets the buffer from `RB_HIZ_CLEAR`.** Without bit 0 the buffer kept what it
  held: after a near quad at 0.438 and a clear, columns from 0.469 on stayed hidden. With bit 1 too, the buffer
  rejected the copy itself (`probe_hiz_discovery.log`). `RB_HIZ_CLEAR`'s low 11 bits are depth in 2048ths: 0x400 hid
  depth from 0.5 + 1/2048 up and passed 0.50043, 0x200 hid from 0.25, and 0x7FF hid nothing, up to 1.0 with
  less-equal; the bits above are ignored, 0x800 holding 0 and 0xC00 0x400 (`probe_hiz_discovery2.log`,
  `probe_hiz_discovery3.log`). So xsdk writes there the top 11 bits of `RB_DEPTH_CLEAR`'s depth.
- **What changes the buffer.** Killed pixels and draws that test without writing depth left it alone; equal depths
  passed less-equal and equal; 48 overlapping rectangles at random depths, less-than and less-equal, came out right
  over clears to 1 and 0.5 (`probe_hiz_discovery.log`, `probe_hiz_discovery2.log`). The test takes depth bias: a decal
  at 0.51 biased by -0.02 drew over 0.5 everywhere, as with the buffer off, and so did greater-than's mirror of it
  (`probe_hiz_discovery5.log`). It covered a 1280x1024 target whole (`probe_hiz_discovery3.log`).
- **Pixels the test rejects skip stencil.** A far quad failing depth everywhere, its depth-fail operation replacing
  stencil, marked 96 of 921600 pixels with the test on and every one with only the write on
  (`probe_hiz_discovery2.log`).
- **A draw's first block can test old values.** After a clear, or a draw writing the buffer, the next draw tested,
  where its first triangle starts, what the buffer held before: 199 pixels of a full-screen quad, (1248, 0) to
  (1278, 7), its first triangle's part of the top right 32x8 pixels, and 22 at the top right of a 200x200 rectangle;
  in 640x480 and 1280x1024 targets alike, and with the resolve's rectangle square (`probe_hiz_discovery3.log`). After
  a draw nearer, that only rejects less; after a clear or a draw farther, it hides what should show. After each clear:
  `EVENT_WRITE` CACHE_FLUSH changed nothing, and SC_WAIT_WC hung the GPU, after the target was set and in the resolve
  alike (`probe_hiz_discovery4.log`, `probe_hiz_discovery5_wait_in_resolve.log`); one-pixel draws testing the buffer
  left 71 of the 199 pixels; a full-screen draw testing it put every pixel right (`probe_hiz_discovery6a.log`). So did
  the resolve's rectangle drawn once more testing it, in copy mode with the null copy command, in depth-only mode, or
  as two triangles in depth-only mode at z 1 testing less-than or at z 0 testing greater-than, which the buffer
  rejects whole; in no-operation mode that pass hung the GPU (`probe_hiz_discovery7a.log`, `probe_hiz_discovery7f.log`,
  `probe_hiz_discovery5_no_operation_pass.log`).

So xsdk:
- after a resolve that clears depth, writes the buffer from the clear, then draws the resolve's rectangle again in
  depth-only mode, which Xenia takes to skip the pixel shader (xenia:src/xenia/gpu/xenos.h:889-907), with depth
  tested with never and the buffer tested from the side that rejects it whole: at z 0 testing greater-than, or over a
  clear to 0 at the rectangle's z of 1;
- takes the clear's side for the buffer: below 0.5 greater-than, else less-than;
- in `xsdk_gpu_set_depth_stencil`, tests the buffer for compares on that side, never, equal and the clear's two, and
  writes it when they write depth; leaves the test off when a stencil fail operation isn't keep;
- leaves the buffer off until depth is next cleared after a depth write with a compare off that side, which can push
  depth past the buffer's bound, after a target of another size, samples or depth tile, and when a recording begins
  or runs; multisampled targets aren't tried and keep it off.

Then, with the milestone's code on top of milestones 31, 33 and 34 (`a5eaa6f`):
- **probe_hiz** (`probe_hiz.log`): 16 hidden full-screen quads through the long shader took 473 us with the buffer on
  and 40124 us off, 84.8 times as fast, less-than over a clear to 1, and 474 us against 40124, greater-than over a
  clear to 0; every pixel kept the near quad's colour both ways. A resolve clearing colour and depth took 319 us, 290
  clearing colour alone; on `a5eaa6f` they took 290 and 291 (`probe_hiz_main.log`). With the rectangle's second pass
  not rejected, at z 1 over a clear to 1, a resolve clearing depth took 424 us (on `079f061`).
- **xsdk_test passed 282 of 284** (`xsdk_test.log`), the two failures the controller's, which was disconnected
  (`XamInputGetState` returned 0x48F). 8 hidden full-screen quads through the long shader took 239 us, 8 drawn ones
  20065; 12 frames of near and far rectangles, less-than and greater-than over clears to 1, 0.75 and 0, each ending
  with near depth everywhere and the next drawing far over it first, held no wrong pixel. A run before it, the
  controller connected, passed all but one check: pacing at three buffers and every vblank missed one, as runs that
  evening did with and without the milestones (milestone 34, above) (`xsdk_test_pacing_missed.log`). On milestone 32
  alone the same code passed 276 of 276, the controller connected (`xsdk_test_on_32.log`); of two runs before that,
  one missed a vblank in replay (`xsdk_test_on_32_replay_missed.log`), and one's log stopped 42 s in, during scale's
  10-second show, with no exit line (`xsdk_test_on_32_cut_short.log`).
- **Broken on purpose,** the resolve leaving the buffer uncleared when it clears depth, 6 of the 12 frames held wrong
  pixels, 5499024 in all, the far quads hidden where the frame before had drawn near, and that check failed; so did
  raster's, its depth bias cell hidden by the frame before's (`xsdk_test_hiz_uncleared.log`). A first form of the
  check ended each frame by drawing the near quad's colour everywhere, hiding the far quads' rejection: the probe
  timing each frame's first quad took 34 us there, as rejected, and 2512 us with the buffer cleared
  (`probe_hiz_frames.c`, `probe_hiz_frames_break.log`, `probe_hiz_frames_r5.log`).
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14. Against milestone 31's run the scenes' GPU times rose
  4 to 41 us, most by 25 to 30, the second pass of their one resolve a frame clearing depth, and the CPU's times
  stayed within 4%; vulkan4xenon's state scenes write a dword more a draw, `RB_HIZCONTROL`.

With that, milestone 30 is done on the console but for Dusklight's logo shot: draws testing depth skip hidden pixels,
the buffer stays right across depth clears, writes and compare changes, and every title built with it passes.

## A pixel shader's depth, vulkan4xenon milestone 18's step 3 (2026-10-16)

Aurora's Z textures write each pixel's depth from a texel (vulkan4xenon:docs/ROADMAP.md, "Milestone 18"), so xost
exports `gl_FragDepth` and xsdk has to know which draws do. Xenia takes a pixel shader's depth from export 61's x
(xenia:src/xenia/gpu/shader_translator.cc:1337-1338, dxbc_shader_translator.cc:1591-1594) and never reads
`SQ_PROGRAM_CNTL`'s ps_export_mode (registers.h:145), which xsdk had at libxenon's 2 for every pixel shader
(libxenon:drivers/xenos/xe.c:419). `tests/probe_depth_export.c` drew with `tools/gen_hiz_shaders.py`'s depth shader,
the interpolated colour to `oC0` and c0.x to `oDepth.x___`, at mode 2 and at 3, each draw after a resolve clearing
colour and depth to 1 (log: `results/2026-10-16-depth-export/probe_depth_export.log`).
- **Mode 2 drew nothing.** A full-screen draw at 0.25 writing 0.75, always, then a plain one at 0.5, less-than: of
  921600 pixels, none held either draw's colour, so the plain draw failed everywhere too. Behind a near quad at 0.25,
  the depth shader's draw at 0.75 writing 0.1 showed nowhere, the hierarchical buffer on or off.
- **Mode 3 exports the depth too.** The plain draw at 0.5 showed on every pixel, over the 0.75 written.
- **The hierarchical buffer tests a draw by its polygon's depth, not the one its pixel shader writes.** Behind the near
  quad, the draw at 0.75 writing 0.1, less-than, showed on 162 pixels with the buffer as xsdk set it and on all 921600
  with it off.

So xost gives a pixel shader that writes `gl_FragDepth` ps_export_mode 3, and `xsdk_gpu_set_shaders` reads the mode's
low bit from the pixel shader's record: while it's set, `RB_HIZCONTROL` is 0, and the buffer is kept for the draws
after, as such a draw's depth still passes the depth test and stays within the buffer's bound.

With that, on the console (`results/2026-10-16-depth-export/`):
- **xsdk_test passed 316 of 316** with the user at the pad (`xsdk_test_pad.log`), and 314 without, the two failures
  the controller's (`xsdk_test.log`). Its new check drew, over clears to 1 and less-than, the depth shader at 0.75
  writing 0.1 behind a near quad, and at 0.2 writing 0.8 with a quad at 0.5 drawn over it: of 921600 pixels, none hid
  the first or failed the second.
- **Broken on purpose,** the buffer's control ignoring the shader, or `xsdk_gpu_set_shaders` leaving it as the depth
  setting left it, 921438 pixels hid the first draw each time and the check failed (`xsdk_test_hiz_test_broken.log`,
  `xsdk_test_hiz_put_broken.log`). The quad at 0.5 still showed everywhere, though the buffer wrote during the draw
  from 0.2: it didn't keep that polygon's depth.

## Blend constants, vulkan4xenon milestone 19's step 3 (2026-10-16)

Vulkan's blend constants take Xenos's constant blend factors, `kConstantColor` to `kOneMinusConstantAlpha`
(xenia:src/xenia/gpu/xenos.h:719-722), and the colour they read, `RB_BLEND_RED` to `RB_BLEND_ALPHA`, four floats from
0x2105 (xenia:src/xenia/gpu/register_table.inc:506-509), which Xenia hands D3D12 as its blend factor
(xenia:src/xenia/gpu/d3d12/d3d12_command_processor.cc:2937-2948). xsdk_test's raster test draws two cells by them
(`results/2026-10-16-blend-constants/`):
- **By a colour's channels:** source times (0.25, 0.5, 0.75) plus destination times one less them came out within a
  step of the CPU's sums, red to blue as the registers run.
- **By its alpha:** source times 0.6 plus destination times 0.4, the colour channels 0, so a draw reading the colour in
  place of the alpha would have shown the destination alone.
- **Each draw's own:** the constants were set before each of the two draws, and each blended by its own.
- **Written alpha first,** the four registers reversed, both cells missed and every other point held
  (`xsdk_test_s3_broken.log`). xsdk_test passed 318 of 318 with the user at the pad (`xsdk_test.log`).

## Float, 10-bit and 64-bit targets and four at once, vulkan4xenon milestone 25 (2026-10-16)

xsdk_test on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-25/`), each target resolved into a
texture of the format it converts to and every texel read back by value. The first run failed eight checks
(`xsdk_test_mode_2.log`), which settled two of the milestone's questions:
- **`ps_export_mode` counts the colours a pixel shader exports,** from bit 1, depth in bit 0, as R600's
  `SQ_PGM_EXPORTS_PS` does (radeonhd:src/r600_exa.c:164, one colour 2). A shader exporting `oC0` to `oC3` at
  libxenon's 2 left targets 1 to 3 at their clears, and target 0 held 1 1 0.2 0.25 where both draws should have left
  1 0.8 0.4 1. At 8, each target took its own export. Xenia never reads the mode (xenia:src/xenia/gpu/registers.h:145).
  xost now writes the count from `oC0` to the highest output, so one colour stays 2 and one with depth 3, as before.
- **A 64-bit target's clear takes its red and green from `RB_COLOR_CLEAR_LO`** and its blue and alpha from
  `RB_COLOR_CLEAR`, the other way round from Xenia (xenia:src/xenia/gpu/draw_util.h:565-567): 16_16_16_16 and
  16_16_16_16_FLOAT cleared to 0.25 0.5 0.75 1 read back 0.75 1 0.25 0.5.

With both fixed (`xsdk_test_alpha_quarter.log`, then `xsdk_test.log`):
- **Every format held its clear and a quad's colour,** each channel in place: 2_10_10_10, its 7e3 float, 16_16_16_16
  with its sign, 16_16_FLOAT, 16_16_16_16_FLOAT and 32_FLOAT, past 1 and below 0, resolved into A2B10G10R10, R16G16F,
  R32F or R16G16B16A16F with `RB_COPY_DEST_INFO`'s float number format for the floats.
- **Which targets blend,** a quad added onto itself: 2_10_10_10, 7e3 and 16_16_16_16 doubled every texel.
  16_16_FLOAT and 16_16_16_16_FLOAT doubled none, 1.5 and 1000 coming out 65536 and 131008, and 32_FLOAT gave NaN,
  so the float targets don't blend.
- **A 2_10_10_10 target rounds the source to its own bits before it blends:** `oC1` at alpha 0.25 blended by its
  alpha came out 0.533 0.733 0.333 where 0.6 0.7 0.35 was worked out, which is the blend at 1/3, 0.25 in 2 bits. The
  check now blends at 1/3, which 2 bits hold.
- **Four targets at once:** 8_8_8_8, 2_10_10_10, 16_16_16_16_FLOAT and 32_FLOAT, set in `RB_COLOR_INFO` and
  `RB_COLOR1_INFO` to `RB_COLOR3_INFO` in one packet, a 64-bit target taking twice a 32-bit one's tiles, each blended
  by its own `RB_BLENDCONTROL` and masked by its own four bits of `RB_COLOR_MASK`, and each resolved by pointing
  `RB_COLOR_INFO` at it.
- **Broken on purpose,** each of the five sets failed the checks `xsdk_test_breaks.py` names for it and only those
  (`xsdk_test_broken_a.log` to `_e`). xsdk_test passed 359 of 359, a button pressed. Its texel compare had taken a NaN
  as near, so 32_FLOAT's blend line counted every texel doubled; it no longer does.

## Raster state, vulkan4xenon milestone 26 (2026-10-16)

xsdk_test on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-26/`):
- **Two-sided stencil works as Xenia reads it** (xenia:src/xenia/gpu/registers.h:799-834): with `backface_enable` set,
  back faces took `RB_DEPTHCONTROL`'s `_bf` fields and `RB_STENCILREFMASK_BF`, the two-sided cell's resolved words
  holding 0x11 for the front face's mark and 0x22 for the back's.
- **User clip planes clip in clip space,** keeping where dot(the exported position, plane) >= 0, as Xenia applies them
  (dxbc_shader_translator.cc:1033-1053): `PA_CL_CLIP_CNTL`'s `ucp_ena` bits and `PA_CL_UCP_0_X` to `PA_CL_UCP_5_W`
  cut planes 0, 3 and 5's cells at their lines, and a target set left nothing cut after.
- **A point's size is its full width in pixels from `oPts.x`,** sprites of 24 and 64 pixels as wide as that, with
  `PA_SU_POINT_MINMAX` at radii 0 to 0xFFFF; `gl_PointCoord`, the pixel parameters' |zw|, ran 0 to 1 from the
  sprite's top left. **The console needs `vs_export_mode` 2 for it:** the break leaving the mode 0 failed the sprite
  check as well as the compiler's (`xsdk_test_broken_s3c.log`), which Xenia, not reading the mode, couldn't show.
- **Wireframe and point fill:** dual mode with both polygon types lines, or points, drew a quad as its triangles'
  edges, or its corners, and nothing inside. The first run failed it (`xsdk_test_fill_unsigned.log`): the test placed
  the quad with `-FILL_HEIGHT`, an enum constant made unsigned by `CLEAR_ARGB` past `INT_MAX`, so its bottom corners
  went far off screen and only the top edge and corners drew (`xsdk_test_fill_constants.log` logs the constant,
  0x4B360B61 for about -0.22), found against a throwaway probe that drew the same quad right in each state the test
  sets. With `-(FILL_HEIGHT / (HEIGHT / 2.0f))` the check passes.
- **Broken on purpose,** each of the nine sets failed the checks `breaks.py` names for it (`xsdk_test_broken_s1a.log`
  to `_s4b`). xsdk_test passed 364 of 366, the two left the controller's, no button pressed.

## The pass after a depth clear, milestone 49 (2026-10-20)

`tests/probe_hiz_pass.c` drew xsdk's pass after a depth clear over other rectangles, one case a boot (logs:
`results/2026-10-20-milestone-49/`). Each case was checked with milestone 30's sequences after a clear and xsdk_test's
12 frames, and the last rounds added 64 rectangles of scattered sizes and places and 16 whose first block lies in the
top two rows of blocks, each the first draw after its own clear.
- **With no pass,** every scattered rectangle went wrong in the top right block of its first row of blocks, 6,560
  pixels over the 64, and 13 of the 16 in the top rows went wrong.
- **Where the pass lies decides which draws it puts right.** The top right block alone fixed nothing. Two blocks
  there fixed the 200x200 draw but left the full-screen draw's 199 pixels, whose first block they cover. Two at the top
  left passed the scattered rectangles but left 174 pixels wrong in a 64x100 draw starting in them.
- **The top 8 rows, the whole target's width,** put every pixel right in every check, for 0.99 to 1.13 us over a
  resolve clearing colour alone (269.9 us at 1280x720), where the whole target's pass took 29.4 to 29.5. xsdk draws the
  pass there since.
- **Skipped where the buffer stays off:** multisampled targets and targets past 1280x1024 get no pass
  (`xsdk_gpu_hiz_fits`).

## Depth clamp, milestone 61 (2026-10-22)

Fast3D turns on `GL_DEPTH_CLAMP` (docs/scope/61-fast3d.md, "Depth clamp"). Xenos turns clipping off with
`PA_CL_CLIP_CNTL`'s `clip_disable`, bit 16 (xenia:src/xenia/gpu/registers.h:547), which Xenia takes as depth clamp
and as user clip planes off (xenia:src/xenia/gpu/d3d12/pipeline_cache.cc:885-886, 1508). xsdk_test's depth clamp
checks drew a rectangle at w = 1 across the near plane, z from -0.5 to 0.5, and one across the far plane, z from 0.5
to 1.5, depth cleared to 0.5 and compared ALWAYS, each with clipping on and off, then resolved its depth and read it
back (`results/2026-10-22-milestone-61/xsdk_test.log`):
- **With clipping on,** nothing beyond either plane is drawn, and the depth there stays 0.5.
- **With `clip_disable`,** the rectangles draw beyond both planes, their depth clamped: 0 (`000000`) where z is
  -0.2475, and 1 (`FFFFFF`) where it's 1.2525. Inside the planes depth is z, as with clipping on (0.2525, 0.7525).
- **User clip planes do nothing while clipping is off:** a plane set after `clip_disable` cut nothing, and the same
  plane set with clipping on cut as before.

So `XsdkRaster`'s `depth_clamp` clamps depth as OpenGL's and Vulkan's do, and a title can't have it and user clip
planes at once. With `clip_disable` never set (`tests/breaks/depth_clamp_off.patch`), the three checks with depth clamp
on failed and no other (`results/2026-10-22-milestone-61/xsdk_test_break_depth_clamp.log`). Both runs failed only the
controller's two checks besides, its pad off.

**It isn't their depth clamp, though: `clip_disable` stops all clipping,** where theirs stops only the near and far
planes. Starship drew through libultraship's Fast3D with it on, as Fast3D's OpenGL backend turns on `GL_DEPTH_CLAMP`
(lus:src/graphic/Fast3D/backends/gfx_opengl.cpp:668), and the console's captures of its intro showed triangles with a
vertex behind the camera drawn wrongly: in the corridor cutscene only the corridor's far end, in a box, its near walls
missing, and a flat triangle across the Arwing passing Corneria
(`results/2026-10-22-milestone-61/starship_clip_disable.png`). With clipping on and z clamped into 0 to w in the vertex
shader where w is positive, the same frames drew the corridor whole (`starship_clipping_on.png`). A title that wants
OpenGL's depth clamp does that; `depth_clamp` suits geometry that stays in front of the camera.

## Hierarchical depth on surfaces narrower than their pitch, milestone 67 (2026-10-27)

vulkan4xenon's small depth test drew a near quad at 0.25 on the left half and a far one at 0.75 on the right of 16x16
and 8x8 sampled D24S8 targets, after a resolve that cleared depth to 1 and the hierarchical buffer from it. Each such
target is 32 texels resolved across an eDRAM pitch of 160. Logs: `results/2026-10-27-milestone-67-hiz-pitch/`.
- **The far quad landed in the top 4 rows alone,** on every target, 16 and 8 rows high alike, and the near quad whole:
  the rows below kept the clear, 1.0, read back from memory and sampled (`before_round15.log`). Drawing the far quad
  first changed nothing (`before_far_first.log`). Xenia, which models no hierarchical buffer, drew them right.
- **That fits a clear that runs through the buffer as though the resolve were as wide as the pitch:** 32 by 16 or 32
  by 8 texels' worth reach only part of the first 4 rows of a 160-pixel pitch, and the rows past them keep what earlier
  draws left there, which rejected the far quad and not the near one. Milestones 30 and 49 checked only targets whose
  width is their pitch, 640, 1280 and 1280x1024.
- **So xsdk keeps the buffer only where the resolved width is the surface's pitch** (`xsdk_gpu_hiz_fits`), and leaves
  it off for the rest. Then every small depth check passed, 565 of 565 in vulkan4xenon_test (`after_round18.log`);
  with the check undone, the memory and sampled checks failed again, the far quad in its top 4 rows alone
  (`break_hiz_kept_narrow.log`).
