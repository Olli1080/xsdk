# Hardware results: xost's compilers and HLSL

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## glslang on the console (2026-10-14)

glslang 16.3.0 builds for xsdk with the toolchain, as a static library a title links (glslang-xenon `1d9d8b04`), and
compiles GLSL to SPIR-V on the console (docs/scope/shader-compiling.md, step 1). Its probe (glslang-xenon
`8755a431`, `xsdk/glslang_probe.cpp`) compiles each of the 145 GLSL programs in Dusklight's shader pack as
`glslang -V` does on the PC: Vulkan 1.0 rules, SPIR-V 1.0, parsed, linked alone and turned into SPIR-V, on a thread of
its own with a 1 MB stack. It compares each program's SPIR-V with what the pack holds, which the PC's glslang 16.3.0
made, by its length and its FNV-1a hash as vulkan4xenon takes it. Logs: `results/2026-10-14-glslang/`.
- **All 145 came out the same as on the PC** (`glslang_probe.log`).
- **The first took 0.94 s,** as it also has glslang set up its built-in symbols; the first vertex shader after it took
  8 ms, so that covers both stages. The other 144 took 11.3 ms each on average, 1.63 s together, and 30 ms at most,
  `407248b726bcb428.vert`. On the PC, the same glslang took 15.1 s for the 145, each run in a process of its own.
- **Heap:** 13.5 MB in use at most after a program, glslang's built-in symbols among it, and the heap grew to 30.5 MB
  at most. Dusklight's title scene runs with 118 MB free (vulkan4xenon:docs/ROADMAP.md, milestone 12).
- **Stack:** 68 KB at most below the compiling thread's first frame, from the stack painted before the first program
  and read after the last.
- **Broken on purpose,** built to target SPIR-V 1.3, every program compiled and none came out the same, and that check
  failed (`glslang_probe_spirv_1_3.log`).

## Containers name xost as their creator (2026-10-14)

xost wrote the XDK compiler's version, 2.0.11626.0, as the creator in the constant table of every container it made,
as the containers it was first checked against had it; xsdk's own generators already wrote `xsdk`
(tools/gen_triangle_shaders.py). xost writes `xost` now, in Python and in xcomb, and
`xenos-toolchain/tests/test_container_creator.py` checks each way it makes a container. libxenon's loader reads the
header's magic and the shader record, not the table's strings (libxenon:drivers/xenos/xe.c:614-629), and xsdk's reads
the header, the microcode and its record (src/shader.c). Logs: `results/2026-10-14-xost-creator/`.
- **174 containers carried the XDK's version:** the texel rate probe's 10, vulkan4xenon's 19 and the 145 in
  Dusklight's pack. Rebuilt, each differs from before only in its creator: the same microcode, program control,
  context and shader record (`compare.py`), and the SPIR-V beside them is unchanged.
- **On the console** every title built with them ran as before: xsdk_test passed 294 of 296, the controller's two;
  vulkan4xenon_test 80 of 80; vkbench 14 of 14, its times within 0.2% of milestone 36's run; the texel rate probe as
  then, xost's build 15.90 a clock; Dusklight's title scene at 29.1 to 30.0 fps once loaded, and its logo shot in
  17.7 ms of GPU time a frame against 17.6, the end frame the same pixel for pixel.
- **Broken on purpose,** xost's default creator put back, the creator check failed for every way xost makes a
  container; xcomb's alone put back, xcomb's parity with the Python combiner failed.

## xost's compiler in C on the console (2026-10-14)

