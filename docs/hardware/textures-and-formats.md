# Hardware results: Textures and formats

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## A textured quad, milestone 7 (2026-10-10)

The test title passed all 66 checks on the console and exited with status 0; the log is in
`results/2026-10-10-milestone-7/xsdk.log`, and `capture.png` beside it is the user's capture of one frame.

- **A texture the SDK uploaded sampled correctly, linear and then tiled.** A 160x96 ARGB texture whose texels all
  differ, drawn one texel to a pixel at (64, 48), held every texel in place in the last of 60 frames each way, with the
  pixels around it the clear colour, and five texels checked in every frame. So the fetch constant, the ARGB swizzle,
  the 256-byte linear pitch, `xsdk_tiled_2d` and the float2 texture coordinates all hold on the console.
- **The capture shows the texture as written:** navy at the top left, red rising to the right and green downwards, and
  blue wrapping from 255 to 128 along x + y = 128, from texel 128 on the top edge to about texel 33 on the bottom.

## Linear and tiled textures side by side (2026-10-10)

The texture test now draws both textures in every frame, the tiled one with red and green swapped and its blue bands
slanted the other way, so a capture shows both and a quad sampling the other texture fails. The test title passed all
64 checks and exited with status 0 (log: `results/2026-10-10-milestone-7-2/xsdk.log`, the user's capture beside it).

- **Each quad held its own texture, every texel in place:** no wrong pixel in either quad or its border in the last of
  120 frames, with the texture rebound to slot 0 between the two draws of each frame.
- **The capture shows both as written:** on the left the linear texture as before; on the right green rising to the
  right and red downwards, a blue seam from the top left corner to texel (95, 95) on the bottom edge, and a teal corner
  cut off from texel 128 on the top edge to row 31 on the right.

## A small texture's mips share its base's tail (2026-10-10)

Milestone 15's first run of `build/xsdk_test.xex` passed 163 of 164 checks (log tail:
`results/2026-10-10-milestone-15/xsdk-run-1-tail.log`). Only the 16x16 tiled texture failed, and only its levels 1 to
4. Its base, read from inside the packed tail, was right. Every pixel of the four levels held an earlier test's clear
colour, read as a texel. GPU memory isn't cleared when allocated, so the GPU had read texels the test never wrote.

`build/probe_mip_tail.xex` settled where those levels are (log: `results/2026-10-10-probe-mip-tail/xsdk.log`).

- **The setup:** six tiled textures whose short side is 16 or less (16x16, 8x8, 4x4, 16x8, 8x16 and 32x16), drawn one
  texel to a pixel at every level. Every texel of four pages around each texture held a code for its page and place.
- **With the mip address on the page after the base, every level came from the base's page.** None came from the mip
  page or from outside the four pages.
- **With the mip address set to the base, every level came from the same texels as before.** So the console ignores the
  mip address once the base is in the tail.
- **Every level read one rectangle at Xenia's tail offsets** (xenia:src/xenia/gpu/texture_util.cc:116-207). That
  includes the base at (16, 0) for a square and (0, 16) for a wide texture. It matches Xenia's own run of the probe,
  page aside.
- **Xenia is wrong to give these mips a tail of their own at the mip address**
  (xenia:src/xenia/gpu/texture_util.h:85-98). Xenia reads from the mip address, so the probe's first setup would pass
  in Xenia and fail on the console.

The SDK now keeps such a texture's mips in its base's tail, and points the mip address at the base so Xenia reads them
there too. `test_sampling` adds a 16x8 texture to the 16x16 one, and 32x32 and 24x20 textures, whose tail starts at
level 1, the case Xenia's note sets apart next (texture_util.h:91-94).

## Sampling and mipmaps, milestone 15 (2026-10-10)

