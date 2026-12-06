# Hardware results: Threads, memory and faults

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## What the kernel leaves a title (2026-10-12)

`build/xsdk_test.xex` at `a6b5743` and Dusklight's first-step `dusklight.xex` (Dusklight `455b3f5`, built with
`int32_t` predefined as `int` until the compiler makes it so; logs: `results/2026-10-12-memory/`, the xsdk_test one
the memory test's lines and the summary): all 222 checks passed, and both titles exited with status 0.
- **`MmQueryStatistics`** answers with the 104-byte result Xenia lays out
  (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_memory.cc:451-473) and refuses one 4 bytes short. Pages are 4 KB: 131072
  of them, 512 MB, the highest 0x1FFFF.
- **The pages add up:** the kernel holds 784 (3 MB) and the system 7408 (29 MB, 1503 of them free), which leaves the
  title 122880 pages, 480 MB, used and free together. xsdk_test, with 1964 in use, had 120916 free (472 MB); Dusklight
  442 MB.
- **The image** counts whole, in elf2xex's 64 KB pages: xsdk_test's 656 pages, and Dusklight's 8272, its 517 64 KB pages
  (33882112 bytes).
- **Heap growth takes free pages:** 16 MB through `sbrk`, every page touched, took 4100 pages, 16 MB and 4 more.
- **Address space:** the title has 767 MB, and `sbrk`'s 256 MB reservation shows as 256 MB reserved.
- **The rest of the title's pages,** the same in both: 256 stack (the main thread's 1 MB), 96 heap, 920 physical. The
  physical pages are taken before the title's first `malloc`, so not by the splash (see the next entry); what holds
  them isn't known. Dusklight's static constructors took 256 KB of newlib's heap.
- **`pread`** read at an offset without moving the position and read nothing at the end, and **`flockfile`** kept a
  second thread waiting while `stdout` was locked twice, then once.

## The heap reserves the title's free memory (2026-10-12)

`build/xsdk_test.xex` at `70e79b6` and Dusklight's first-step `dusklight.xex` relinked with it (logs:
`results/2026-10-12-heap-reservation/`, the xsdk_test one the reservation, the memory lines and the summary): all 223
checks passed, and both titles exited with status 0.
- **At the heap's first growth,** before `main`, `sbrk` reserved what `MmQueryStatistics` gave as the title's free
  memory: 472 MB in xsdk_test and 442 MB in Dusklight, after its 32 MB image. The kernel then shows 472 MB reserved.
- **The reservation covers what's free later:** the memory test found 120916 pages free, the 472 MB of the first
  growth, after the splash had run, and Dusklight 442 MB at `main`, as at its first growth. So the 920 physical pages
  both titles hold were taken before the first `malloc`, not by the splash.

## Threads on all six hardware threads, milestone 26 (2026-10-13)

A thread xsdk starts unplaced runs on its creator's hardware thread. A probe title found it before the milestone
(`results/2026-10-13-threads-probe/`, its source and logs, built from a copy of xsdk with `probe_threads.c` and the
patches there): the main thread ran on hardware thread 0, and so did every thread it started. Alone, a busy thread
counted 31 million loop passes in 500 ms; two unplaced threads got 51% and 48% of that each, and six 16% to 20%.
`KeSetAffinityThread` moved a running thread where asked (status 0, the previous mask 0x01), and `ExCreateThread`'s
processor bits started one where asked, on 4 (`probe_threadflags.log`, the same probe placing threads only that way).
Two busy threads on two cores got 100% and 93%, on one core's two hardware threads 51% each, and six placed one to a
hardware thread 44% to 51%. A busy thread on hardware thread 2 got 93% beside one on 0, and one alone on 4 got 87%,
so something of the system's seems to run on those cores. xsdk now places threads both ways (xsdk `91075c2`,
src/thread.c). Logs:
`results/2026-10-13-milestone-26/` and vulkan4xenon:results/2026-10-13-milestone-26/.
- **xsdk_test passed 254 of 254** (`xsdk_test.log`). Threads started on 0 to 5 ran on 0 to 5, a thread moved to each
  ran there, and an unplaced one ran on 0 with the main thread. One busy thread counted 18.6 million passes in 300 ms;
  two on hardware threads 0 and 2 got 100% and 93% of that, and two on 0 got 51% and 53%.
