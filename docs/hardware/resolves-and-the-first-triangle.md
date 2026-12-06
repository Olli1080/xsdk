# Hardware results: Resolves, the cleared screen and the first triangle

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## A first resolve runs but copies only parts (2026-10-10)

`tests/probe_resolve.c` showed a CPU-filled magenta 640x480 front buffer, then resolved four times in libxenon's way,
each clearing eDRAM to the next colour (white, red, green, black) while copying the previous one into the front buffer
(log: `results/2026-10-10-probe-resolve/xsdk.log`).

- **Every stage finished:** state and the inline vertex shader, the rectangle draw in copy mode, `EVENT_WRITE`
  `CACHE_FLUSH` and the coherency wait all let their fences land. So with render-target state set, the cache flush
  doesn't wedge the GPU.
- **The copies landed only in parts.** Pixels 0 and 100000 stayed magenta through the first two resolves and read 0
  after the third and fourth. The user saw no white, red or blue, and at one point magenta and green in stripes.
- **The console froze when Aurora came back.** The probe left `RB_MODECONTROL` at 6 (copy) and had loaded its shader at
  instruction address 0, either of which could have upset XAM's device.

## The resolve's tile map (2026-10-10)

`tests/probe_resolve.c` repeated the four resolves and mapped the front buffer, one character per 4 KB tile, after
each one and half a second later (log: `results/2026-10-10-probe-resolve-2/xsdk.log`, xbWatson's copy).

- **The first two resolves wrote nothing:** every tile stayed magenta, though all their stages' fences landed.
- **The third wrote zero over the whole frame,** not the white or red the earlier clears should have left in eDRAM, so
  when a copy does land its rectangle covers the screen. After the fourth every tile still read zero.
- **Nothing changed in the half second after each map,** so the writes don't arrive late in time.

## Only the third resolve writes (2026-10-10)

`tests/probe_resolve.c` refilled the front buffer with magenta before each of four resolves, cleared white, white, green
and green, and mapped the buffer after each resolve and again after a second cache flush and coherency wait (log:
`results/2026-10-10-probe-resolve-3/xsdk.log`, xbWatson's copy).

- **The first, second and fourth resolves wrote nothing:** every tile stayed magenta, though all their fences landed.
- **The third changed every tile, but not to one value:** each tile held more than one value, and none started with a
  value outside the probe's colours and zero. The map can't tell part-white, part-magenta tiles from others.
- **The second flush changed nothing,** so the missing writes aren't held in a cache.
- **The third resolve was also the only one to write in the previous run,** whose holds and stages differed, so the
  pattern follows the resolve's position in the sequence, not the time or the ring position.

## Every third resolve writes (2026-10-10)

`tests/probe_resolve.c` flushed the fetch constants after setting them, as libxenon does
(libxenon:drivers/xenos/xe.c:1146), then ran eight resolves, clearing white, white, green, green, blue, blue, white and
white, with the front buffer refilled with magenta before each (log: `results/2026-10-10-probe-resolve-4/xsdk.log`).

- **Only the third and sixth resolves wrote.** The third wrote 0 to all 307200 pixels, the sixth 0x00FF00FF (green) to
  all of them. Every other resolve left every pixel magenta, though all fences landed.
- **A skipped resolve skips its clear too.** The sixth copied the green the third cleared to, not the blue the fifth
  should have left, so the skipped resolves did nothing in eDRAM.
- **The green clear value 0xFF00FF00 landed as the word 0x00FF00FF,** the green the display shows.
- **The fetch constant flush didn't change the pattern.**
- **The console still froze on the way back to Aurora,** though the probe set `RB_MODECONTROL` back to 4 first.

## libxenon's set-up makes the resolves work (2026-10-10)

`tests/probe_resolve.c` took the GPU, sent libxenon's set-up (`tests/libxenon_gpu.h`, from
libxenon:drivers/xenos/xe.c:398-568) in fenced stages, resolved eight times as libxenon does, and wrote back the
registers it had changed before giving the GPU up (log: `results/2026-10-10-probe-resolve-5/xsdk.log`, cut off during
the second resolve). The user reported that the run went perfectly and the console returned to Aurora.

- **Every set-up stage's fence landed,** `ME_INIT` included, with the console's own microcode.
- **The first two resolves wrote,** where before only every third did: the first copied zero over all 307200 pixels,
  and the second the white the first cleared to.
- **The kernel leaves the shader unit set up differently from libxenon.** Read after taking the GPU, then after the
  set-up: `SQ_GPR_MANAGEMENT` 0x00040400, then libxenon's 0x00070100; `SQ_INST_STORE_MANAGMENT` 0x00000800, then
  0x00010800; `PA_CL_ENHANCE` 7, then 3. `SQ_FLOW_CONTROL` read 0x04007000 both times, though the set-up wrote
  0x04000000. `UNKNOWN_0A02` to `0A05`, `UNKNOWN_0E42` and `RB_BC_CONTROL` already held libxenon's values.
- **Drawing registers don't read back what a title writes.** From 0x2000 up, each read the same before and after the
  set-up, even where it wrote another value: the window scissor read 16x16 after the set-up set 1024x720. The values
  look like XAM's last resolve: a 1280-pixel surface and a 1280x720 copy to 0x1C0F2000.
- **The console didn't freeze on the way back to Aurora.** The probe wrote back what it read, which for drawing
  registers is that XAM-like state.

Which part of the set-up makes every resolve write, and which write-back stops the freeze, isn't isolated.

## The SDK resolves every frame; the display's size is the viewport (2026-10-10)

The test title ran `tests/test_present.c` after `tests/test_gpu.c` had opened and closed the GPU: it opened the GPU
again through the SDK, which now sends libxenon's set-up, and resolved 240 frames into two front buffers in turn,
fading the clear colour (log: `results/2026-10-10-milestone-5/xsdk.log`).

- **Every resolve landed:** all 240 fences, and every frame after the first held the colour the resolve before it
  cleared to, at its first, middle and last pixel. So the set-up works from `xsdk_gpu_open`, also on a second open.
- **The display check failed.** `xsdk_display_open` took the size from `D1GRPH_PITCH` and `D1GRPH_Y_END`, which XAM
  sets to 1280x720 when `VdShutdownEngines` hands the GPU back ("What XAM writes to show the Guide"). Through that
  hand-back `AVIVO_D1MODE_VIEWPORT_SIZE` (0x6584) stayed 0x028001E0, 640 wide in its high half and 480 high
  (`results/2026-10-10-probe-guide-2/xsdk.log`), so the display still scaled up a 640x480 surface. With the size
  wrong, the test showed nothing.
- **The other 39 checks passed.**

## A cleared screen, milestone 5 (2026-10-10)

The test title passed all 41 checks on the console and exited with status 0; the log is in
`results/2026-10-10-milestone-5-2/xsdk.log`.

- **`xsdk_gpu_open` sets the GPU up as libxenon does,** after taking it, on the title's second open as well as its
  first, and `xsdk_gpu_close` gives it back each time.
- **`xsdk_display_open` reports the viewport's 640x480,** though the earlier close had left XAM's surface registers
  at 1280x720, and fills the LUT.
- **Every frame clears, resolves and presents.** Over 240 frames the clear colour faded between magenta and green;
  each frame resolved into one of two front buffers in turn, held the colour the resolve before it cleared to at its
  first, middle and last pixel, and was shown with `xsdk_display_show`, whose 0x60EC write the display took every
  time.

The user didn't report what the screen showed in this run; earlier runs showed CPU-filled buffers through the same
registers ("A title's buffer on screen").

## A resolve keeps colours; the clear colour is packed red-low (2026-10-10)

`tests/probe_resolve.c` cleared eDRAM through the SDK with `RB_COLOR_CLEAR` 0xFFFF0000, resolved it into a magenta
front buffer and showed it (log: `results/2026-10-10-probe-resolve-6/xsdk.log`).

- **Every pixel held 0xFF0000FF, and the user saw blue,** as the CPU's 0xFF0000FF shows ("A title's buffer on screen").
- **Xenia's model gives the same:** a `k_8_8_8_8` target packs red into the low byte (xenia:
  src/xenia/gpu/shaders/pixel_formats.xesli:113-116, 289-292), the clear writes `RB_COLOR_CLEAR` as that packed value,
  and the copy's swap bit, which libxenon sets, swaps red and blue on the way out (shaders/resolve.xesli:632-635). By
  that model 0xFFFF0000 is a blue clear, and the green run's 0x00FF00FF comes out too.

