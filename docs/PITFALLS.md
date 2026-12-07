# Pitfalls

What breaks a title on the console and not on a PC, or not in Xenia. Each gives what it looks like, what to do, and
where the evidence is; docs/HARDWARE.md is cited by section.

## Big-endian data

- **Looks like:** numbers, colours and coordinates from files or tables made on a PC come out scrambled.
- **Do:** read and write PC data a byte at a time or swap it (`__builtin_bswap16`, `32`, `64`); data the console
  writes for itself needs nothing. Code with a byte-order switch is built big-endian, and its swaps checked: a port's
  swap that runs whatever the host is turns the console's data around.
- **Evidence:** the `.xex` is PowerPC big-endian, machine 0x01F2 (SCOPE.md, section 2.2); the GPU takes big-endian
  words as the CPU wrote them ("Constants loaded from memory go in groups of 4 too"), and audio big-endian floats
  ("Runtime, milestone 2"); Dusklight's swaps that ran on any host (vulkan4xenon:docs/ROADMAP.md, "Milestone 9:
  Dusklight on Aurora's null backend").

## Plain stores to GPU memory

- **Looks like:** the title dies at a 64-bit store (`std`) into memory from `xsdk_gpu_alloc`, and its log just stops.
- **Do:** write GPU memory through `volatile uint32_t *` stores, a word at a time, as the samples do, or copy into it
  with `memcpy`, xsdk's, which keeps to the stores it takes. GCC merges plain stores into 64-bit ones, and one that
  isn't 8-byte aligned faults in write-combined memory. VMX `vec_st` to an address checked 16-byte aligned is fine.
- **Evidence:** "A ring without VdInitializeEngines"; "Copies into write-combined and cached memory"; "The SDK's
  memcpy, milestone 20".

## Writes the GPU doesn't see

- **Looks like:** a draw shows what the memory held before: last time's vertices or colours, now and then.
- **Do:** after the CPU writes vertices, indices or texels, `xsdk_texture_upload`'s included, call
  `xsdk_gpu_invalidate` over them before the draws that read them; and don't rewrite memory a queued draw may still
  read, waiting for its fence first, as samples/triangle does.
- **Evidence:** "The pacing modes pace, but small vertex invalidates don't take"; "Fewer dwords a draw, milestone 19".

## Constants in groups of four

- **Looks like:** the GPU hangs at the first draw: `xsdk_gpu_wait` and `xsdk_present_begin` return 0xC00000B5,
  `STATUS_IO_TIMEOUT`, and the screen stops.
- **Do:** set float constants through `xsdk_gpu_set_vertex_constants` and `xsdk_gpu_set_pixel_constants`, which write
  whole groups of 4. Constants the GPU loads from memory (`xsdk_gpu_load_*_constants`) go in whole groups of 4, from a
  multiple of 4, from 64-byte aligned memory, and a group loaded isn't also set. Pixel constants 252 to 255 are xsdk's.
- **Evidence:** "Shader constants: partial writes hang the GPU, libxenon's whole blocks don't"; "Float constants go in
  groups of 4"; "Constants loaded from memory go in groups of 4 too"; `include/xsdk/gpu.h`.

## 64 KiB GPU allocations

- **Looks like:** GPU memory runs out long before the sizes asked for add up to it.
- **Do:** each `xsdk_gpu_alloc` takes whole 64 KiB pages, so allocate a few large blocks and place small buffers in
  them; shaders' microcode already shares pages. A block starts on a 64 KiB page; start each vertex stream and index
  list in it on 4 bytes, each texture on 4 KB and constants the GPU loads on 64 bytes. A vertex stream at an address
  off 4 bytes is read, without a word, from the dword below it. docs/GUIDE.md, "Memory the GPU reads", has the rules.
- **Evidence:** src/gpu.c, `allocate`; "Shaders' microcode in shared pages, milestone 25", where 201 shaders took
  3,216 of the kernel's 4 KB pages at an allocation each, and 16 sharing them; TODO.md, "Small GPU allocations other
  than shaders"; for the boundaries, xenia:src/xenia/gpu/xenos.h:1113-1134 and "Indexed draws and topologies,
  milestone 12".

## A mutex locked after it's freed

