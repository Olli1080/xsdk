# Hardware results: Fences, queries and fill rates

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## A clock the GPU and the CPU both read (2026-10-13)

`probe_timestamp.c`, built as a probe against milestone 33's code on `db55e35`, before milestone 32 came under it,
looked for a GPU time stamp to time fence waits by (log: `results/2026-10-13-milestone-34/probe_timestamp.log`, its
source beside it).
- **The performance counters stood at 0 as XAM left them:** `CP_PERFCOUNTER0_LOW`, `RBBM_PERFCOUNTER0_LOW` and
  `RBBM_PERFCOUNTER1_LOW` (xenia:src/xenia/gpu/register_table.inc:42-52) read 0 and didn't move in 1 ms.
- **With `CP_PERFMON_CNTL` reset and then set to 1, and the counters' selects 0,** written from the CPU or through the
  ring alike, each counted 499,747 to 499,809 in 1,001,764 ns of the CPU's clock: 498.9 a microsecond, near the GPU's
  published 500 MHz. Linux's Adreno 2xx registers name those values PERF_STATE_ENABLE, RBBM1_COUNT and ALWAYS_COUNT
  (Linux:drivers/gpu/drm/msm/registers/adreno/a2xx.xml:719-720, 738-739, 1022-1025).
- **`PM4_REG_TO_MEM` copied each counter into memory** (xenia:src/xenia/gpu/command_processor.cc:1069-1090), the copy
  between the CPU's reads of it before the fence and after: the command processor and the CPU read the same clock.
- **`PM4_EVENT_WRITE_SHD` with its initiator's bit 31 set wrote a clock in place of the packet's value,** as Xenia has
  it (command_processor.cc:1204-1206). Two such writes differed by 6,043,369 while `RBBM_PERFCOUNTER1` moved 6,043,389
  between them, so it runs at the GPU's clock too, from another start, and no register read by the CPU was found to
  hold it. With bit 30 set instead, it wrote the packet's value.
- **Fences, timed by spinning on them:** a fence alone passed 1.3 us after its submit, a 1280x720 resolve 290 us after
  it, four resolves 1,157 us. `xsdk_gpu_wait`, sleeping 1 ms between looks, returned 1.06 to 2.56 ms after the submit
  for each of them.

## Looking at a fence costs the GPU (2026-10-13)

The first build of milestone 34 looked at the fence without a break for up to 2 ms. Its xsdk_test timed each 1280x720
resolve at 287 to 290 us by `RBBM_PERFCOUNTER1` (`results/2026-10-13-milestone-34/xsdk_test_looks_unspaced.log`),
where a wait that sleeps first, as the broken build's does, leaves it 269 us (`xsdk_test_sleep_first.log`). Every
look reads the fence from uncached memory, which the GPU shares. `probe_fence_look.c`, built against that first build,
timed 16 resolves for each way of waiting (`probe_fence_look.log`, its source beside it):

