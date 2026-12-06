# Hardware results: CPU: copies, streams and compiled code

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Sleeps, write speeds, and a set-up that wouldn't run from a cached stream (2026-10-11)

vulkan4xenon's vkbench, at xsdk `8859829` (log: `results/2026-10-11-milestone-19-stream/vkbench.log`), for milestone
19. Its probes ran before the GPU opened:

- **A 1 ms sleep took 1993 us on average,** from 1839 to 1999 over 100 (`xsdk_thread_sleep(1)`, so
  `KeDelayExecutionThread`). So the ring's wait for room, which slept 1 ms at a time, cost about 2 ms a wait.
- **Writing 1 MB, fastest of 8:**
  - into write-combined memory with volatile 32-bit stores: 291 us, 3603 MB/s;
  - into write-combined memory with newlib's `memcpy`: 5658 us, 185 MB/s, 20 times slower;
  - into cached memory with 32-bit stores, 667 us, then `dcbst` over it, 94 us: 1377 MB/s in all.
- **The set-up never finished from a cached stream.** At that commit every packet, `xsdk_gpu_set_up`'s included,
  went into 4 MB of cached memory, written out with `dcbst` and run from the ring with `PM4_INDIRECT_BUFFER` after a
  vertex cache invalidate, as libxenon runs its own (libxenon:drivers/xenos/xe.c:52-75, 83-147). The set-up's fence
  didn't land within 1 s, so `xsdk_gpu_open` returned `STATUS_IO_TIMEOUT`. Whether the console refused the cached
  memory or the set-up's packets in an indirect buffer isn't isolated. libxenon loads its own microcode (xe.c:224-252,
  336-343); the SDK runs the kernel's.

So the set-up goes straight into the ring again, as before, and the stream moved to write-combined memory, where
milestone 18's recorded buffers ran and 32-bit stores were faster.

## A write-combined stream ran its first segment and hung on the next (2026-10-11)

vkbench again, at xsdk `f1d385c` (log: `results/2026-10-11-milestone-19-stream-2/vkbench.log`, the whole of it; the
title hung on the boot logo). The set-up went straight into the ring and finished, and later packets went into a
write-combined stream.

- **The probes repeated:** a 1 ms sleep took 1990 us on average; write-combined 32-bit stores again ran at 3603 MB/s,
  `memcpy` at 185 MB/s, and cached stores with `dcbst` at 1413 MB/s.
- **The stream's first segment ran:** the xsdk backend's start waits for a resolve and a fence written into the stream
  (`clear_first`), and it passed. That segment started at the stream's offset 0.
- **The first frame never finished.** Its segments started wherever the one before ended, at any dword. libxenon starts
  each of its segments on a 128-byte line (libxenon:drivers/xenos/xe.c:123), and milestone 18's buffers were
  page-aligned. So the stream now starts each segment on a 128-byte line; the next run tells whether that was all.

## Segments on 128-byte lines run, and the waiting is gone (2026-10-11)

vkbench at xsdk `b5933a0` (log and CSVs: `results/2026-10-11-milestone-19-stream-3/`). All 14 checks passed, both
backends drew the same picture in every scene, and the console went back to Aurora. The only change from the run that
hung was each stream segment starting on a 128-byte line, so that was the cause.

- **No waits:** in every scene, the ring and the stream never made the CPU wait. `draws_4000` ran 602.6 segments a
  frame, 156.4 dwords a cube.
- **Draw and submit, median, against the first run** (vulkan4xenon:results/2026-10-11-milestone-5/vkbench_run1.log):
  - xsdk `draws_1000` 1,213 us, from 37,590, so 1.21 us a cube; `draws_4000` 4,836 us, from 151,190; `states_1000`
    2,167 us, from 55,496;
  - vulkan4xenon `draws_1000` 2,867 us, from 47,515; `draws_4000` 11,703 us, from 195,871.