- **Looks like:** with a title built before milestone 79's toolchain, a crash some time later in `free` or `malloc`
  (`_free_r`), far from the bug. Since milestone 79 the critical section lives in the mutex itself, so locking a mutex
  whose memory was freed touches dead memory only, as on a PC; it is still a bug.
- **Do:** destroy a mutex, and free the memory holding it, only once no thread can lock it again: join or wake and
  stop the threads first. The linker refuses an object built before the milestone (`EF_PPC_XSDK_ABI2`), so a rebuilt
  title has the new mutex.
- **Evidence:** "Dusklight runs the title scene" (the old behaviour); docs/scope/79-cpp-library.md; xsdk_test's
  `library:` mutex checks (10,000 `std::mutex` leave the heap whole, zeroed memory is a mutex).

## Sleeps that take twice as long

- **Looks like:** a loop paced with 1 ms sleeps runs at half the speed meant; short timeouts last longer.
- **Do:** a sleep takes up to a millisecond more than asked: 1 ms took 1.84 to 2.00 ms, and 2 ms 2.05 to 3.00 ms.
  Pace frames with `xsdk_present_begin`, wait for the GPU with fences, and keep sleeps for waits where a millisecond
  more doesn't matter. `xsdk_gpu_set_wait_spin` has fence waits spin instead.
- **Evidence:** "Sleeps, write speeds, and a set-up that wouldn't run from a cached stream"; "SDL's drivers and the
  fixed clocks on the console"; "Fence waits, and drawing after a resolve, milestone 34".

## Threads that don't run in parallel

- **Looks like:** more threads make nothing faster: two busy ones each get about half as far as one alone would, six
  about a fifth.
- **Do:** place the threads that should run beside each other, with `xsdk_thread_create_on`, `xsdk_thread_move` or
  `xsdk_thread_place`. `pthread_create`, `std::thread` and `xsdk_thread_create` start one on its creator's hardware
  thread, so all of a title's share the main thread's until placed. docs/GUIDE.md, "Threads and where they run".
- **Evidence:** "Threads on all six hardware threads, milestone 26".

## Open files and removing or renaming them