The second run of `build/xsdk_test.xex` ran with `test_sampling` and the small-texture fix (log:
`results/2026-10-10-milestone-15-2/xsdk.log`, with the user's screenshot of the last frame). All 164 checks passed,
and the console went back to Aurora.

- **All 59 checked frames held all 560 points, and every pixel of the last frame was right:** 221,775 pixels across 56
  cells and the ring of clear pixels around each.
- **Mip levels, drawn one texel to a pixel, came from where the SDK put them:**
  - **128x128:** the packed tail from level 3.
  - **136x68 and 68x136:** each level's rows and pitch sized as if the base were 256x128 or 128x256, and the tail laid
    out wide or tall.
  - **32x32 and 24x20:** the tail from level 1.
  - **16x16 and 16x8:** the base and its mips in one tail.
  - **16x16 linear, with one level:** its base in the tail at (16, 0) with a 64-texel pitch.
- **The GPU picked each level from the drawn size.** The non-square textures' levels came to up to 0.32 above a whole
  level, and still read that level. Nothing here tells rounding to the nearer level from rounding down.
- **Filters, each with the other filter of the pair set the other way:**
  - **Magnified four times:** point matched exactly; linear stayed within 3 per channel of a bilinear blend around texel
    centres.
  - **Minified twice, a quarter texel in:** point matched exactly; linear stayed within 3 of weights of 1/4 and 3/4.
  - **So the GPU took the magnification filter below level 0 and the minification filter above it.**
- **Mip filters, at level 1 biased by the fetch constant's 12/32:** point read level 1 alone, and linear blended 3/8 of
  level 2 into it, within 3.
- **Addressing, with half the texture past each edge:** wrap, mirror and clamp were right, and so was mirroring across
  with clamping down. So the u and v modes sit where the SDK writes them.
- **The screenshot shows each level's hue** where a level is big enough to sample. The 1- and 2-pixel levels blur in
  the screenshot after the scaler; the log checks them.
- **Not covered:**
  - **Anisotropic filtering:** it waits, as SCOPE.md says.
  - **The border and mirror-once modes:** not offered.
  - **Linear textures with mips:** creating one fails with `STATUS_NOT_IMPLEMENTED`.
  - **A level of detail exactly halfway between two levels:** avoided.
  - **The precision of linear filtering:** only bounded by the tolerance of 3.

With that, milestone 15 is done.

## Texture formats, milestone 16 (2026-10-11)

`build/xsdk_test.xex` ran with `test_formats` (log: `results/2026-10-11-milestone-16/xsdk.log`, with the user's
screenshot of the last frame). All 175 checks passed, and the console went back to Aurora.

- **All 59 checked frames held all 620 points, and every pixel of the last frame was within tolerance:** 123,102 pixels
  across 62 cells and the ring of clear pixels around each.
- **Every format read back right, linear and tiled:** A8R8G8B8, R5G6B5, A1R5G5B5, A4R4G4B4, A2B10G10R10, R8, R8G8,
  R16F, R16G16F, R16G16B16A16F, DXT1, DXT3 and DXT5.
- **The fixed-point and half-float formats matched the CPU's decode exactly,** alpha included: the largest error in any
  channel was 0.
  - The 4-, 5-, 6- and 10-bit channels and the 1- and 2-bit alphas came out as the value times 255 over its maximum,
    rounded.
  - Halves of 2.0 and -1.0 clamped to 255 and 0 in the 8-bit target.
- **So each format's endian swap and component order are right.**
  - **Endian swaps:** 8-in-16 for 16-bit units, half floats and DXT's words; 8-in-32 for 32-bit units; none for bytes.
  - **Component order:** x is the lowest bits or the first byte, as Xenia maps the formats to Vulkan.
- **DXT decoded as the CPU worked it out:**
  - **Endpoints and DXT1's transparent black came out exact,** within the tolerance of 1.
  - **Blends came within 3 (DXT1, DXT3) and 4 (DXT5)** of exact thirds, halves, sevenths and fifths. Xenia's host
    GPU was off by up to 6.
  - DXT1's three-colour mode with transparent black works, and so do DXT5's six-alpha mode with 0 and 255, and DXT3's
    4-bit alphas.
- **Mips work in blocks:** every level of 32x32 tiled R8, R5G6B5, A2B10G10R10, R16G16B16A16F, DXT1 and DXT5 textures
  read right. That covers 1-, 2-, 4- and 8-byte texels, and 8- and 16-byte blocks, each with its tail from level 1 and
  DXT's tail offsets in blocks.
- **The screenshot's linear and tiled rows match each other,** within the screenshot's own scaling noise: at most 10 in
  a channel, 2.2 on average.
- **Not covered:**
  - DXT3 and DXT5 colour blocks with the first endpoint not above the second: the test kept them four-colour.
  - Signed and gamma textures.
  - The formats outside the milestone, such as DXN, 16-bit fixed point and 32-bit float.
  - Linear filtering of these formats: the test point-sampled.
  - Whether linear rows need 256-byte alignment: the SDK always uses it, so nothing tested less.

With that, milestone 16 is done.

## Textures in memory the caller owns, and byte-order RGBA (2026-10-11)

Two runs, at `7ff6c4c` (logs: `results/2026-10-11-texture-attach/`):
- **`build/xsdk_test.xex`** (`xsdk_test-tail.log`, the tail the user sent). All 194 checks passed.
  - `xsdk_texture_create`, now `xsdk_texture_init`, an allocation and `xsdk_texture_attach`, made every texture the
    earlier milestones' tests sample.
  - `test_formats` passed with its 66 cells, which include `XSDK_FORMAT_R8G8B8A8` and `XSDK_FORMAT_B8G8R8A8`, linear
    and tiled.
- **vulkan4xenon's milestone 2 title** (`vulkan4xenon_test.log`). All 33 checks passed. Its images are
  `xsdk_texture_init`, then `xsdk_texture_attach` at an offset into memory the app allocated. The two byte-order
  formats showed every texel of a 4x4 image exactly: red and blue in place, each format's bytes unswapped
  (k_8_8_8_8, `ENDIAN_NONE`).

## 32-bit float textures, milestone 28 (2026-10-13)

`XSDK_FORMAT_R32F` is the TextureFormat `k_32_FLOAT` (xenia:src/xenia/gpu/xenos.h:512), its 32-bit units swapped
8-in-32 like the other 32-bit formats. On the console the GPU read the floats xsdk_test wrote, 0 to 1 and past both
ends, linear and tiled. Logs: `results/2026-10-13-milestone-28/`.
- **xsdk_test passed 255 of 255** (`xsdk_test.log`). R32F's largest error in a channel was 0, linear and tiled, with
  every other format's as before.
- **Broken on purpose,** with R32F's units left unswapped, 4056 of the 4356 pixels of each of R32F's two cells were
  wrong, black: the floats' bytes read in reverse come out next to 0, and only the formats check failed
  (`xsdk_test_r32f_unswapped.log`). The controller had gone idle for that run, so its two checks failed as well:
  `XamInputGetState` returned 0x48F, device not connected.
- **vulkan4xenon_test** passed 72 of 72 and **vkbench** 14 of 14.

With that, milestone 28 is done: a title can sample 32-bit float textures, and every title built with it passes on the
console.

## A 2x1 texture's tail (2026-10-13)

vulkan4xenon's milestone 12 test draws a 2x1 R8 image, texels 00 and C8, filtered linearly between them. On the
console the quad's left end read 80 and its right end 60, neither texel, and that check failed (log:
`results/2026-10-13-milestone-29/vulkan4xenon_test_2x1_as_wide.log`). Such a texture's base is in its packed tail, and
xsdk, after Xenia (xenia:src/xenia/gpu/texture_util.cc:116-207), put a 2x1 base at (0, 16), where a wide texture's
goes.

