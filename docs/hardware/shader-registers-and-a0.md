# Hardware results: Shader registers and a0

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Pixel shaders past 16 registers, milestone 24 (2026-10-12)

xsdk's set-up now stops stepping the shader unit's register split at the kernel's own 0x00040400, 64 registers for
pixel shaders and 64 for vertex shaders (xsdk `2562309`), where libxenon's steps go on to 0x00070100, 16 and 112
("libxenon's set-up makes the resolves work", above). The fields are Adreno 2xx's: pixel shaders' share in bits 4-11
of `SQ_GPR_MANAGEMENT`, vertex shaders' in bits 12-19 (Linux:drivers/gpu/drm/msm/registers/adreno/a2xx.xml:1231-1235).
xost builds for that split and refuses a shader past its share (xost `67994ad`), as do vulkan4xenon's builds
(vulkan4xenon `3368b84`) and Dusklight's shader pack (Aurora `82e33fa`, Dusklight `1961c31`). Logs:
`results/2026-10-12-milestone-24/` and vulkan4xenon:results/2026-10-12-milestone-24/.
- **xsdk_test passed 241 of 241** (`xsdk_test.log`). Its new checks draw with pixel shaders using 18 and 64 registers
  and a vertex shader using 64, each filling every register with a constant of its own and adding the square of how far
  each is off into its colour (tools/gen_register_shaders.py): all three quads held their colours in every one of the
  59 frames checked.
- **Under libxenon's split the 18-register draw hung the GPU** (`xsdk_test_libxenon_split.log`): its fence never
  landed in the first frame, and the GPU hadn't finished at close (0xC00000B5, so xsdk kept it and its memory); the
  231 checks before it passed. That is xost's "r16 hangs, r15 runs"
  (xost:xasm/program.py), from the split.
- **Broken on purpose,** the 18-register shader writing r17's fill into r16, as two registers sharing would, washed
  that quad to white in every frame, FFFFFFFF where 208020FF was due, and passed the other two
  (`xsdk_test_alias.log`).
- **vulkan4xenon_test** passed 64 of 64 and **vkbench** 14 of 14 (vulkan4xenon:results/2026-10-12-milestone-24/).
  Against milestone 23's run the CPU's draw and submit times moved within 1.4%, and most GPU times within 2% though
  vertex shaders went from 112 registers to 64; the state scenes' GPU times fell, xsdk's `states_250` from 793 to 591 us and
  `states_1000` from 842 to 665, and vulkan4xenon's `states_250` from 608 to 420, while vulkan4xenon's `states_1000`
  stayed at 305. Why the split helps those three and not the fourth isn't looked into.
- **Dusklight** (`dusklight.log`), with its pack's 69th program, the 18-register `e3fba406929fde97.frag`, ran the boot
  screens and the title scene as at milestone 23 and exited with status 0; the backend no longer reports that program
  missing from the pack, and its other errors are milestone 23's.

With that, milestone 24 is done: pixel shaders get 64 registers, and every title built for it passes on the console.

## Reads at a0, and the pixel position (2026-10-12)

For vulkan4xenon's milestone 11, xost reads a uniform array at an index known only at run time, `MOVA` setting `a0`
and the read at `c[a0 + n]`, and a pixel shader's `gl_FragCoord.xy` from the pixel parameters (xost `4d7c297`,
`7a5e42e`). Logs: vulkan4xenon:results/2026-10-12-milestone-11-step-3/.
- **Reads at a0 work in both kinds of shader.** vulkan4xenon_test's vertex shader placed and coloured each of four
  quads by the matrix its vertices named, and a pixel shader with its index from an interpolant coloured each of ten
  bands right (`vulkan4xenon_test.log`, `vulkan4xenon_diag.log` D1). Ignoring the index on purpose stacked the quads in
  one corner and turned the bands one colour (`vulkan4xenon_test_broken.log`).