- **Broken on purpose,** threads asked for on a hardware thread started without the processor bits all ran on 0, and
  the two busy ones got 53% and 52%, failing the start and two-core checks (`xsdk_test_created_unplaced.log`); and with
  the move kept where the thread was, only the move check failed, the thread staying on 0
  (`xsdk_test_never_moved.log`).
- **vulkan4xenon_test** passed 72 of 72 and **vkbench** 14 of 14, its frame times as at milestone 25 and its CPU times
  within 4%; neither places a thread.
- **Dusklight** (`dusklight.log`; Aurora `afb5062`, Dusklight `b0221ad`) logged each placed thread where the list puts
  it: the main thread on 0; the GPU waiter and the game's six threads on 1; the render worker on 2; both pipeline
  compiles and texture preconversion on 3; the FIFO processor on 4; the decode helper on 5. Its title scene ran at
  16.2, 19.9, 24.4, 20.0, 20.4 and 27.6 fps over its 10-second windows, against 16.9 to 22.1 with every thread on 0
  (vulkan4xenon:results/2026-10-13-milestone-11-step-5/dusklight.log), and exited with status 0, 10 MB free as then.
  Twenty frames a second is three vblanks a frame: most frames still take longer than the 33 ms of two, and what holds
  them there is measured next.

With that, milestone 26 is done: a title places its threads on the six hardware threads, and every title built with it
passes on the console.

## The console keeps only LR's low word across an interrupt (2026-10-14)

Mbed TLS's self-tests, built through xsdk (mbedtls-xenon), passed every suite but SHA-3's: its known answer for a
million 'a's, fed 1000 bytes at a time, came out wrong (`mbedtls_selftest.log`). Logs, and the probes' sources:
`results/2026-10-14-lr-high-word/`.
- **Wrong only sometimes.** `sha3_probe2.c` hashed 2000 and 1,000,000 'a's in 1000-byte updates with Mbed TLS's
  `sha3.c` built several ways. 2000 always came out right. The million came out right at -O0, and wrong at -O1, -O2
  and -O2 with inlining off (`sha3_o0.log` and the rest), and the same -O2 build gave a different wrong digest each
  run (`sha3_o2.log`, `sha3_o2_again1.log`, `sha3_o2_again2.log`).
- **The permutation against itself.** Mbed TLS's Keccak-f[1600], built at -O2 and at -O0, run on the same states:
  - 65 of 100,000 differed, and each -O2 result, recomputed ten times from its input, came out as -O0's ten times
    (`keccak_diff_first.log`);
  - on every hardware thread, 4 to 52 of 50,000 (`keccak_diff_threads.log`);
  - whatever the stack below held, zeros, ones or 0x5A (`keccak_diff_stack_filled.log`);
  - without update forms (`-mno-update`), without `rotld`, and with theta unrolled, which drops `mulhwu`
    (`keccak_diff_variants.log`, `keccak_diff_theta.log`).
- **On the clock.** The -O2 permutation, run on one input for 2 s and checked against -O0's answer, failed 126 times
  in 203,712, every lane wrong, and every gap between failures was a whole number of milliseconds of the 49.875 MHz
  time base: 995, 1994, 2994, 3989 us and so on (`keccak_diff_timing.log`, `keccak_diff_timing.c`). So the 1 kHz
  clock interrupt broke it whenever it landed in the wrong place.
- **Not the GPRs, the stack or the arithmetic.** Through half-second spins of the time base:
  - 64-bit patterns in r6-r12 and r14-r31 came back whole (`regs_probe.log`);
  - so did r0, r3-r5, r10-r12, CTR, CR1-CR7 and XER (`regs_probe2.log`);
  - so did a 512-byte frame filled with patterns (`mem_probe.log`).

  The same 64-bit integer work done twice never differed: 60,000 times in registers and 15,000 through memory, on
  hardware threads 0, 2 and 4 (`alu_probe.log`).
