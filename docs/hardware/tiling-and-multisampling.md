# Hardware results: Tiling and multisampling

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Multisampled targets, milestone 32 (2026-10-13)

`xsdk_gpu_set_target_samples` and `xsdk_gpu_set_target_samples_at` take 1, 2 or 4 samples a pixel, and
`xsdk_gpu_target_sample_tiles` counts their eDRAM tiles; the three calls without samples take 1, so vulkan4xenon builds
as it is. `RB_SURFACE_INFO` holds the count (xenia:src/xenia/gpu/registers.h:670-679), a pixel's 2 samples take two
rows of eDRAM and its 4 a square of two by two (xenia:src/xenia/gpu/shaders/edram.xesli:27-32), and a resolve averages
them with `RB_COPY_CONTROL`'s sample select, 4 for samples 0 and 1 and 6 for 0 to 3 (registers.h:858; xenos.h:1000-1008;
libxenon:drivers/xenos/xe.c:1096-1105). Logs: `results/2026-10-13-milestone-32/`.

A probe settled the rest before the test (`probe_msaa.c`, built from xsdk at the milestone's code commit with
`xsdk-probe.patch`, which puts back libxenon's `PA_SC_AA_CONFIG` values, as xsdk had them then, and lets the probe set
the resolve's; `probe_msaa.log`). Each case cleared a 256x128 target with a resolve, drew a triangle, resolved, and
counted the pixels near its edges at each blend of its colour and the clear colour:
- **`PA_SC_AA_CONFIG` takes the samples less one.** Its fields are the count and, from bit 13, the farthest sample from
  a pixel's centre in 16ths of a pixel (Linux:drivers/gpu/drm/msm/registers/adreno/a2xx.xml:1540-1543). With 0x8001
  at 2 samples and 0xC003 at 4, the value XAM leaves ("A resolve needs multisampling off"), edges blended: of 1290
  pixels near them, 247 half way at 2 samples, and 118, 138 and 116 a quarter, half and three quarters of the way at 4.
  Every pixel off the edges came out as at 1 sample. libxenon's 0x8002 and 0xC004 (xe.c:1738-1740), which it never
  runs (xe.c:1004), fail: at 2 samples no pixel blended, the edges as at 1 sample; at 4 the resolve wrote every other 4
  pixels of a row and left half the pixels unwritten.
- **A resolve needs the target's value too.** With 0 there, a 2-sample resolve wrote every pixel wrong, the first ones
  0, and a 4-sample one left half the pixels unwritten.
- **Draws need `PA_SU_SC_MODE_CNTL`'s msaa_enable** (registers.h:474), which libxenon sets with samples
  (xe.c:1411-1412): without it, at 2 and 4 samples alike, the edges came out as at 1 sample.
- **Where the samples sit.** An edge rising one pixel over 256 columns, and one moving a pixel over 128 rows, give each
  sample's offset down and across. 1 sample sits at the centre, as the half-pixel edges assume
  (xenia:src/xenia/gpu/draw_util.cc:837); 2 at a quarter of a pixel either side of it, down and across; 4 at an eighth
  and three eighths either side, each at an offset of its own down and across. The farthest, 4/16 and 6/16 of a pixel
  each way, are the farthest-sample fields of 0x8001 and 0xC003. Which offsets pair up into one sample, and which
  sample is which, the sweeps don't show; Xenia takes sample 0 of 2 for the top one (draw_util.h:317-320).

Then, with xsdk setting 0x8001 and 0xC003:
- **xsdk_test passed 267 of 269** (`xsdk_test.log`), the two failures the controller's, none connected:
  `XamInputGetState` returned 0x48F. Over four rounds, a triangle with a shallow, a steep and a diagonal edge, drawn
  at 1, 2 and 4 samples into a 240x128 target, in xsdk's layout and placed as vulkan4xenon places targets, with raster
  state set after the target, resolved into a tiled A8R8G8B8 texture. Counted over the rounds, the pixels near the
  edges held the clear colour 2844 times at 1 sample and the triangle's 2032; at 2, the clear colour 2368 times, half
  way 956 and the triangle's 1552; at 4, 2132 times, then a quarter, half and three quarters of the way 464, 500 and
  452, and the triangle's 1328. No pixel near the edges held anything else, and every pixel off them was as the CPU
  works it out, placed or not. The 4-sample target, 240 pixels wide, counts 8 tiles across as its texture's
  256-texel pitch does, so the resolve across the pitch read it where it was drawn.
- **Broken on purpose,** the resolve copying sample 0, the pixels near the edges at 2 and 4 samples were all one
  colour or the other, 2836 and 2040, and the four checks at 2 and 4 samples failed, besides the controller's
  (`xsdk_test_one_sample.log`).
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14, its xsdk scenes' CPU and GPU times within 3% of
  milestone 29's. A first vkbench run's log stopped 12.8 s in, after "xsdk: opened", with no exit line, while the
  console reported no title running (`vkbench_cut_short.log`); the cause isn't known, and run again it passed.
- **A vblank missed at times this evening:** two runs of this milestone's earlier builds each missed one, in replay and
  in pacing's 2 buffers at every vblank, and so did xsdk_test at `db55e35`, before the milestone, in replay
  (`xsdk_test_before.log`). The runs recorded above missed none.

With that, milestone 32 is done: a title can draw into targets of 2 and 4 samples, resolves average them, and every
title built with it passes on the console.

## Milestones 33 and 34 on top of milestone 32 (2026-10-13)

The runs above were of milestones 33 and 34 on `db55e35`. Moved onto milestone 32, each ran its checks again, built
clean at xsdk `75e17eb` and `ca0fd64` (logs: the `_on_32` ones in `results/2026-10-13-milestone-33/` and
`results/2026-10-13-milestone-34/`). The controller was disconnected throughout, so its two checks failed in every run
(`XamInputGetState` returned 0x48F).
- **Milestone 33:** xsdk_test passed 274 of 276, milestone 32's multisampling checks among them, the stripes' contrast
  0, 0, 0, 0.501, 1.000 and 1.000 as before. With the field left out, every quad came out grey and the check at 16
  failed; replay missed two vblanks in that run. vulkan4xenon_test passed 80 of 80 and vkbench 14 of 14, its times
  within 1.1% of milestone 32's run.
- **Milestone 34:** xsdk_test passed 275 of 277 and missed no vblank. Eight waits after a 1280x720 resolve returned
  1.4 to 2.4 us after their fences, the resolves taking 271 to 272 us, and the assert held through every test,
  milestone 32's multisampled draws among them. Sleeping first, the waits returned 186 us to 1.66 ms late, but for one
  whose sleep ended before its fence passed, 3.2 us, and that check failed. probe_draw_after_resolve stopped at the
  assert, now at src/gpu_draw.c:328. vulkan4xenon_test passed 80 of 80 and vkbench 14 of 14, its CPU times within 2%
  of milestone 33's run and its GPU times within 4%.

## Tiling's registers and packets, milestone 44 step 1 (2026-10-17)

`tests/probe_tiles.c` on the console, its cases 1 to 4 twice and 5 to 10 each alone from a fresh boot
(docs/scope/44-tiling-and-msaa.md, step 1). Logs: `results/2026-10-17-milestone-44-step-1/`.
- **A window offset moves a band to eDRAM's top.** `PA_SC_WINDOW_OFFSET` at (0, -64) put a 256x128 target's rows 64
  to 127 at eDRAM rows 0 to 63, under a 256x64 `PA_SC_SCREEN_SCISSOR`, every pixel and nothing else
  (`probe_tiles.log`, `probe_tiles_2.log`, case 1). The window scissor moved with the offset, and with
  `window_offset_disable` stayed where it was set, as Xenia has both (xenia:src/xenia/gpu/registers.h:586-633). The
  offset flipped to (0, 64) drew nothing where it belonged (`probe_tiles_flip.log`).
- **`gl_FragCoord` gives the row in the band.** Under the offset, the pixel parameters xost reads with
  `SC_OUTPUT_SCREEN_XY` held each pixel's eDRAM row, 0 to 63, not its row in the target, every one of 16,384 (case 2),
  as Xenia reads them (xenia:src/xenia/gpu/dxbc_shader_translator.cc:705-725). A tiled pass must add the band's top.
- **A resolve lands at a band's rows with `RB_COPY_DEST_BASE` moved.** 32-row bands resolved with the base moved by
  the row times the pitch times 4 bytes landed at rows 32, 64 and 96 of a tiled texture, the rows around them left
  alone (case 3), as Xenia addresses a tiled texture in 32-row steps (xenia:src/xenia/gpu/texture_address.h:190-207).
  Not moved, every band landed at row 0 (`probe_tiles_nomove.log`).
- **Depth stays in eDRAM across bands with `RB_DEPTH_INFO`'s base moved.** Four 32-row bands drew a fill and a near
  quad, then a far quad hidden behind the near one, each band's depth at its own base, one wrapping from tile 2044
  past 2047 to 3: every pixel right in both passes (case 4).
- **The hierarchical buffer doesn't follow the depth base; bits 18 to 26 of `RB_HIZCONTROL` move it, in 512
  pixels.** With the bits left at 0, every band's drawn quads were rejected against band 0's near depth, 24,576 pixels
  wrong. Moved by the band's 32 rows of a 320-pixel pitch over 512, 20 a band, every pixel was right. Moved by the
  band's 8 eDRAM tiles, band 1 overlapped band 0's and lost 1,024 pixels. Hidden quads took 3 us for 8 full-band quads
  of the long shader against 185 us drawn, so the buffer rejected them. Milestone 30 saw the same unit from the other
  side ("Hierarchical depth, milestone 30": 512 pixels for bit 18).
- **Predication works as Xenia models it, with `PM4_SET_BIN_MASK` and `PM4_SET_BIN_SELECT`.** A type-3 packet with
  header bit 0 ran only where select and mask shared a bit, over all 64 bits: masks 1, 2, 1 << 32 and all ones under
  selects 1, 2 and 1 << 32 landed and skipped as xenia:src/xenia/gpu/command_processor.cc:704-713 and 815-828 say, in
  the ring (case 5) and in a recording run with `PM4_INDIRECT_BUFFER` (case 8). Without the bit every draw landed
  (`probe_tiles_nopred.log`). Each register's two words sent the other way round gave the same (case 6), so which word
  is high isn't known: the probe sends both registers alike.
- **The one-word packets wedge the GPU.** `PM4_SET_BIN_MASK_LO` (0x60) and the three after it, sent alone, never let
  the fence land: 0x1740 read 0x80050110, busy, and 0x07D8 0x20007FFF, bit 29 set beside the 0x7FFF it holds at title
  start, bit 28 (halted) clear; the read pointer had reached the write pointer (case 7). Xenia handles them
  (command_processor.cc:793-814); the console doesn't. Tiling uses 0x50 and 0x51.
- **XAM leaves predicated draws running.** A predicated draw before any bin packet landed (case 9), on a fresh boot and
  after a title that left both registers all ones and ended (case 10). Whether XAM's own drawing, the Guide over the
  dashboard, is right after that wasn't looked at.

## Tiled passes at one sample, milestone 44 step 2 (2026-10-17)

xsdk's tiled passes (`xsdk_gpu_begin_tiles`, `src/gpu_tiles.c`) on the console: a pass recorded once and run a band of
rows at a time, as step 1 found the registers and packets work. Logs: `results/2026-10-17-milestone-44-step-2/`.
- **Every pixel as untiled.** xsdk_test's tiles checks (`xsdk_test.log`) passed: 1280x720 in 2 bands of 384 rows and
  3 of 256, with triangles across the band edges, xost's `gl_FragCoord` gradient, hidden quads over hierarchical
  depth and a draw given band 0's rows that reaches into band 1; the same with depth whole; four targets, 8_8_8_8,
  2_10_10_10, 16_16_16_16_FLOAT and 32_FLOAT, with depth, 4320 tiles in 3 bands; a 2048x2048 depth-only pass in 2
  bands, its depth resolved a band at a time and then sampled. Each was compared with the same draws untiled.
- **`gl_FragCoord` reads c255.** xost adds the pixel shader's constant 255 to the pixel parameters, and xsdk keeps it
  at 0.5, and 0.5 more than the band's top in a tiled pass (`XSDK_XSC_FRAG_COORD_CONSTANT`). A shader reading it
  leaves c252 to c255 to xsdk.
- **Each break failed what it aims at** (`xsdk_tiles_*.log`, built from `local/m44/step2_breaks.patch`): the window
  offset left at 0, or the resolve's base not moved, failed the 1280x720 frames, the four targets and both 2048x2048
  checks; a band's resolve not clearing failed all those but depth whole; the bin select left all ones, or
  `gl_FragCoord`'s constant left at band 0's, the three 1280x720 frames; the hierarchical buffer left uncleared, the
  two band frames and the four targets.
- **What a band costs** (`probe_tiles.log`, case 11, by the GPU's clock at 1280x720): a band's fixed cost 5 us; a
  fill-bound frame 10,331 us untiled and 10,349 in 3 bands; a vertex-bound one 2,403, 4,515 and 6,622 us in 1, 2 and 3
  bands, each band running every draw's vertices again; a predicated draw outside its band 0 us against 2,103 drawn.
- **Unchanged elsewhere.** vulkan4xenon_test passed 426 of 426 twice and vkbench 14 of 14, built against it; Dusklight,
  its pack rebuilt with this xost, ran its title scene at the frame rates before.
- **Depth whole keeps hierarchical depth off.** Step 1 found bits 18 to 26 of `RB_HIZCONTROL` move the buffer, but a
  recording writes the register with every depth state, so it can't differ a band; and bands keep it on only up to
  1024 tiles of depth, the 1280x1024 milestone 30 checked.

## Render passes past eDRAM in the layer, milestone 44 (2026-10-18)

vulkan4xenon draws a subpass whose attachments pass eDRAM's 2048 tiles as xsdk's tiled pass at one sample: its
commands go once into a recording each band runs, a load drawn back at the recording's start, a store a band's resolve,
depth kept whole at eDRAM's top when it fits and otherwise stored a band at a time and drawn back from its texture.
Logs: vulkan4xenon:results/2026-10-18-milestone-17-part-1/.
- **The hierarchical buffer rejected pixels it shouldn't at a 2048 pitch.** A 2048x2048 shadow map with a colour
  attachment ran in 4 bands of 512 rows, each band's depth 832 tiles, under the 1024 xsdk then allowed the buffer: from
  row 812 on, 300 rows into the second band where the first band's near square had stood, 1,652,496 of 4,194,304
  texels kept the clear's depth (`vulkan4xenon_test_hiz_on.log`). With the buffer off past the 1280x1024 milestone 30
  checked ("Hierarchical depth, milestone 30"), which xsdk now keeps to, tiled or not, every texel was right. Why a
  wider pitch goes wrong isn't known.
- **xsdk keeps pixel constants c252 to c255.** `xsdk_gpu_set_pixel_constants` and `xsdk_gpu_load_pixel_constants`
  assert below `XSDK_PIXEL_CONSTANTS`, so nothing moves `gl_FragCoord`'s constant (c255, "Tiled passes at one
  sample"); the layer refuses a fragment shader whose constants reach c252 and gives `maxUniformBufferRange` as 4032.
- **Checks.** vulkan4xenon_test passed 439 of 439 twice: four attachments of four formats at 1280x720 stored by one
  tiled pass and loaded by the next, an untiled pass loading the depth they left at eDRAM's top, a 2048x2048 shadow
  map stored a band at a time, loaded back and sampled, every texel checked, and the refusals. Each of five break sets
  failed the checks it names. xsdk_test, vkbench, probe_tiles, probe_shader_cost, probe_a0_predicated and Dusklight
  ran as before.

## Multisampled formats and targets, milestone 44 step 3 (2026-10-20)

`tests/probe_msaa.c` on the console, its default group once and its pattern and depth cases each alone from a fresh
boot (docs/scope/44-tiling-and-msaa.md, step 3). Logs: `results/2026-10-20-milestone-44-step-3/`.
- **8_8_8_8, 2_10_10_10, its 7e3 float and 16_16_16_16 take 2 and 4 samples:** drawn, blended as at 1 sample, and
  resolved with every edge pixel at a step of the samples' average. **16_16_FLOAT, 16_16_16_16_FLOAT and 32_FLOAT
  don't average:** drawn right off the edges, their edge pixels resolved between the steps, a half-covered
  16_16_16_16_FLOAT pixel 0.625 1.0625 27.625 -98304 for 0.875 1.375 500.375 -0.5. xsdk refuses those three at 2 and
  4 samples (`xsdk_gpu_set_targets_samples`).
- **Tiles:** each format's held at its count, a 64-bit target's twice a 32-bit one's, and four targets at once
  resolved the non-float ones by value.
- **The sample pattern,** in 16ths of a pixel across, then down, from the pixel's centre: at 2 samples 0 at (-4, 4)
  and 1 at (4, -4); at 4 samples 0 at (-2, -2), 1 at (2, 2), 2 at (-6, 6) and 3 at (6, -6). Copy sample selects 0 to
  3 each copy one sample, and `PA_SC_AA_MASK` bit i, set in every nibble, lets sample i through. At 2 samples sample 0
  is the lower one, where Xenia takes it to be the upper (xenia:src/xenia/gpu/draw_util.h:315-320).
- **Depth resolves:** selects 0 to 3 copy one sample's depth; 4 to 6 average it, where Xenia copies one sample
  (xenia:src/xenia/gpu/draw_util.cc:717-757). xsdk's depth resolves copy sample 0 at every count.
- **Hierarchical depth at 2 and 4 samples,** at 1280x256 with xsdk's buffer and pass after a clear: hidden quads 84
  times as fast, every visible pixel drawn, and milestone 30's and 49's draws after clears all right. xsdk keeps it
  on up to 1280 wide and 1024 rows times samples.
- **Rates,** by the GPU's clock: fills 3.4 Gpixels/s at 1, 2 and 4 samples, 6.9, 13.8 and 27 samples a clock,
  blended as opaque; a 1280x720 resolve 270 us whole at 1 and 2 samples, and 277 in 3 bands at 1, 2 and 4.
- **On the console,** built clean at `654c07e` (local/m44p2/build.sh): xsdk_test 496 of 498, the controller's two
  failing with the pad idle, every new multisample and tiles check passing, the 720p frames tiled at 2 samples in 2
  and 3 bands and at 4 in 3 equal to their untiled references pixel for pixel with hierarchical depth on. Each break
  failed what it names, `msaa_bands2`'s colour wrapping past tile 2047 without hanging the GPU. vulkan4xenon_test 492
  of 492 twice, vkbench 17 of 17.
- **vkbench and code placement:** vulkan4xenon's `uniforms_1000` took 772 us against main's 670, but main with 256
  bytes of code added to gpu_draw.c took 676, and this build with 128 added 733; `states_1000` went 1277, 1300, 1262
  and 1317 over the same four. Padding alone moved them 4 to 5%, and nothing this step changed runs in their draws, so
  the 15% is most likely where code lands; a change in those two scenes needs such a control before it's put down to
  the code.

## Alpha to coverage, milestone 44 step 4 (2026-10-20)

`tests/probe_msaa.c`'s six alpha to coverage cases on the console, each alone from a fresh boot
(docs/scope/44-tiling-and-msaa.md, step 4). Logs: `results/2026-10-20-milestone-44-step-4/`.
- **`RB_COLORCONTROL`'s `alpha_to_mask_enable`, bit 4, works at 1, 2 and 4 samples,** and nothing hung. With it off,
  every sample was covered at every alpha.
- **Offsets 2, 2, 2, 2 (0xAA000017) cover every pixel of a quad alike:** the share of its samples nearest its alpha, a
  tie rounding up. The first alpha covering n samples: at 4 samples 2/16, 6/16, 10/16 and 14/16; at 2 samples 4/16 and
  12/16; at 1 sample 8/16, an alpha test at 1/2. xsdk's `XsdkBlend.alpha_to_coverage` takes these.
- **libxenon's 3, 1, 0, 2 (0x87000017) dither:** each pixel of a quad its own thresholds, the quad's total n/4 of its
  samples at alpha n/4 at every count.
- **The rule:** with offset o, a pixel's n-th of N samples is covered from alpha (4n - o) / (4N), as Xenia reads the
  offsets (xenia:src/xenia/gpu/registers.h:710-721). Samples are covered in index order, sample 0 first.
- **Offset i goes to the quad's pixel at column i & 1, row i >> 1:** under 3, 1, 0, 2 at 4 samples the top right
  pixel covered its first sample from 3/16 (offset 1) and the bottom left from 4/16 (offset 2). Xenia's code takes
  the column as the high bit (xenia:src/xenia/gpu/dxbc_shader_translator_om.cc:1881-1894), so it gives those two
  pixels each other's offsets; with 2, 2, 2, 2 it doesn't matter.
- **On the console** (xsdk_test built clean at `747d3b5`): 501 of 503, the controller's two failing with the pad
  idle, each count's squares covering the samples above at every alpha step and the colour control back to xsdk's
  once the target is set; `xsdk_test_atoc_noenable` and `_offsets0` each failed the three coverage checks alone.
  vulkan4xenon_test 492 of 492 twice and vkbench 17 of 17, vkbench's xsdk backend filling `XsdkBlend` by name.

## A band's depth clear goes on a colour resolve, milestone 44 step 5 (2026-10-20)

vulkan4xenon's 720p pass tiled at 4 samples with depth in bands, the hierarchical buffer on in its 256-row bands, came
out right in band 0 and wrong from band 1 on, the first pass's draws missing, while the layer resolved each band's
stored depth last, so the band's depth clear, and the buffer's, went on a resolve of depth. Resolving depth first, so
the last colour resolve clears, put every pixel right; with depth last again the two checks failed alone, and with the
buffer off in every tiled pass nothing failed either way (vulkan4xenon:results/2026-10-20-milestone-17-part-2/). xsdk's
tiled passes resolve a band's depth before its colour since (`runs_at`, src/gpu_tiles.c). Milestone 17's first part's
2048x2048 shadow map with the buffer on lost pixels from its band 1 too, and cleared on a depth resolve the same way,
so its 2048 pitch, blamed above ("Render passes past eDRAM in the layer, milestone 44"), may not have been the cause;
it hasn't been run again, and the buffer stays off past 1280 wide.

## Multisampling's cost, and Dusklight at 2 and 4 samples, milestone 44 step 5 (2026-10-20)

Logs: results/2026-10-20-milestone-44-step-5/.
- **Samples cost fill nothing; bands cost vertices.** probe_tiles' fill-bound 720p frame took 10,302 us untiled at 1
  sample and 10,320 to 10,331 us at 2 and 4 samples in 2 or 3 bands; its vertex-bound frame 2,374 us untiled and 4,487
  and 6,594 us in 2 and 3 bands at any count, each band running every draw's vertices again. A band's fixed cost 6 us.
- **Through the layer, banding is the replay's cost.** Dusklight's logo shot replayed in 1.1 ms of CPU at 1 sample and
  in 29 ms with every pass with depth forced into 2 or 3 bands, the GPU's work past the replay 3 ms; at 2 and 4 samples,
  where only the EFB's passes tile, 11 and 13 ms of replay and 4 and 6 ms more GPU a frame than at 1 sample.
- **At 2 samples Dusklight dips under 30 fps:** the title scene 28.8 to 29.9 fps, Ordon's village 27 to 28 against 29
  to 30 at 1 sample. Its edges come out blended. Dusklight stays at 1 sample.