probe_mip_tail, run with eleven shapes one or two texels high or wide in place of its own, found where the console
reads each (log: `probe_mip_tail_thin.log`). Every one read one rectangle of the base's page, with the mip address on
its own page or on the base's.
- **2x1 at (16, 0),** as a square's base, and **1x2 at (16, 0),** as a tall one's.
- **4x1, 8x1, 16x1 and 32x1 at (0, 16),** as a wide one's, and so 4x2, 16x2, 16x4 and 16x8; **1x16 at (16, 0).**
- So one texel high counts as two when the console weighs width against height for the tail. A 2x1 level further down
  a larger texture's tail, 16x8's level 3, was already where xsdk put it: there the rule takes the base's sides.

xsdk lays out a 2x1 base as the console reads it (src/texture_layout.c), and probe_mip_tail now draws 2x1, 4x1 and 1x2
among its shapes. Xenia still lays out 2x1 as wide, so a 2x1 texture with the SDK's layout reads wrong there.

## Uploads in runs, and channel swizzles, milestone 29 (2026-10-13)

`xsdk_texture_upload` writes runs of blocks that sit together in memory, one offset each and as whole words: 16 bytes
of Xenos's tiled layout (xsdk_tiled_2d), or a linear row. `xsdk_texture_swizzle` sets the fetch constant's swizzle
(xenia:src/xenia/gpu/xenos.h:1015-1030), composed with the format's own. Logs: `results/2026-10-13-milestone-29/`.
- **xsdk_test passed 257 of 257** (`xsdk_test.log`). Every format, linear and tiled, and every mipped level read as the
  CPU decodes it, as before. R8 swizzled to red in every channel and R8G8 to red, red, red then green read every pixel
  as decoded.