- **LR.** Under register pressure GCC's -O2 permutation parked 64-bit lanes in LR, `mtlr` and later `mflr`. Held in
  LR through half a second, A1B2C3D4E5F60718 came back as 00000000E5F60718, every round, while CTR held it whole
  (`lr_probe.log`).

So xsdk's GCC keeps LR to 4-byte modes under -mcall-xsdk (tools/toolchain/gcc-xsdk.patch,
`rs6000_hard_regno_mode_ok_uncached`, xsdk `158c339`), and spills such values to the stack. LR still holds
addresses and other 32-bit values, such as a table pointer or a loop's end, whose low word survives. xsdk_test's
`interrupts` check runs a Keccak-f[1600] with every lane a variable through half a second of clock interrupts,
checking each result against the all-zero state's known permutation:
- **Built with the toolchain before it** (`~/xsdk-gcc-lr64`), 163 of 259,065 came out wrong and the check failed
  (`xsdk_test_old_toolchain.log`); its permutation had 13 `mtlr` and `mflr`.
- **Rebuilt in full with the fix,** every title clean:
  - xsdk_test passed 294 of 296, the two failures the controller's, disconnected: 266,343 permutations, none wrong
    (`xsdk_test.log`);
  - vulkan4xenon_test passed 80 of 80 and vkbench 14 of 14, its CPU times within 1.6% of the run before and its GPU
    times within 10 us (`vulkan4xenon_test.log`, `vkbench.log`);
  - Dusklight's title scene ran at 29.1 to 30.0 fps with 123 MB free, as before (`dusklight.log`), and its logo shot
    at 34.8 ms a frame, the GPU taking 17.6 ms, its last frame the same byte for byte (`dusklight_diag.log`);
  - Mbed TLS's self-tests passed, all 30 suites (results/2026-10-14-tls/).

## How the kernel hands a title its faults, milestone 40's probe (2026-10-15)

`tests/probe_fault.c`, with its faulting instructions at known labels in `tests/probe_fault_sites.S`, ran once per mode,
the mode read from `probe_fault.txt` beside it (docs/scope/40-fault-handler.md; logs:
`results/2026-10-15-milestone-40-probe/`, one per mode). Nothing public gives `RtlSetVectoredExceptionHandler`'s
arguments or the console's register context (Xenia lists the export with no code:
xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_table.inc:891-892), so the probe found them. The console runs the debug monitor
`Xbdm.xex` ("XEX checks the kernel enforces"), which may account for what happens with no handler, and for the trap.
- **With no handler,** a store to address 0 didn't stop the title (`probe_fault_plain.log`). Its next line was logged,
  then the title ended within 1 to 2 s, and the console was back at the dashboard. A run after the handler was cleared
  did the same (`probe_fault_probe.log`). A side check on 2026-10-13 had seen `main` run again after such a store; it
  didn't happen here.
- **The hook.**
  - `RtlSetVectoredExceptionHandler` (0x36D), passed the handler as both arguments, returned 0.
  - The kernel then called the handler for every fault below, on the faulting thread, including threads placed on each
    of hardware threads 0 to 5.
  - r3 points to two words, the exception record and the register context, all three on the faulting thread's own
    stack, as Windows' `EXCEPTION_POINTERS` holds them. r4 to r6 held 0, 0x9030 and -1.
  - `RtlClearVectoredExceptionHandler` (0x36E), passed 0, returned 0, and the next fault didn't reach the handler.
- **The record** is laid out as Xenia's `X_EXCEPTION_RECORD` (xenia:src/xenia/xbox.h:314-323): the code, flags 0, no
  nested record, the faulting instruction's address, then the parameters.
  - A load or store at address 0: 0xC0000005, with 2 parameters: 0 for a read or 1 for a write, then the address
    accessed.
  - A 64-bit store 4 bytes into write-combined memory: 0x80000002, with 1 parameter, the address (0xBFC40004).
  - Primary opcode 0: 0xC000001D.