- **The execs around them keep addressing mode 0.** With the mode set to a0 (1) the same pixel shader drew black
  (`vulkan4xenon_diag.log` D1b): `const_address_register_relative` in each ALU instruction is what picks a0.
- **The pixel parameters need `SQ_CONTEXT_MISC.SC_OUTPUT_SCREEN_XY`.** With `SQ_PROGRAM_CNTL.PARAM_GEN` and
  `PARAM_GEN_POS` alone, their x read 0 at every column, whether they went in r0 or r1, and with the vertex shader
  exporting the interpolator they land in (D2, D2b, D3); with bit 1 of `SQ_CONTEXT_MISC` set too, their |xy| was the
  pixel's column and row at every sample, 0 to 1279 and 0 to 719 (D4). Xenia names the bit
  (xenia:src/xenia/gpu/registers.h:156) but doesn't say what it does.
- **vulkan4xenon_test passed 72 of 72** with both, its bands right either side of their edges.

## Shaders' microcode in shared pages, milestone 25 (2026-10-12)

xsdk loads each shader's microcode into 256-byte blocks of shared 64 KiB pages (xsdk `4bcc93f`, src/microcode.c),
the alignment libxenon gives it (libxenon:drivers/xenos/xe.c:943), where `xsdk_gpu_alloc` had given each shader a
page. Logs: `results/2026-10-12-milestone-25/` and vulkan4xenon:results/2026-10-12-milestone-25/.
- **xsdk_test passed 248 of 248** (`xsdk_test.log`). Its 200 pixel shaders, each reading a constant of its own
  (tools/gen_microcode_shaders.py), and a vertex shader took 16 of the kernel's 4 KB pages, one shared page, where a
  page each took 3,216; each drew its own tile in its own colour in every frame checked, and freeing them gave the
  pages back.
- **Broken on purpose,** two shaders handed overlapping blocks, shader 98's tile drew shader 99's colour, failing only
  that check (`xsdk_test_overlap.log`); and with a page each again, the shaders took 3,216 pages, failing only the
  page check, every tile right (`xsdk_test_page_each.log`). Xenia doesn't count the pages: the check passes there
  either way.
- **IM_LOAD takes microcode from 256-byte blocks:** every shader drew right from its block, whatever block of the page
  it had.
- **vulkan4xenon_test** passed 72 of 72 and **vkbench** 14 of 14, with the same command stream as milestone 24's run:
  the CPU's draw and submit times within 1%, the GPU's within 3.5%, most of them lower.
- **Dusklight's title scene** (`dusklight.log`, saved from xbWatson, as the console's copy was cut short) ended with
  13 MB free, from 9 at vulkan4xenon's milestone 11, step 2, the title holding 69 MB of physical pages from 73; it ran
  at 29.2 to 29.8 fps once loaded, as at step 2, and exited with status 0.

With that, milestone 25 is done: shaders' microcode shares pages, and every title built with it passes on the console.

## a0 doesn't survive an alloc (2026-10-17)

`tests/probe_relative_constants.c` draws vertex shaders `tools/gen_relative_constant_probe.py` builds by hand, each
loading a0 with xost's `maxasf` from a vertex input and reading `c[k+a0]`; c[n] draws as red n, green 255 - n and blue
n ^ 0x5A, so a pixel names the constant read (`results/2026-10-17-milestone-45/`). Its first run,
`probe_relative_constants.log`, drew 39 shapes over four quads each, a0 the same in all four and then 3, 7, 12 and 18.
Its stress run, `probe_relative_constants_stress.log`, draws ten shapes as one draw each of a 64 by 36 grid of 20-pixel
quads, 13824 vertices, quad i's a0 2 + i % 97, every quad's centre checked: 20 draws of each under three loads, the
plain pixel shader, one of 120 ALU instructions before its export, and that with four full-screen draws before the grid.
- **a0 is lost at any control flow `alloc`.** Read after the interpolators' alloc with a0 loaded before it, all 46,080
  quads of each load were wrong, reading no constant; so were the first run's reads after the position's alloc (case
  13). The wrong reads are a0's, not the instruction's: vector-only or co-issued with an `rcp`, src3 a temp or a
  constant, a `mul` with the constant either operand, all failed (cases 4 to 7, 9).
