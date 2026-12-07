# Hardware results: Ports: Fast3D and Starship

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Vertices written after an invalidate, milestone 61 (2026-10-22)

Fast3D on xsdk writes each batch's vertices into a ring of write-combined memory and draws them from there
(lus:src/graphic/Fast3D/backends/gfx_xsdk.cpp). A segment of the ring is written again only once the fence after its
last use has passed. To save a cache invalidate a draw, one version invalidated a 512 KB segment's whole range once,
before the first draw that used it, and started each draw's vertices on a 4 KB page of its own; the CPU went on writing
later draws' pages while the GPU drew earlier ones. On the console, in Starship's intro, one run drew a large flat
polygon that isn't in the game across the hangar shot
(`results/2026-10-22-milestone-61/starship_ring_invalidate_once.png`), and one run with `xsdk_gpu_invalidate` of each
draw's own range before it drew the frame as the game does (`starship_ring_invalidate_each_draw.png`). That was taken
for the GPU reading past a draw's range, and the version was reverted.

It wasn't that. The polygon was a cached vertex pointer that Fast3D read back as an offset, which draws one in about
half of all runs whatever the invalidate (next section). With that fixed, four runs of the once-a-segment invalidate
drew Starship's intro at frames 2950, 3025, 3100 and 3175 and the hangar at 4800 as the per-draw invalidate does, pixel
for pixel (`starship_vertex_cache.txt`, `starship_ring_invalidate_once_marked.png`). So nothing here shows the GPU's
vertex fetch reading past a draw's range; four runs don't rule it out either.

## Cached vertex pointers below 1 MB, milestone 61 (2026-10-22)

xsdk's heap starts low: `sbrk` reserves it with `NtAllocateVirtualMemory` at an address the kernel picks, and on the
console that's 0x00070000 (`results/2026-10-20-milestone-49/dusklight.log`, "the heap may grow to 438 MB from
0x00070000"). So a pointer into the heap can be below 1 MB, and code that tells pointers from small numbers by size
can't.

libultraship's Fast3D does. A `G_VTX_OTR_HASH` command holds an offset into a vertex resource; the first time it runs,
the interpreter writes the vertices' address over the offset, and after that takes any value above 0xFFFFF for that
address (lus:src/graphic/Fast3D/interpreter.cpp, `gfx_vtx_hash_handler_custom`). A resource below 1 MB has its address
read back as an offset and added to the address again, every time the command runs, until the sum passes 1 MB; from
then on its vertices come from that address, which holds something else. Where resources land differs from run to run
with the order the loader's threads allocate in, so the same build drew Starship's intro right in one run and with
the team's limbs stretched across the corridor in the next. Of four runs, three had one to four vertex resources below
1 MB and each of those drew stray polygons; each stray pointer was its resource's address times two or three
(`results/2026-10-22-milestone-61/starship_vertex_cache.txt`, `starship_cached_pointer_low.png`).