- **The context** (`probe_fault_probe.log`). Before faulting, the probe set every register it could to a pattern; this
  is where each turned up:

  | Offset | Holds |
  |---|---|
  | 0x000 | 0x17, the context's flags as Windows keeps them first (unverified) |
  | 0x004 | 0xB030, likely MSR (unverified) |
  | 0x008 | IAR |
  | 0x00C | LR |
  | 0x010 | CTR, 64 bits |
  | 0x018 | r0 to r31, 64 bits each, to 0x117 |
  | 0x118 | CR |
  | 0x11C | XER |
  | 0x120 | 0xFFF80000_00000000, likely FPSCR held as a double (unverified) |
  | 0x128 | f0 to f31, 64 bits each, to 0x227 |

  The vector registers weren't probed.
- **Resuming.** The handler returned -1, Windows' "continue execution", with IAR moved 4 past the faulting instruction.
  Each fault then resumed at the next instruction, with r14-r31 and f14-f31 whole. 13 faults resumed in one run,
  one of them while presenting: 60 frames of 60 shown, and the GPU closed after.
- **The stack.** Walking the back chain from the context's r1, the slot 4 bytes into each caller's frame held xsdk's
  return addresses, both of the two checked. Above them, the kernel's frames that started the title held one at 8
  bytes below the next frame, 0x80075E5C.
- **A trap** (`tw 31,0,0`, which `__builtin_trap` emits) never reached the handler, and the title carried on past it.
  The debug monitor may take it as a breakpoint; a console without one may differ. Xenia treats `twi 31,r0,N` as special
  traps, 20 a debug print and 22 a break (xenia:src/xenia/cpu/backend/x64/x64_emitter.cc:371-380).
- **A stack overflow hangs the console, with a handler or without.** A thread with a 64 KB stack, 0x70120000 to
  0x70130000, recursed a kilobyte a call. It logged depth 48 at r1 = 0x70122B50, then nothing. The handler never logged,
  and the console stopped answering until the user restarted it, in both runs (`probe_fault_overflow.log`,
  `probe_fault_plain_overflow.log`, each fetched after the restart). The record and context go on the faulting thread's
  own stack, so an overflowed stack leaves the kernel nowhere to put them.
- **Ending from the handler.** `XamLoaderTerminateTitle`, called in the handler with the GPU and display open and frames
  presenting, took the console back to the dashboard within about 2 s (`probe_fault_end.log`).

So milestone 40's handler:
- sets itself with `RtlSetVectoredExceptionHandler`;
- reads the record and context through the pointers in r3, at the offsets above;
- ends the title with `XamLoaderTerminateTitle`.

It can't catch a stack overflow, and on this console it doesn't see traps.

## Windows-style objects and executable image memory, milestone 55 (2026-10-20)

The user's console ran `probe_objects` (18 passed, 0 failed) and `probe_exec` in `spike` and `query` modes.
The unchanged logs are in [results/2026-10-20-milestone-55](../../results/2026-10-20-milestone-55/).

- Wait-any returned index 2; wait-all succeeded with three set events and timed out with one clear. Up to 64
  objects were accepted; 65 returned `C000000D`.
- Clearing a set event left it unsignalled. A pulse woke a waiter, reported previous state 0 and left the event
  clear. Signal-and-wait woke its worker.
- Recursive mutant acquisition and two releases succeeded. An unowned release returned `C0000046`; an abandoned
  mutant returned `00000080`. The probe did not separately record the other thread's release result.
- A one-shot timer signalled after 202422 time-base ticks. A periodic timer fired 100 times during the probe's
  window; after cancellation a wait timed out. This log does not establish every requested period's accuracy.
- Base priorities -16, -2, -1, 0, 1, 2 and 16 read back as requested. On one hardware thread, +2 performed 99% of
  the work and +0 less than 1%. Raised busy threads can starve other threads on that hardware thread.
- `ObReferenceObjectByHandle` with the imported `ExThreadObjectType` value returned a native thread object. Changing
  its affinity moved the worker from hardware thread 0 to 3. The pseudo handle and moving a sleeping thread were
  not separately established in this log; the new M55 checks cover them.