- **The GPU still finished 0.3 ms after the submit** in the cube scenes, and the GPU-bound scenes kept their times.
- **Reading uniform buffers is now the largest cost through vulkan4xenon:** `uniforms_1000` took 6,852 us against
  `draws_1000`'s 2,867, 4.0 us a draw for its two blocks read from mapped write-combined memory at submit. The first
  run measured 1.0 us.

## Every test passes on the stream (2026-10-11)

Two runs at xsdk `5a06bc3` (the tails the user sent: `results/2026-10-11-milestone-19-regression/`):
- **`build/xsdk_test.xex`:** all 197 checks passed, the 194 from before and the three for the counters and the
  stream, and the title exited with status 0. So every drawing test, milestone 18's recorded buffers among them, ran
  from the stream.
- **vulkan4xenon's test title:** all 58 checks passed, and the title exited with status 0.

With the run before, milestone 19's done-when holds on the console: `draws_1000` drew and submitted in 1,213 us,
under 16 ms; `draws_4000` is recorded with its counts; both titles pass in full; and vkbench's backends drew the same
pictures. Its third step, fewer dwords a draw, hasn't been started.

## Copies into write-combined and cached memory (2026-10-11)

vkbench at vulkan4xenon `86866e8`, xsdk `a465595` (log: `results/2026-10-11-milestone-20-probe/vkbench.log`), for
milestone 20. All 14 checks passed again, with draw and submit times within 4% of the run before. Its probes copied
1 MB from memory, flushing the source from the cache with `dcbf` before each of 8 rounds, and every copy came out
right:

- **Into write-combined memory:** newlib's `memcpy` 185 MB/s; 32-bit stores with `dcbt` 517 MB/s; 64-bit stores with
  `dcbt` 883 MB/s; VMX stores 568 MB/s; VMX stores with `dcbt` 8 lines ahead 1485 MB/s.
- **Into cached memory, flushed too:** newlib's `memcpy` 410 MB/s; VMX with `dcbt` 1823 MB/s; VMX, `dcbt` and `dcbz`
  2274 MB/s.
- So aligned 64-bit and VMX stores work in write-combined memory, and VMX with `dcbt` copied fastest into it.
- **Reading the source from memory bounds a copy:** in-order 32-bit stores of values the CPU made wrote 3603 MB/s,
  where copying with the same stores ran at 517 MB/s.
- **VMX runs in titles,** as it already did in the C++ unwinder, which saves vector registers with `stvx` when a test
  throws.

## The SDK's memcpy, milestone 20 (2026-10-11)

Three runs at xsdk `bf425b9` and vulkan4xenon `109487a` (logs: `results/2026-10-11-milestone-20-memcpy/`, with the
tails the user sent for the two test titles):
- **vkbench** (`vkbench.log`): all 14 checks passed, both backends drawing the same picture in every scene. Every copy
  in the title went through the SDK's `memcpy` (`src/copy.c`), and its probes timed it:
  - into write-combined memory: 5577 MB/s for 256 KB from the cache, and 1476 MB/s for 1 MB from memory, where
    newlib's managed 185 MB/s;
  - into cached memory: 1814 MB/s for 1 MB from memory, where newlib's managed 410 MB/s;
  - prefetching 16 lines ahead copied at 1508 MB/s and 32 lines at 1315 MB/s, against 1470 MB/s for 8, so `memcpy`
    stays at 8;
  - `stream_8000` drew and submitted in 526 us through xsdk, from 5,553, and in 539 us through vulkan4xenon, from
    5,562; `stream_1000` in 32 us, from 698. The other scenes stayed within 3%.
- **`build/xsdk_test.xex`** (`xsdk_test-tail.log`): all 201 checks passed and the title exited with status 0. Among
  them were the four copy checks: every size from 0 to 300 at every source and destination alignment, 1 MB at four
  alignments, copies into write-combined memory, and `memmove` over itself both ways.
- **vulkan4xenon's test title** (`vulkan4xenon_test-tail.log`): all 58 checks passed and it exited with status 0.