- **Remedies that don't hold.** One, two or four throwaway reads before the read, `max rN._, c[k+a0], c[k+a0]` with
  write mask 0, and the read done twice, passed in the first run's light draws of four quads (cases 10, 12 and 15), and
  failed in every draw of the stress run under every load: 69 to 87% of quads wrong, most reading another vertex's
  row, some no constant at all.
- **What holds:** a0 loaded again after the alloc with the same `maxasf` of the same input, right after the alloc or in
  the read's exec with an exec of other work between; the read moved before the alloc, into a temp; and reads in the
  alloc region a0 was loaded in, any number of instructions or execs later. Each passed all 46,080 quads under every
  load, and the first run's cases 1 to 3, 11 and 14 too. An export between the load and the read, no alloc between,
  doesn't matter (case 14).
- **Dusklight:** `93d36ce55e3f9bad.vert` and `c0ddfd4547c71e5a.vert` load a0 after the position's alloc for a skinned
  vertex's matrix, `c[120..122+a0]`, and read its normal matrix, `c[152..154+a0]`, for the lighting after the
  interpolators' alloc, so skinned characters were lit from wrong rows. Case 8 replays 93d36's instructions from its
  `maxasf` to its `c[152+a0]` read as xost wrote them before milestone 45 and at its step 4, at both register counts and
  with the lighting's instructions as fillers: none read the row, and the two read different wrong values.
- **xost now** loads a0 again after an alloc before a read at a0 that needs it (`set_a0`, `src/xsc_lower_block.c`): the
  lowering keeps the instruction that loaded a0 and the program's alloc count then (`xsdk_xsc_program_alloc`,
  `src/xsc_program.c`), and a read at the same index with an alloc since emits that instruction again first, in the
  read's alloc region, right before it. Every alloc kind xost emits counts, position, interpolators and colours, in
  vertex and pixel shaders. It goes in before register allocation, so the allocator keeps the load's source live to it,
  and the optimiser moves no read at a0 past an a0 load, nor, since milestone 48 step 6, past an alloc (`same_values`,
  `src/xsc_optimize.c`). Over milestone 45's corpus only those two Dusklight shaders take one,
  an ALU instruction more each and no register more, besides the test shader below.
- **The throwaway was wrong** (`b6b9004`, withdrawn): the first run read the row after one, and it took that as the
  first read after an alloc writing nothing. Across 2304 quads a draw, a0 itself is gone, and xsdk_test's check of it,
  two quads, failed in about 4 of 59 frames.
- **Xenia doesn't show it:** its a0 changes only at `maxa`, `maxas` and `maxasf`
  (xenia:src/xenia/gpu/shader_interpreter.cc:600-602, 808-823), a constant at a0 is read from it whatever came between
  (260-266), and an alloc only opens an export there (242-249) and matters to its SPIR-V translator only for memory
  export (xenia:src/xenia/gpu/spirv_shader_translator.cc:1125-1131). xost's simulator (`xdis/equivalence.py`) modelled
  a0 the same way, so no check on the PC could see it; since milestone 48 step 6 it and `xdis/simulate.py` lose a0 at
  an alloc.
- **Not tried:** reads at the loop index, aL, after an alloc. xost reads at aL only in `xsdk_xsc_lower_real_loop`'s
  loop (`src/xsc_lower_loop.c`), before the colours' alloc, so nothing it compiles does.

