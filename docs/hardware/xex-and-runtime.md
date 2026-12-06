# Hardware results: The XEX and the runtime

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## XEX loading (2026-10-09)

Launched from Aurora, logs read through xbWatson and `xsdk.log`.

- **Accepted:** an unsigned, unencrypted XEX2 in retail format with BASIC compression (one raw block), written by
  `elf2xex`. A copy re-packed by XexTool as devkit, encrypted and uncompressed also runs.
- **Refused:** every earlier build. Their import thunks had zero in word 1. The working builds differ in four ways at
  once, so which one the loader needed isn't isolated:
  - thunks hold `01LLOOOO 02LLOOOO mtctr r11 bctr` and are 16-byte aligned;
  - import slots are in read-only data;
  - the imports claim 2.0.21256.0 with minimum 2.0.1861.0 (it was 2.0.17559.0 for both);
  - there's no default heap size header.
- **The working layout** matches an XDK-built homebrew title that runs on the same console.
  - Its import library IDs are `0xFCA15C76` for xam.xex and `0x45DC17E0` for xboxkrnl.exe.
  - It has one page descriptor per 64 KB page.
  - Its import libraries header ends the XEX headers.

## XEX checks the kernel enforces (2026-10-09)

`tests/xex_checks.py` copies the working title with one digest broken by a single flipped byte:

| Broken digest | Result |
|---|---|
| Header digest (security info +0x164) | Launches and passes every test, so not enforced |
| Page digest (a byte nothing reads, in page 0) | Launches and passes every test, so not enforced |
| Import table digest (security info +0x12C) | Refused, so enforced |

An xbWatson minidump's system information reports build 21256, but XAM's D3D hang report on the same console says
kernel 17559 (both 2026-10-10), so which number is the kernel's isn't settled. The minidump's module list names the
kernel `xboxkrnld.exe` and XAM `xamd.dll`, with `Xbdm.xex` loaded. The patch set isn't recorded; another patch set may
differ.

## Runtime (2026-10-09)

The test title (`tests/main.c`) ran and logged:

- `game:` with root `OB_DOS_DEVICES` resolves to the folder the title was launched from, and it's writable.
- Read-only data, initialised data and zeroed data are loaded and laid out as linked. Data is writable.
- Kernel calls from GCC's 32-bit code work through `tools/gen_imports.py` stubs:
  - `NtCreateFile`, which takes 9 arguments, so arguments past the eighth reach the kernel from `r1+0x54`;
  - `NtWriteFile`;
  - `NtClose`;
  - `NtAllocateVirtualMemory`, which newlib's `malloc` reaches through `sbrk`;
  - the variadic `DbgPrint`.
- newlib's printf formats correctly. The two stray NUL bytes per conversion seen in Xenia come from Xenia skipping
  `mcrf`.
- `XamLoaderTerminateTitle` returns to the dashboard and doesn't come back.

## Runtime, milestone 2 (2026-10-09)

The test title passed all 12 checks on the console:

- **Threads.** `ExCreateThread` with an XAPI startup routine calls it with the start address and context, as in
  Xenia (xthread.cc:518-521). `ExTerminateThread` ends the thread, and `NtWaitForSingleObjectEx` on its handle
  returns.
- **Synchronisation.** Two semaphores and a synchronization event hand 100 items from one thread to another (sum 5050).
  Two threads log through the critical-section-guarded log without corrupting it.
- **Files through newlib.** `fopen`, `fputs`, `fgets`, `fseek`, `ftell` and append mode work on
  `game:\xsdk_file_test.txt` through the SDK's `open`, `read`, `write`, `lseek` and `fstat`.
- **Controller.** `XamInputGetState(0, 0, &state)` returns live state:
  - the packet number advances only when the state changes;
  - sticks are signed 16-bit over the full range;
  - triggers run 0-255;
  - buttons are a bit mask, for example `0x0200` and `0xA200`.
- **Audio.**
  - The render driver calls the client callback 376 times in 2000 ms. That's one call per 256-sample frame at
    48 kHz, matching Xenia's frame size and rate.
  - The callback may call `XAudioSubmitRenderDriverFrame` itself.
  - `MmAllocatePhysicalMemoryEx` returns usable memory for the frame.
  - The frame layout plays as intended. Checked by ear on a stereo TV with `audio_check.xex`:
    - channel 0 sounds from the left speaker only, channel 1 from the right only;
    - the centre and back channels sound as a stereo downmix allows;
    - a 750 Hz tone sounds an octave above 375 Hz.
    So frames are 6 channels of big-endian floats, channel after channel, in Xenia's 5.1 order (front left, front
    right, centre, LFE, back left, back right).

## C++23 runtime, milestone 3 (2026-10-10)

The test title, built with the GCC 15 toolchain, passed all 30 checks on the console; the log is in
`results/2026-10-10-milestone-3/xsdk.log`.

- **Start-up.** A static constructor in `.init_array` runs before `main`. 64-byte, 16-byte and page-aligned
  allocations come back aligned.