- A virtual allocation changed from read-write to read-only and back; the read-only query returned `00001002`.
  Decommit and release succeeded. Physical memory's protection changed from `00000404` to read-only `00000002`
  and read-write `00000004`.
- **The initial two-argument `NtQueryVirtualMemory` calls returned `C000000D`** for both the allocation and `.jit`,
  leaving the result zeroed. The three-argument follow-up below establishes the allocation query. `mmap` keeps
  its own reservation and committed-page bookkeeping for ownership; `munmap` releases a reservation after its last
  tracked page is decommitted.
- The singly linked list pushed and popped 1000 entries, then flushed a remaining entry and was empty. Concurrent
  pushes are covered by the new checks, not this probe.
- The 64 KB `.jit` pool at `82080000` reported protection `00000020`. Written code returned 42 after a flush;
  rewritten code returned 99 after a flush. Rewriting to 42 **without** a flush also returned 42 on this run.
  Logging occurred between the previous call and that rewrite and may have evicted the cached instructions.
  The observation does not isolate cache effects or establish that a flush is unnecessary. Host checks trace the
  C flush's exact line ranges and barriers; wrong-code variants test the console's return-value checks.

Steps 3–8 add SDK APIs and console checks on top of these results. Their new console checks, deliberate failures,
SDL, Dusklight and Vulkan regressions have not yet been run here. No new hardware result is claimed by a successful
cross-build or host mock test. GCC's builtin/libgcc cache flush and rebuild remain tracked in [TODO.md](../../TODO.md).

M55 query follow-up (2026-10-20): the console ran `probe_query_memory` v1, retained unchanged as
[probe_query_memory.log](../../results/2026-10-20-milestone-55/probe_query_memory.log), copied from
`Z:\Xbox-360-SDK\local\m55\logs\query\probe_query_memory.log`. It resolved ordinal 0x0EE and called
`NtQueryVirtualMemory(address, information, 0)` with a guarded seven-word result.

- All six allocation queries returned success with intact guards: the 64 KB committed read-write allocation,
  an interior address, its first 4 KB changed to read-only, the writable neighbour, the decommitted first page
  still reserved, and the free range immediately after release. The reported regions contained the address,
  their state and allocation base matched, and committed protection agreed with `MmQueryAddressProtect`.
- The read-only region was 4 KB with protection `00001002`; its neighbour was 60 KB with `00000004`.
  After decommit, state was `00002000` with protection zero. After release, state was `00010000`, allocation
  base zero and protection `00000001`.
- Title code and `.jit` returned `C000000D` with all seven words still `A5A5A5A5` and guards intact.
  `MmQueryAddressProtect` returned `00000020` for both image addresses. The log's **20 passed, 2 failed** reflects
  v1 incorrectly expecting those image queries to succeed. v2 checks for `STATUS_INVALID_PARAMETER` instead;
  this retained log is not a run of v2. The splash also passed.

The SDK restores the three-argument declaration and import for regions from `NtAllocateVirtualMemory`, including
`mmap`'s backing allocations (`src/mman.c`); this log did not separately exercise the `mmap` wrapper. Image
protection uses `MmQueryAddressProtect`. Pass zero as the third argument: its meaning and nonzero values remain
unverified. The earlier two-argument logs are retained as historical results.


## M55 acceptance failures (2026-10-21)

The [retained acceptance logs](../../results/2026-10-21-milestone-55-acceptance/) include `m55_check` (51 passed,
four failed), the full SDK run and all 47 negative titles. M55 is not ready: the four baseline failures recur
in the full run. The full run also lacks network configuration and a connected controller for unrelated checks.

- A requested 5 ms periodic timer produced 16 firings once, 17 nineteen times and 18 twenty-eight times in the old
  100 ms loop, excluding the intentional 20 ms period. The one-shot baselines measured 5.67 and 5.99 ms.
  This is consistent with accumulated timer/scheduling lateness; it does not isolate the kernel's tick interval.
  The revised check measures 20 expirations with a 2 ms allowance per period and logs interval extremes and statuses.