With that, milestone 20 is done: `memcpy` writes write-combined memory at 5.6 GB/s from the cache, `stream_8000` fell
to match, and every test passes.

## Loop unrolling, milestone 35 (2026-10-13)

GCC already unrolls small loops at -O2 for PowerPC: from -O2 up it turns `-funroll-loops` on with
`-munroll-only-small-loops` and keeps register renaming off (gcc:common/config/rs6000/rs6000-common.cc:39-46), which
unrolls a loop of up to 6 instructions 4 times and one of up to 10 twice (config/rs6000/rs6000.cc:5569-5582).
`-funroll-loops` given on the command line unrolls every loop whose count is known on entry, up to 8 times and 200
instructions (params.opt:779-784), and renames registers (rs6000.cc:3421-3435); `-Q --help=optimizers --help=target`
on xsdk's GCC lists those differences and no others. Everything below was built both ways, every C and C++ compile of xsdk,
vulkan4xenon, Aurora, Dusklight and the libraries Dusklight builds given `-funroll-loops` or not (`build.sh`); newlib,
libstdc++ and SDL, built before, are the same in both. Logs: `results/2026-10-13-milestone-35/`.
- **probe_unroll** builds six loops into one title both ways and times each nine times, alternating
  (`probe_unroll.log`; `probe_unroll_again.log` matched it to three digits). The best of nine, in CPU clocks, 64 a
  time-base tick, at -O2 and with `-funroll-loops`:
  - 8 independent chains of double multiply-adds: 1.668 and 1.251 clocks a multiply-add, 3.83 and 5.10 GFLOPS, 1.33
    times as fast. Unrolled 4 times, the 8 chains take 10 clocks, so a dependent multiply-add takes 10; at -O2 the
    loop's count, compare and branch add 3.3 clocks to every 8.
  - FNV-1a over bytes, one chain of multiplies: 16.0 and 14.1 clocks a byte, 1.14 times.
  - A word copy: 7.52 and 6.30 clocks a word, 1.19 times at best and 1.07 at the median.
  - MurmurHash3's finalizer over keys: 41.7 and 40.1 clocks a key, 1.04 times.
  - A multiply-add over float arrays, `out[i] = a * x[i] + y[i]`, which -O2 already unrolls twice: 13.8 and 14.9 clocks
    a result, 0.92 times.
  - A 4x4 matrix times vectors: 46.8 and 49.5 clocks a vertex, 0.95 times.

  Each loop's results were the same both ways. In the two float loops that lose, each result is stored through a
  pointer that may alias the next iteration's loads, so GCC can't move those loads above the store, and unrolled
  iterations still wait on each other's 10-clock multiply-adds.
- **Dusklight's logo shot**, from the diagnostics build (`dusklight_diag_o2.log` and `dusklight_diag_unroll.log`, each
  with an `_again` run; means over phases 0 to 8, the same still shot):
  - The FIFO worker took 11.6 ms a frame at -O2, both runs, and 10.3 unrolled, both runs.
  - The render worker took 11.6 ms at -O2 and 14.2 unrolled. Its own work, besides the replay and present, went from
    2.0 ms to 4.7; the replay's CPU work, without its wait for a resolve rectangle, stayed at 0.6 ms.
  - The GPU took 14.0 ms from submit, and 14.1 unrolled; in phase 0, nothing skipped, 20.1 and 20.3 ms, and 20.4 and
    20.5.
  - The game thread never waited on Aurora either way, and the shot's last frame drew the same pixel for pixel.
- **The title scene** (`dusklight_o2.log`, `dusklight_unroll.log`) ran at 21.8, 29.8, 29.0, 30.0, 29.9 and 29.9 fps at
  -O2 and 21.7, 30.0, 28.9, 30.0, 29.9 and 29.8 unrolled; the GPU holds it near 30 either way. It ended with 122 MB free
  at -O2 and 106 unrolled: the image 3 MB larger, 9280 pages from 8496, and newlib's heap holding 257 MB in use, from
  242. The diagnostics runs ended with 119 and 116 MB free, 242 MB in use, against 101 and 104, 252 MB in use.