libultraship-xenon marks the cached address with bit 0 of the command's first word, which the command never sets
(starship:tools/Torch/src/n64/gbi-otr.h:132-133; all 4662 in Starship's archive have it clear). In six runs, three
with vertex resources below 1 MB, every cached pointer lay inside its resource and every frame drew as the game does
(`starship_cached_pointer_marked.png`).

## Starship's audio follows its updates, milestone 61 (2026-10-25)

Starship makes its audio a frame a game update: after each update and its drawing, the game wakes its audio thread
and waits for it (starship:src/port/Game.cpp, `push_frame`; src/port/Engine.cpp, `HandleAudioThread`). An update makes
two audio frames of 528 or 560 samples at 32 kHz, 560 while the queue holds fewer than libultraship's 2480
(lus:src/audio/AudioPlayer.h:12), so 30 updates a second make what the console plays and fewer make less. The game
updates 30 times a second and, interpolating to 60, draws its display list twice an update
(starship:src/port/Engine.cpp, `ProcessGfxCommands`).

On the console, counting each audio frame the game queued and what the queue held before it, over 100 s from boot
(`results/2026-10-25-milestone-61/`; the counters, since taken out, are `starship_diagnostics_*.patch` there):
- **At 60**, the default the port came with, the scenes that drew under 60 made 25.6 to 28.9 updates a second, so
  28,294 to 31,307 samples a second of the 32,000 played, and the queue was empty before an audio frame up to 92
  times in 10 s; in the windows at 59.1 to 60 fps its lowest was 0 to 1429 samples (`starship_audio_at_60.log`).
  The player hears it crackle.
- **At 30**, the updates held 30.0 a second in every window without a scene load, and the queue was never empty in
  them (`starship_audio_at_30.log`; `starship_default_30.log` with 30 as starship-xenon's default and the player's
  settings untouched).
- **Loading** held one update 130 to 440 ms, in the game's own work (once 351 ms in its audio), in each window where
  the game loaded a scene's resources: its animation loader logged and 29 to 46 textures were new. The queue ran dry
  one to four times in each such window at either rate (`starship_update_parts_at_30.log`). An update otherwise took
  2.5 to 13.8 ms of the game's work, 16 to 26 ms drawing and presenting, the present's wait for the frame's time
  included, and 3.7 to 5.5 ms of audio, one after the other.

The texture uploads in the heavy scenes, 0.45 to 0.79 ms a frame, are textures the game invalidates every frame: about
90 of them missed Fast3D's cache once a frame each, with the cache never full and nothing evicted
(`starship_texture_cache_misses.log`).

## A Fast3D draw's parts, milestone 61 (2026-10-25)

gfx_xsdk's `DrawTriangles` timed a part at a time with the time base, over Starship's first 100 s from boot at the
game's own 30 fps (`results/2026-10-25-milestone-61/starship_draw_parts.log`; the timing, since taken out, cost about
0.01 us a draw). In the windows of 87 to 104 draws a frame, a draw took, in us:
- **0.33 to 0.37 binding textures:** 78 to 95 of a frame's draws bind a texture, as an N64 display list changes texture
  with each part of an object; a bind writes 7 dwords, the texture's fetch constants (src/gpu_draw.c,
  `xsdk_gpu_set_texture`).
- **0.35 to 0.42 on the block of constants:** building and comparing it every draw, and writing its 3 registers in 29
  to 44 of them, when a texture's size or filtering changes. Its sizes were converted from integers each draw, which
  the in-order core does through memory; kept as floats with each texture, the block took 0.27 to 0.33
  (`starship_draw_parts_sizes_as_floats.log`).
- **0.26 to 0.28 on the invalidate,** 11 dwords, a WAIT_REG_MEM among them, every draw (src/gpu_draw.c,
  `xsdk_gpu_invalidate`).
- **0.19 to 0.20 submitting:** the vertices' fetch constant and the draw, the GPU layer's own cost.
- **0.14 to 0.16 switching programs and 0.08 to 0.09 on state,** for the 7 or so of a frame's draws that change them.

A part costs about what it writes into the ring, about 25 to 50 ns a dword, not what it decides. Invalidating the
vertex ring once a segment as it's first written, with each draw's vertices on pages of their own (previous section's
argument), took 0.22 to 0.31 us off a draw and left GPU time where it was. Frames 600, 1800 and 2400 then came out
byte for byte the same as with the per-draw invalidate, in two runs; frame 1200 differed, by as much between two runs
of the same build, in a patch of the planet's glow (`starship_invalidate_captures.txt`).

With both, the build of record's costs (`starship_draw_costs_final.log`), at 30 fps, a frame of 33.3 ms:
- **A draw less its copy,** 1.18 to 1.35 us in the windows of 58 to 104 draws, and up to 3.6 us in the title's 6,
  as a frame's fixed calls are shared among fewer draws.