- The event/semaphore/mutant/thread wait-all failed in all 49 M55 runs. Its old check omitted the returned status,
  so no kernel limit or API correction is established. Diagnostics now log setup, the combined wait, and each
  individual object after failure; the success assertion remains unchanged.
- Exact priority read-back from -16 through 16 failed in all 49 runs. The old check omitted the failing levels.
  The new sweep records each set/query result and read-back, and verifies restoration before continuing. It does
  not fake requested values or assume a clamping rule. The console must still establish the cause.
- Heap free-page counts were unchanged: 121074 in `m55_check`, 118946 in `xsdk_test`. Inspection of the compiled
  local baseline `test_pages.o` found no `malloc` or `free` call: GCC deleted the unused allocation. The old
  page counts cannot establish failed decommit. The revised test touches and verifies a volatile word on every
  4 KB page, records heap breaks and page counts, and still requires a full 32 MB return. Its compiled calls are checked separately; actual page
  return remains unverified until the next console run.

The separate [query v2 run](../../results/2026-10-21-milestone-55-acceptance/probe_query_memory_v2.log) passed all 22
checks, including both image refusals and the splash. It does not settle the four acceptance failures above.

## M55 diagnostics v2 (2026-10-21)

The [unchanged console log](../../results/2026-10-21-milestone-55-acceptance/m55_check_diagnostics_v2.log), supplied
from `local/m55/logs_check2/m55_check.log`, records 59 passes and one failure.

- Twenty requested 5 ms periodic firings took 118.561 ms; individual intervals ranged from 4.999 to 6.000 ms.
  The revised per-expiration allowance passed. Cancellation still timed out after its drain, as required.
- The touched 32 MB heap allocation reduced free pages from 121074 to 112874; free restored 121074 (8,200 pages).
  All 8192 touched words read back correctly. This verifies the corrected test and actual heap page return.
- All 33 priority set/query pairs succeeded, with `SCHED_OTHER` reported. The title thread's read-backs were:

  | Requested | Read back |
  |---|---|
  | -16 | -16 |
  | -15 through -4 | -3 |
  | -3 through +4 | unchanged |
  | +5 through +15 | +4 |
  | +16 | +16 |

  Restoration to the original 0 succeeded. The old all-level assertion was incorrect. The SDK's native calls stay
  unchanged; the test now checks these exact results. This observation is for the tested title thread; it does not
  establish clamping under other process base priorities. The +2 share and previous-priority checks also passed.
- Mixed event/semaphore/mutant/thread wait-all returned `STATUS_SUCCESS` in 2.646 microseconds and mutant release
  succeeded. Logging before the wait may have allowed the target to finish; that is an inference, not a measured
  explanation of the earlier failures. V3 explicitly separates completed-thread and gated pending-thread cases,
  logs after the pending interval, and releases the mutant on its acquiring thread. The wait result remains strict.

At this stage diagnostics v3 and its new wait-any negative had not run on hardware. This log cleared the
timer/heap questions for this focused run; the v3 hardware result follows below.

## M55 diagnostics v3 (2026-10-21)

The [unchanged console log](../../results/2026-10-21-milestone-55-acceptance/m55_check_diagnostics_v3.log), from
`local/m55/logs_check3/m55_check.log`, records 67 passes and one failure caused by a zero-only wait-all assertion.

- With its thread already completed, mixed wait-all returned 0 in 2.887 microseconds.
- With the target behind a gate, both target and waiter polls returned `STATUS_TIMEOUT` before the gate opened.
  The combined wait returned `0x00000003` after 20.991 ms: `STATUS_WAIT_0 + 3`, the thread's position in the array.
  Its semaphore token was consumed and releasing the mutant on the waiter succeeded, confirming acquisition.
- WAIT_ALL can therefore return a nonzero object position too. V4 requires exactly `STATUS_WAIT_0 + 3` for this
  gated case, retaining the zero requirement for the ready control. No `src/` call uses wait-all; the change is
  to the test and public documentation, not an SDK status conversion.