So the copy and the display carry a colour through unchanged, and only the clear value needs red and blue swapped
from 0xAARRGGBB. What a shader draws isn't covered yet.

## The packed clear shows red (2026-10-10)

With `xsdk_gpu_resolve` swapping red and blue in the clear colour, the same probe's red clear stored 0x0000FFFF in all
307200 pixels, the word the display shows as red (log: `results/2026-10-10-probe-resolve-7/xsdk.log`). The user didn't
report the screen in this run; the log names the colour the stored word shows.

## Milestone 5 with a red and blue fade (2026-10-10)

The test title, with the present test fading between red and blue, passed all 41 checks, exited with status 0 and
returned to Aurora (log: `results/2026-10-10-milestone-5-3/xsdk.log`). Every frame held the colour cleared before it,
red and blue in the right places, so `xsdk_gpu_resolve`'s packing of the clear colour holds across 240 frames.

## The first triangle draws nothing (2026-10-10)

The test title ran `tests/test_triangle.c`: shaders from `tools/gen_triangle_shaders.py` loaded with `IM_LOAD`, its
size given in dwords, the vertex fetches patched, and 120 frames each drawing a triangle with `DRAW_INDX_2` and
resolving it into a front buffer (log: `results/2026-10-10-milestone-6/xsdk.log`, xbWatson's copy).

- **Every frame's fence landed, but nothing was drawn:** the pixels inside the three corners held the clear colour in
  every frame checked, and the last frame had no pixel other than the clear colour. The same commands draw the triangle
  in Xenia, all 86160 pixels of it.
- **The log ended after the triangle test's last check,** before the GPU was closed and before the test count and exit
  lines, so the title seems to have stopped there.
- **The vertex shader matches xost's passthrough,** which xost has drawn on hardware through libxenon: the same control
  flow, `SQ_PROGRAM_CNTL` and fetch encoding, apart from its registers and the fields the patch rewrites. libxenon
  gives `IM_LOAD` the shader's size in bytes (libxenon:drivers/xenos/xe.c:1210-1215, 1383), where the SDK gave dwords.

## The triangle doesn't draw however its shaders load (2026-10-10)

`tests/probe_triangle.c` drew the triangle four ways into the same front buffer, each after a resolve that cleared eDRAM
to grey, and counted the pixels other than grey (log: `results/2026-10-10-probe-triangle/xsdk.log`).

- **With a fence before the resolve, every pixel came out grey,** whether `IM_LOAD` was given the size in bytes or the
  shaders were loaded inline with `IM_LOAD_IMMEDIATE`, as the resolve loads its own. So the draw writes nothing, and
  how the shaders are loaded isn't why.
- **Without that fence, every pixel held zero,** with `IM_LOAD`'s size in dwords and in bytes. The buffer was never
  filled by the CPU, so the resolve after the draw most likely wrote nothing.
- **The patched vertex fetches read back as written.**
- **The console froze after returning to Aurora,** as it did before the probe gave back the registers it changed.

## No single draw setting makes the triangle draw (2026-10-10)

`tests/probe_triangle.c` drew the triangle six ways, each from an idle GPU with eDRAM cleared to grey, its shaders
loaded inline, a fence after the draw, and a magenta front buffer (log: `results/2026-10-10-probe-triangle-2/xsdk.log`).

- **None drew a pixel:** not as the SDK draws, nor with z 0.5, clipping off, `DRAW_INDX` with a viz query token,
  vertex fetch constant 0, or screen-space corners with no viewport transform or clipping, as the resolve draws.
- **After three of them the resolve wrote nothing,** leaving every pixel magenta, though a fence came between the draw
  and the resolve: z 0.5, `DRAW_INDX` and fetch constant 0. After the other three it wrote grey.

## libxenon's frame draws the triangle (2026-10-10)

`tests/probe_triangle.c` drew the triangle with the frame that xost's libxenon triangle app sends, as libxenon's `xe.c`
builds it on the host, then with one of its differences from the SDK's draw undone at a time, then as the SDK draws
(log: `results/2026-10-10-probe-triangle-3/xsdk.log`).

- **libxenon's frame drew the triangle:** 86160 pixels, as in Xenia, red at the top. So the kernel's command processor
  microcode, the SDK's memory and the generated shaders can draw it.
- **It still drew with each difference undone:** `IM_LOAD`'s size in dwords, no depth test, `DRAW_INDX_2`, and the ALU
  or the bool and loop constants left alone.
- **The SDK's draw, run last, drew nothing, and the resolve after it wrote nothing,** though every fence landed. The
  earlier draws had zeroed the constants and pointed vertex fetch constant 95 at the same vertices, so what was left to
  differ was those five settings together and how the SDK sets the fetch constant: its two dwords alone from `0x48BE`,
  its size in dwords, 0 in `SHADER_CONSTANT_FLUSH_FETCH_1` where libxenon writes 0x00025000, its own vertex cache
  invalidate, and the order of its packets.
- **The console froze after returning to Aurora.**

## The triangle draws (2026-10-10)

The test title ran `tests/test_triangle.c` with `xsdk_gpu_set_vertices` writing the fetch constant's whole group (log:
`results/2026-10-10-milestone-6-2/xsdk.log`, xbWatson's copy).

- **Every triangle check passed:** the last frame drew 86160 pixels, as in Xenia, every frame had red, green and blue
  corners on the clear colour, and the GPU closed.
- **The present test failed, though it passed in the first triangle run and nothing it runs has changed since.** In the
  four frames logged, the first pixel held the colour the resolve before had cleared to, so the middle or the last pixel
  didn't; the test logged only the first.

## Resolves without draws miss the last pixel (2026-10-10)

The test title ran again, the present test now logging the three pixels it checks (log:
`results/2026-10-10-milestone-6-3/xsdk.log`, xbWatson's copy).

- **The triangle drew and passed again;** the user saw it, and the console went back to Aurora without freezing.
- **Every present frame missed its last pixel,** (639, 479), which still held the zero the buffer was allocated with,
  while the first and middle pixels held the colour cleared before. The present test passed in the runs before the
  last two.
- **The triangle's resolves in the same run wrote that pixel:** unwritten, it would have counted as drawn, and the last
  frame drew 86160 pixels, as in Xenia. The triangle sets its draw state before resolving, where the present test only
  resolves.
- **A missing last row and column is what the other pixel centre would give.** The resolve's corners sit half a pixel
  up and left (libxenon:drivers/xenos/xe.c:1074-1081); Xenia adds that half pixel back for Direct3D centres, which the
  set-up selects, and without it coverage stops one pixel short of the right and bottom
  (xenia:src/xenia/gpu/draw_util.cc:837-867).

## A resolve needs multisampling off (2026-10-10)

`tests/probe_resolve.c` read the drawing registers XAM left, resolved as the present test does, then after setting
`PA_SC_AA_CONFIG` to 0, then after the rest of the triangle's target state (log:
`results/2026-10-10-probe-resolve-8/xsdk.log`).

- **XAM had left multisampling set up:** `PA_SC_AA_CONFIG` 0x0000C003, next to libxenon's 4x value 0x0000C004
  (libxenon:drivers/xenos/xe.c:1738-1740), and `RB_SURFACE_INFO` with 4x samples, which the resolve overwrites.
- **With it, each resolve wrote half the pixels:** 153600 were left unwritten, the first at (8, 0), with 320 of the last
  row's 640 and all of the last column, as if every other 8-pixel column were skipped. The present test's first and
  middle pixels, both at x = 0, fell in columns that were written.
- **With `PA_SC_AA_CONFIG` 0, every resolve wrote every pixel,** and after the triangle's target state too, which sets
  it to 0 with the rest.

The resolve now sets `PA_SC_AA_CONFIG` to 0, and the SDK gives XAM's value back when it closes the GPU.

## A triangle, milestone 6 (2026-10-10)

The test title passed all 51 checks on the console, exited with status 0 and went back to Aurora without freezing; the
log is in `results/2026-10-10-milestone-6-4/xsdk.log`.

- **xost-encoded shaders, loaded with `IM_LOAD`, drew a coloured triangle from a vertex buffer.**
  `xsdk_shader_load` took the containers from `tools/gen_triangle_shaders.py`, `xsdk_shader_set_vertex_layout`
  patched the vertex fetches for a float4 position and colour, and `xsdk_gpu_set_vertices` wrote vertex fetch constant
  95 with its group. Each of 120 frames had red, green and blue corners on the clear colour, and the last drew 86160
  pixels, as in Xenia. The user saw the triangle in the run before.
- **The present test passed again** with the resolve setting `PA_SC_AA_CONFIG` to 0: every frame held the colour
  cleared before it.

## Render to texture, milestone 8 (2026-10-10)

The test title passed all 77 checks on the console and exited with status 0; the log is in
`results/2026-10-10-milestone-8/xsdk.log`, with the user's captures of each half beside it.

- **A scene resolved into a texture that a second pass sampled.** Each of 120 frames drew the source texture mirrored
  over a 160x96 render target, resolved it into that tiled texture with `xsdk_gpu_resolve_texture`, then drew the
  source and the render target side by side on screen. The rendered quad held the mirrored source in every texel in
  the last frame of each half, and its sampled texels in every frame, through the switch from mirroring left to right
  to top to bottom at frame 60, so no frame sampled a stale texture. The render target started magenta.
- **The resolve's 8-in-32 byte order leaves ARGB words,** as for libxenon's ARGB surfaces
  (libxenon:drivers/xenos/xe.c:1104-1108): sampled with the same fetch constant as an uploaded texture, every colour
  came out right.
- **Both resolve sizes in each frame came out right** with a rectangle kept for each; this run didn't time whether the
  CPU still waited.
- **The captures show both halves as written:** first the right quad mirrored left to right, magenta at its top left
  and its seam from about texel 32 at the top to 127 at the bottom; then mirrored top to bottom, navy at its bottom
  left and its seam from texel 33 at the top to 128 at the bottom.

## Placed targets, resolves that clear less, and byte-order resolves, through vulkan4xenon (2026-10-11)

Two runs, at `c5d87ed` (logs and a capture: `results/2026-10-11-render-to-texture/`):
- **`build/xsdk_test.xex`** (`xsdk_test.log`). All 194 checks passed, and the console went back to Aurora, so the
  existing callers lost nothing: `xsdk_gpu_set_target` and the resolves still write what they did.
- **vulkan4xenon's milestone 4 title** (`vulkan4xenon_test.log`, `render_to_texture.png`). All 58 checks passed, and
  the console went back to Aurora.

That title's eight render passes a frame, for 60 frames, ran on the xsdk additions made for them:

- **Targets placed with `xsdk_gpu_set_target_at`:** colour from tile 0 and depth from 2048 less the target's tiles,
  for a 200x120 target with depth, colour-only targets of 96x64 and 64x32, and the 1280x720 swapchain. Depth tested
  right at the top of eDRAM.
- **A resolve that clears neither leaves eDRAM as it was** (`xsdk_gpu_set_resolve_clears(false, false)`):
  - depth survived a colour-only target's draws and resolve between two passes: a quad at depth 0.45 stayed hidden
    behind one at 0.3 drawn two passes before;
  - colour survived for the next pass, which drew over it without drawing it back.
- **Byte-order resolves** (`xsdk_gpu_resolve_texture`): R8G8B8A8 without the red-blue swap and B8G8R8A8 with it. Read
  back from memory and sampled, red and blue were in place, within 2 per channel.
- **Resolving the pitch:** a 200-wide texture resolved across its 224-texel pitch, and its column 199 held what was
  drawn there.
- **Sampling straight after a resolve** into the same texture, in the same submission, as milestone 8 did, now for
  the byte-order formats. A front buffer also sampled as a tiled B8G8R8A8 texture of its size.
- **Xenia differs:** in vulkan4xenon's title, a draw sampling an image resolved into earlier in the run got its
  earlier contents, even across submissions, though `test_render` passes there with an R8G8B8A8 target too. The
  console is right; the cause in Xenia isn't known.

## Depth resolves (2026-10-15)

`xsdk_gpu_resolve_depth_texture` copies eDRAM's depth and stencil into a tiled `XSDK_FORMAT_D24S8` texture: a resolve
with `RB_COPY_CONTROL`'s source 4, depth (xenia:src/xenia/gpu/registers.h:856), into `k_8_8_8_8` swapped 8-in-32, as
Direct3D 9 copies depth (xenia:src/xenia/gpu/draw_util.cc:968-972). A depth resolve can't clear colour
(xenia:src/xenia/gpu/xenos.h:925-931), so its colour clear is masked out. xsdk_test's depth check draws the overlaps
again and resolves their depth with no clears (tests/test_depth.c, check_depth_texture). On the console
(`results/2026-10-15-depth-resolves/`):
- **Each word the CPU reads** is the sample's depth in its top 24 bits above stencil in its low 8, exactly:
  `60000000` for depth 0.375 (`600000`), `40000000` for 0.25, `80000001` for 0.5 inside the stencil mask.
- **Sampled as `k_24_8`,** format 22 with the swizzle depth, 0, 0, 1, a fetch returns the depth from 0 to 1 in red:
  written to an 8-bit target, 0.375 came out 96, 0.25 64 and 0.5 128, as rounding gives. Xenia gives 127 for 0.5.
- **Broken on purpose,** the resolve copying colour target 0, the words hold the overlaps' colours (`FF4040E0`), and
  both checks fail.
- vulkan4xenon resolves a sampled depth attachment with it when a render pass leaves the attachment to be read, and
  Aurora answers GXPeekZ and makes Twilight Princess's depth copies from it (vulkan4xenon's milestone 14, step 5).