xost's compiler, SPIR-V to a Xenos container, is C in libxsdk now (xsdk `02dede7`, src/xsc_*.c), so a title can
compile shaders on the console (docs/scope/shader-compiling.md, step 2). Its probe (`tests/probe_xsc.c`, its programs
from Dusklight's pack through `tools/gen_xsc_probe.py`) compiles the SPIR-V of each of the pack's 145 programs at
xsdk's register split with the optimiser on, as the pack was built, on a thread of its own with a 1 MB stack, and
compares the container, literals and resources with the pack's, which the Python compiler made on the PC. It also
compiles two shaders xost refuses. Logs: `results/2026-10-14-xsc-c/`.
- **All 145 came out as the pack's,** and both refusals gave the PC's messages (`probe_xsc.log`).
- **1.33 s for the 145:** 9.1 ms a program on average, 76 ms at most, `407248b726bcb428.vert`, the program glslang
  took longest over too. With glslang's 11.3 ms ("glslang on the console"), GLSL becomes a container in about 20 ms.
- **Heap:** the heap grew to 1.06 MB at most, from 32 bytes in use; what stayed in use between programs never passed
  5.7 KB, as each compile frees its memory at its end.
- **Stack:** 30 KB at most (29,840 bytes), from the stack painted before the first program and read after the last.
- **Broken on purpose,** built with the fetch layout off, 117 of the 145 matched and the probe failed
  (`probe_xsc_break.log`).
- **On the PC,** the C gave the same bytes as the Python for all 1068 compilations of xost's testdata, vulkan4xenon's
  shaders and Dusklight's pack over both register splits, the optimiser off and on (`parity.txt`, run at `02dede7`
  while the Python was there); its encoder matched on 8000 random instructions (`encode.txt`). Rebuilt through it,
  vulkan4xenon's shader files and Dusklight's pack are byte-identical to those committed (`rebuild.txt`).
- **xsdk_test checks it on every run:** two of xost's test shaders, a vertex shader with blocks and a literal and a
  pixel shader with four fetches laid out, compile into the container, literals and resources the PC makes
  (`tests/test_xsc.c`). Both passed, 296 checks in all and the controller's two failing as ever (`xsdk_test.log`);
  with the fetch layout off, the pixel shader's failed (`xsdk_test_break.log`).

## Shaders compiled as the game asks (2026-10-14)

Step 3 of docs/scope/shader-compiling.md: a program Dusklight's pack doesn't hold is compiled on the console the first
time the game asks for it, its GLSL to SPIR-V through glslang-xenon in Aurora's vulkan4xenon backend and the SPIR-V
to a container through xost's compiler in vulkan4xenon, and both are kept on the hard disk, each file written beside
its name and renamed into place ("Files renamed on the console"). vulkan4xenon's folder is named after
`xsdk_xsc_version()` (xsdk `9f12704`), Aurora's after glslang's version. vulkan4xenon `a624f2e` and `da2ea21`, Aurora
`953d207` and `2ba57e8`, Dusklight `828f1f561d` and `1d0abc8611`. Logs: `results/2026-10-14-shader-compiling-step3/`.
- **Without the pack, nothing kept** (`dusklight_nopack_1.log`, built with `DUSK_XSDK_GLSL_PACK=OFF`): the boot
  screens and a minute of the title scene asked for 107 programs, all compiled. Through glslang the first took 919 ms,
  glslang starting with it, and the other 106 24.4 ms each on average, 61 ms at most; through xost 20.5 ms on average,
  126 ms at most. The title scene ran at 28.7 to 30.0 fps, drawn as with the pack (`title_nopack_1.png`,
  `title_pack.png`, at another moment of the camera's pan).
- **The next runs read them back:** the second read all 107 and compiled the 3 programs only it reached, at its exit;
  the third read those 110 and compiled 1 more (`dusklight_nopack_2.log`, `dusklight_nopack_3.log`). glslang started
  only for those. The second run held 50 s longer on the boot's warning screen, nothing compiled or read meanwhile, as
  the run before step 3 had (`results/2026-10-14-xost-creator/dusklight.log`).
- **What the console compiled is the PC's:** the 111 programs' SPIR-V is the pack's word for word, and their 111
  containers its bundle's byte for byte, with as many literals and resources (`compare_cache.txt`).
- **Played by the user** from nothing kept: the title, a new file, the opening cutscenes and Ordon, stages F_SP102,
  F_SP108, F_SP103 and F_SP104 (`dusklight_played_1.log`). 189 programs compiled, none refused: through glslang the
  first in 919 ms and the rest in 23.9 ms on average, 64 ms at most; through xost 17.0 ms on average, 136 ms at most.
  The second time through the same stages compiled nothing, and read 159 programs and their 159 containers back
  (`dusklight_played_2.log`).
- **The memory card** wasn't made the first time: Aurora's atomic write named its temporary file after the card's,
  44 characters where FATX holds 42, and each create failed with 0xC0000033, `STATUS_OBJECT_NAME_INVALID`. Named in 21
  characters (Aurora `2ba57e8`; its io tests, `aurora_io_tests.txt`, and with the old name put back
  `aurora_io_tests_old_name.txt`), the second run made it, `01-GZ2E-gczelda2.gci`.
- **Ordon's minimap drew as noise** (`minimap_noise.webp`, the user's capture): the vulkan4xenon backend doesn't convert
  EFB copies through a palette, so the texture the map is drawn from is never written. In the first played run free
  memory also reached 0, the GPU's growing from 53 MB to 143 MB, and 204 of those textures weren't made; the second,
  glslang never started, kept 65 MB free or more. Both are proposed as vulkan4xenon's milestones 14 and 15 (its
  docs/ROADMAP.md).