- All 33 measured priority read-backs and restoration passed. The periodic timer passed at 118.394 ms for 20
  firings, and freeing the touched 32 MB heap allocation again returned 8,200 pages (112875 to 121075).

The retained log remains a v3 run with its original failure; it is not a run of the corrected v4 assertion.

## M55 acceptance (2026-10-21)

Diagnostics v4 passed on the console, with each break failing its listed checks
([results](../../results/2026-10-21-milestone-55-acceptance/README.md#full-v4-run)).

**A thread at 16 that polls costs the threads it shares a hardware thread with.** Once priorities reached the kernel,
Dusklight's title scene lost about 2.5% in its heaviest windows. SDL's audio thread asks for TIME_CRITICAL, which SDL
turns into 16, and its xsdk driver polls with `SDL_Delay(1)`. Ignoring requests for 16 alone, or the driver asking for
NORMAL (SDL-xenon `d16871365`), brought the frame rate back; Aurora's own requests and the heap's decommit didn't
([runs](../../results/2026-10-21-milestone-55-acceptance/README.md#dusklight-and-sdl_check)).

## newlib's large blocks go back to the kernel (2026-11-06)

`build/xsdk_test.xex` at `16611cb` and `d650527`, newlib built with maps for blocks of 256 KB and more
(newlib-xsdk.patch), and the same source linked with the newlib before it, `~/xsdk-gcc-pre-mmap` (logs:
`results/2026-11-06-malloc-maps/`: `xsdk_test.log` and `run2/` with maps, `break-premmap/` and `run2-break/` without).
With maps 683 checks passed and 2 failed, the controller checks with no pad connected (0x48F); without, 677 and 8, the
six malloc checks and `mallopt` refusing maps on top of those two.
- **1 MB went to a map of its own and back:** at 0x1D0F0008, outside the sbrk heap at 0x00074000, in one map of
  1028 KB. Free pages read 118868 before it, 118610 while held and 118868 after its free (`run2/`), so
  `NtFreeVirtualMemory`'s release with size 0 returns pages still committed.
- **A fresh map reads zero:** calloc's 1 MB, which newlib leaves to the kernel to clear, read zero after a freed 1 MB
  had been filled with 0xA5. `memalign(4096, 512 KB)` gave 0x1D0F1000, and its free released the map from its start.
- **The fragmentation round trip:** 16 blocks of 256 KB to 1.2 MB, each followed by a 4 KB one, then the large ones
  freed, grew the sbrk heap by 0 KB with maps and by 11840 KB without, all of it still held with only the small
  blocks left.
- **Free pages alone don't tell the two apart:** without maps the 1 MB came from the heap's top, at 0x000734F8, took
  256 pages (118612 free while held) and gave them back as the top was trimmed (118884 after its free,
  `run2-break/`). So xsdk_test only logs those counts.

## malloc's blocks are 16-byte aligned (2026-11-16)

`build/xsdk_test.xex` with newlib built at a `MALLOC_ALIGNMENT` of 16 and an 8-byte lead before each mapped chunk
(newlib-xsdk.patch), and main's build with the 8-byte newlib before it, `~/xsdk-gcc-pre-malloc16`, run from the same
folder on the same boot (logs: `results/2026-11-16-malloc-16/`: `xsdk_test.log` with it, `baseline/` without).
- **1 MB went to a map at 0x1D0F0010,** a page and 16 bytes; without it, at 0x1D0F0008, 8 bytes off 16, as every
  mapped block was since 2026-11-06. A VMX store there lands 8 bytes low, with no fault: gamecube-xenon's thp_check
  wrote its planes so (its 781bca9).
- **With it 663 checks passed and 22 failed; without, 662 and the same 22.** The one more is the 16-byte check of 48
  small sizes, calloc's, mapped blocks and realloc's. Of the 22, 4 file checks failed on an exFAT drive, 16 network
  checks on a socket refused 10013 at boot, and 2 controller checks with no pad connected (0x48F). The map, realloc,
  memalign, calloc and fragmentation checks passed in both.
