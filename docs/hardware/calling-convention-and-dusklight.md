# Hardware results: The console's calling convention and Dusklight

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Calls between xsdk's GCC and the console's MSVC (2026-10-11)

A probe title of 36 cases, built once with the user's leave to compile its other half with the Xbox 360 SDK's own
compiler: GCC code called that MSVC code with each case and it called GCC code back, each side recording what
arrived (log: `results/2026-10-11-abi-probe/abi_probe.log`). The MSVC half stays in `local/`, out of git. The kernel
and XAM are MSVC's, so this is how they take calls from a title and make them into one. Xenia gave the same results.

| Case | GCC calls MSVC | MSVC calls GCC |
|---|---|---|
| 8 or fewer int or pointer arguments | pass | pass |
| arguments past the 8th | fail | fail |
| a `uint64_t` argument, or one returned | fail | fail |
| `char` and `short` arguments | pass | fail |
| `char` and `short` returned | pass | pass |
| a `float` and a `double` | pass | pass |
| int, float, int, double, int | fail | fail |
| 9 doubles | fail | fail |
| structs of 1, 8 and 24 bytes and of two floats, by value | fail | fail |
| an 8-byte struct returned | fail | fail |
| a 24-byte struct returned | pass | pass |
| varargs of int, `uint64_t`, double, int | fail | fail |
| r14-r31, f14-f31 and v14-v31 kept across the call | pass | fail |