- **With the pack** (`dusklight_pack.log`; the diagnostics build, `dusklight_diag.log`) nothing was compiled or read.
  The title scene ran at 28.6 to 30.0 fps, and the logo shot took 17.6 ms of GPU time a frame against 17.7 in the run
  before, its end frame the same byte for byte.
- **xsdk_test** passed 300 of 300, the controller's two among them; **vulkan4xenon_test** 94 of 94; **vkbench** 14 of
  14, its draw and submit times within 2.5% of the run before.

## xost's code quality, milestone 45 (2026-10-17)

docs/scope/45-xost-code-quality.md. `tests/probe_shader_cost.c` measured each step on the console, run through the
console agent (logs: `results/2026-10-17-milestone-45/`, whose README also has the PC's counts and each step's checks).
- **What it times.** Each of the 150 programs in Dusklight's pack, compiled on the console from the pack's SPIR-V with
  the optimiser on, as vulkan4xenon compiles them. 4 draws of each are timed by the GPU's clock, copied with the GPU
  idle before and after, at 498.75 clocks a us, and the best of 3 rounds counts. Each line logs the program's ALU
  instructions and registers, which equal `tools/check_optimize.py`'s counts for it.
- **Pixel shaders** each draw two triangles over a 1280x720 target, 921,600 pixels, behind a vertex shader of the
  probe's own. Every constant holds a fixed sixteenth, the shader's literals over them, and every sampler a 64x64
  texture, filtered, one level. Each picture is resolved and hashed, so a step that changes what a pixel shader
  computes shows.
- **Vertex shaders** each draw 65,535 vertices whose inputs all hold the same four values, so every triangle has no
  area. A visibility query around one draw shows nothing reaches the pixels.

What it leaves out:
- **3 pictures that never repeat.** `1510c05add37f2b3.frag`, `29fab4bb2516d607.frag` and `2eefbbd89e53921c.frag` hash
  differently in every run, the baseline's two as well, so each step's pictures are compared on the other 100. All
  three sample at coordinates offset by another texture's texel times 255, GX's indirect texturing, so the coordinates
  run into the thousands. Two other shaders that do the same repeat; why these three don't was found after the
  milestone ("Slow fetches across execs", below).
- **Interpolators a pixel shader doesn't read.** Each pixel shader is drawn with one past its highest input Location.
  The probe's first run drew all 16 for every shader, and every pixel shader up to 45 ALU instructions then took about
  1,852 us, a pixel a clock: interpolating 64 components a pixel set the pace, and hid what their code cost.