- **Where the difference comes from:** the diagnostics build relinked from both builds, some libraries from one and the
  rest from the other (`diagnostic/relink.sh`). With the game's own objects unrolled and every library at -O2
  (`dusklight_diag_unroll_game_only.log`), it ran as -O2 did: the FIFO worker 11.6 ms, the render worker's own work
  2.0, 242 MB in use; and so with only xsdk and vulkan4xenon unrolled (`dusklight_diag_unroll_sdk_only.log`): 11.5
  ms, 2.1 and 242 MB. With only the xxhash library unrolled (`dusklight_diag_unroll_xxhash_only.log`), it ran as the
  unrolled build did: 10.0 ms, 4.4 and 252 MB; so it did with abseil and xxhash unrolled
  (`dusklight_diag_unroll_abseil_xxhash_only.log`), and with everything unrolled but Aurora's own libraries
  (`dusklight_diag_unroll_aurora_o2.log`). Aurora hashes vertex and storage data, pipelines and bind groups with
  xxhash's XXH3 (aurora-xenon:lib/gfx/hash.hpp:18, lib/gfx/recording.cpp:894, 952). Its hashes are right unrolled: a
  title hashing the same data through each build's library logged what xxhash on the PC does (`xxh_check_o2.log`,
  `xxh_check_unroll.log`, `xxh_check_host.log`; `diagnostic/xxh_check.c`). Why its unrolled code makes the render
  worker slower and the heap fuller isn't known.
- **vkbench** (`vkbench_o2.log`, `vkbench_unroll.log`) passed 14 of 14 both ways. Unrolled, xsdk's scenes took 6 to 7%
  less CPU time a frame (draws_4000 2418 us to 2257) and vulkan4xenon's 8 to 10% less (draws_4000 5266 us to 4751,
  recording 1168 to 1094 and the replay 4102 to 3656), but its uniforms_1000 3% more (708 to 729).
- **Code** (`sizes.txt`): unrolled, Dusklight's text grew 12.3%, from 26.07 MB to 29.27 MB, and its .xex from 34.8 MB to
  38.0 MB; xsdk_test's text grew 3.1%, vulkan4xenon_test's 13.3% and vkbench's 12.3%. RmlUi grew most, by 630 KB, then
  zstd by 398 KB. The instructions Xenia skips (`tools/xenia_scan.py`) went from 539 to 558 in Dusklight and from 36 to
  50 in xsdk_test.

So the toolchain keeps GCC's -O2, and tools/toolchain/build.sh doesn't change: unrolled, Dusklight's render worker
took 2.6 ms more a frame, more than its FIFO worker saved, and it had 16 MB less free, for code 12% larger. Unrolling
paid in xsdk's and vulkan4xenon's own code, 6 to 10% of vkbench's CPU time with nothing lost in Dusklight, but not as
the default for everything a title builds.

With that, milestone 35 is done: the console's numbers keep loop unrolling at GCC's -O2 default.

## Counted loops end in bdnz, milestone 52 (2026-10-19)

With the spec's `-mpowerpc64`, GCC 15's `rs6000_preferred_doloop_mode` gave a counted loop's counter the word mode, 64
bits, which `doloop_end` refuses for 32-bit code (gcc/config/rs6000/rs6000.md:13686-13696; gcc/loop-doloop.cc:756-778),
so every counted loop ended in `addi`, `cmpdi` and `bne` instead of `bdnz`. gcc-xsdk.patch makes it the pointer mode.
Logs: `results/2026-10-19-milestone-52/`.
- **A title runs in 32-bit mode:** `probe_ctr` read MSR 0x9030, SF clear, and `bdnz` counted only CTR's low word,
  3 passes from 0xFFFFFFFF00000003 as from 3. So a counter moved to CTR from a 32-bit value is safe whatever its high
  word holds.