On the console on 2026-10-17, xsdk_test's raster test draws xost's `vk_dynamic_interpolator.vert`, compiled there,
over a grid of 560 quads in one draw, each its own index of 16, the colour read at a0 past the interpolators' alloc:
0 of 33,040 quads wrong over 59 frames, in each of two runs; with the reload off, 33,040 of 33,040. Dusklight's
skinned models, read at `c[152..154+a0]` past the interpolators' alloc, are lit from their own rows for the first
time.

## a0 through fetch grouping (2026-10-17)

A compiler bug in xost, found while the reload above was built, now a rule xost keeps. Built and run on the console on
2026-10-17.
- **Hardware fact, Xenia's:** a0 changes only at `maxa`, `maxas` and `maxasf`, and a read at a0 takes what a0 holds
  when the read runs (xenia:src/xenia/gpu/shader_interpreter.cc:260-266, 808-823). No register links the read to the
  load before it.
- **Compiler bug:** a pixel shader's fetch grouping (`ordered`, `src/xsc_program.c`) took the work a sample's
  coordinate needs up before the rest, and the a0 load that work reads at isn't among it. xost's
  `vk_dynamic_texcoord.frag` samples at `coords[i]` scaled by `1 / scales[j].w`, read first: its read of `coords[i]`
  went up past i's load, which landed after the sample, and read at j, every index wrong on xost's simulator. No
  program of milestone 45's corpus or Dusklight's pack had that shape.
- **The rule:** a read at a0 stays after every a0 load before it, and a load after every read and load before it, in
  any shader the grouping lays out, as the optimiser moves no read at a0 past an a0 load (`fixed` and `same_values`,
  `src/xsc_optimize.c`).