- **A 512x512 R8 tiled upload from cached memory took 2226 us,** 117 MB/s, against the check's 4 ms.
- **Broken on purpose,** with each block written on its own as before, it took 84730 us, 3 MB/s, and that check failed
  (`xsdk_test_one_block_runs.log`). With the swizzles left at the format's, R8 and R8G8's cells had 4096 of 4356 pixels
  wrong each, red in red alone, and only the swizzle check failed (`xsdk_test_swizzle_ignored.log`). The controller had
  gone idle for both runs, so its two checks failed as well: `XamInputGetState` returned 0x48F, device not connected.
- **probe_mip_tail** read 2x1, 4x1 and 1x2 where xsdk puts them (`probe_mip_tail.log`), and vulkan4xenon_test's 2x1 R8
  image drew its texels, filtered between them.
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14.

With that, milestone 29 is done: textures upload in runs, a title can pick a texture's channels, and every title built
with it passes on the console.

**Whole tiles at once, vulkan4xenon milestone 29 step 6 (2026-10-19).** Dusklight's attract movie spent about 2.35 ms
of every frame uploading its video planes, R8, through `xsdk_texture_upload`. `copy_rows` now puts a row's whole
32-block tiles in one call (`put_tiles`, src/texture.c): each tile's offset steps from the last, the carry skipping the
bank and pipe bits between (`xsdk_tiled_tile_bits`, src/tiled.c), and a tile's runs go at offsets fixed for its block
size. R8 writes 32-bit stores; wider blocks write VMX stores to 16-byte aligned runs. Rows that aren't word-aligned, the
blocks before a row's first whole tile and after its last, downloads and linear textures take the old path. Logs:
`results/2026-10-19-tiled-uploads/`.
- **A 512x512 R8 tiled upload took 461 us, 568 MB/s,** from 2226; a 512x512 A8R8G8B8 one 948 us, 1106 MB/s.
- **Byte for byte as before:** 11 textures of every block size, 2D, cube and 3D, every level of four, rows split in
  two and at varying alignment, widths past whole tiles, each uploaded both ways over a sentinel.
- **Broken on purpose,** the step between tiles not carrying across the bank and pipe bits, that check failed alone.
- **Dusklight's movie** uploaded its frames in 460 to 544 us a frame, and its scene's whole submit took 0.61 to 0.69 ms.

## Anisotropic filtering, milestone 33 (2026-10-13)

`XsdkSampler`'s `max_anisotropy` sets the fetch constant's `aniso_filter`: 0 for none, then 1 to 5 for at most 1, 2,
4, 8 and 16 to 1 (xenia:src/xenia/gpu/xenos.h:140-148, 1259). The tests' pixel shader leaves the filter to the fetch
constant, its `tfetch` built with AnisoFilter 7 (tools/gen_texture_shaders.py; xost:xasm/encode.py:407). Logs:
`results/2026-10-13-milestone-33/`.
- **xsdk_test passed 264 of 264** (`xsdk_test.log`). It drew a tiled 256x256 texture of black and white stripes two
  texels wide, its nine levels box-filtered, with linear filters and mips, on 256x32 quads: a texel a pixel across and
  eight down. The stripes' contrast, the white stripes' average less the black ones' over 255, came to 0 with none and
  with at most 1 and 2, 0.501 with 4, and 1.000 with 8 and 16; every quad averaged 0.50.
- **So the level read is the squeeze over the most anisotropy,** as an anisotropic filter's should be. 8 over 8 or 16
  leaves level 0. Over 4 it leaves level 1, whose one-texel stripes, read a quarter texel off their centres, keep half
  their contrast. Over 2 or 1, or with none, it leaves level 2 or 3, all grey. At most 1 draws as none.