- **The copy** about 3.2 GB/s: 165 KB a frame in 0.052 ms.
- **The frame's shares:** the backend 0.13 to 0.24 ms, under 1%; Fast3D's interpreter with the backend, from
  `StartFrame` to `EndFrame`, 5.2 to 7.0 ms, 16 to 21%; the GPU 4.5 to 7.1 ms. The game's own work, its audio and the
  present's wait are the rest (previous sections).

## Corneria at the game's own 30, milestone 61 (2026-10-25)

Starship played from boot into Corneria by a script of buttons held over counted updates, read in its controller code
(`results/2026-10-25-milestone-61/starship_corneria_input_script.txt`; the reader, since taken out,
`starship_diagnostics_input_script.patch`): Start past the intro and the title, A on Main Game, Start past the prologue,
then A every 150 updates through the map, the briefing and the level, which fires. Nobody steers, so the Arwing flies
into the scenery and the level starts again from its checkpoint, twice, through the sea, the city and the pipeline
(`starship_corneria_frames.png`, updates 2600 to 6200).

At 30 fps, the default since this session (docs/scope/61-fast3d.md, Decisions, 10), every 10 s window from the level's
start, about update 2700, ran at 29.8 to 30.0 fps; the windows before it, the menus and the level's opening, at 29.7 to
30.0, but the first, at boot, at 25.6 (`starship_corneria_at_30.log`). A frame drew 50 to 199 draws; Fast3D's
interpreter with the backend took 3.8 to 12.0 ms of it and the GPU 3.9 to 9.8 ms.

## The map at 30: recording only what's replayed, milestone 61 (2026-10-25)

Starship records each frame's matrices for its frame interpolation, which draws frames between the game's
(starship:src/port/interpolation/FrameInterpolation.cpp; src/port/Engine.cpp, `ProcessGfxCommands`). At the game's
own 30 fps, xsdk's default (docs/scope/61-fast3d.md, Decisions, 10), nothing is drawn between, yet the recording was
made, and switched on again within the frame by each object that asks for it. On the map, a frame of about 410 draws,
the game's own work took 18.0 to 23.7 ms an update, and the map ran at 21.3 to 25.6 fps in all 27 windows
(`results/2026-10-25-milestone-61/starship_map_recorded_unreplayed.log`, the update's parts from
`starship_diagnostics_framediag.patch`). Fewer than 30 updates a second slow the sound and run its queue dry (Starship's
audio follows its updates, above), which the player heard after the first level.

Recording only when the frame will be replayed, by `ProcessGfxCommands`' own rule, the game's work on the map fell to
3.4 to 3.6 ms an update and the map held 29.9 to 30.0 fps in 60 of its 61 windows; the other, 29.0, held the log's
stall of the next section (`starship_hiccups_assets_on_disk.log`).

## Starship's assets from memory, milestone 61 (2026-10-25)

libultraship loads each asset the first time the game asks for it, from its archive on the disk through libzip, on the
thread that asked: the drawing for a texture, the audio for a sound bank. Below libzip, newlib's stdio reads 1 KB at a
time (its buffer is BUFSIZ, as xsdk's `fstat` gives no block size; src/file.c). In the levels of a play from disk, the
drawing stalled 80 to 95 ms four times and the audio 76 and 86 ms twice, away from the log's boundaries
(`results/2026-10-25-milestone-61/starship_hiccups_assets_on_disk.log`).

On xsdk, libultraship-xenon reads an archive of up to 64 MB into memory when it opens it, and libzip reads from there
(lus:src/resource/archive/O2rArchive.cpp, `OpenInMemory`). sf64.o2r, 14,559,161 bytes, was read in 336 ms; opening it
from the disk had taken 309 ms. In the same two levels played again, the drawing's longest update was 37 ms, the game's
own work 18 ms and the audio 23 ms, and the audio's stall at boot fell from 1,101 to 532 ms
(`starship_hiccups_assets_in_memory.log`).

What a load still costs is the resources it makes: Starship builds an asset from many small entries in the archive, and
each costs about 0.1 to 0.16 ms, whatever its size; one of 1,020 bytes took 0.1 ms to read. At boot, one update made
3,366 resources, the sound banks and their samples, in 534 ms; the first radio message in a level made 778, the message
table, in 78 ms, stalling the game's work 79 ms (`starship_slow_loads.log`, `starship_load_totals.log`; the timing,
since taken out, `starship_diagnostics_loads_lus.patch`). Some scene changes held the game's work 252 to 257 ms in one
update with only 74 resources made, in 8.8 ms, in that window: not loading, and not yet known; they fall while the
screen is filled black between scenes and the music is stopped.