- **Checks:** `tests/test_dynamic_index.py` runs `vk_dynamic_texcoord.frag` on `xdis/simulate.py` for each of 16
  indices, optimiser off and on. xsdk_test's raster test compiles it on the console and draws it as one grid of 280
  quads 10 pixels square, each its own i and a j never i, sampling a 32 by 32 texture in 4 by 4 blocks, a block an
  index, every quad's centre checked in each frame. On the console 0 of 16,520 quads were wrong over 59 frames; with
  the rule off (a copy of xsdk_test built without it, its compiler check's header made by that compiler), 16,520 of
  16,520, each quad sampling the block at j.

## a0 and the predicate's execs (2026-10-17)

A pixel shader's if/else on a uniform goes in execs on the predicate where the unroller merges it, in a shader with a
loop or with `gl_FragDepth` under an if/else (`wanted`, `src/xsc_unroll.c`), so the arm not taken is skipped
(xenia:src/xenia/gpu/ucode.h:114-124). xost's new `vk_dynamic_if.frag` reads `colors[i]`, then on a uniform one arm
loads a0 with j and reads `tints[j]` while the other reads `tints[i]` at the i loaded before the arms, then reads
`colors[i]` again. xost put each arm in a `cond_exec_pred` exec, each instruction in it predicated the same way.

**The earlier hang.** xsdk_test's raster test, with xost at `3f35da3` (the reload below) compiling
`vk_dynamic_if.frag` on the console, drew it as a grid of 280 quads in two draws, the arm reading at j taken over the
top half: 585 of 1120 quads were wrong over four frames, then frame 5's fence didn't land, the GPU hung, and the tests
after it couldn't open it (`results/2026-10-17-a0-predicated/xsdk_test_hung.log`). Every wrong quad it logged but one
held the colour the program gives when the arm's read at a0 writes nothing; that one held the clear colour.

**The probe.** `tests/probe_a0_predicated.c` draws pixel shaders `tools/gen_a0_predicated_probe.py` builds by hand
with xost's encoders, each over 128 by 72 quads of 10 pixels, every quad's centre checked: the arms' condition a
uniform, true, false, and true over the top half then false below in two draws; one set of indices for all quads, and
each quad's own. Each case reads `c[k+a0]` or a plain constant into a register that starts at a marker no read gives,
and exports it, so a pixel names the constant read or shows nothing was written. 26 cases, 240 draws, run once on
2026-10-17 (`results/2026-10-17-a0-predicated/probe_a0_predicated.log`); it didn't hang. Hardware facts, the console's:
- **No a0 in the arms: right.** Plain reads in `cond_exec_pred` arms (case 1), and a read at a0 after the setp with no
  arms (case 2), passed every quad of every draw.
- **a0 doesn't reach into an exec on the predicate.** A read at a0 in a `cond_exec_pred` arm that runs, a0 loaded
  before the arms, wrote nothing in any quad (cases 5, 6, 13, and 21 with the condition false); in about a third of
  them nothing was drawn at all, the clear colour left.
- **A skipped exec on the predicate that loads a0 loses it.** With its condition false, a read after the arms at the
  a0 loaded before them wrote nothing in any quad (cases 7 and 8). Loading a0 again after the arms fixed it, every quad
  (cases 9 and 10).
- **xost's encoding with a load in the arm:** a `cond_exec_pred` arm, each instruction predicated too, loading a0 and
  reading at it: 236 to 384 quads of 9216 a draw, about 3%, wrote nothing in the `(p0)` arm (cases 3, 12, 14 to 17);
  the same arm with the exec alone on the predicate (case 23), or the instructions alone predicated in a plain exec
  (case 22), was right in every quad. On `(!p0)` it was right but for one quad of the split draws (case 4).
- **Plain execs, each instruction predicated:** `vk_dynamic_if.frag`'s arms in that shape (case 20) were right in
  every quad of every draw, the `(!p0)` arm's read at the a0 loaded before the arms among them, with no load in it.
- **The condition each quad's own**, so the predicate differs within a vector of 64 pixels: about 6200 quads of 9216
  wrong with both arms (case 24), and about 2250 with the `(p0)` arm alone, which loads a0 and reads (case 25).
- **`vk_dynamic_if.frag` as xost compiled it,** without the reload (`d8206eb`, case 18) and with it (`3f35da3`, case
  19, and 26 over 15 rounds): wrong as above, the quads matching what the raster test logged.

Compiler rules xost keeps, built and run on the console on 2026-10-17:
- **An arm using a0 goes in plain execs.** An arm that loads a0 or reads a constant at it goes in plain execs, each
  instruction predicated as before, cases 20's and 22's shape (`exec_entry`, `src/xsc_program.c`). An arm that doesn't
  stays in execs on the predicate, byte for byte as before.
- **a0 loaded again past the arms.** After arms where one loads a0 at another index, the next read at the index from
  before them loads it again (`emit_predicated`, `src/xsc_lower_flow.c`; `set_a0`, `src/xsc_lower_block.c`): the
  lowering had put its record of a0 back as it was before the arms, so `vk_dynamic_if.frag` read `colors[j]` past the
  arm reading at j, every index wrong on xost's simulator. In a plain exec a predicated `maxasf` whose predicate fails
  doesn't run (xenia:src/xenia/gpu/shader_interpreter.cc:118-121), so the load again is needed only past the arm that
  ran; it's one instruction, and the probe didn't try a read past arms in plain execs.
- **Uniform conditions only.** Arms go on the predicate only in a pixel shader, outside another arm, on a condition
  `xsdk_xsc_find_varying` doesn't mark (`predicated`, `src/xsc_lower_flow.c`): it marks inputs, `gl_FragCoord` and
  `gl_FrontFacing` among them, locals, samples, derivatives, what a hardware loop carries from any of those, and
  everything read from what it marks, the unroller's selects reading their condition. So every pixel of a vector takes
  the same arm, and the divergent predicate of cases 24 and 25 never comes from xost; an if/else on data becomes
  selects.
- **Over the corpus,** milestone 45's, optimiser off and on, and Dusklight's pack: no other program has an arm using a0,
  only testdata's `vk_loop_uniform_if.frag` and vulkan4xenon's `loop_uniform_if.frag` have execs on the predicate, and
  every program but `vk_dynamic_if.frag` compiles byte for byte as before.
- **Checks:** `tests/test_dynamic_index.py` builds a program with one arm loading a0 and reading at it and one reading
  a plain constant, and wants the first in a plain exec and the second in a `(!p0)` exec; it wants both of
  `vk_dynamic_if.frag`'s arms in plain execs and runs it on `xdis/simulate.py`, which predicates each instruction, for
  16 indices, both arms, optimiser off and on. xsdk_test's raster test draws it as `3f35da3` had it.
- **Xenia doesn't show it:** its a0 changes only at `maxa`, `maxas` and `maxasf`, whatever exec they're in
  (xenia:src/xenia/gpu/shader_interpreter.cc:600-602, 808-823), and so does xost's simulator.

Still unknown:
- **The hang's cause.** The probe drew the program that hung in 96 draws without hanging; the raster test drew it
  among the other grids of its frames, which the probe doesn't.
- **A divergent predicate.** Cases 24 and 25 fail in xost's old encoding, which also mixes in a0's own failures; a
  divergent predicate in plain execs, or with no a0 at all, wasn't tried.
- **a0 past a skipped exec on the predicate that doesn't use it.** Case 7 lost a0 past an arm that loads it; whether
  an exec on the predicate that doesn't touch a0 loses it too wasn't tried. No program of the corpus reads at a0 past
  such an exec.

On the console on 2026-10-17, xsdk_test's raster test drew xost's `vk_dynamic_if.frag`, compiled there with both rules,
over its two grids, the arm taken in the first: 0 of 16,520 quads wrong over 59 frames, in each of two runs, and no
hang. With the load again past the arms off, 8,260 of 16,520, the arm-taken half. With the plain-exec rule off the
program is commit `3f35da3`'s, the run in `results/2026-10-17-a0-predicated/xsdk_test_hung.log`: half the arm
quads wrong, then the GPU hung at frame 5; it wasn't run again.

## Slow fetches across execs (2026-10-17)

"Serialized fetches" (2026-10-15) took an exec boundary for a wait, as every program that drew right read a fetch's
result in a later exec. It isn't one: a slow fetch's result read in the next exec came too soon, and only the
serialize bit makes an instruction wait. Logs: `results/2026-10-17-fetch-wait/`.
- **What showed it.** `1510c05add37f2b3.frag`, `29fab4bb2516d607.frag` and `2eefbbd89e53921c.frag`, the three of
  Dusklight's pixel shaders that drew a different picture in every run of `tests/probe_shader_cost.c` (milestone 45,
  "3 pictures that never repeat"). Each does GX's indirect texturing, a texel times 255 offsetting another fetch's
  coordinates into the thousands, and each reads its first fetch's result in the exec after it, unserialized. The two
  indirect-texturing shaders that repeated, `820f98f280587ea8.frag` and `ca44599827bbdb23.frag`, read it in the fetch's
  own exec, which the 2026-10-15 rule serialized.