- **Broken on purpose,** with the field left out, every quad came out grey, contrast 0, and the check at 16 failed
  (`xsdk_test_aniso_left_out.log`). That run also missed one vblank in the replay test. A second run of the same build,
  with the controller disconnected, missed two in pacing's two buffers at every vblank instead
  (`xsdk_test_aniso_left_out_2.log`). The build that passed missed none, and the change touches no timing.
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14, its times as at milestone 29.

With that, milestone 33 is done: a title's samplers take up to 16 times anisotropy, and every title built with it passes
on the console.

## Texture and vertex formats, vulkan4xenon milestone 20 (2026-10-16)

The formats vulkan4xenon milestone 20 added, on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-20/`;
vulkan4xenon:results/2026-10-16-milestone-20/):
- **Every format's channels as written:** xsdk_test's formats test drew all 24 formats, DXN, DXT5A, the 16-bit fixed
  point and 10-11-11 ones new, with no wrong point in 59 frames; the largest error in a channel was 4, DXT5's, DXN's
  and DXT5A's, against the CPU's decoding. Each of vulkan4xenon_test's 47 Vulkan formats, sampled nearest, held every
  texel's channels, BC's blocks swapped 8 in 16 on their way in as the layer copies them.
- **Signed and gamma reads:** TextureSign 1 read 8-, 10- and 16-bit channels as two's complement from -1 to 1, the most
  negative as -1, and 3 read colours through Xenos's piecewise-linear curve (xenia:src/xenia/gpu/xenos.cc:27), each
  as the CPU worked it out. Filtered, an sRGB image blended its texels after the curve, which is Vulkan's order.
- **BC2 and BC3 colour blocks** whose first endpoint isn't above the second still took four colours, as Vulkan's do.
- **A vertex attribute's components picked** in the fetch's destination swizzle (`XsdkVertexElement`'s `components`)
  came out in place, in xsdk_test's four cells and vulkan4xenon_test's 19 vertex formats.
- **Linear filtering of 10-10-10-2 and 16-bit floats is wrong.** Halfway between two texels, every 8-bit, 16-bit fixed
  point and BC format gave their mean within the test's tolerance, but `A2B10G10R10` and `A2R10G10B10`, unsigned and
  signed, missed all 360 of their probes over 30 frames and the 16-bit floats 270 to 360: one point that should have
  held 66 33 88 held 06 B3 0A (`vulkan4xenon_test_filtering_counts.log`). Sampled nearest, every one of them held its
  texels. The cause isn't known. Untried: the formats Xenos has for filtering at more precision,
  `k_2_10_10_10_AS_16_16_16_16` and `k_16_EXPAND` to `k_16_16_16_16_EXPAND` (xenia:src/xenia/gpu/xenos.h:503-505, 530).
  vulkan4xenon samples them nearest (TODO.md).

## LODs, facing and vertex textures, vulkan4xenon milestone 22 (2026-10-16)

xost's milestone 22 lowering on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-22/`;
vulkan4xenon:results/2026-10-16-milestone-22/), each drawn over an image whose levels are each a colour:
- **A LOD, gradients or a bias the shader works out** took the level Xenia's model says, in eight bands each:
  `setTexLOD` with the fetch's computed LOD off for `textureLod`, `setGradientH` and `setGradientV` with
  UseRegisterGradients for `textureGrad`, and `setTexLOD` added to the computed LOD for `texture()`'s bias; a constant
  LOD of 1.25 and 6.25 in the fetch's LOD bias field took levels 1 and 6. Each band was one LOD, so the pixel groups in
  flight agreed; where they don't, nothing may wait between a setter and its fetch ("Loops on the console, milestone
  46 step 1").
- **`setTexLOD`'s value held across execs:** a vertex shader whose setter and fetch sit in different execs sampled the
  level it set.
- **`gl_FrontFacing`,** the sign of the pixel parameters' x, held on the face the pipeline's front face makes front,
  clockwise and counter-clockwise, and a `discard` on it with no interpolator, the parameters in r0, kept the front
  face alone.