- **Vertex shaders' results.** With no area, their exports reach no pixel, so the probe times them and checks nothing
  they compute. The PC's simulator compares their exports with the optimiser on and off (`xdis/equivalence.py`), and
  Dusklight's title scene drew them at every step.

Each shader's time summed, against the baseline as each shader's better time in its two runs
(`probe_baseline_1.log` and `_2.log`, 0.46% apart a shader on average):

| Run | Pixel shaders, us | Vertex shaders, us | Registers a pixel and a vertex shader | ALU, pixel and vertex |
|---|---|---|---|---|
| Baseline | 77,668 | 16,472 | 6.19, 9.77 | 1687, 4930 |
| Step 2, values computed into place (`probe_step2.log`) | 66,036 (-15.0%) | 14,054 (-14.7%) | 6.21, 7.49 | 1342, 3593 |
| Step 3, registers packed (`probe_step3.log`) | 62,830 (-19.1%) | 14,056 (-14.7%) | 4.53, 6.34 | 1342, 3593 |
| Step 4, more co-issue (`probe_step4.log`) | 62,921 (-19.0%) | 13,916 (-15.5%) | 4.53, 6.38 | 1342, 3546 |
| The a0 reload (`probe_reload.log`) | 62,830 (-19.1%) | 13,935 (-15.4%) | 4.53, 6.38 | 1342, 3548 |
| Step 6, unused fetches dropped (`probe_step6.log`) | 62,894 (-19.0%) | 13,923 (-15.5%) | 4.52, 6.38 | 1342, 3548 |
| Steps 5 and 6, fetch constants (`probe_step56.log`) | 62,947 (-19.0%) | 13,458 (-18.3%) | 4.52, 6.38 | 1342, 3276 |
| Step 2's copies together (`probe_together.log`) | 62,913 (-19.0%) | 13,349 (-19.0%) | 4.52, 6.38 | 1342, 3257 |

- **The gain.** Dusklight's pixel shaders take 19.0% less of the GPU and its vertex shaders 19.0%, 19.0% together. 93
  of the 150 programs take more than 2% less than their better baseline time, and none more than 2% above their worse.
  Every run drew the same 100 pictures as the baseline, and no vertex draw reached the pixels.
- **Where it came from.** The pixel shaders' from step 2, and step 3's registers, 4.9% less than at step 2 with 4.53
  registers a shader for 6.21. The vertex shaders' from step 2; step 4, in the two vertex shaders read at a run-time
  index, `93d36ce55e3f9bad.vert` 638.7 to 578.4 us and `c0ddfd4547c71e5a.vert` 704.4 to 635.9; and step 5, 3.3% less
  than at step 6; and step 2's copies placed together, 0.8% less again. Their ALU falls by 33.9%, their time by 19.0%.
  The baseline's two runs differ by 0.2% in the pixel
  shaders' total, so the pixel shaders' moves after step 3 are noise.
- **Registers.** Pixel shaders take 4.52 a shader for 6.19 and vertex shaders 6.38 for 9.77. The two vertex shaders read
  at a run-time index take one more each than before the milestone, from step 4: `93d36ce55e3f9bad.vert` 14 and
  `c0ddfd4547c71e5a.vert` 13.
- **Compiling the pack on the console,** as `probe_xsc` times its 150 programs from a pack built by each step's xost:
  1.32 s before the milestone, 3.39 s at step 2, 1.42 s once step 2's pass stopped the optimiser's round starting over
  for every copy it took (`probe_xsc_compile_time.log`), 1.45 s at step 4, 1.43 s with the a0 reload and at step 6,
  1.32 s at steps 5 and 6, and 1.33 s with step 2's copies placed together (`probe_xsc_together.log`). Every program
  came out on the console as on the PC.