- **The experiment.** xost with what fetches wrote tracked for the whole program, not reset at each exec, and cleared
  only by a serialized instruction. 140 of the pack's 150 programs changed, each only in its serialize bits. In two
  runs of `probe_shader_cost` (`probe_shader_cost_1.log`, `probe_shader_cost_2.log`) the three drew the same picture
  both times, `BE5FB0A3`, `5FB6B0A3` and `891EC12B`, and the other 100 drew the pictures milestone 45 ended with
  (`results/2026-10-17-milestone-45/probe_together.log`).
- **What it costs.** A draw of each pixel shader took 65,487 and 65,498 us against milestone 45's 62,913, 4.1% more;
  each vertex shader 13,355 and 13,386 us against 13,349, within the 0.46% a shader moves between runs. 19 pixel
  shaders take more than 5 us longer, most of all `b4a8c01218dcffe9.frag` (+38%), `b40238367bc2ae70.frag` (+35%) and
  `6dd3a70373df59bf.frag` (+31%): in each the fog table's fetch, at coordinates the ALU works out in the exec before,
  is serialized after three fetches that need nothing, so it waits for them too.
- **Won back by putting such a fetch first.** Fetch grouping now puts a fetch that needs the ALU's work ahead of
  those that don't in its run (`take_ready_round`, `src/xsc_program.c`), so it waits for the work alone. 21 of the
  pack's pixel shaders change, only in their fetches' order and serialize bits. In two runs of `probe_shader_cost`
  (`probe_shader_cost_ordered_1.log`, `_2.log`) a draw of each pixel shader took 62,917 and 63,045 us against
  milestone 45's 62,913, within run to run; each vertex shader 13,361 and 13,348. All 103 pictures were the
  experiment's.
