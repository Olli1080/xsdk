# Hardware results: The display and the scaler

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## The kernel doesn't flip on VdSwap (2026-10-10)

`tests/probe_swap.c` registered the swap fence's address with `VdSetSystemCommandBufferGpuIdentifierAddress`, passed
the value from `VdGetSystemCommandBuffer` as `VdSwap`'s fifth argument, and swapped first to a red 1280x720 buffer,
then to a blue 640x480 one, reading the display controller's registers (libxenon:drivers/xenos/xenos.h:26-44) along
the way (log: `results/2026-10-10-probe-swap-3/xsdk.log`).

- **At title start the display shows a 640x480 surface at address 0, scaled up.** `D1GRPH_ENABLE` 1,
  `D1GRPH_CONTROL` 2, `D1GRPH_PRIMARY_SURFACE_ADDRESS` 0, pitch and end 640x480, viewport size 640x480, scaler on.
  That matches the 640x480 front buffer `VdGetCurrentDisplayInformation` reports.
- **Neither swap changed the display.** Each `VdSwap` wrote the same fence, now with the value from
  `VdGetSystemCommandBuffer`, and it landed, but the surface address stayed 0 and the display information stayed
  640x480, so the screen stayed black. So the kernel doesn't flip on `VdSwap` and its fence alone.

## The display takes a title's surface but stays black (2026-10-10)

`tests/probe_display.c` kept the kernel's 640x480 mode and wrote only `D1GRPH_PRIMARY_SURFACE_ADDRESS`, inside
libxenon's update lock (`D1GRPH_UPDATE` 1, then 0; libxenon:drivers/xenos/xenos.c:366-379), pointing it at a buffer the
CPU filled (log: `results/2026-10-10-probe-display/xsdk.log`).

- **The display controller takes the address.** The register read back as the buffer's physical address, 0x1FB00000,
  with `D1GRPH_UPDATE` reading 4 just after the write and 0 by the end, and the old address went back the same way.
- **The screen stayed black** through red, green and blue in libxenon's pixel layout and the tiled stripe pattern. So
  something after the surface keeps the output black while a title runs.

## VdSetDisplayMode doesn't change the display (2026-10-10)