- **The PC's counts,** `tools/check_optimize.py` over the 367 shaders the baseline compiled, optimiser on
  (`baseline.json` against `step2_together.json`): ALU 8895 to 6467 (-27.3%), copies 3253 to 903 (-72.2%), co-issued
  slots 675 to 726, registers 2115 to 1529 (-27.7%), control flow 2573 to 2173 (-15.5%), fetches 614 to 610.
  Dusklight's and vkbench's 157: ALU 6641 to 4620 (-30.4%), copies 2397 to 431, co-issued slots 583 to 630, registers
  1117 to 784, control flow 1581 to 1239.

The milestone also found that a0 doesn't survive an alloc ("a0 doesn't survive an alloc", above), which had lit
Dusklight's skinned models from the wrong rows before it and at its step 4.

## The scalar unit's constant forms, milestone 48 step 5 (2026-10-19)

Step 5's first console run drew three of Dusklight's pixel shaders unlike the baseline and every pixel of xsdk_test's
`vk_loop_grid.frag` grid wrong where xost co-issued `mulsc` and `addsc` (results/2026-10-19-milestone-48/README.md,
"Step 5"). `probe_scalar_forms` (tests/probe_scalar_forms.c, its cases from tools/gen_scalar_forms_probe.py) runs 695
pixel shaders, each loading r0 to r63 from constants whose every lane holds its own value, running one instruction and
reading back what its scalar or vector op wrote. Log: `results/2026-10-19-milestone-48/probe_scalar_forms.log`.

| Form | Pass | Fail |
|---|---|---|
| `mulsc`, `addsc`, `subsc` | 124 each | 36 each |
| `adds`, `muls`, `maxs`, `mins` | 30 each | 0 |
| `subs` | 26 | 0 |
| `floors`, `truncs` | 14 each | 0 |
| `frcs`, `maxs` copies | 10 each | 0 |
| `rcp`, the control | 2 | 0 |
| the vector half beside a form | 19 | 0 |

- **A constant form whose constant's component is its temp's reads the temp for both.** `mulsc`, `addsc` and `subsc`
  read a constant's component in src3's lane w and a temp's in lane x (xenia:src/xenia/gpu/ucode.h:950-962). Every case
  whose two components were one failed, x and x or w and w, 36 a form, and the GPU gave the temp with itself under the
  one negation: `mulsc c0.x, r1.x` gave r1.x * r1.x, `addsc c1.w, r2.w` r2.w + r2.w, `addsc -c13.x, -r0.x`
  -r0.x - r0.x, and `subsc` 0. Every case whose components differ passed: temps r0 to r63 through each bit of the index
  the opcode's bit 0, src3_sel and the swizzle's bits 2 to 5 spread (ucode.h:1992-1995), c0, c1, c13 and c105 in every
  lane, negated or not, alone and beside a vector op of two temps, of a temp and a constant, and of two constants. y
  and y, and z and z, weren't run; xost takes them as the same.
- **Xenia doesn't show it:** its interpreter reads the constant whatever the lanes
  (xenia:src/xenia/gpu/shader_interpreter.cc:655-671), and xost's simulators, its model, ran step 5's programs as their
  vector ops. Everything else is as that model says, bit for bit, both orders of a max's and a min's operands among it.
- **What step 5's programs read:** the three pictures that changed used `mulsc r0.w, c0.w, r1.w`, `mulsc c2.w, r1.w`
  and `mulsc c4.x, r1.x`, and `vk_loop_grid.frag` `addsc r15.z, c13.z, r9.z`, each with equal lanes; the programs whose
  pictures matched used `subsc c105.y, r0.z`, `mulsc c145.w, r0.y` and `subsc c105.y, r1.z`. vulkan4xenon_test's six
  failures, `branch_data.vert`, `branch_uniform.vert` and `loop_break.frag` compiled on the console, held such forms as
  the PC compiles them.