## Starship's saves, milestone 61 (2026-10-25)

Starship saves 8 bytes at a time, and for each, libultraship reads its 512-byte save whole, makes the file again and
writes it whole (lus:src/public/libultra/os_eeprom.cpp:31-46). `tests/probe_save_writes.c` writes 16 blocks so, after
the disk was idle 15, 60 and 180 s, and then each block in place in the file instead
(`results/2026-10-25-milestone-61/probe_save_writes_1.log`, `_2.log`):
- **Made again whole,** 16 blocks took 16.8 to 60.4 ms; **in place,** 5.5 to 5.7 ms, but once 47 ms, a single write of
  42 ms.
- **How long the disk was idle didn't matter:** after 180 s, the save made whole took 16.8 ms, as after 60 s.

A save after a level is 32 ms or so more than it need be, not the 257 ms stalls of the previous section; libultraship's
writes are left as they are.

## Torch on the console, milestone 64 (2026-10-25)

Torch-xenon, Torch at Starship's pin built for xsdk, makes `sf64.o2r` on the console in `torch_check`, a title that
runs it on the US 1.1 ROM beside it (starship-xenon:xsdk/torch_check.cpp); `compare_o2r.py` compares that archive
with the one the PC made from the same ROM, entry by entry (starship-xenon:xsdk/compare_o2r.py;
`results/2026-10-25-milestone-64/compare_*.txt`):
- **In the host's order, 1 of 15,898 entries matched.** Torch's readers and writers default to the host's byte order
  (Torch:lib/binarytools/endianness.h, `Endianness::Native`), big-endian on the console, and its resource headers say
  which they were written in (`compare_written_big_endian.txt`).
- **Little-endian by default, as on the PC, 15,712 matched.** The 57 places Torch swaps bytes itself were left as they
  are: reading as the PC does, each swap meets the order it was written for. The 186 left were animations, whose joint
  keys Torch wrote as their array's raw bytes, in the host's order (Torch:src/factories/sf64/AnimFactory.cpp:116;
  `compare_little_by_default.txt`).
- **With the keys written one at a time, all 15,898 match** (`compare_animation_keys.txt`), as in every run since.
- **It took 234 to 238 s, and 56 s without a copy of the ROM for each asset:** Torch's `AddAsset` took a copy of the
  12 MB ROM and didn't use it (Torch:src/Companion.cpp). Without it, 55.7 to 55.8 s (`torch_check_rom_copied.log`,
  `torch_check_no_rom_copy.log`).
- **The heap holds 215 MB when Torch is done,** in use by newlib's count, and 63.8 MB once its companion is deleted.
  Starship's first run starts the title again afterwards, so the game doesn't start with it.