- **Threads.** Two `std::jthread`s rally 100 times each through a `std::mutex` and a `std::condition_variable`, and see
  their own `thread_local` values (emulated TLS on `KeTlsAlloc`/`KeTlsGetValue`/`KeTlsSetValue`).
- **Atomics.** Four threads counting 10,000 times each give exact 32-bit and 64-bit totals, so the inline
  `lwarx`/`stwcx.` and `ldarx`/`stdcx.` loops work. Over a 200 ms `std::atomic::wait` the waiter yielded 16 times and
  blocked once, so it sleeps.
- **Time.** A 250 ms `sleep_for` measured 249 ms and 250 ms on `steady_clock` in two runs. That was too coarse to show
  that `KeQueryPerformanceFrequency` overstates the time base's rate by 0.25%, nor that the sleep can end early (see
  "The time base runs at 49.875 MHz (2026-10-11)"). `system_clock` reads the right date from `KeQuerySystemTime`.
- **File system.** `std::filesystem` creates, lists and removes a directory under `game:`:
  - `NtCreateFile` with `FILE_CREATE` and `FILE_DIRECTORY_FILE` creates it;
  - `NtQueryDirectoryFile`, given the pattern `*` on the first call and none after, lists it;
  - `NtSetInformationFile` with `FileDispositionInformation`, then `NtClose`, deletes the file and then the empty
    directory. Xenia ignores this, so the console is the first proof.
- **Formatting.** `std::format`, `std::expected` and `std::println` work; `println` reaches the log through stdout.
- **Exceptions.** A throw is caught, an `exception_ptr` from another `std::jthread` rethrows, and `dynamic_cast` and
  `typeid` work. Before the unwinder register-size fix in `tools/toolchain/gcc-xsdk.patch`, the first throw ended in
  an access violation at a stack address, 0x7010FA4C, repeated as first-chance exceptions in xbWatson.

The rule that every `lwarx` pairs with a `stwcx.` (`tools/toolchain/gcc-xsdk.patch`) isn't observable in this run and
stays unverified.

## Logs cut off at the previous run's length (2026-10-10)

Four logs came back cut off mid-line, each at exactly the length of the run before it: 2050 bytes after a 2050-byte
log, 1454 after 1454, 962 after 962, and 1002 after 1002. Calling `NtFlushBuffersFile` after every line didn't change
that, so it was reverted. A shorter log always came back whole, which fits the FTP transfer reusing the old file's size
rather than the console's file system; that's unconfirmed. xbWatson's copy of a log is complete.

## The time base runs at 49.875 MHz (2026-10-11)

SDL's check title (`test/xsdk/sdl_check.c` in the SDL fork; logs: `results/2026-10-11-sdl-check/xsdk.log`, then
`results/2026-10-11-sdl-check-2/xsdk.log`) found three things wrong with the SDK's clocks:
- **`CLOCK_MONOTONIC_RAW` was refused.** SDL's timer reads it wherever the C library defines it, and fell back to
  `gettimeofday`, the kernel's system time: `SDL_Delay(100)` took 101000 us and `SDL_DelayPrecise(16 ms)` 16000 us,
  whole milliseconds, and every check passed. The SDK now reads the raw clock from the time base, and the title checks
  that SDL's clock steps finer than 0.1 ms.
- **The time base runs 0.25% slower than the kernel reports.** Read from the time base, the second run's
  `SDL_Delay(100)` took 99774 us. `KeQueryPerformanceFrequency` gives 50000000 Hz
  (`results/2026-10-10-probe-vblank/xsdk.log`), and at that rate the 60 Hz vblank there lasts 16624 us (930 + 15694),
  and vkbench's frames, 20 scenes of 600 paced to it, 16625 to 16627 us
  (vulkan4xenon:results/2026-10-11-milestone-8-reverted/vkbench_summary.csv). 16667 us times 49.875/50 is 16625 us:
  the time base runs at the CPU's 3192 MHz over 64, as libxenon has it (libxenon:libxenon/drivers/ppc/timebase.h:6),
  while the display and the kernel's sleeps keep true time. The SDK's monotonic clocks now count at 49875000 Hz. Times
  logged before read 0.25% short: those 16625 us frames are 16667 us. Xenia runs its time base at the 50 MHz the kernel
  reports (xenia:src/xenia/emulator.cc:151), so there the clocks run 0.25% fast, and the check that they keep the
  kernel's time fails.
- **The kernel's sleep ends early.** At the true rate, the 250 ms `sleep_for` of earlier runs, logged as 248 to 250 ms
  (248 in `results/2026-10-10-milestone-12/xsdk.log`, 249 or 250 in most), took 248.6 to 251.6 ms: a relative
  `KeDelayExecutionThread` can end up to 1.4 ms before the time asked for, which fits a wait counted from the kernel's
  last clock tick. `nanosleep`, and so `sleep_for` and `SDL_Delay`, now waits again until `CLOCK_MONOTONIC` passes its
  deadline.

## SDL's drivers and the fixed clocks on the console (2026-10-11)