`tests/probe_display.c` called `VdSetDisplayMode(0x40000000)` after taking the GPU, then swapped with `VdSwap`, then set
the surface directly (log: `results/2026-10-10-probe-display-2/xsdk.log`, xbWatson's copy).

- **`VdSetDisplayMode` returned 0 and changed none of the display registers** or the 640x480 display information.
- **`VdSwap` again only landed its fence;** setting the surface directly again took, and the screen stayed black.
- **The LUT looks ordinary:** 0x64C0 to 0x64DC read 0, 0, 0, 0, 0xFFFF, 0xFFFF, 0xFFFF, 0, black offsets 0 and white
  offsets at the maximum if they follow libxenon's `DC_LUTA_CONTROL` at 0x64C0. 0x6080 to 0x60BC, a range libxenon
  doesn't use, read all zeros.

## How XAM switches the display (2026-10-10)

`tests/probe_guide.c` left the GPU with XAM and logged every change to the display registers around libxenon's names
for 15 seconds while the user opened and closed the Guide (log: `results/2026-10-10-probe-guide/xsdk.log`).

- **XAM switched the display to its own surface twice and back,** at 1021 and 6701 ms, back at 4890 and 9654 ms. Each
  time it changed only these registers, all of them back afterwards:
  - 0x6110 `D1GRPH_PRIMARY_SURFACE_ADDRESS`: 0 to 0x01C10000;
  - 0x6120 `D1GRPH_PITCH` and 0x6134 `D1GRPH_X_END`: 640 to 864;
  - 0x6584 `AVIVO_D1MODE_VIEWPORT_SIZE`: 640x480 to 852x480;
  - 0x65B4: 0x00800000 to 0x00AA6660, the ratio 852/640 if 0x00800000 is 1.0, and 0x65B8: 0x0005C000 to 0x0005D600;
  - 0x65E8: 0x9F to 0xD4, the viewport width / 4 - 1, as libxenon writes it (libxenon:drivers/xenos/xenos.c:390);
  - 0x60EC, libxenon's `D1CRTC_DOUBLE_BUFFER_CONTROL`: 1 in the sample where the new values appeared, 0 by the next.
- **Nothing else changed:** no blanking or LUT register. Several registers count or toggle every frame (0x6024, 0x6054,
  0x6058 to 0x6068, 0x6530, 0x6554, 0x6578, 0x657C), and 0x6144 `D1GRPH_UPDATE` read 2 for a sample every so often,
  with 0x6534 and 0x6544 going to 0x1000 and 0x10 at the same moments.

So XAM shows its surface the way the probes tried, plus 0x60EC, which the probes never wrote.

## XAM's display registers don't show a title's buffer either (2026-10-10)

`tests/probe_display.c` took the GPU and applied a surface the way XAM did: the registers, then 0x60EC = 1. First only
the address of a red buffer in the kernel's 640x480 mode, then XAM's whole set (852x480 at pitch 864, its scaler
values) on a blue buffer, then the originals (log: `results/2026-10-10-probe-display-3/xsdk.log`).

- **Every register took its value, and 0x60EC read 0 again straight away** each time, where XAM's read 1 for a sample.
- **The screen stayed black** throughout. Every colour the probes have shown had a zero low byte, which is the alpha if
  the display reads pixels little-endian, as libxenon's console suggests (libxenon:drivers/console/console.c:67-70).

The Guide did appear on screen during the run that recorded XAM's registers, so the output isn't muted while a title
runs: XAM's surface shows through the same registers that leave the title's buffers black.

## A title can't move the display while XAM has the GPU (2026-10-10)

`tests/probe_display.c` showed opaque white (0xFFFFFFFF) from a buffer high in memory (physical 0x1FB20000) and one low
(0x03ED0000), both before taking the GPU, then the high one after taking it, then red with an opaque alpha (log:
`results/2026-10-10-probe-display-4/xsdk.log`, cut off after the second step).

- **Before the title takes the GPU, its surface writes don't stick.** Both times `D1GRPH_PRIMARY_SURFACE_ADDRESS` read
  0 straight after the write and 0x60EC. After taking the GPU, earlier runs showed the address sticking.
- **Nothing showed on screen** at any step, opaque white from either buffer included.

So the display is held on the kernel's placeholder while XAM has the GPU, and shows nothing the title gives it after.

## What XAM writes to show the Guide (2026-10-10)

`tests/probe_guide.c` watched wider register blocks while the Guide opened and closed, then snapshotted them around
`VdInitializeEngines` and `VdShutdownEngines` (log: `results/2026-10-10-probe-guide-2/xsdk.log`).

- **XAM also writes its surface to 0x2840 and 0x2844,** alongside D1GRPH: 0x2840 took 0x01C10000, the same address as
  0x6110, and 0x2844 took 864, the same as the pitch. libxenon writes its framebuffer address and width there too
  (libxenon:drivers/xenos/xenos.c:384-386). The earlier probes never wrote them.
- **XAM loads the LUT as the Guide appears.** `DC_LUT_RW_INDEX` (0x6488) counted up over about 200 ms while 0x648C,
  0x6490 and 0x6494 took a rising ramp (0x6494 went 0x00100401, 0x00401004, 0x00601806, ...), so the Guide fades in
  through the LUT. At start `DC_LUT_WRITE_EN_MASK` read 7 and `DC_LUT_AUTOFILL` 2.
- **0x28BC, 0x28C0 and 0x28C4** went from 0x00010000, 0x01B8D000 and 0x01000000 to 0, 0x1000 and 0x10000 while the Guide
  showed, and back after.
- **`VdInitializeEngines` changed none of these registers.** `VdShutdownEngines` handed the display back to XAM, which
  set a 1280x720 surface at 0x1FC59000 in both 0x2840 and 0x6110, with 1280 in 0x2844, 0x6120 and 0x6134 and 720 in
  0x6138.

So a surface shows when 0x2840 and 0x2844 match D1GRPH, and the LUT may be holding the screen black in between.

## A title's buffer on screen (2026-10-10)

`tests/probe_display.c` took the GPU, then set the surface address and pitch in both 0x2840/0x2844 and D1GRPH and set
0x60EC, keeping the kernel's 640x480 mode, and showed a buffer the CPU filled. The user reported what the screen showed.

- **White didn't show with the surface set alone.**
- **White showed once the LUT was filled** with libxenon's autofill: `DC_LUTA_CONTROL` 0, `DC_LUT_RW_INDEX` 0,
  `DC_LUT_RW_MODE` 0, `DC_LUT_WRITE_EN_MASK` 7, `DC_LUT_AUTOFILL` 1, then waiting for its bit 1
  (libxenon:drivers/xenos/xenos.c:419-424). So the LUT holds the screen black while a title runs, and every earlier
  test was black because of it.
- **Pixels are 0xAARRGGBB stored little-endian.** The words 0x0000FFFF, 0x00FF00FF and 0xFF0000FF, written by the
  CPU, showed red, green and blue.
- **The display reads libxenon's 32x32 tile layout** (libxenon:drivers/console/console.c:60-61): red and blue stripes
  drawn with it showed as stripes, with the white diagonal in place.

Whether 0x2840 and 0x2844 are needed as well as D1GRPH isn't settled, since the surface was set in both throughout.

## The console outputs 1920 pixels wide; a 1280x720 surface shows 1:1 (2026-10-10)

`tests/probe_720p.c` showed a 1280x720 image in the kernel's 640x480 viewport, then with libxenon's scaler settings for
a mode shown 1:1 (libxenon:drivers/xenos/xenos.c:381-417), logging the display's registers, and put them back (log:
`results/2026-10-10-probe-720p/xsdk.log`, with the user's captures of both phases).

- **The output is 1920 pixels wide, not 1280.** `D1CRTC_H_TOTAL` read 0x897 and `D1CRTC_H_BLANK_START_END` 0x00BF083F,
  which libxenon writes as the total less one and as the sync offset over the active width plus that offset
  (xenos.c:344-346): 2200 pixels a line, 1920 of them shown. The kernel's scale factors fit 1920 by 1080: 0x00555560
  and 0x0071C720 in 0x65B4 and 0x65C4, a third and four ninths if 0x01000000 is 1.0, as libxenon writes it for 1:1,
  so 640 to 1920 and 480 to 1080. An earlier run's `VdQueryVideoMode` reported 1280x720 ("VdSwap writes only a
  fence"), so the console's output setting has changed since or differs with the user's capture card.
- **libxenon's settings show the surface 1:1.** With the scaler off, the viewport at 1280x720, 0x65E8 at 319 and the
  scale registers at 1.0, the whole image showed unscaled, its one-pixel border and all four corner squares in view,
  in the top left two thirds of the screen with black around it, as 1280x720 sits in 1920x1080.
- **The kernel's 640x480 scaling showed the top left 640x480 of the image,** twice as wide and half again as tall.
- **0x6024, libxenon's `AVIVO_D1CRTC_V_BLANK_START_END`, changed between reads,** and `D1CRTC_V_TOTAL` read 0, which
  libxenon also writes (xenos.c:340), so neither gives the output's height.
- **Putting the registers back returned the display to the kernel's mode,** and the console went back to Aurora.

## Scaling 1280x720 by hand scrambles it (2026-10-10)

`tests/probe_720p.c` showed the 1280x720 test image scaled to the console's output with the scaler on, the kernel's
tap control 0x505, scale factors of source over output in 8.24, and start phases from a formula that fits the
kernel's and libxenon's values, then with both phases 0 (log: `results/2026-10-10-probe-720p-2/xsdk.log`, with one
capture whose phase the user didn't say).

- **The output is 1920x1080 progressive by the kernel's own account:** `VdQueryVideoMode` gave 1920x1080, not
  interlaced, widescreen and hi-def, and `VdGetCurrentDisplayInformation` a 640x480 front buffer on a 1920x1080
  display, its scaler parameters a 640x480 source rectangle, a 1920x1080 output and filter type 1 both ways.
- **The scaler registers drop low bits.** The scale written as 0x00AAAAAA read back 0x00AAAAA0, and the phase written
  as 0x3D555 read 0x3D400, which fits the kernel's own values ending in zeros.
- **The image came out scrambled.** The capture shows a narrow copy of the image's frame, its border and all four
  corner squares striped every other line, across the left sixth of the screen, and the middle blocks larger in the
  middle. The same surface showed whole at 1:1 the run before, so the scaler, not the surface, is set wrong; which of
  its registers isn't known. The kernel builds the scaler's packets itself in `VdInitializeScalerCommandBuffer`
  (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_video.cc:270-293), which the next probe asks it for.
- **Putting the registers back returned the kernel's scaling,** and the console went back to Aurora.

## The kernel's scaler packets name the registers but carry zeros (2026-10-10)

`tests/probe_720p.c` asked `VdInitializeScalerCommandBuffer` for 1280x720 to the reported 1920x1080 with the
kernel's own filter settings, logged the packets, applied their register writes through MMIO, showed the test image
for 12 seconds and wrote back what it had read from each register (log: `results/2026-10-10-probe-720p-3/xsdk.log`).

- **The call returned 43 dwords: type-0 headers over the registers libxenon sets, plus more, every value 0.** In
  order: 0x6590-0x6594 (scaler enable and taps), 0x6528, 0x6580-0x6584 (viewport start and size), 0x6120-0x6138
  (`D1GRPH` pitch to Y end), 0x6044-0x6050, 0x65E8, 0x65A0, 0x65B0-0x65C8 (taking in 0x65BC, which nothing here had
  written), 0x65DC and 0x6578. Six dwords followed that don't parse as packets: 0xFFFF995F, 0x195E, 0x00020000,
  0xFFFF995F, 0x1964, 0. Whether the values come later from elsewhere, or the arguments as Xenia guesses them are
  wrong, isn't known.
- **Applying the zeros blanked the screen,** viewport and surface sizes included, and it stayed black from launch to
  exit. That was the probe's fault: it applied the writes without checking them.
- **The console didn't come back to Aurora.** Besides the scaler, the probe had written back values it read from
  0x6044-0x6050 and 0x6578, which libxenon writes as 0 and may not read back what was written; that, or the zeros
  themselves, most likely left the display unable to recover.

So the scaler set the kernel builds includes 0x65BC and 0x6578, which the hand-set scaling left alone.

## 0x65BC isn't it, and calling the kernel's scaler builder breaks the way back (2026-10-10)

`tests/probe_720p.c` logged the kernel's starting values for its scaler set, asked `VdInitializeScalerCommandBuffer`
for its packets only to log them, then scaled the 1280x720 image as before and again with 0x65BC set, writing only
scaler registers (log: `results/2026-10-10-probe-720p-4/xsdk.log`, with one capture whose phase the user didn't say).

- **The kernel's own 640x480-to-1920x1080 setup:** 0x6590 1, 0x6594 0x505, 0x6528 0, viewport start 0 and size
  640x480, `D1GRPH` pitch and X end 640 and Y end 480, 0x65E8 0x9F, 0x65A0, 0x65B0, 0x65BC and 0x65DC 0, 0x65B4
  0x00555560, 0x65B8 0x3AA00, 0x65C0 0x01000000, 0x65C4 0x0071C720 and 0x65C8 0x3B800.
- **The packets carried zeros again,** the same 43 dwords, and the buffer passed as the tenth argument stayed zero.
- **0x65BC started at 0,** matching none of the scale or phase values, so the probe gave it the horizontal scale as a
  guess. The capture looks as scrambled as before; which phase it shows isn't known.
- **The console crashed after the title exited,** the screen black, and xbWatson reported it restarting. The probe
  wrote only registers the hand-set scaling had written, which went back to Aurora, plus 0x65BC, and put them back.
  The two runs that called `VdInitializeScalerCommandBuffer` both failed to return to Aurora, and the one that didn't
  call it returned, so the call itself may change the kernel's display state, perhaps from arguments it reads
  differently from Xenia's guess; that isn't shown. The SDK won't call it.

## What AMD's code says about the scaler (2026-10-10)

Not a hardware run: what public AMD sources say about this display block, to read the probes against. AMD's register
guides for the M56 and RV630 (x.org/docs/AMD/old) give the CRTC, graphics and LUT registers at the same offsets as
here (`D1CRTC_H_TOTAL` 0x6000, `D1GRPH_*` 0x6100-0x614C, `D1MODE_MASTER_UPDATE_LOCK` 0x60E0) but leave out
0x6500-0x65FF, the viewport and the scaler.

- **radeonhd scales on R5xx without scale factors or phases** (xf86-video-radeonhd:src/rhd_crtc.c:767-786,
  `DxScaleSet`): 0x65A4 0x00010001, tap control 0x101, and 0x00030100 in both 0x65B0 and 0x65C0. Its names for those
  registers are marked as guesses (rhd_regs.h:205-213). Its scaler update lock is bit 16 of 0x65CC (rhd_regs.h:412-413).
- **AMD's later display code names the fields** (linux:drivers/gpu/drm/amd/include/asic_reg/dce/dce_8_0_sh_mask.h,
  `SCL_*`). Tap control holds the taps less one, vertical in bits 0-2 and horizontal in 8-11. A filter control's bit 8
  selects a built-in 2-tap filter, and bit 0 nearest. The automatic mode control's bits 0 and 16 make the hardware work
  out the scale factors. The coefficient select takes the tap pair in bits 0-3, the phase in 8-11 and the filter type
  in 16-18. The update lock is bit 16, and bit 0 is the pending flag, which libxenon and these probes write. Read that
  way, radeonhd asks for 2 taps each way with the built-in filter and automatic scale factors, and the kernel's 0x505
  is 6 taps each way.
- **The same code starts each filter at (scale + taps + 1) / 2** (linux:drivers/gpu/drm/amd/display/dc/dce/
  dce_transform.c, `calculate_inits`). That is the formula that fit the kernel's and libxenon's phases, with the taps
  one more than the field. It loads coefficients by filter type, phase and tap pair through `SCL_COEF_RAM_SELECT` and
  `SCL_COEF_RAM_TAP_DATA` (`program_multi_taps_filter`). It also refuses vertical taps that aren't fewer than the lines
  the line buffer holds, which is the buffer's size over the source width (`dce_transform_get_optimal_number_of_taps`).
  A 1280-wide source fits half as many lines as the kernel's 640-wide one.
- **The kernel's six trailing dwords read as coefficient loads.** xenon-emu names 0x6578 `D1SCL_COEF_RAM_SELECT` and
  0x657C `D1SCL_COEF_RAM_TAP_DATA` (XenosRegisters.h:919-920). The tail selects filter type 0, then type 2
  (0x00020000). After each selection comes a header for 0x657C with bit 15 set, which writes every dword to the one
  register (xenia:src/xenia/gpu/command_processor.cc:651-656), and with its count bits all set. xenon-emu names 0x65BC
  `D1SCL_HORZ_FILTER_INIT_CHROMA` (XenosRegisters.h:929), which fits it not mattering for RGB.
- **The scrambled capture fits source lines landing in the wrong place.** Read again (`results/2026-10-10-probe-720p-2/
  capture.png`), each output line in the corner squares' rows shows either the red square at the left edge, about the
  right size, or the green one about a sixth of the way across, never both. So the horizontal source position changes
  from line to line, which a filter or a scale factor alone wouldn't do. Too many vertical taps for the line buffer
  would, as lines overwrite each other.

## The built-in 2-tap filter scales 1280x720 to 1920x1080 whole (2026-10-10)

`tests/probe_720p.c` scaled the 1280x720 test image with the scaler on at 1:1, then to the output with fewer and fewer
vertical taps, with 2 horizontal taps, and with the built-in 2-tap filter each way, each variant on its own
background tint, writing only scaler registers (log: `results/2026-10-10-probe-720p-5/xsdk.log`, with the xbWatson
lines from the launch, a cropped capture of the purple variant and a full-frame screenshot of it at 1280x720).

- **Only the built-in 2-tap filter came out whole,** by the user's eye: tap control 0x101, bit 8 set in both filter
  controls (0x65B0 0x00000100, 0x65C0 0x01000100), scale 0x00AAAAA0 both ways, phases 0x1D400. In the full-frame
  screenshot the white border shows on all four edges, the corner squares sit in all four corners, and the middle
  blocks span x 448-832 and y 296-423, where the source has them.
- **Every variant on the kernel's coefficient table came out scrambled:** 6 taps each way at 1:1 and scaled, 4, 3 and 2
  vertical taps with 6 horizontal, and 2 horizontal with 6 vertical. So the line buffer limit on vertical taps
  (above) doesn't explain it alone: 2 vertical taps with 6 horizontal still scrambled. 2 taps each way on the table
  wasn't tried, so whether the table or the tap count is at fault isn't known.
- **The log can't tell scrambled from whole.** Every write read back as written, less the low bits the scaler drops,
  and the registers read after each variant didn't change: 0x6524 0, 0x65CC 0, 0x65D0 1, 0x65E0 0.
- **At start:** 0x6520 0, 0x6524 0, 0x6548 0, 0x6550 0xFF (libxenon writes 0xFF there, xenos.c:392), 0x65A0 and
  0x65A4 0, 0x65B0 0, 0x65BC 0, 0x65C0 0x01000000, 0x65DC to 0x65E4 0, 0x65E8 0x9F, 0x6CBC 3 and 0x7118 0x780, which is
  1920 and which xenon-emu names `DC_LB_MEM_SIZE` (XenosRegisters.h:952).
- **Putting the registers back returned the kernel's scaling,** and the console went back to Aurora.
- **Neither of the display's own checks can see the scaled image.** The M56 guide places `DCP_CRC_*` (0x6C80-0x6C94)
  on the data going into the line buffer, before the scaler, and calls `D1CRTC_PIXEL_DATA_READBACK` (0x6078) a debug
  register for one-shot clocking. A test of the scaled output needs a capture.

## 720p in the test title: one late flip at the first vblank (2026-10-10)

`build/xsdk_test.xex` ran with every GPU test at 1280x720 on the display's scaler, and the new scale test (log:
`results/2026-10-10-720p/xsdk.log`, with the xbWatson lines from the launch). 108 checks passed and 3 failed.

- **The 1280x720 front buffers work.** The present, triangle, texture and render tests passed every check, with 0
  wrong pixels in the texture and render tests and 258720 pixels drawn for a triangle of 259200.
- **The scaler took the SDK's settings and gave the kernel's back.** With the update lock at bit 16, the scale test read
  back tap control 0x101, the built-in filter bit in both filter controls, and the output's scale factors and phases
  100 ms after showing, then the kernel's values 100 ms after closing. 0x652C, which libxenon names
  `AVIVO_D1MODE_DESKTOP_HEIGHT`, read 1080.
- **The 3 failures were one late flip each, in the three pacing modes whose first flip came at vblank 1.** The mode
  whose first flip came at vblank 2 had none, and every mode missed no vblank and flipped every swap interval. At
  640x480 a first flip at vblank 1 wasn't late (`results/2026-10-10-milestone-9/xsdk.log`).
- **Why isn't shown.** The late check compares 0x6530, the line counter, with the front buffer's height. The counter
  runs in viewport lines: under the kernel's 480-line viewport its two calls a frame came 28 lines and 930 us apart,
  63 lines of the 1080p output ("The vblank callback, flips and giving the callback back"), so it stays below about
  500 there (1125 output lines times 480/1080). The SDK switches the scaler to 720 lines just before pacing starts. If
  the switch hadn't taken by the first vblank, the counter would still read on the old scale, under 720, and the flip
  would count as late whether or not it tore. So the first 1280x720 show now waits until the counter passes 720 and
  logs how long that took, and a late flip records its vblank and line.

## 720p at 1080p output passes clean, after waiting for the scaler (2026-10-10)

`build/xsdk_test.xex` ran again with the first 1280x720 show waiting until the line counter passed 720, and late flips
recording where they came (log: `results/2026-10-10-720p-2/xsdk.log`, with the user's screenshot of the scale test at
1280x720). All 111 checks passed, and the console went back to Aurora.

- **The counter took 18154 to 32559 us to reach 720 after each switch:** nine opens read 27794, 30122, 18154, 30123,
  22392, 32559, 30048, 29562 and 24900 us. That fits the new size taking at the next vblank, up to a frame (16.7 ms)
  away, and the counter then reaching 720 one active display later, 720 of 750 lines or about 16.0 ms: 16.0 to 32.7
  ms in all. So the first vblank after a switch still counts on the old scale, which is what the late flips needed.
  The next run's shortest wait, 16492 us, also falls in that range.
- **No flip was late.** Three of the four pacing modes made their first flip at vblank 1, where each had one late flip
  in the run before; all four had 0 missed and 0 late.
- **The scale test's screenshot shows the image whole and in place:** the blue-grey background, the white border on all
  four edges, the corner squares in all four corners, and the middle blocks at x 448-832 and y 296-423, as in the
  source.
- **Not covered by this run:** a title asking for `XSDK_DISPLAY_KERNEL`, which no test opened, and 1:1 at a 720p output,
  as the console outputs 1080p.

## The kernel's mode through the SDK, at 1080p output (2026-10-10)

`build/xsdk_test.xex` ran with the scale test also opening `XSDK_DISPLAY_KERNEL` (log:
`results/2026-10-10-720p-3/xsdk.log`). All 115 checks passed.

- **The kernel's mode opened at the kernel's 640x480 and left the scaler alone,** both 100 ms after showing a buffer
  and 100 ms after closing.
- **The 720p checks passed again,** with no late flip, and the counter reached 720 between 16492 and 32553 us after
  each switch.

## 720p at 720p output, and 720p done, item 10 (2026-10-10)

`build/xsdk_test.xex` ran with the console's video output set to 720p (log: `results/2026-10-10-720p-4/xsdk.log`,
with the user's screenshot of the scale test). All 115 checks passed, and the console went back to Aurora.

- **The kernel reported a 1280x720 output, and the SDK showed 1280x720 1:1 with the scaler off,** as libxenon does.
  The scale test read back the settings it expected for that, and `AVIVO_D1MODE_DESKTOP_HEIGHT` read 720.
- **The screenshot shows the whole 720p frame:** the blue-grey image, its border on all four edges, the corner squares
  and the middle blocks. The user's OBS canvas is 1920x1080, so a 720p signal sits 1:1 in its top-left, and the
  1280x720 screenshot shows the frame as its top-left 853x480.
- **Pacing at 720p output had no missed or late flip,** and the counter reached 720 19069 to 31152 us after each
  switch, inside the 16.0 to 32.7 ms worked out above.
- **The kernel's mode again opened at the kernel's size and left the scaler alone.**

With the 1080p runs above, item 10 is done. Titles get a 1280x720 front buffer by default: scaled to a 1080p output by
the display's built-in 2-tap filter, shown 1:1 on a 720p output, and the kernel's 640x480 when they ask for it. The
GPU tests pass at 1280x720, the captures show the image whole, and the console goes back to Aurora. Interlaced outputs
aren't tried and fall back to the kernel's mode.

## Ten minutes of paced frames at 720p (2026-10-10)

`build/pacing_test.xex` ran its 10-minute mode (3 buffers, a flip every vblank) with the 1280x720 front buffer scaled
to the 1080p output (log: `results/2026-10-10-pacing-720p/xsdk.log`). All 8 checks passed.

- **36093 frames, 36093 flips over 36094 vblanks: 0 missed, 0 late, 0 frames wrong.** The longest wait for a front
  buffer was 17950 us, as at 640x480 ("Ten minutes of paced frames, milestone 9").
- **The line counter reached 720 30702 us after the switch,** inside the 16.0 to 32.7 ms worked out above.
- **Every frame checked held its bar.** Frame 0 is still left out of the check, as since the 640x480 fix, because its
  background is whatever eDRAM held.

So milestone 9's pacing holds at the 720p default.

## Letterboxing, milestone 54 step 5 (2026-10-20)

`tests/probe_letterbox.c` and xsdk_test on the console, its output 1920x1080 and widescreen, and once 480p at 4:3
(results/2026-10-20-milestone-54/):
- **AVIVO's external overscan doesn't place the picture.** radeonhd keeps a picture's aspect with
  `D1MODE_EXT_OVERSCAN_LEFT_RIGHT` and `_TOP_BOTTOM` (0x6588, 0x658C) as the bars and 0x659C, its guess at
  `D1MODE_CENTER`, at 1 (xf86-video-radeonhd:src/rhd_crtc.c:612-679, 721-790). All three read 0 before a title wrote
  them (`probe_letterbox_read.log`). Written with the rest of the scaler under its lock, 0x00880088 and 1, they read 0
  again after ten presents, while the scale into 808 lines written with them held (`xsdk_test_overscan.log`), so Xenos
  doesn't keep them there. The check that they went back passed only because they never changed, and the build that
  never wrote the bars failed the same line (`xsdk_test_overscan_nobars.log`). No one looked at the screen.
- **The kernel's scaler builder ends the title.** `VdInitializeScalerCommandBuffer` (xboxkrnl 0x1C5), asked for
  1280x720 to the 1920x1080 output with the filters `VdGetCurrentDisplayInformation` names (type 1, settings 0), a
  marker-filled buffer as its tenth argument and 1024 words of room, never returned: the log ends just before the
  call, and the console kept answering, with no reboot (`probe_letterbox_kernel.log`). xsdk doesn't call it.
- **Holding the display without `VdSwap` hung the console.** The probe's first fill case showed 1280x720 scaled to the
  whole output right, the ring round in the user's capture (`fill_16x9_1080p_fixed_surface.png`), through
  `xsdk_display_show` alone, then polled the controller every 50 ms with nothing pressed; the console stopped answering
  and needed a power cycle, the log ending at "showing" (`probe_letterbox_fill.log`). Why isn't shown; a title
  presents through `VdSwap` every frame ("The Guide shows through VdSwap"), as the probe now does.
- **So xsdk letterboxes by drawing,** and that works: on a 4:3 screen `xsdk_present`'s front buffers are 1280x960,
  the frame resolved from row 128 between black bars, and the scaler fills the output with them (src/present.c).
  Forced on the widescreen output, the display showed a 1280x960 surface with the scaler planned for it, the line
  counter reaching 960; the buffer held black above row 128 and from row 848 with the frame between on every row; and
  the scaler went back as the present closed (`step5_xsdk_test.log`, 549 of 549). The break resolving the frame at
  row 0 failed the bars' check alone (`step5_xsdk_test_lb_row0.log`).
- **On a 4:3 screen the frame keeps its shape.** The probe's fill case, presenting through `xsdk_present` on a 4:3
  480p output, showed 1280x720 in OBS's 800x600 capture as an 800x450 picture between bars of about 82 and 68 lines,
  128 and 112 rows of the 960, the circle round and the squares square (`letterbox_4x3_480p.png`).

## A 1920x1080 front buffer shows one to one (2026-12-07)

`tests/probe_1080p.c` on the console, its output 1920x1080, progressive and widescreen, over HDMI
(results/2026-12-07-1080p/):
- **The display takes 1920x1080 as it takes 1280x720.** Planned by `xsdk_display_plan`, the surface read back with the
  scaler off, viewport 1920x1080 and pitch 1920, the line counter reaching 1080 and going on to 1125 or 1126. Switching
  between it and a scaled 1280x720 buffer worked both ways (`probe_1080p_switching.log`, 106 passed, none failed;
  `probe_1080p_same_size.log`, 230 of 230).
- **The GPU fills it.** A 1920x1080 colour target takes 1632 of eDRAM's 2048 tiles; two resolves of it finished, and
  every pixel read back as the clear colour.
- **On the screen** the user saw the corner squares, the ring and the one-pixel white border of the 1920x1080 picture,
  and one-pixel lines looking different from the same scene at 1280x720, which can't hold them.
- `buffer-1080p.png` and `buffer-720p.png` are the two front buffers as the CPU read them (2026-12-08), not what the
  output showed.
- **`XSDK_DISPLAY_1080P` through the present** (2026-12-08, `xsdk_test_mode.log`): 1920x1080 with the scaler off, ten
  flips with none missed or late, the frame on every row, 1280x720 where letterboxing is forced, and the scaler taken
  back at close. All `scale:` checks passed; the run's 15 failures, 809 passing, were the network checks, run without
  `tools/net_echo.py` and `net_host.txt`.
- **XAM draws the Guide through eDRAM's first tiles, and its picture stays there.** With the title's 1920x1080 colour
  from tile 0, the user saw copies of the Guide at the top of the screen, following its selection; at 1280x720 there
  were none. XAM's surface, 852x480 with pitch 864 at both sizes, held them in its top 100 rows, and so did the title's
  own front buffer in its top 220 lines, as XAM's picture read at the title's pitch (`tests/probe_1080p_guide.c`,
  `front-from-tile-0.png`, `guide-from-tile-0.png`): XAM's commands run in `VdSwap`, after the resolve has cleared
  eDRAM, so the next frame draws onto them, and XAM puts that frame under the Guide again. 220 lines of 24 tiles each
  are the 330 tiles an 852x480 target takes. With the colour from tile 416 both pictures were clean
  (`front-from-tile-416.png`, `guide-from-tile-416.png`, `probe_1080p_guide.log`), as the user saw on the screen.
  Clearing all of eDRAM before each swap, or describing a 1280x720 front buffer to XAM, changed nothing
  (`probe_1080p_guide_remedies.log`).
- **A 1280x720 target's depth lies in those tiles.** `xsdk_gpu_set_target` puts it at tile 0, so with the Guide open a
  title testing depth would find XAM's picture in it at the top of the frame. Not tried.
- **The moving bar in parts is open.** In the Guide check the user saw the moving full-height bar in four parts, each
  about a pixel left of the one above; stopped, it was straight, and six stopped frames read back whole held it on the
  same columns of every row, with no late flip (`tests/probe_1080p_bar.c`, `probe_1080p_bar.log`). Not compared with
  1280x720. The Guide check passed, 8 of 8, with the colour still at tile 0 (`guide_check_1080p.log`).
- **A title with an ImGui interface runs at 1920x1080** with the colour from tile 416 (2026-12-08): the user saw it
  clean, also with the Guide open.