So the console's code (MSVC 16.00.11886) takes each argument in one register, r3 to r10: a 64-bit integer whole, a
`float` or `double` in f1 to f13 while also taking up an integer register's place, a struct as its bytes across as
many registers as it fills. Structs of 8 and 24 bytes start at a register's high byte; a 1-byte struct sits in the
low byte (`clrlwi r10,r4,24` in the MSVC half's code); the probe has no other sizes. Arguments past the 8th take
8-byte slots from 0x50(r1), a 32-bit value in a slot's low word, so the 9th at 0x54. It returns 64-bit integers and
structs of 8 bytes or less in r3, larger structs through a pointer in r3. Whoever receives a `char` or `short`
extends it: the callee its arguments, the caller what comes back (`extsb r3,r3` after the call). It keeps r14-r31
whole, f14-f31 and v14-v31; it changed CR6.

xsdk's GCC, the 32-bit SysV convention, differs in each failing case: register pairs for 64-bit integers, structs by
pointer, arguments past the 8th 4 bytes apart from 8(r1), doubles in f1 to f8 only, 8-byte structs back in r3 and r4,
callers that extend, and r14-r31 kept by their low halves only, v20-v31 only. In real MSVC code, 3 of 12 `uint64_t`
values kept across a GCC call came back wrong. Layout agreed for doubles, 64-bit integers, padding and a 3:7:22
bitfield, but not `wchar_t` (2 bytes in MSVC, 4 in GCC) or a struct mixing `u8` and `u32` bitfields (12 bytes in
MSVC, 4 in GCC). r2 was 0 and r13 0x801B0000, the processor control region, before and after each side's code.

What xsdk did about it, until milestone 22 had GCC call as MSVC does ("Calls between GCC and MSVC, with GCC calling as
MSVC does"):
- **Imports:** the stubs pass r3 to r10 through and move arguments past the 8th into the kernel's slots, so imports
  take only integers and pointers of 32 bits or less. `gen_imports.py` refuses a declaration with a 64-bit integer,
  floating point or a struct by value, until a stub converts them. An import that takes UTF-16 text takes `uint16_t`,
  not `wchar_t`; none does yet.
- **The kernel calling a title:** `XSDK_KERNEL_ENTRY` saves r14-r31 whole around the title's code, and the toolchain
  keeps GCC off v14-v19 (`-ffixed-v14` to `-ffixed-v19`).

## The kernel's calls into a title keep its registers (2026-10-11)

`build/xsdk_test.xex` at `c806a87`, built with the toolchain that leaves v14-v19 alone (log:
`results/2026-10-11-kernel-entry/xsdk_test.log`): all 210 checks passed, and the title exited with status 0.
- **XSDK_KERNEL_ENTRY:** GCC code that keeps 64-bit values across calls and twenty vectors live, called directly,
  changed the high halves of r27-r31; called through the trampoline, r14-r31 came back whole, and f14-f31 and v14-v31
  unchanged. GCC's code touched none of v14-v19.
- **The audio callback,** which the kernel calls through the trampoline, ran 376 times in 2000 ms and played its tone,
  as before.
- **Threads' stacks:** a thread's stack, read from its processor control region, is 1 MB by default
  (`ExCreateThread` with a size of 0); asked for 384 KB through pthread attributes, it is 393216 bytes.

## The console's calling convention, register by register (2026-10-12)

Milestone 22's first step: a title of 195 checks drove the Xbox 360 SDK compiler's own code from both ends, so what
it measured is MSVC's convention, not GCC's (logs: `results/2026-10-12-convention-model/abi_model.log`, then with the
stack below r1 measured, `results/2026-10-12-convention-model-2/abi_model.log`, whose file was cut short in copying
and whose end comes from the title's debug output). MSVC's caller of each case called a stub that recorded r3-r10,
f1-f13 and 16 stack slots. That image went to MSVC's callee of the same prototype twice: whole, and with only the
registers and slots below named, garbage in all the rest. Each time the callee read what the caller meant, and
returns went the other way. All 195 checks passed in both runs, as in Xenia.
- **Arguments:** one 8-byte slot each, r3 to r10 and then the stack from 0x50(r1), each in the next register, with no
  padding for alignment, even before 8- and 16-byte-aligned structs. The cases here all fitted in r3 to r10; past
  them, a struct of more than 8 bytes starts on an even slot of the stack (corrected in "Calls between GCC and MSVC,
  with GCC calling as MSVC does").
  - A 32-bit value goes in its slot's low word, and the high half carries nothing: MSVC's caller zero-extended an
    `int` of -5 to `00000000FFFFFFFB`, and its callee widened arguments with garbage high halves right itself.
  - 64-bit integers go whole.
  - `float` and `double` go in f1 to f13 in turn, each also taking a slot, whose register or stack word the callee
    doesn't read. From the 14th on they go in their slots, a `float` as single precision in the slot's low word.
  - Structs go as their bytes: 1, 2 and 4 bytes right-justified like integers, every other size from its first
    slot's high byte across as many slots as it fills. Structs of floats and of doubles go the same way, never in
    FPRs.
  - Varargs each take their own slot, a `double` as its bits, past the 8th too. MSVC's caller also copies doubles
    into f1, f2 and on, but its variadic callee reads only the slots.
- **Returns:** `float` and `double` in f1, a `float` as a double. Structs of 1, 2, 4 and 8 bytes in r3, 1, 2 and 4
  right-justified, a struct of one `double` too. Every other size through a pointer the caller passes in r3, which
  comes back in r3. MSVC's caller widens a returned `int` itself; its callee returned -5 sign-extended.
- **Registers kept:** f14-f31: MSVC's caller held doubles there across a call, and lost 16 of 18 when the callee
  clobbered them. It held 18 vectors across a call in VMX128's v110-v127 rather than v14-v31, saved with
  `__savevmx_110`; GCC can't reach v64-v127. No CR field: conditions MSVC held across a call survived every field
  clobbered.
- **Frames:** MSVC's code writes LR at -8(r1) through r12 and its GPR saves under that, before `stwu`, then points r12
  under the GPR saves for `__savefpr_N` and `__savevmx_N`, which store below r12 (`addi r12,r1,-72` after saving
  r24-r31; xenia:src/xenia/cpu/xex_module.cc:1341-1455). Its callers keep nothing at 4-15(r1) across a call: a
  callee that overwrote those words broke nothing. Its callees don't write there.
- **Below r1:** the console writes there, but never within 1348 bytes of r1, with r1 16-byte aligned.
  - Callees that write nothing (an empty one, MSVC's leaf for an 8-byte struct, and MSVC's 15-double callee besides
    its own saves) saw a block from 1348 to 1792 bytes below r1 written in 1 run of 8.
  - The first run's every case showed it at 1792 bytes, each straight after a line was logged.
  - A 20 ms spin saw blocks from 1348 down to 2272 bytes in every run.
  - The blocks hold what looks like a thread's saved state: `801B0000`, the processor control region; addresses in
    the title; `24FFFF22`, like a CR value.
  - So code may use up to 1348 bytes below r1 without a frame, as MSVC's saves before `stwu` do. Xenia writes nothing
    there.

## Calls between GCC and MSVC, with GCC calling as MSVC does (2026-10-12)

Milestone 22's second step: xsdk on the `mcall-xsdk` branch, built with `-mcall-xsdk` from the toolchain patches there
into `~/xsdk-gcc-next` (logs: `results/2026-10-12-convention-compiler/`).

**Two counts.** MSVC counts the GPRs apart from the parameter area's slots. A struct of more than 8 bytes starts on an
even slot, a 16-byte boundary, whatever its own alignment; its GPRs, and those of what follows, come from the GPR
count, which that padding doesn't move. The cases of step 1 never showed it, since they fitted in r3 to r10. MSVC's code
for the model's new cases showed it (`local/abi/msvc_model.dis`), and the console confirmed it with `abi_model.log`,
whose callers sent and whose callees read each word where the two counts put it, with garbage in the rest:

| Before the struct | Struct | Its GPRs | Its slots | The int after it |
|---|---|---|---|---|
| 5 ints | 24 bytes | r8-r10, all of it | 6-8 | slot 9, 0x5C |
| 6 ints | 24 bytes | r9-r10, bytes 0-15 | 6-8 | slot 9 |
| 7 ints | 9, 12 (`u32` aligned), 16 (bytes or two doubles) | r10, bytes 0-7 | 8-9 | slot 10 |
| 7 ints | 24 bytes | r10, bytes 0-7 | 8-10 | slot 11 |
| 3 ints | 48 bytes | r6-r10, bytes 0-39 | 4-9 | slot 10 |
| 9 ints | 24 bytes | none | 10-12 | slot 13 |

A slot that holds part of a struct in a register carries nothing from the caller; the callee spills the register there.
A variadic callee spills the GPRs left into the slots after its named arguments: after an int and a 24-byte struct, r7
to r10 into slots 5 to 8, which reaches 0x50(r1), past the 64 bytes a caller always leaves. Its caller passed five
varargs, so that slot was its own; a caller that passes fewer gets 0x50(r1) written all the same. GCC now does the same
in both places, so the hazard is shared.

**The probe of 2026-10-11** (`abi_probe.log`): 36 of 36 cases passed, against 9 then. Layout agreed with `ms_struct` on
GCC's side: the struct mixing `u8` and `u32` bitfields is 12 bytes in both, with the same bytes, and `char16_t` is the 2
bytes of MSVC's `wchar_t`. MSVC's code changed CR6 across a call, which GCC no longer keeps anything in.

**Both directions** (`abi_model.log`): GCC builds the model's MSVC half too, and each case's caller and callee were
called across the two compilers. All 176 calls, structs of 1 to 24 bytes as arguments and returns, 15 doubles and 15
floats, varargs past 8 slots, widening, and every case above, delivered what MSVC's own pair delivers. Built with a GCC
that has a single count, the 10 cases whose struct is padded failed both ways, in Xenia; 2 of those 20 calls had
passed anyway until each call first scrubbed the stack below it, on values the previous call had left in the slot.

**xsdk_test** (`xsdk_test.log`): 218 of 219 checks passed.
- The kernel's way of calling a title, straight into GCC code holding 64-bit values, doubles and vectors, gave back
  r14-r31 whole, f14-f31 and v14-v31. Threads and the audio callback now take GCC code directly.
- `setjmp` and `longjmp` gave back all 54 registers after frames below them had overwritten every one.
- `KeQueryPerformanceFrequency`, declared with its 64-bit return, read 50000000.
- A C++ exception thrown through those frames gave back none of the 54: the catch's caller found every register as the
  deepest frame had left it. That run is the only one that did. With the unwinder's view of each frame logged
  (`repeats.log`), the catching frame held the original values and the catch got them. Then 400 throws a launch, half
  through the same empty catch as the failing run, kept every register in three launches: after a power cycle, straight
  after, and after abi_probe and abi_model as in the failing session, where each title also passed in full. The cause
  is unknown; the 400 throws stay in xsdk_test to catch it if it comes back.

**What xsdk does now.** A title calls an import through the loader's thunk alone, each its own symbol, and declares it
with its natural types: `imports/imports.txt` lists library, ordinal and name, and `gen_imports.py` checks no
signatures. The kernel calls a title's threads, audio callback and other callbacks directly, with no trampoline, and
the toolchain no longer keeps GCC off v14-v19.

**Mixing objects.** The assembler flags each object made under `-mcall-xsdk` (`EF_PPC_XSDK`,
tools/toolchain/binutils-xsdk.patch), and the linker refuses to put one in with an object without it, either way round
(binutils:bfd/elf32-ppc.c, `ppc_elf_merge_private_bfd_data`). The convention's own attribute, `.gnu_attribute 12`,
marks only objects that return small structs. The flag turned away the probe's harness and MSVC objects assembled by
the old toolchain, and every object in the new toolchain's libc, libstdc++ and libgcc carries it.

## Dusklight's first step on the console's calling convention (2026-10-12)

`build/xsdk_test.xex` at `4302e7c`, this branch with main's `-mcall-xsdk` toolchain merged, and Dusklight's first-step
`dusklight.xex` (Dusklight `455b3f5`, SDL-xenon `c86389c89`), every object rebuilt from scratch with that toolchain and
no source changed (logs: `results/2026-10-12-dusklight-mcall-xsdk/`, the xsdk_test one its summary): all 228 checks
passed, and both titles exited with status 0.
- **Dusklight** started with the whole game linked, its heap reserving 443 MB at its first growth, and had 442 MB free
  at `main`, as on the old toolchain.
- **Its image** is 8192 pages, exactly 32 MB: 80 pages smaller than the old toolchain's, and again the image elf2xex
  packed, the 33570816-byte `.xex` less its 16 KB of headers.

## The switch to the console's calling convention (2026-10-12)

Milestone 22's third step: `~/xsdk-gcc` became the `-mcall-xsdk` toolchain, built from xsdk `8a349aa`, with the SysV
one kept at `~/xsdk-gcc-sysv`. Everything was rebuilt from clean on it and run on the console:
- **sdl_check** (`results/2026-10-12-switch/sdl_check-tail.log`), from the SDL fork at `c86389c89`, where the kernel
  now calls the audio callback directly: all 16 checks passed.
- **vulkan4xenon's test title** and **vkbench** (vulkan4xenon:results/2026-10-12-mcall-xsdk/), with titles no longer
  linking `crt0.o`: all 58 and all 14 checks passed. Against the run before the clock fix
  (vulkan4xenon:results/2026-10-11-milestone-8-reverted/), its times taken as 0.25% short:
  - `stream_8000`'s simulation took 1592 us through xsdk, from 1853, and 1596 through vulkan4xenon, from 1856.
  - xsdk's own recording ran 2 to 3% faster in every draw and state scene.
  - vulkan4xenon's recording ran 10.5 to 12% slower in the draw and state scenes, and its submit about 1% faster, so
    draws and submits together took 0.5 to 1.7% longer. Two runs of the same code before differed by up to 5% in
    recording. The layer's recording functions are the same instructions under both compilers; each non-leaf frame
    now reserves the 64-byte parameter area, so `vkCmdDraw`'s grew from 32 to 96 bytes. The cause is open (TODO.md).
  - GPU times moved within the 8% two runs of the same code differed by.
  - Frames read 16667 us, the true 60 Hz; vkbench prints that as 59.9 fps, cutting off to tenths.
- **Dusklight** ("Dusklight's first step on the console's calling convention", above): its first step passed
  again, its sources unchanged; `int32_t` as `int` cleared the type errors zlib-ng, imgui's FreeType glue, zstd's
  legacy decoders, Aurora and Dusklight had.

With that, milestone 22 is done: xsdk's GCC calls as the console's own compiler does, by default, and every title
built with it passes on the console.

## Dusklight runs up to the disc (2026-10-12)

`build/xsdk_test.xex` at `f770193` and Dusklight's second-step `dusklight.xex` (Dusklight `13316c3`, Aurora `c7f5905`,
SDL-xenon `c86389c89`) linked with it, run with no disc image beside it (logs: `results/2026-10-12-dusklight-step-2/`,
the xsdk_test one its summary): all 230 checks passed and xsdk_test exited with status 0. Dusklight ended with status
1, as it does without a disc.
- **Dusklight's own startup ran** on Aurora's null backend. It read its config (none yet, so the defaults), started
  Aurora with no window, and loaded RmlUi's eight font faces from `res\`. It then found no `game:\dusklight.iso`
  (0xC0000034, `STATUS_OBJECT_NAME_NOT_FOUND`; xenia:src/xenia/xbox.h:60) and ended there, since the game reads the
  disc's ID before `OSInit`.
- **`main` gets argc 1 and an empty `argv[0]`** (`6ea8d10`), which xsdk_test checks; Dusklight reads its options from
  `argv[1]` on.
- **Paths that `std::filesystem` makes absolute reach the file** (`f770193`). libstdc++ takes `game:\TwilitRealm\Dusk`
  for a relative path and puts the current directory, `game:\`, in front of it. xsdk turned that into
  `game:\game:\TwilitRealm\Dusk`, which the kernel refused (0xC0000033, `STATUS_OBJECT_NAME_INVALID`;
  xenia:src/xenia/xbox.h:59). The run before the fix (`dusklight-before.log`: the same Dusklight, its `Build:` line
  naming `4559590`, the commit `13316c3` amended, linked with xsdk `6ea8d10`) logged 16 such `stat` failures, from
  borealis comparing its data folders through `weakly_canonical` (dusklight:extern/borealis/src/data.cpp:34-56). xsdk
  now starts a path over at a drive anywhere in it: this run logged none, and xsdk_test reads a file back through
  `absolute()` and `weakly_canonical()`.
- **Left as they are:**
  - The `mkdir` line is a folder that was already there (0xC0000035, `STATUS_OBJECT_NAME_COLLISION`;
    xenia:src/xenia/xbox.h:61).
  - The pipeline cache opens no database, since sqlite here has no VFS, and says "out of memory".
  - The window keeps its title, with no video subsystem.
  - The log carries Dusklight's colour codes.

## Dusklight runs the title scene (2026-10-12)

vulkan4xenon's milestone 9, step 3: Dusklight at `0069f0d` (Aurora `94c1353`, SDL-xenon `c86389c89`), linked with xsdk
at `c98ceb8`, with Twilight Princess's GameCube disc (GZ2E01) beside it as `game:\dusklight.iso` (logs:
`results/2026-10-12-dusklight-step-3/`, each the part of the log that was sent). xsdk hasn't changed since its 230 of
230 above.
- **The title scene ran its minute** on Aurora's null backend, and the title exited with status 0 (`dusklight.log`).
  The game logs that minute only once stage F_SP102 has started. The run before the last fix
  (`dusklight-shutdown.log`), the same game up to its shutdown, gives the frame rate: 19.1 fps over the first 10
  seconds, as the scene loaded, then 29.6 to 30.0, as in Xenia.
- **At their peaks,** the game's root heap held 140176 KB of its 262127 and newlib's heap 385684 KB, 377 MB of the
  443 MB it reserves. The game's own heaps peaked as in Xenia, to the KB.
- **A float load from the command stream raised an alignment exception** (`dusklight-float-load.log`): 0x80000002 at
  an `lfsx` in Aurora's `handle_aurora`, loading a viewport's floats, which Aurora's stream packs at any byte. The
  integer loads from the same stream before it ran. GCC had merged an integer load and a `std::bit_cast` to float into
  that one float load, as it does where nothing swaps between them; Aurora `94c1353` keeps it an integer load. Xenia
  doesn't check alignment, so it ran there.
- **A mutex relocked after its memory is freed corrupts the heap** (`dusklight-shutdown.log`): an xsdk mutex is a
  pointer to a critical section allocated on first use, and once its memory is freed that word is newlib's free-list
  link, which a lock then takes for the critical section. Dusklight's `OSResetSystem` woke the threads waiting on its
  message queues and freed the queues, mutexes included, before those threads relocked them. The title then crashed
  in `_free_r` (newlib's `_mallocr.c:2723`) with a write to 0xC, an unlink through a null link. With the queues kept
  (Dusklight `0069f0d`) it exited cleanly. Xenia never showed it.

## Floats at any address, milestone 23 (2026-10-12)

`~/xsdk-gcc` became milestone 23's toolchain, built from tools/toolchain/gcc-xsdk.patch at xsdk `e2a48fb`, with
milestone 22's kept at `~/xsdk-gcc-m22`. On xsdk's target GCC now moves a `float` or `double` between a float register
and memory only where it knows the memory is aligned to the value's size, as the console requires ("Dusklight runs the
title scene", above); any other goes through the integer registers, and an unaligned read reaches its float register
through the stack (`lwz`, `stw`, `lfs`). `-mcheck-fpr-alignment` makes any other float register access a compile
error. Logs: `results/2026-10-12-milestone-23/` and vulkan4xenon:results/2026-10-12-milestone-23/.
- **The check found none** in xsdk, SDL-xenon (`c86389c89`), vulkan4xenon (`a863279`), Aurora (`037ac39`) or
  Dusklight (`43b8f65`), every object of each compiled with it.
- **xsdk_test passed 231 of 231** (`xsdk_test.log`), among them its new check: floats and doubles written at every
  offset from 0 to 7 and read back through `memcpy`, `std::bit_cast` and packed structs, 76 reads, none wrong.
- **Built with milestone 22's compiler, the same test stopped there** (`xsdk_test_unfixed.log`): the log ends at the
  check's first line, and nothing after it ran. That build has 14 float register loads and stores on the test's
  buffer, the fixed build none; offset 0 is aligned, so the first to fault is offset 1's `lfs f1,0(r3)` in
  `read_float_memcpy`. The exception itself wasn't captured.
- **sdl_check** passed 16 of 16 (`sdl_check.log`), **vulkan4xenon_test** 64 of 64 and **vkbench** 14 of 14
  (vulkan4xenon:results/2026-10-12-milestone-23/). Against milestone 22's vkbench run
  (vulkan4xenon:results/2026-10-12-mcall-xsdk/), on the same clock: the layer's draws and submits together took 0.4 to
  0.9% less in its draw and state scenes, xsdk's own within 1.2% either way, and GPU times within 2.6%. The larger
  percentages in the summary are of values of 3 to 5 us, where 1 us of rounding reads as 20%.
- **Dusklight ran as at vulkan4xenon's milestone 10** (`dusklight.log`, against
  vulkan4xenon:results/2026-10-12-milestone-10-step-2/dusklight.log): the boot screens at 50 fps, the title scene at
  29.7 to 30.0 fps once loaded, and exit status 0, with the same unsupported-feature errors and 9 MB free at the end,
  from 7. Aurora `94c1353`'s integer read of the command stream's floats is still in, so the run shows that nothing
  else regressed; xsdk_test's `read_float_bits` is that read.

With that, milestone 23 is done: xsdk's GCC keeps float registers off memory it doesn't know is aligned, and every
title built with it passes on the console.