| While the CPU waits | The resolve, mean | The wait's return after the fence, at most |
|---|---|---|
| asleep, then looking once | 134,582 clocks, 269.2 us | (the sleep's) |
| looking without a break | 140,266 clocks, 4.2% longer | 1.4 us |
| looking every 1 us | 0.45% longer | 2.2 us |
| looking every 2 us | 0.27% longer | 2.9 us |
| looking every 5 us | 0.13% longer | 4.2 us |
| looking every 10 us | 0.05% longer | 11 us |
| looking every 20 or 50 us | as asleep | 17 and 33 us |

So `xsdk_gpu_wait` looks every 5 us, spinning on the time base in between.

## Fence waits, and drawing after a resolve, milestone 34 (2026-10-13)

`xsdk_gpu_wait` looks at the fence every 5 us for up to 2 ms, as long as one of its 1 ms sleeps takes (1993 us, "Sleeps,
write speeds, and a set-up that wouldn't run from a cached stream"), then sleeps as before (src/gpu.c). A draw after a
resolve, before the target was set again, hung the GPU while milestones 30 to 35 were measured (SCOPE.md, milestone
34): a resolve leaves eDRAM copying with the viewport transform off, and keeps only where `xsdk_gpu_set_target_at` put
the target. Draws now assert that the target was set since the last resolve; draws into a recording aren't checked, as
they run when their buffer does (src/gpu_draw.c). Logs: `results/2026-10-13-milestone-34/`.
- **xsdk_test passed 263 of 265** (`xsdk_test.log`), the two failures the controller's, which was disconnected
  (`XamInputGetState` returned 0x48F). Eight waits on a fence after a 1280x720 resolve returned 3.8 to 5.0 us after it
  by `RBBM_PERFCOUNTER1`, copied by `PM4_REG_TO_MEM` once the GPU was idle just before the fence and read by the CPU as
  each wait returned; the resolves took 279 us. The assert held through every test.
- **Two earlier runs of the same build missed vblanks in pacing,** one at two buffers and every second vblank, two at
  two buffers and every vblank (`xsdk_test_2.log`, `xsdk_test_3.log`); their waits returned 1.3 to 4.7 us after their
  fences, the resolves taking 271 and 279 us. The misses came with the console that evening, not with the milestones:
  xsdk_test built at `db55e35`, before milestone 33, missed two in replay (`xsdk_test_before.log`), and two of
  milestone 33's runs missed some too. Pacing's frames wait in `xsdk_present_begin`'s own sleeps, not in
  `xsdk_gpu_wait`. No recorded run before that evening missed one, and other sessions' probes ran on the console
  between these runs.
- **Broken on purpose,** sleeping 1 ms before the first look, the waits returned 317 us to 1.55 ms after their fences,
  and that check failed besides the controller's two (`xsdk_test_sleep_first.log`).
- **probe_draw_after_resolve stopped at the assert** (`probe_draw_after_resolve.log`). After drawing a triangle,
  resolving and waiting, it drew again without setting the target. Its log ended with newlib's line for the assert,
  `assertion "!target_undone || xsdk_gpu_recording()" failed`, in `xsdk_gpu_draw` at src/gpu_draw.c:263, then
  `exit: signal 6` and status 134. The draw never reached the GPU, and the console went back to Aurora.
- **vulkan4xenon_test** passed 80 of 80 with the assert in, and **vkbench** 14 of 14, its CPU times within 1% of
  milestone 33's run and its GPU times within 4%; its frames look at their fences themselves.

With that, milestone 34 is done: a fence wait returns within microseconds of a short job's fence, a draw after a
resolve stops at an assert, and every title built with them passes on the console. Why the console missed vblanks that
evening, with xsdk_test from before the milestones too, isn't known.

## The pixel rate, milestone 31 (2026-10-13)

Every pixel shader xsdk drew asked the scan converter for centroids and centres, `SQ_CONTEXT_MISC`'s sc_sample_cntl 2
(xenia:src/xenia/gpu/registers.h:157; xenos.h:804-808): xost writes it into every pixel shader it builds
(xost:xasm/program.py:604), xsdk's own generators do too, and `xsdk_gpu_set_shaders` passed it on. On the console that
holds the pixels to a quad a clock. xsdk now asks for centres only, whatever the shaders say (xsdk `4b137de`,
src/gpu_draw.c). No pixel changes: xsdk interpolates every interpolant at its centre (`SQ_INTERPOLATOR_CNTL`
0xFFFFFFFF, libxenon:drivers/xenos/xe.c:1400), the pattern that centroids and centres samples by
(xenia:src/xenia/gpu/xenos.h:810-831). Logs: `results/2026-10-13-milestone-31/`.

`tests/probe_pixel_rate.c` times, into a 1280x720 target: full-screen quads, opaque, blended, and depth-only with the
colour masked and with `RB_MODECONTROL`'s kDepthOnly (xenos.h:886-911); 4 point or 4 bilinear samples a pixel from a
256x256 tiled texture, a texel a pixel; 28,800 triangles of 8 pixels, listed and by index; and 1280x720 resolves.
Each batch takes about 100 ms by the time base and ends with a fence it looks at every 20 us ("Looking at a fence costs
the GPU"), and after each, a resolve checks its pixels. The fill's pixel shader writes c0 in one instruction and reads
no register; the sampled one takes its 4 samples into r1 to r4 and sums them, 5 registers (tools/gen_fill_shaders.py);
the vertex shader is tools/gen_texture_shaders.py's. A clock is the published 500 MHz. Each variant changes one piece
of xsdk's state, from Xenia, libxenon or the console's own values.
- **Centroids and centres hold the pixels to a quad a clock.** Built before the fix (`probe_pixel_rate_before.log`, an
  earlier version of the probe, on xsdk before milestones 32 to 34), opaque, blended and colour-masked depth fills all
  ran 1990 Mpixels/s, 3.98 a clock, and 8-pixel triangles by index 166 million a second, 3 quads a triangle. With
  sc_sample_cntl 1, centres only, the fills ran 3442 Mpixels/s, 6.88 a clock, and the triangles 249 million; with 0,
  centroids only, 3424, 6.85. `PA_SU_SC_MODE_CNTL`'s sc_one_quad_per_clock (registers.h:483) brought every fill to
  the same 3.98, kDepthOnly's too, under any sample control.
- **With centres only in xsdk** (`probe_pixel_rate.log`) the fills run 3442 Mpixels/s, 6.88 a clock, and the indexed
  triangles 249 million a second; every check drew right.
- **Broken on purpose,** built with `xsdk_gpu_set_shaders` passing the shaders' sample control on as before, xsdk's
  state fell back to 1990 Mpixels/s, 3.98 a clock, and 166 million triangles (`probe_pixel_rate_fix_reverted.log`).
- **Nothing else tried moved the fills past 6.91 a clock** on top of centres only, nor, of those the earlier version
  tried, from 3.98 under the old state (`probe_pixel_rate_before.log`):
  - `SQ_CONTEXT_MISC`'s inst_pred_optimize and yield_optimize (registers.h:155, 236);
  - `SQ_INTERPOLATOR_CNTL`'s param_shade 0 (registers.h:247), which also put the texture coordinates wrong, those
    checks failing, so xsdk's 0xFFFF there is right;
  - `PA_SU_SC_MODE_CNTL`'s quad_order_enable and persp_corr_dis (registers.h:479-482);
  - `RB_SURFACE_INFO` without its HiZ pitch (registers.h:676), and colour before depth in eDRAM;
  - `PA_SC_VIZ_QUERY`, `PA_SC_MPASS_PS_CNTL`, `VGT_ENHANCE`, `SQ_DEBUG_MISC_0` and `_1` and `RB_SAMPLE_COUNT_CTL`
    written 0, which xsdk never writes (xenia:src/xenia/gpu/register_table.inc:567-607);
  - `PA_CL_ENHANCE` 7, as the kernel leaves it, for libxenon's 3, and `SQ_FLOW_CONTROL` 0x04007000 for 0x04000000
    ("libxenon's set-up makes the resolves work"); read at title start in these runs, `SQ_FLOW_CONTROL` held 0x04001000,
    0x04004000 or 0x04005000, so its bits 12-15 change by themselves;
  - the register split at 16 vertex and 112 pixel registers, and at 96 and 32, stepped as libxenon steps it;
  - the fill reading its interpolant, taking its colour through a second instruction, or with its alloc unserialized
    (xenia:src/xenia/gpu/ucode.h:488);
  - each quad drawn as one rectangle with clipping off, as the resolve draws (xenos.h:53; libxenon xe.c:1140).

  So fills through a pixel shader reach 6.88 of the 8 a clock, and what holds the rest isn't found.
- **kDepthOnly ran 6711 to 6897 Mpixels/s, 13.42 to 13.79 a clock,** under every state but sc_one_quad_per_clock, its
  depth written (a quad behind it then drew nowhere): past the 8, so the pixel shader doesn't hold it, as Xenia supposes
  it isn't run there (xenos.h:888-910). xsdk doesn't use the mode.
- **4 samples a pixel ran 1990 Mpixels/s, 7960 Mtexels/s, 15.9 a clock,** point and bilinear, before the fix and after:
  the texture units' 16, with the shader's 5 registers. Declared with 12 it ran 6344 Mtexels/s, 12.7 a clock, and with
  12 and the split at 112 pixel registers 7960 again; with 5 and 32 pixel registers, 7224. So what held a sampled fill
  was threads in flight, as xost's register packing found (xost `cbf5c3e`), not the sample control.
- **Listed 8-pixel triangles ran 162 million a second** under every state, 3 vertices each, about a vertex a clock.
- **A 1280x720 resolve took 270 to 279 us, 3298 to 3416 Mpixels/s,** under every state; the earlier version of the
  probe, which looked at its fences without a break, timed them 4 to 7% longer.
- **xsdk_test passed 275 of 277** (`xsdk_test.log`), the two failures the controller's, none connected:
  `XamInputGetState` returned 0x48F. Milestone 32's edges counted as before, 2368, 956 and 1552 at 2 samples and 2132,
  464, 500, 452 and 1328 at 4. No vblank was missed.
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14 (`vulkan4xenon_test.log`, `vkbench.log`). Against
  milestone 34's run the CPU's times moved within 6%, and the GPU's fell where pixels fill the frame: `fill_16` from
  7708 to 4578 us and `fill_4` from 2153 to 1366 in both backends, `stream_8000` from 6829 to 4119 and `stream_1000`
  from 1112 to 774, `draws_250` and `states_250` to 0.70 to 0.79 of their times; the rest moved within 5%.

Dusklight's logo shot isn't run here. With that, milestone 31 is done but for it: fills through a pixel shader run
6.88 pixels a clock where they ran 3.98, small indexed triangles 249 million a second where they ran 166, and every
title built with it passes on the console; what holds the fills below 8 isn't found.

## Milestones 30 to 35 together, and fence waits that sleep again (2026-10-14)

Milestones 30 to 35 together on main, with vulkan4xenon's and Dusklight's shaders register-packed by xost (`cbf5c3e`),
built clean at `13ee341` (logs: `results/2026-10-14-milestones-30-to-35/`):
- **xsdk_test passed 282 of 284** (`xsdk_test.log`), the two failures the controller's, which was disconnected
  (`XamInputGetState` returned 0x48F). Eight waits after a resolve returned 3.6 to 5.5 us after their fences, and no
  vblank was missed.
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14 (`vulkan4xenon_test.log`, `vkbench.log`); against
  milestone 31's run the GPU's times rose 5 to 41 us, as in milestone 30's.
- **Dusklight's title scene** ran at 29.9, 29.1, 30.0, 29.9 and 29.9 fps (`dusklight.log`), as in milestone 35's run.
- **Dusklight's logo shot**, from the diagnostics build (`dusklight_diag.log`): in phase 0, nothing skipped, the GPU
  took 17.6 ms from submit, where milestone 35's runs at -O2 took 20.1 and 20.3, and 12.2 ms over phases 0 to 8, where
  they took 14.0; the render worker 14.8 ms, from 16.5 and 16.7, waiting less for resolve rectangles. The shot's last
  frame came out the same, byte for byte, as in milestone 29's last run, and so it did in every run below.
- **But its frames took 36.0 ms,** where milestone 35's, without milestone 34's code, took 34.8 and 35.3, the FIFO
  worker 11.5 ms as there.

Aurora runs the game's main thread on hardware thread 0 and its GPU waiter on hardware thread 1, one core
(aurora-xenon:lib/thread.cpp:297-299). The waiter waits on each frame's fence through vulkan4xenon's `vkWaitForFences`
(aurora-xenon:lib/vulkan4xenon/device.cpp:530, vulkan4xenon:src/sync.c:81), so under milestone 34 it looked at the
fence every 5 us for the first 2 ms of each frame's wait. The same diagnostics build, relinked with that look cut to
1 us, and the build as it was ran one after the other:

| Phase 0, nothing skipped | Frame | GPU from submit | FIFO worker | Render worker |
|---|---|---|---|---|
| looking for 2 ms first (`dusklight_diag_spin.log`) | 36.0 ms | 17.6 ms | 11.6 ms | 14.8 ms |
| sleeping between looks (`dusklight_diag_sleep.log`) | 34.3 ms | 17.6 ms | 11.5 ms | 14.8 ms |

Phases 1 to 8 took 34.7 to 36.0 ms a frame with the look and 33.9 to 35.1 without. The game thread waited on Aurora
0.0 ms a frame both ways, so its own work set the frame, and it alone shares the waiter's core: the look took 1.7 ms
of its frame, 5%. So `xsdk_gpu_wait` sleeps between looks again, unless the title calls `xsdk_gpu_set_wait_spin` to
look first for as long as it says (`ee5577d`); xsdk_test's wait check asks for 2 ms.

Built clean with `ee5577d`'s code, every title built against it (logs: the `_waits_sleep` ones):
- **xsdk_test passed 282 of 284** (`xsdk_test_waits_sleep.log`), the two failures the controller's. Its wait check,
  asking for 2 ms, saw each wait return 3.9 to 5.5 us after its fence, and no vblank was missed.
- **Broken on purpose,** `xsdk_gpu_set_wait_spin` ignoring what it's given, those waits returned 43 us to 1.74 ms
  after their fences and the check failed, besides the controller's two (`xsdk_test_spin_ignored.log`).
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14, its times within 1% of the run above; its frames
  look at their fences themselves.
- **Dusklight's title scene** ran at 29.8, 29.1, 30.0, 30.0 and 29.9 fps (`dusklight_waits_sleep.log`), and its logo
  shot at 34.8 ms a frame in phase 0, the GPU taking 17.9 ms, and 33.9 to 34.7 in phases 1 to 8
  (`dusklight_diag_waits_sleep.log`), its last frame as before.

With that, milestones 30 and 31 are done: Dusklight's logo shot draws as before, in less GPU time. A fence wait
returns within microseconds of its fence when the title asks, and otherwise sleeps between looks, leaving the core to
the thread beside it.

## The texel rate, milestone 36 (2026-10-14)

A pixel shader taking four bilinear samples a texel apart, its coordinates worked out from a constant, sampled about
10 texels a clock through xost, of the texture units' published 16 (docs/scope/36-texel-rate.md).
`tests/probe_texel_rate.c` times hand-built layouts of that shader, written in xost's assembly
(tools/gen_texel_shaders.py), and xost's own build of its GLSL. Each fills a 1280x720 target with 4 samples a pixel
from a 256x256 ramp texture, checked after against the four texels' average, timed as milestone 31's probe times its
fills ("The pixel rate, milestone 31"); a clock is the published 500 MHz. Logs: `results/2026-10-14-milestone-36/`.
- **The fetches together reach the 16; between their coordinates' work, they don't.** Bilinear, with each layout's own
  registers under xsdk's split of 64 pixel registers (`probe_texel_rate.log`; point ran within 0.06 of each):

  | Layout | Registers | Texels a clock |
  |---|---|---|
  | Reference: four fetches at the interpolated coordinates | 5 | 15.92 |
  | xost's before: each add, then its fetch, the coordinates through one register | 6 | 10.17 |
  | The same order, each coordinate in a register of its own | 8 | 8.82 |
  | The coordinates first, then the four fetches together in an exec of their own | 8 | 15.90 |
  | Two coordinates to a register, then the fetches together | 7 | 15.92 |
  | xost's build now | 8 | 15.90 |

  So the layout held the rate, not the registers: a register for each coordinate, its fetch still after its add, ran
  slower than sharing one.
- **The wait bit changed nothing.** Each layout with it on the first instruction reading a sample
  (xenia:src/xenia/gpu/ucode.h:230-231) ran within 0.01 a clock of the same layout without.
- **More registers held fewer threads, as milestone 31 found.** Bilinear, with 12 and 17 registers declared:

  | Layout | 12, split 64 | 17, split 64 | 12, split 112 | 17, split 112 |
  |---|---|---|---|---|
  | Reference | 14.09 | 9.19 | 15.99 | 15.32 |
  | xost's before | 6.09 | 3.88 | 10.01 | 7.08 |
  | Each coordinate in its own register | 6.10 | 3.88 | 10.06 | 7.16 |
  | The fetches together | 12.24 | 7.53 | 17.01 | 15.04 |
  | Two coordinates to a register | 12.56 | 7.73 | 16.50 | 14.99 |
  | xost's build now | 12.24 | 7.53 | 16.61 | 14.97 |

  With their own registers under 112 pixel registers the reference ran 16.76, the fetches together 15.92 and xost's
  layout from before 12.29. Rates past the published 16 came only under that split, timed as the others are; what
  allows them isn't looked into.
- **A 64-bit texture, trilinear,** R16G16B16A16F, 512x512 with every level, drawn 1.41 texels a pixel so levels 0
  and 1 blend: the fetches together ran 3.93 a clock with their own registers and with 12, the reference 3.96, xost's
  layout from before 1.21 and 2.10, and each coordinate in its own register 1.24 and 2.10.
- **xost lays a pixel shader's fetches out together now** (xost `fe34a9d`, `_group_fetches`): the work their
  coordinates need first, then the fetches, a run of two or more in an exec of its own, what they read kept till the
  run ends. Its build of the probe's GLSL is the "together" layout but for its sum, and the probe judged it
  `xost's build 15.90 a clock, the fastest hand-built (two coordinates to a register, the fetches together) 15.92:
  within 5%`.
- **Broken on purpose,** xost's build laid out as before (`gen_texel_shaders.py --before`), it ran 10.17 a clock and
  the probe logged `FAIL, more than 5% slower` (`probe_texel_rate_xost_as_before.log`). The first such run went
  through every measurement, but the console stopped answering on the network before the verdict reached its log; it
  answered again only once switched off and on, and the run again went through, verdict and all. What stopped it
  isn't known.
- **Dusklight's shader pack**, rebuilt with it, holds all 145 programs within xsdk's split. 28 of its 98 pixel
  programs are laid out anew: the longest run of fetches grew in 24 of them, 13 from 1 to 2 and 6 to 4, and one
  grew from 12 registers to 14. Each gave the same exports as before on xost's simulator, from the same random
  interpolators, constants and texture, three times (`compare_pack.txt`); with the layout broken on purpose to ignore
  what each instruction reads and writes, 5 differed (`compare_pack_dependencies_ignored.txt`). vulkan4xenon's shaders
  all sample at their interpolated coordinates and came out byte for byte the same.
- **Dusklight with that pack** (`dusklight.log`) ran its title scene at 29.0 to 30.0 fps in 10-second windows once
  loaded, as the last run did (29.1 to 30.0, "The console keeps only LR's low word across an interrupt"), its
  capture the same scene at another point of the camera's pan. Its logo shot (`dusklight_diag.log`, the diagnostics
  build) took 17.6 ms of GPU time a frame, as in that run, and 35.0 ms a frame against 34.8; the end frame is the same
  pixel for pixel, and the start frame differs in 0.05% of its pixels, the logo's shine, as earlier runs' start
  frames differ from each other (0.05 to 0.07%). So the layout didn't change what the shot's GPU time goes on; which
  of the programs laid out anew the shot draws with isn't looked into here.
- **xsdk_test passed 294 of 296** (`xsdk_test.log`), the two failures the controller's, none connected;
  **vulkan4xenon_test** 80 of 80 and **vkbench** 14 of 14 (`vulkan4xenon_test.log`, `vkbench.log`), vkbench's CPU
  and GPU times within 1.3% of the last run's.

With that, milestone 36 is done: xost lays a pixel shader's fetches out together, and four samples at worked-out
coordinates run 15.9 texels a clock where they ran 10.2, and 3.9 from a 64-bit texture filtered trilinearly where
they ran 1.2. Left for later, as agreed: a register split giving pixel shaders more, under which 12 registers ran
16.6 a clock rather than 12.2.

## Queries and events, vulkan4xenon milestone 19's step 6 (2026-10-16)

`probe_queries.c` asked what Vulkan's events, time stamps and occlusion queries need of the command processor, in six
runs (`results/2026-10-16-queries-probe/`, a log a run):
- **The clock's high word counts.** With the counters on as before ("A clock the GPU and the CPU both read"),
  `RBBM_PERFCOUNTER1_HI` read 0, then 1 once the low word wrapped 8.8 s later (`probe_queries_steps.log`). The low
  word ignores the CPU's writes: set to 0xFFFFF000, it read 0x00264397, counting on from where it was. xsdk turns the
  counter on at set-up and puts it back at close; `xsdk_gpu_write_clock` copies the high word, the low word and the high
  word again, so a wrap between the copies shows.
- **The clock counts 498.75 a microsecond,** ten times the time base's 49.875 MHz ("The time base runs at 49.875
  MHz"). xsdk_test's two copies 100 ms apart by the CPU's clock gave 498.751 and 498.746
  (`xsdk_test_check_at_498.9.log`, `xsdk_test.log`), and vulkan4xenon's two time stamps 52 ms apart 498.74
  (vulkan4xenon:results/2026-10-16-milestone-19-step-6/vulkan4xenon_test_period_2.004.log). The 498.9 of "A clock
  the GPU and the CPU both read" came from 1 ms windows between two register reads.
- **xsdk_test passed 321 of 321** with the user at the pad, its three checks of these functions new and the fence-wait
  check moved onto the clock's (`xsdk_test.log`). Broken on purpose, a word written one more than asked, a wait that
  always passes and the low word copied for the high ones (`xsdk_test_breaks.py`), the three failed, and the fence-wait
  check, which times waits by the clock (`xsdk_test_s6_broken.log`).
- **The command processor waits on memory the CPU writes.** `PM4_WAIT_REG_MEM` with its memory bit (0x10) and the
  equal function, read through the 8-in-32 swap, held the fence after it while the word was 0 and passed 1 to 2 us
  after the CPU stored 1, after 50 ms and after 2 s alike; read without the swap, the CPU's 1 didn't match
  (`probe_queries_steps.log`). That's `xsdk_gpu_wait_word`; `xsdk_gpu_write_word` writes a word as fences do.
- **`ZPASS_DONE` wedges the GPU, and nothing tried wrote a sample count.** Each run filled the counts' memory with
  D3D's 0xFFFFFEED (xenia:src/xenia/gpu/command_processor.cc:1252-1270), set `RB_SAMPLE_COUNT_ADDR` (0x2325) to it, and
  sent the event: the fence after the event landed with the memory unwritten, and the next draw never finished. A draw
  after the address alone was fine (`probe_queries_isolated.log`). What hung it:
  - `PM4_EVENT_WRITE_ZPD` (0x5B) with `ZPASS_DONE` (21) (xenia:src/xenia/gpu/xenos.h:1559, 1598), as D3D sends it
    for a query's two records (LostOdysseyRecomp:docs/notes/occlusion-queries.md): with `RB_SAMPLE_COUNT_CTL` as the
    console leaves it, 2 (`probe_queries_hang.log`, `probe_queries_steps.log`), and at 0 (`probe_queries_controls.log`);
  - Adreno 3xx's sequence, from a capture of Qualcomm's driver: the address, the control's COPY bit (bit 1, RESET
    bit 0; Linux:drivers/gpu/drm/msm/registers/adreno/a3xx.xml), a draw of no points, then the event
    (freedreno:fdre-a3xx/freedreno.c:1113-1127), with `PM4_EVENT_WRITE_ZPD` (`probe_queries_sequence.log`) and with
    `PM4_EVENT_WRITE` (0x46) (`probe_queries_event_write.log`).
  The command processor had read everything the ring held, and `RBBM_STATUS` read 0xE8A50110: the render backend,
  shader export and memory hub busy, the vertex, primitive and scan-converter units idle
  (Linux:drivers/gpu/drm/msm/registers/adreno/a2xx.xml, `RBBM_STATUS`). So the counts' write to memory is what never
  finishes. Left untried: the RESET bit, a resolve between the event and the next draw, and the rest of the state the
  console leaves before xsdk's set-up. vulkan4xenon refuses occlusion queries until a sequence that writes the counts
  is found (TODO.md).

## Occlusion queries, vulkan4xenon milestone 28 (2026-10-17)

`tests/probe_occlusion.c` on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-28/`), each try from a
fresh boot, a 256x128 quad of 32768 pixels and one hidden behind it drawn once to count them, then with the try's
counting around each. None got sample counts:
- **`registers`:** Yamato's `RB_TOTAL_SAMPLES` to `RB_SFAIL_SAMPLES`, 0x0F0F to 0x0F12
  (amd-gpu:include/reg/yamato/22/yamato_offset.h:578-581), read 00000000, 0000001A, 00001041 and A5A5A5A5 before and
  after every draw, by the CPU and through `PM4_REG_TO_MEM` alike: not counters, or not counting.
- **`viz_query`:** `PM4_VIZ_QUERY` around a draw with `PA_SC_VIZ_QUERY` on set its query's bit of
  `PA_SC_VIZ_QUERY_STATUS_0` for the quad, for the quad hidden behind it too, and for one with the register's
  `KILL_PIX_POST_HI_Z`, which then drew nothing, and left it clear for an empty query. So it answers whether a draw got
  past rasterizing and the coarse hierarchical test, not whether a sample passed the depth test, and Vulkan's occlusion
  query can't take it as a count. It didn't hang the GPU. The command processor's copy of the status word at the
  query's end held the bits from before it, and its copy once the GPU was idle the query's.
- **Every try that sent `ZPASS_DONE` hung at its first one,** its own fence landing and the wait for idle never ending,
  `RBBM_STATUS` E004450C, as the six runs before (see "Queries and events"): `RB_SAMPLE_COUNT_CTL`'s RESET at a first
  event, alone or with COPY at each; the `RST_PIX_CNT` event first; the resolve's cache flush or a whole resolve after
  each; `RB_BC_CONTROL`'s `DISABLE_SAMPLE_COUNTERS` set, so the event hangs without the counters too; and the registers
  xsdk's set-up writes put back as the dashboard leaves them before each event, all of them and each of seven groups,
  of which only `CP_PERFMON_CNTL` differed, 0 against xsdk's 1.

So sample counts stay out of reach, and nothing public is left to try. The user took the visibility query for
vulkan4xenon's occlusion queries all the same, a deviation without `occlusionQueryPrecise`: a query answers 1 if its
draws rasterized anything (`xsdk_gpu_begin_visibility`; vulkan4xenon:docs/SUPPORT.md, Queries).

`xsdk_gpu_begin_visibility` and `xsdk_gpu_end_visibility` then ran in xsdk_test (`xsdk_test.log` in the same folder),
each status word copied once the GPU was idle:
- **A query's end writes its result, set or clear:** id 1, begun again around no draw after its quad had set it, read
  clear (0x2, then 0x8 once ids 3 and 1 had run), so an id can be reused once its last result is copied.
- **Ids 32 to 63 answer in `PA_SC_VIZ_QUERY_STATUS_1`,** id 63's quad setting its bit 31 and id 32's no draw leaving its
  bit 0 clear.
- **`PA_SC_VIZ_QUERY`'s id picks the bit the draws set, not the packet's:** with the id written unshifted, over the
  enable bit, a query whose packet named id 1 set bit 0, the id the register then held (`xsdk_test_broken_c.log`), where
  Xenia sets the packet's (xenia:src/xenia/gpu/command_processor.cc:1622-1630). xsdk writes the same id in both.
- **The status words outlast a title:** the broken runs began with bits 0 and 3 set, left by an earlier run, which is
  why the break sets don't list the checks such a bit could pass.
- Through vulkan4xenon, a quad off screen and one culled left their bits clear, and `vkCmdClearAttachments` ended and
  began its query's id around itself so its rectangle isn't counted (vulkan4xenon:docs/ROADMAP.md, milestone 28).

Broken on purpose, the copy without the idle wait, every id read from the first word and the id unshifted each failed
the checks `xsdk_test_breaks.py` names (`xsdk_test_broken_a.log` to `_c`). xsdk_test passed 380 of 382, the two left
the controller's, no button pressed.