- **xost now** (`exec_entry` and `control_flow`, `src/xsc_program.c`) serializes an ALU instruction that reads or
  writes a temp a fetch wrote since the last serialized instruction, in any exec, and a fetch that reads a temp any
  instruction wrote. A loop's body starts with what any instruction in it writes marked, as a pass reads what the pass
  before wrote, and what was marked before a loop stays marked past it, as a loop may run no times. Code on the
  predicate, an exec on it or one whose instructions are, may not run, so what was marked before it stays marked after
  it. Dusklight's pack compiles byte for byte as in the experiment: 93 of its pixel shaders and all 47 vertex shaders
  change, serialized ALU instructions 4 to 100 and 0 to 47, serialized fetches 5 to 36 and 0 to 0.
- **Vertex shaders keep the rule.** Every one so far drew right with its vertex fetches read unserialized in a later
  exec, but a vertex fetch reads memory as a texture fetch does and can miss a cache too, and the first instruction
  reading one waiting cost nothing measurable. The vertex cache mask ("A fifth vertex fetch") depends only on how many
  vertex fetches an exec holds, which this doesn't change.
- **Checks.** `tests/test_dependent_fetch.py` runs the rule over each program's control flow, loops and code on the
  predicate as paths, and wants no instruction it needs left unserialized, over xost's testdata and hand-built
  programs: a fetch's result read in a later exec, a serialized instruction in between, a loop, arms on the predicate.
  With what fetches wrote reset at each exec, with a loop's writes left unmarked, with what was marked before a loop
  dropped past it, or with an arm's serialized instruction taken as a wait for the other arm, it fails. xsdk_test's
  raster test compiles xost's `vk_slow_fetch.frag` on the console and draws it over 128 quads 10 pixels square, every
  pixel of every frame checked: two fetches far across a 1024 by 1024 texture, each pixel's 37 columns and 48 rows
  from its neighbours', so in a tile of its own, read in the next exec by the work that picks the row a third fetch
  reads. Each of the texture's rows holds row mod 16's colour, so a pixel's colour is its quad's whatever column it
  samples. On the console (`xsdk_test.log`) it had 0 of 755,200 pixels wrong; built with what fetches wrote reset at
  each exec (`xsdk_test_nofix.log`), 710,754 wrong. vulkan4xenon_test passed 426 of 426 twice and vkbench 14 of 14,
  their shaders built with `--optimize`, and Dusklight's title scene ran as at milestone 45's end, 30 fps.
- **Not known.** In milestone 45's binaries of the pack, the three were the only programs with an ALU instruction
  reading a fetch's result, unserialized, with no alloc between: every such read in the other 137 programs came past
  one, and xost's allocs have Xenia's `is_unserialized` clear (xenia:src/xenia/gpu/ucode.h:488). Whether a serialized
  alloc waits for the fetches before it wasn't tried. Nor was whether a fetch must wait for the ALU's results from an
  earlier exec: 28 pixel shaders read them unserialized, and 25 of those drew the same pictures every run.