- **A vertex shader's texture fetches,** at the LOD it gives, with FetchValidOnly off and no vertex cache bits, read
  the same 32 fetch constants as a pixel shader's: two textures moved a column of vertices and picked its level.
  `xsdk_shader_move_textures` moved a fetch's constant to slot 5 and back, and vulkan4xenon's vertex samplers drew
  from the slots after the fragment shader's.
- **One launch froze the console** before the title opened its log, the run before it clean; three runs after a
  reboot passed, so it's not known to be the title's.

## Cube and 3D textures and the rest of addressing, vulkan4xenon milestone 23 (2026-10-16)

xsdk_test on the zero-fuse console (`results/2026-10-16-vulkan4xenon-milestone-23/`), its draws through shaders xost
compiled, so its cube lowering and 3D fetch with them:
- **Cube textures,** laid out as Xenia has them (xenia:src/xenia/gpu/texture_util.cc:209-449): a level's six faces
  in turn, each a page apart, the mips after the base's six faces, each face's packed tail its own. A 32x32 cube at
  levels 0 and 1 and an 8x8 one at levels 0 and 2, from each face's packed tail, showed each face where Vulkan's
  directions point, +x, -x, +y, -y, +z then -z, through xost's cube op, its 1/|ma| and its 1.5 bias.
- **3D textures,** tiled 32 by 32 by 4 slices, the bank flipping every 4 slices: a 32x32x8 texture showed its eight
  slices at their w, and an 8x8x3 one its three from its packed tail. Along w it wrapped, clamped, and filtered
  linearly halfway between two slices, the volume filters set in the fetch constant's dword 4.
- **Every face and slice read back** as uploaded, a slice at a time.
- **ClampMode 3 to 7** worked as worked out: mirror once, the halfway modes, and the border, black or white; the
  black border's alpha is 0, as Xenia's backends take it (xenia:src/xenia/gpu/vulkan/vulkan_texture_cache.cc:817-824).
- **Broken on purpose,** a face's stride worked out for seven faces, 3D's bank never flipped, the border colour left
  out, downloads always from slice 0, the volume filters nearest, every border white and w's addressing dropped each
  failed the checks they aim at (`xsdk_test_broken_a.log` to `_c`). xsdk_test passed 343 of 345, the two left the
  controller's, no button pressed.

## A small base with packed mips off, vulkan4xenon milestone 31 (2026-10-21)

Dusklight's bloom copies into a 20x11 texture, whose base xsdk lays out in the packed tail at (0, 16), where a resolve,
which writes from the corner, can't reach (vulkan4xenon:docs/ROADMAP.md, milestone 31). In Xenia a texture with the
fetch constant's packed mips off has no tail, its base at the corner whatever its size
(xenia:src/xenia/gpu/xenos.h:1281; texture_util.cc:251-253). xsdk and libxenon always set the bit, and Xenia was wrong
about small textures' tails twice before ("A small texture's mips share its base's tail", "A 2x1 texture's tail").

probe_mip_tail ran a third setup on the console: packed mips cleared in the fetch constant of tiled one-level textures
of 20x11, 11x20, 16x16, 32x16, 2x1, 4x1 and 1x1, a shape for each place the tail puts a base, each drawn one texel to a
pixel from four pages whose every texel names its page and place (log:
`results/2026-10-21-vulkan4xenon-milestone-31/probe_mip_tail.log`).
- **Every one read one rectangle of the base's page from its corner:** 20x11 from (0, 0) to (19, 10), 11x20 to
  (10, 19), 16x16 to (15, 15), 32x16 to (31, 15), 2x1 to (1, 0), 4x1 to (3, 0), and 1x1 at (0, 0). With packed mips
  on, the same shapes' bases sit at (0, 16) or (16, 0).
- **The two setups with packed mips on,** the control, read as on 2026-10-13, line for line
  (`results/2026-10-13-milestone-29/probe_mip_tail.log`).

So with packed mips off the console reads a small base at the corner, as Xenia does. `xsdk_texture_base_at_corner`
turns the bit off for a tiled 2D texture of one level whose base would sit in the tail; xsdk's layout then puts that
base at the corner for uploads and downloads (src/texture_layout.c), and the resolves take such a texture.
vulkan4xenon calls it for every colour attachment. Only tiled textures were probed, so a linear one isn't taken.