`sdl_check.xex` from the SDL fork at `3d6afe95b` and `build/xsdk_test.xex`, both on the SDK at `ac1747b` (logs:
`results/2026-10-11-sdl-check-3/xsdk.log` and `results/2026-10-11-clocks/xsdk_test.log`): all 16 and all 215 checks
passed, and both titles exited with status 0.
- **SDL:** the platform reads "Xbox 360". `game:\` is the base path, and `game:\xsdk\sdl_check\` was made and a file
  written there read back. A thread ran. The controller showed up as an Xbox 360 controller, its buttons and sticks
  read, and both motors rumbled. Audio opened at 6 channels of big-endian floats at 48 kHz and played a 750 Hz tone.
- **The clocks:** `CLOCK_MONOTONIC` kept the kernel's system time to 7 ppm over 252 ms, where it was 2500 ppm off, and
  the system time stepped 1 ms at a time. Twenty 2 ms `nanosleep`s took 2.05 to 3.00 ms, none early, and
  `SDL_Delay(100)` 100016 us, with SDL's clock stepping 221 ns. Over the 2000 ms tone SDL pulled exactly 96000 frames,
  where it pulled 95744 while the clock ran slow.
- **Rumble:** `XamInputSetState` ran controller 1's motors at half strength for 500 ms and stopped them.
- **Pacing's** longest wait for a buffer reads 17995 us where it read 17949 us: the same wait, at the true rate.

## Each title's log is named after its .xex (2026-10-12)

xsdk names a title's log after the `.xex` the loader started (xsdk `7b23184`), from the path the kernel leaves in
`ExLoadedImageName`, xboxkrnl's export 0x1AF (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_module.cc:177-185). On the
console it held the path the title was launched from: `\Device\Harddisk0\Partition1\XSDK\xsdk_test.xex` and
`\Device\Harddisk0\Partition1\dusklight\dusklight.xex`, so the logs came out as `game:\xsdk_test.log` and
`game:\dusklight.log` (`results/2026-10-12-milestone-24/`).

## The log, read while it's open, milestone 27 (2026-10-13)

xsdk opened a title's log with no share access, and on the console a second open of it, for reading while the title
ran, failed with error 5, access denied. Opened shared for reading (src/log.c), it can be followed as the title writes
it. Xenia ignores share access (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_io.cc:102-145), so only the console tells the
two apart. Logs: `results/2026-10-13-milestone-27/`.
- **xsdk_test passed 255 of 255** (`xsdk_test.log`). It opened its own log for reading while it was open, status 0,
  and read its first line's "log: ".
- **Broken on purpose,** with the log opened unshared, the second open failed with 0xC0000043, a sharing violation, and
  that check failed (`xsdk_test_log_unshared.log`). The controller was disconnected for that run, so its two checks
  failed as well: `XamInputGetState` returned 0x48F, device not connected.
- **vulkan4xenon_test** passed 72 of 72 and **vkbench** 14 of 14.

With that, milestone 27 is done: a title's log can be read while the title runs, and every title built with it passes
on the console.

## The log's file grows a unit at a time, milestone 61 (2026-10-25)

The log writes each line to its file as it's logged, from the thread that logs (src/log.c). In a 16-minute Starship
play, the game's drawing stalled 358, 368 and 361 ms as the file grew past 16, 48 and 64 KB, each time on a line the
game's own thread wrote (`results/2026-10-25-milestone-61/starship_hiccups_assets_on_disk.log`). The 80 KB
boundary, written from the same thread, didn't stall; the 32 KB one was written by a loading thread.

`tests/probe_file_growth.c` writes files in game: as the log makes its own, 512 bytes at a time
(`probe_file_growth_1.log` to `_4.log`):
- **The disk's unit is 16 KB:** 8,581,979 of its 9,453,636 units were free.
- **A write took about 0.5 ms;** 512 KB took 0.49 to 0.54 s. Writing as fast as it could, a write stalled 11 to 76 ms
  once or twice in each 512 KB, at no boundary in particular.
- **Growth itself cost little on a quiet disk:** after 10 s idle, the write that starts a unit took 0.54 to 0.58 ms in
  7 of 9 tries, 5.2 and 47 ms in the others, while a write inside a unit took 0.35 to 0.52 ms but 6.6 and 40.5 ms
  once each. The probe didn't make the 360 ms stalls.
- **Room reserved by NtCreateFile's allocation size is kept,** whether the file is new or made over an old one: with
  1 MB reserved, every write that started a unit took 0.34 to 0.39 ms but two, 58 and 19 ms. The kernel takes the
  room's 64 units when the file is made and still holds them after it closes, with 48 KB written; making it again over
  the old one frees them.

So the log reserves 1 MB when it's made. In the next play, of the same two levels and the map, the log grew past nine
boundaries, 16 to 144 KB, and no update stalled as before: the longest in a window with a boundary was 70 ms, at a
level's end, where the game draws at 20 and the earlier play took 68 ms with no boundary near
(`starship_hiccups_assets_in_memory.log`).