- **Looks like:** removing or renaming a file or folder another handle holds open fails, `EBUSY` from the kernel's
  0xC0000043, a sharing violation, when that handle was opened without delete sharing (another title's, the
  dashboard's, or a raw `NtCreateFile` with `FILE_SHARE_READ | FILE_SHARE_WRITE`). A file xsdk opens is shared for
  read, write and delete, so an xsdk title can remove or rename what it has open, and `std::filesystem::remove_all`
  works on nested folders (milestone 79 step 3). Xenia allows all of it whatever the share flags are.

  A delete that does go through leaves the name: the file stays in its folder, listed and openable, until its last
  handle closes, so a loop that lists a folder and deletes what it finds never ends. xsdk's `unlink` and `unlinkat`
  move such a file into `.xsdk_trash/` at the root of its drive, where it goes at the last close.
- **Do:** open with `FILE_SHARE_DELETE` on every handle that may meet a removal, and let both sides share it: the
  delete needs it on the existing handle and on the one that deletes. Otherwise close a file or folder before removing or
  renaming it. A title that deletes with `NtSetInformationFile` itself has to close the file's handles, or move the file
  away, before the name is gone. `.xsdk_trash/` stays once made, and after a crash or a reset so does what was in it;
  nothing cleans them up. A move that fails is logged and leaves the file where it was.
- **Evidence:** results/2026-12-06-milestone-79-step-3-probe/ (the `remove_open` rows on `hdd:` and `usb0:`: a second
  open without delete sharing 0xC0000043; with it, delete and rename go through while both handles are open);
  "The log, read while it's open, milestone 27"; tests/test_remove_open.c. For the name that stays,
  docs/scope/79-findings.md, F27, and results/2026-12-07-milestone-79-library-checks/ (`cpp_files-1`: 128,000
  `unlinkat` calls on one file in 5 s; `cpp_files-3`: `remove_all` returns).

## Absolute POSIX paths

- **Looks like:** `/data/level1.bin` isn't found, though `data/level1.bin` sits beside the `.xex`.
- **Do:** use paths relative to the title's folder, `game:\`, which is the current directory at start, or name the
  drive, `game:/data/level1.bin`. A path starting with `/` goes to the kernel as a device path, such as
  `\Device\Harddisk0\Partition1\...`.
- **Evidence:** src/path.c; docs/PARITY.md, "Files, drives and storage".

## xost's GLSL subset

- **Looks like:** the build stops with `xost didn't compile it (refused): ...`, or worse, a shader that builds gives
  wrong values: `sin` and `cos` far from -pi to pi, `atan` past -1 to 1, integer division of negative numbers, and
  `mod` at some exact multiples, such as `mod(3.0, 3.0)` giving 3.
- **Do:** keep to what xost lowers: no bitwise operations or `switch` cases falling through; angles reduced to -pi to
  pi first; loops with at most 255 passes; at most 64 registers a shader. docs/GUIDE.md, "Shaders and their constants",
  says what else the build takes.
- **Evidence:** xenos-toolchain/docs/xsc.md, "Approximate builtins", "Register budget" and "Not yet / out of scope".

## Floats at unaligned addresses

- **Looks like:** an alignment exception at `lfs` or `lfd` reading a float out of a packed struct or a byte stream.
- **Do:** nothing, built with xsdk's GCC: it moves floats through integer registers where it can't tell they're
  aligned. Code built by another compiler, or assembly, must keep float loads aligned.
- **Evidence:** "Dusklight runs the title scene"; "Floats at any address, milestone 23".

## Colours in an enum

- **Looks like:** a check that can't fail, or geometry thrown off screen, where a negated or subtracted size meets a
  float: `-CELL_HEIGHT / 360.0f` comes out about 1.2e7.
- **Do:** keep 32-bit colours and other values past INT_MAX out of an enum of sizes, as `static const uint32_t`. GCC
  gives an enum holding such a value an unsigned type, every constant in it with it, so a negated member wraps.
- **Evidence:** results/2026-10-20-milestone-50/README.md, "The skin check was blind, and is fixed".

## Data held in LR

- **Looks like:** a 64-bit value comes back with its high word zeroed, about once a millisecond.
- **Do:** nothing, built with xsdk's GCC, which keeps LR to 32-bit values; assembly mustn't park data in LR.
- **Evidence:** "The console keeps only LR's low word across an interrupt".

## Record forms on 64-bit values

- **Looks like:** a test of a 64-bit value goes wrong from 2^31 up: a `long long` of 0x90000000 counts as negative and
  one of 0x100000000 as zero, so `truncate` refused a length of 2.25 GiB with `EINVAL`.
- **Do:** nothing, built with xsdk's GCC since milestone 79's record-form fix. Rebuild whatever was built before it,
  libraries and ports included: the ABI didn't change, so the linker takes an old object without a word. Assembly mustn't
  branch on the CR0 of a record form (`mr.`, `or.`, `add.`, `rldicl.` and the rest) for a 64-bit value, as it comes from
  the low 32 bits; compare with `cmpdi` or `cmpldi`.
- **Evidence:** docs/scope/79-findings.md, F26; results/2026-12-07-milestone-79-library-checks/ (`cpp_files-2`: `or.`
  measured; `library_breaks-5`: the check fails with a record form put back by hand); tests/test_cpp_library.cpp.

## Stack overflows

- **Looks like:** the console hangs and needs restarting; the log just stops.
- **Do:** keep big arrays off the stack, `static` or on the heap; the main thread and others get 1 MB unless they ask
  for more.
- **Evidence:** "How the kernel hands a title its faults, milestone 40's probe"; "The kernel's calls into a title
  keep its registers" and "What the kernel leaves a title", for the 1 MB.

## Ending under the Guide

- **Looks like:** a title that ends by itself while the Guide is open hangs as it ends.
- **Do:** end on a button the title reads, as the samples end on Back, which XAM keeps from the title while the Guide
  is open. Leaving through the Guide's Xbox Home is fine.
- **Evidence:** "The Guide, milestone 37"; TODO.md, "The Guide, beyond milestone 37".

## Xenia's differences

- **Looks like:** a check that passes in Xenia fails on the console, or the other way round.
- **Do:** take Xenia as a crash and smoke check only, and the console's log as the answer. docs/GETTING_STARTED.md,
  "Xenia, as a smoke check", lists what Xenia gets wrong, among them the instructions it skips without a word, which
  each build's `xenia_scan` lines name by function.
- **Evidence:** CODE_GUIDELINES.md, section 12, and the Xenia sources each item there names.