Torch's own SHA-1 (Torch:lib/hj/sha1.h) is GPL-3.0-or-later, the one part of Torch that isn't MIT, so on xsdk
Torch-xenon hashes the ROM with `XeCryptSha`, xboxkrnl's ordinal 0x192, which hashes up to three buffers into one digest
(xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_table.inc:416; xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_crypt.cc:146-167).
On the console its digest of "abc", whole and in three parts, is FIPS 180-2's, and it writes no more than the 20
bytes asked for (`xsdk_test_xecryptsha.log`; 648 of 650 passed, the 2 failures the controller's state and rumble, with
no one at the console). It hashed the ROM to Starship's US 1.1 hash, `09f0d105...` (starship:README.md:24), and Torch
took 55.7 s with it (`torch_check_kernel_sha1.log`).

## Starship's first run, milestone 64 (2026-10-25)

With no `sf64.o2r` beside it, Starship 0.2.0.0 looks there for a ROM before its archives open
(starship-xenon:src/port/xsdk/FirstRun.cpp): any `.z64`, `.n64` or `.v64`, put in `.z64` order, its SHA-1 checked.
Torch runs on a thread of its own, with a 2 MB stack, while the main thread draws its progress in xsdk's text. Torch
writes the archive into a folder of its own; it's copied beside the `.xex` as `sf64.o2r.part`, renamed `sf64.o2r` and
opened with libzip, and only then is the ROM deleted and the title started again.
- **A rename into another folder failed:** `NtSetInformationFile` renaming `game:\sf64.part\sf64.o2r` to a name
  beside the `.xex` returned 0xC0000022, and the ROM was kept, as decided
  (`results/2026-10-25-milestone-64/first_run_rename_across_folders.log`). A rename within the folder works.
- **It took 61 to 62 s, and 82 s the first time,** from a `.z64`, a `.v64`, and a `.n64` with a cut run's folder left
  (`first_run_z64.log`, `first_run_v64.log`, `first_run_n64_after_cut_run.log`, `first_run_kernel_sha1.log`). Each
  archive fetched back matches all 15,898 of the PC's entries (`compare_first_run_*.txt`).
- **Each error stays on the screen until a button:** a ROM Starship doesn't take, by its SHA-1, and no ROM at all
  (`first_run_wrong_rom.log`, `first_run_no_rom.log`); too little space, broken on purpose to ask for 1 PB
  (`first_run_break_space.log`). Each keeps what's beside the `.xex`.
- **From the store:** the store, on a test-signed catalogue, updated 0.1.0.0 to 0.2.0.0 in place, 105 files in its
  receipt, keeping the player's `sf64.o2r`, saves and settings (`store_update_0.1_to_0.2.log`, `store_update_page.png`,
  the store's own capture). With `sf64.o2r` taken away and a ROM put in its place, the first run took 62 s and deleted
  the ROM, and the game read the new archive, 14,559,161 bytes in 419 ms, and ran at 28.3 to 30.0 fps
  (`first_run_store_update.log`, `first_run_store_update_restart.log`).

## Text in two colours drew whole (2026-12-07)

Milestone 64 saw the second of two `xsdk_text_draw` calls in different colours come out scattered on Starship's
first-run screen (TODO.md). `probe_text_colour` (tests/probe_text_colour.c) compares every pixel of a frame with the
font's bits, and none was wrong (`results/2026-12-07-text-in-two-colours/`):
- **Starship's screen on the display:** its title, its lines and its bar in 0xFFEEEEEA and 0xFF2A2A2C over 0xFF0D0D0E,
  through `xsdk_present` with 2 buffers, as starship-xenon:src/port/xsdk/FirstRun.cpp draws it. Still, moving, and moving
  with a second thread writing and copying 4 MB blocks, with `#` and with U+2588; 600 frames each, every 50th front
  buffer read back.
- **Two strings of 16 cells into a texture,** side by side and on two lines, in either order of the colours, with and
  without a GPU wait between them; 30 frames each.

This doesn't say the fault is gone. xsdk's text and constant code haven't changed since its TODO.md entry (9fa8225),
nor has anything in the draw code that a string runs through, so nothing here explains a fix. What the check leaves out
is Starship's own binary, built with the toolchain of that time, and Torch's load on memory.