- **xost never writes one** (src/xsc_optimize.c, `scalar_form`; src/xsc_program.c, `register_kinds`): it reads a
  literal from another lane of its register that holds the same number, as a splat's lanes do, keeps an op on a
  uniform in its temp's lane in the vector unit, and leaves the temp in its lanes when it packs registers. xost's
  simulators (xdis/simulate.py, xdis/equivalence.py) read the temp for both, and with them the probe's cases expect what
  the console gave, all 695.
## Exports through the scalar unit, milestone 48 step 7 (2026-10-20)

xost now writes one lane of an export with the scalar op beside the vector op that writes the export's other lanes,
an alpha beside its colour, as Xenia's interpreter models an export's scalar op writing the vector op's register
(xenia:src/xenia/gpu/ucode.h:2041-2059; shader_interpreter.cc:911-939). The console agreed
(results/2026-10-19-milestone-48/, step 7): xsdk_test's tiles and instancing draws of `vk_frag_coord_rows.frag`,
`vk_instance_cells.vert` and `vk_instance_step.vert` passed, and all 103 of Dusklight's pixel pictures, 28 of them from
programs that changed, hashed as before, bit for bit.

## HLSL on the console, milestone 50 (2026-10-20)

xsdk_test's HLSL grid (`tests/test_hlsl.c`), its shaders compiled by xost from HLSL through glslang
(results/2026-10-20-milestone-50/):
- **VFACE** is +1 on a clockwise front face and -1 on a back one, D3D9's convention, from the same sign
  `gl_FrontFacing` reads.
- **VPOS** is each pixel's whole column and row as the pixel parameters' xy plus c255's zw, (0, the band's top):
  gl_FragCoord less a half, in a tiled pass too.
- **An ALU export with no write mask writes nothing:** a vertex shader's exports the pixel shader doesn't read go to
  interpolator 0 with no mask after `xsdk_shader_link`, and the pixel shader's own interpolator 0, written by another
  export first, came out right in every pixel, as Xenia describes the empty export (xenia:src/xenia/gpu/ucode.h:
  2041-2059).
- **A hardware loop an int in `$Global` counts,** from HLSL's loop in SSA form put back in the shape GLSL's takes, ran
  as its GLSL twin with each pixel leaving at its own pass.
- **D3D9's binding** (`step6_xsdk_test.log`): samplers at register(s3) and (s7) read the textures set at fetch
  constants 3 and 7; a bool an `if` reads, at boolean constant 128, took its arms through `cexec b128` and
  `cexec !b128`, the negated form's first run on the console; an int counting a loop ran through loop constant 16.
  With `register(b2)` and `register(i1)` kept (`step7_xsdk_test.log`), the bool took its arms through `cexec b130`
  and `cexec !b130`, the first boolean constant past 128 run on the console, and the loop counted through loop
  constant 17. A title's own CMake build (`step8_cmake_check.log`) drew `register(s2)`, `(b1)` at boolean constant
  129 and `(i3)` at loop constant 19, set as D3D9 sets them.
- **A loop-free pixel shader's if/else,** an if with no else and nested if/else, merged by the unroller's selects,
  drew what HLSL defines in every pixel (`step8_xsdk_test.log`). So did early returns put back where spirv-opt's
  merge-return took them from, and a switch as an if/else chain (`step8b_xsdk_test.log`).
- **A deferred kill:** `clip` before an if and a discard in an if inside another, each folded into one condition
  killed on where the shader ends, `kill_gt` or the comparison's own kill, left the clear in every killed pixel and the
  right colour in every live one (`step8c_xsdk_test.log`).
- **Skinning from int4 BLENDINDICES** fetched as UBYTE4, a0 loaded from each index lane in turn times a bone's 3
  registers, picked each corner's four float4x3 bones: the quad landed and shaded as the CPU skins it, and a palette
  with two bones swapped, or the indices unscaled, drew elsewhere (`step5_probe_skin.log`).