- **What it changed:** xsdk_test's loops ending in `cmpdi` went from 234 to 6, Dusklight's from 4,724 to 1,147 (SDL3,
  prebuilt with the old toolchain, holds 1,111), and code got slightly smaller. Of probe_unroll's loops typical of game
  code, 8 multiply-add chains ran 6% faster and a word copy 5%, a 4x4 matrix times vectors 3% slower, the rest within
  1%. Dusklight's CPU frame didn't change: its hot loops aren't counted loops of this kind.
- **Every title passed as before** with the new toolchain: xsdk_test, vulkan4xenon_test and vkbench.
- **Unrolling, measured again,** libxsdk and libvulkan4xenon alone with `-funroll-loops`: vkbench's CPU 0 to 5% less,
  Dusklight's the same, libxsdk's code a quarter larger and tools/xenia_scan.py's count in it from 2 to 44 (`rldic`,
  which Xenia skips). It stays off, as milestone 35 left it.
- **What an atomic costs** (`probe_atomics`), one thread: a relaxed `__atomic_fetch_add` 54.7 ns, acquire or release
  69.5, acq_rel 84.7, seq_cst 124.5; `sync` alone 53 ns, `lwsync` and `isync` 12. C++'s `operator++` on an atomic and
  `__sync_*` are seq_cst, so a counter that needs no ordering costs less than half as much asked for as relaxed. Two
  threads on one core contending: 146 to 173 ns relaxed, 285 seq_cst.

## Byte-reversed loads and stores cost what plain ones do (2026-10-23)

For a JIT running little-endian guest code on this big-endian host, `tests/probe_byterev.c` timed each byte-reversed load
and store beside its plain indexed form on hardware thread 0, its sibling idle: nine runs of about 40 ms each, each run
checking the bytes it moved (log: `results/2026-10-23-byterev/byterev.log`; with nine of its kernels broken on
purpose, exactly their checks failed, `byterev_break.log`). CPU clocks an operation, the median:
- **Integer loads:** `lhzx`, `lhbrx`, `lwzx`, `lwbrx`, `ldx` and `ldbrx` 1.6 each, eight independent a pass, as eight
  independent `add`s take. Chained, each load giving the next one's offset, `lwzx`, `lwbrx`, `ldx` and `ldbrx` 5.0 each.
- **Integer stores:** every form 16.3, `sthbrx`, `stwbrx` and `stdbrx` included. That's this kernel's bound, the same
  eight cache lines stored again each pass, not a store's usual cost.
- **A store then a load of the same word:** 48.1 a pair, whether either reverses bytes or not.
- **Into and out of the FPRs,** which have no byte-reversed load or store, so the value goes through a GPR and memory:
  - `lwbrx; stw; lfs` 34.8 against `lfsx`'s 3.3, and `ldbrx; std; lfd` 34.8 against `lfdx`'s 3.3.
  - `stfs; lwz; stwbrx` and `stfd; ld; stdbrx` 67.4 each, against `stfsx`'s and `stfdx`'s 16.3.
  - Chained, the reversing hop added 50 clocks: 124.2 against 74.3, for floats and doubles alike.
- **VMX:** `lvx` 3.3 alone, and 3.2 followed by a `vperm` that reverses each word or the whole vector. `stvx` took 16.3
  with or without a `vperm` before it.
- **The sibling:** a spinner of adds on hardware thread 1 counted 254 million passes a second while the main thread
  slept, and 177 million beside the main thread's adds, its `lwzx` loads and its `lwbrx` loads alike. The byte-reversed
  loads hold the other hardware thread up no more than plain ones.
- **`ldbrx` and `stdbrx` run,** as Xenia has them for 360 code (xenia:src/xenia/cpu/ppc/ppc_emit_memory.cc:640-690).
- **Calibration:** a chain of dependent adds took 2.0 clocks an add, eight independent ones 1.6.

So a JIT reaches little-endian guest memory through the byte-reversed forms at no cost for integers. A guest float
pays the trip between a GPR and an FPR through memory, about 31 clocks a load and 51 a store, while VMX reverses bytes
for nothing.