**The replay and pacing checks read their stats too late.** "replay: no vblank missed" failed in 2 of 3 console runs
with the depth checks in and passed in the run from HEAD before them. Each miss came after the last frame: a test
waited for the GPU, checked the frame and wrote the log before closing the present, and a vblank in that time found no
frame queued and counted as missed ("30 flips over 31 vblanks (first 1, last 30), 1 missed";
`xsdk_test_replay_missed.log`, `xsdk_test_replay_missed_earlier.log`, `xsdk_test_head.log`). Both tests now read the
present's stats as soon as the last frame has flipped (tests/test_pacing.c, test_present_stats_at_last_flip). Twice
since, xsdk_test passed but for the controller's two checks, with no pad attached (`xsdk_test.log`, `xsdk_test_2.log`),
and with the pad, 305 of 305 (`xsdk_test_pad.log`).
Broken on purpose, the replay test sleeping 40 ms halfway, "no vblank missed" and "a flip every swap interval" fail
(`xsdk_test_break_replay.log`).

## Resolving part of a target, vulkan4xenon milestone 27 (2026-10-17)

xsdk_test on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-27/`): a resolve keeps to its drawn
rectangle and its window scissor, as Xenia has it (xenia:src/xenia/gpu/xenos.h:911-984). Rectangles of four quarters
meeting off the grid in a 204x116 target, one inside and one reaching the right and bottom edges, resolved into a
texture of sentinels into the same texels and no others, 0 texels wrong, and each resolve cleared what it copied
alone; past an edge off the grid it wrote only the texture's padding. A depth clear of a rectangle cleared its depth
alone, and a quad between the two depths showed in the rectangle alone, hierarchical depth turned off after it. Broken
on purpose, the rectangle at the corner, the whole target resolved, and hierarchical depth left on each failed the
checks they aim at (`xsdk_test_broken_a.log` to `_c`). xsdk_test passed 373 of 373, a button pressed.

vulkan4xenon's render areas and blits drawn on the GPU, through it, passed too (vulkan4xenon:docs/ROADMAP.md,
milestone 27): a replay with a blit drawn took 87 us of the CPU against 24816 us with it on the CPU, its submission
done after 9.8 ms against 25.9 ms.
