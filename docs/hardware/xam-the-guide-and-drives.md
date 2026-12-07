# Hardware results: XAM: the Guide, saves, drives

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Files renamed on the console (2026-10-14)

`rename` opens the file for `DELETE` and hands `NtSetInformationFile` the rename class, 10, with 16 bytes
(xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_io_info.cc:170-172): whether to replace what's at the new name, a byte padded
to 4; a root directory handle, 0; and the new name as an ANSI string, the whole kernel path, `game:\...`, as xsdk opens
files by (src/path.c). `std::filesystem::rename` comes to it too. Logs: `results/2026-10-14-rename/`.
- **A file renamed over another takes its place,** and its old name is gone; a folder with a file in it renames, the
  file going with it (xsdk_test, `xsdk_test.log`).
- **The first byte is the replace flag:** with it 0, renaming over a file fails with 0xC0000035,
  `STATUS_OBJECT_NAME_COLLISION`, and both checks failed (`xsdk_test_break.log`); the folder still renamed.
- **Xenia renames nothing:** its handler takes the class and has no case for it (xboxkrnl_io_info.cc:202-251).
- **A folder within a folder doesn't go through `remove_all`,** as xsdk opens everything sharing nothing and libstdc++
  deletes the inner folder while it still holds it open: 0xC0000043, a sharing violation (TODO.md).

## The Guide shows through VdSwap (2026-10-15)

The Guide never opened in a title built on xsdk: the button sounded, and the Guide showed only once the title had
exited. A probe drew frames through `xsdk_present` and called `VdSwap` on each, as D3D does (xenia:src/xenia/kernel/
xboxkrnl/xboxkrnl_video.cc:352-360), while the user opened and closed the Guide (logs: `results/2026-10-15-guide/`,
`probe_1.log` and `probe_2.log`; the probe isn't kept, as `xsdk_present_end` now does the same).

- **XAM tells the title** with notification 9, `XN_SYS_UI` (xenia:src/xenia/kernel/xam/xam_ui.cc:72-75), from a
  listener `XamNotifyCreateListener` made: parameter 1 as the Guide opened, 0 as it closed.
- **While the Guide is open, `VdSwap` writes more than its fence.** First the frame's front buffer into texture fetch
  constant 15 (register 0x485A), its address made physical, clamping and linear filtering added; then
  `PM4_INDIRECT_BUFFER` to XAM's commands, from three buffers in turn (0x01DB0000, 0x01DF0000, 0x01E30000) of 0xA2A to
  0x2720 dwords; then the fence. Closed, the fence alone (`probe_1.log`, frames 0 and 59).
- **`VdGetSystemCommandBuffer`'s 0x94 bytes say so too:** XAM's commands' address and length; a surface of XAM's
  (0xE1C18000), format 6, colour space 0, 852x480; on some frames, with word 7 set, words 8 to 0x15 giving 0, 0,
  852x480 and 1920x1080; and with word 0x24 set, words 0x16 to 0x23 giving 0, 0, 640x480 and 1920x1080. Closed, zeros.
- **XAM's commands draw into its own surface,** not the title's: a scissor 852 wide (`PA_SC_WINDOW_SCISSOR_BR`
  0x03D40354), a target 880 wide (`RB_SURFACE_INFO` 0x0D800370), and a resolve to 0x01C19000, 864 wide and 480 high,
  `RB_COPY_DEST_INFO` 0x01000300: `k_8_8_8_8` swapped and not byte-swapped, as `xsdk_gpu_resolve` writes front buffers.
  They write no display register (`probe_2.log`, each buffer walked). Their type 3 packets are draws, shader loads,
  constant loads, invalidates, waits and events: no `ME_INIT`.
- **The first opening held a frame up 2.7 s,** and the next few took 120 to 290 ms each; later openings didn't slow the
  frames.
- **Nothing showed:** the title flipped its own buffers.
- **Reading XAM's buffers from the title killed it,** twice, while the Guide first opened: the screen froze on the
  title's last frame and the console kept answering over the network, as the title had ended without giving the GPU back
  (`probe_3_killed.log`, `probe_4_killed_live.log`, both ending inside a read of XAM's buffer through the 0xC0000000
  window). The probe then read none of XAM's memory (`probe_5.log`, in which the Guide wasn't opened: the controller
  had dropped off with a reboot, as `XamInputGetState`'s 0x48F says in xsdk_test).

**What the title is to do, from the console's kernel and XAM.** Copied page by page from a title on the console
(kernel 2.0.17559.0, base 1888) and disassembled, a local step kept out of this repository:

- **The kernel's `VdSwap`** (0x800C8B90) writes the fetch constant and the indirect buffer when the system command
  buffer's word 0 is set, the address made physical as the low 29 bits plus 0x1000 for the 0xE0000000 window; and when
  word 2 is set it writes words 2 to 6 through the pointers it was given for the front buffer's address, format, colour
  space, width and height (0x800C8C70 to 0x800C8C98). It ends by calling `VdCallGraphicsNotificationRoutines(8, 0)`.
- **The kernel keeps three system command buffers** that XAM sets in turn with `VdSetSystemCommandBuffer`
  (0x800C8AB8). `VdGetSystemCommandBuffer` (0x800C8B48) copies the newest, and gives a value counting up 2 a call,
  kept with it; `VdQuerySystemCommandBuffer` (0x800C8A08) tells XAM whether the GPU has written a buffer's value at the
  address `VdSetSystemCommandBufferGpuIdentifierAddress` gave (0x800C8940), that is, whether it's done with it.
- **XAM's routine for the graphics notifications** (0x816CBFD8, set through `VdRegisterXamGraphicsNotification`)
  times every swap at event 8. At event 1 it takes 64 bytes describing the title's display; their last 56 come back
  in words 0x16 to 0x23 (0x816CD674).
- **D3D sends event 1** (XAM's copy, 0x8184F578 and 0x8184F3D8): the front buffer's width and height and the output's,
  four halfwords; then the scaler between them, the source's left, top, right and bottom (0, 0 and the front
  buffer's size when all four are 0), the output's width and height (the display's when 0), and eight words of filter
  settings, 0 for the defaults. The kernel's own calls are other events: `VdInitializeEngines` sends 4 and
  `VdShutdownEngines` 5, with 12 bytes of the display's (0x800C7D68). xsdk sent no event 1, so the 640x480 was what
  XAM held from before the title took the GPU.
- **XAM's present** (0x81841AE4 to 0x81841E68), D3D's own: after `VdSwap`, when word 2 was set and the colour space
  matches its own, it shows the surface `VdSwap` gave back, at the size it gave back, with the scaler of words 8 to
  0x15, kept from the last frame word 7 was set; when word 2 is 0 again, its own buffer and scaler.

So a title shows the Guide by swapping every frame and showing XAM's surface while `VdSwap` hands it back: milestone
37 (docs/scope/37-guide.md).

## The Guide, milestone 37 (2026-10-15)

`xsdk_present_end` hands every frame to `VdSwap` in the ring itself, shows XAM's surface while `VdSwap` gives it back,
and `xsdk_present_open` tells XAM the title's display through event 1 (docs/scope/37-guide.md). On the console
(`results/2026-10-15-guide/`, and vulkan4xenon:results/2026-10-15-guide/):

- **xsdk_test passed 313 of 313** (`xsdk_test.log`). In each pacing mode all 30 frames went through `VdSwap` and its
  last fence landed (`30 swaps, fence 000265E7, landed 000265E7`), and with the Guide closed XAM drew none. With the
  swap broken on purpose, NOPs in its room, those four checks failed and no other (`xsdk_test_break_swap.log`, 309 of
  313). An earlier run, after a reboot had dropped the controller, failed only the controller's two checks
  (`xsdk_test_no_pad.log`).
- **guide_check passed 8 of 8** (`guide_check.log`): the user opened the Guide three times; XAM drew 269 frames, and its
  surface showed in place of each; at every close the title's own frames came back, every frame held its bar, and 1
  of 67,528 frames missed its vblank, the longest wait for a front buffer 20 ms. The user saw the Guide over the whole
  frame, the bar moving under it. An earlier run failed the check on the title's frames after the close only because
  it wanted a second of them, and the user pressed Back 0.6 s after closing (`guide_check_quick_back.log`); the check
  now asks that no frame after the close showed XAM's surface and that the title's own came after it.
- **Broken on purpose,** present never showing XAM's surface: the Guide stayed hidden, XAM drawing 3,551 frames and
  none showing (`guide_check_break_show.log`). That build also left the set-up unqueued after XAM's commands, and
  every frame still held its bar, so no check shows the set-up is needed; it stays, as XAM's commands set registers
  xsdk sets only at open.
- **Without event 1,** the frame under the Guide was its top left 640x480, stretched over the screen. Dusklight showed
  it first: the HUD's "ITEMS" sat at about (185, 450) under the Guide and (90, 300) in the game, 2 times across and
  1.5 down (`dusklight_zoomed.log`, the user's captures). Broken on purpose so present sends no event 1, guide_check's
  bar under the Guide was zoomed the same way, as the user saw (`guide_check_break_describe.log`); no check catches
  it, as the title can't read XAM's surface.
- **Dusklight** with event 1 (`dusklight.log`): the user opened the Guide in game and saw it over the whole frame,
  Link and the HUD where they belong; the game held 30 fps; leaving through the Guide's Xbox Home took the console back
  to Aurora, with no reboot.
- **vulkan4xenon_test passed 112 of 112 and vkbench 14 of 14,** this morning's vkbench and the new one twice each in
  turn (vulkan4xenon:results/2026-10-15-guide/). Each build repeated its times to within 2 us. The new one's draw
  scenes record 0.7 to 2.7% slower, vulkan4xenon's `draws_1000` 1,241 us against 1,263 and `draws_4000` 5,193 against
  5,286, xsdk's `states_1000` 977 against 1,003, and vulkan4xenon's uniform scene 3.4% faster, 740 against 715. The
  differences grow with the draws, `draws_4000`'s four times `draws_1000`'s, where the swap comes once a frame and
  outside the times; the code the draws run didn't change, only where it lies.
- **Ending with the Guide open hangs.** The break run's title ended on its own with the Guide open and never finished
  ending: it logged its exit, and the console was rebooted 15 s later. XAM's Guide thread, stopping,
  spins until the GPU has written the fence of the system command buffer it last set, then sets an empty one and spins
  again (xam 0x816C9A20, called at 0x816CE3AC), and no swap after the title's last can write it. Leaving through Xbox
  Home ends the title while it's still swapping, and went cleanly. guide_check and Dusklight end only through the
  controller or Xbox Home, and XAM keeps the controller from them while the Guide shows; a title that ends by itself,
  as xsdk_test does, would hang if the Guide were open then.

## Listing a folder on a FAT32 USB stick (2026-10-17)

github.com/xenosworks/xsdk issue 1: on an RGH console, listing a folder that has entries on a FAT32 stick
(`\Device\Mass0`) crashed the title about a second later; the hard drive was fine. `tests/probe_usb_dir.c` on the
console with a FAT32 stick in, logs in `results/2026-10-17-usb-dir/`:
- **The stick's driver leaves `next_entry_offset` and `file_index` unwritten.** Each `NtQueryDirectoryFile` into a
  buffer of 0xA5 returned one entry, even with 20 KB of room, and left both fields 0xA5A5A5A5; it wrote the times,
  sizes, attributes, name length and name (67 bytes for `sub`, 69 for `a.txt`), then answered 0x80000006 when no
  more were left.
- **`readdir` followed what the buffer held.** It took a non-zero `next_entry_offset` for another entry in the same
  buffer, so a `DIR` from heap memory holding old bytes read far past it: from a heap whose free blocks held the
  pattern, it listed `sub` and stopped, and the title died between 0.5 and 1 s later, as the issue says
  (`probe_usb_dir_nofix.log`). From fresh, zeroed heap it had listed right, which is why it went unseen.
- **xsdk now clears the buffer before each query** (src/dir.c), so a field the driver leaves reads 0, the last entry.
  From the same dirty heap both folders listed right and the title lived on (`probe_usb_dir.log`); xsdk_test's
  filesystem checks, on the hard drive, passed (`xsdk_test.log`).

## XAM's saves, profiles and asynchronous calls, milestone 51 (2026-10-19)

`tests/probe_xam.c` ran its unattended cases with nobody signed in, presenting the bar from a thread of its own
throughout (logs: `results/2026-10-19-milestone-51/`, `probe_xam.log` and, under a second title ID,
`probe_xam_t2.log`).

- **An overlapped call** returns 0x3E5, `ERROR_IO_PENDING`, with the overlapped's result already 0x3E5 and its context
  0x000106A0. When done, XAM writes the result, length and extended error, sets the event if there is one, and puts
  the context back to 0. Without an event the call completes just the same.
- **`XamGetOverlappedResult` (XAM 0x1FB)** with its third argument 0, straight after the call: 0x3E4,
  `ERROR_IO_INCOMPLETE`, in under a microsecond, the length left alone. Once the call is done, 0 and 1 both give its
  result and length, with an event or without one; 1 straight after the call, on a thread of its own, returned once
  the call was done.
- **Errors come in the overlapped:** `XamContentClose` of a root not mounted completed with 0x65B and extended error
  0x80070002, `XamContentGetDeviceState` of device 0x7F with 0x65B and 0x8007048F. With no overlapped,
  `XamContentGetDeviceState` returned 0 at once.
- **With nobody signed in,** `XamUserGetSigninState` gives 0 for users 0 to 3; `XamUserGetXUID` for user 0 gives
  0x80070525 with type masks 1, 2, 4 and 7, the XUID set to 0; `XamUserGetName` gives 0x525, writing only a zero
  first byte; `XamUserGetSigninInfo` gives 0x80070525 with flags 0 to 2, the 40 bytes zero but byte 0x17, 0xFE.
- **The device enumerator** for saved games, 8 devices, asked for 0x280 bytes and gave the hard disk, device 1, type
  1, "Hard Drive", 154,888,372,224 bytes, and the USB stick, device 3, type 0x10, "USB Storage Device", in one pass;
  the next pass gave 0x103. `XamContentGetDeviceData`, `XamContentGetDeviceName` and `XamContentGetDeviceState` agreed.
- **Saves need no profile for users 0xFE and 0xFF.** `XamContentCreateEx` on device 1, open always, made each package
  (disposition 1) in 32 to 98 ms; `fopen("save:\probe.dat")` wrote 26 bytes, `XamContentFlush` took 49 to 93 ms,
  `XamContentClose` 0 to 2; open existing found it again (disposition 2) at once, and it read back as written. For
  user 0 with nobody signed in it completed with 0x65B, extended error 0x80070525, and its content enumerator
  returned 0x525. The enumerators for 0xFE and 0xFF each list both packages, with the display names given.
- **Each title ID has its own saves:** the packages are files of 61,440 bytes at
  `\Device\Harddisk0\Partition1\Content\0000000000000000\<title ID>\00000001\<file name>`. Under 0x5853444C the same
  names made new packages beside 0x5853444B's, and its enumerators listed only its own.
- **A package closed with a file open in it:** the close took 82 ms, 49 under the second title ID, and succeeded;
  the file's handle then failed writes and reads with 0xC000026E and closed fine, and the 7 bytes written before the
  close, with no flush, were there when the package opened again.
- **xsdk's helpers on the console** (`xsdk_test.log`): `xsdk_save_device` found the hard disk in 12 ms; a save for
  user 0xFE mounted in 187 ms, made new, flushed and closed in 75; mounted again in 15 ms it opened the package
  (disposition 2) and read back what was written; `XamContentDelete` took it away in 9 ms.
- **With a profile signed in** (`probe_xam_person.log`, `probe_xam_signed_in.log`): `XamUserGetXUID` gave the
  profile's XUID with type masks 1 and 7, and 0x80070525 with 2 and 4; `XamUserGetName` its gamertag;
  `XamUserReadProfileSettings` invert Y and vibration, 88 bytes, completing at once. User 0's save landed at
  `Content\<XUID>\<title ID>\00000001\<file name>`, and user 0's enumerator listed it, then the saves no profile owns,
  the first byte of their file names garbled in that second pass.
- **XAM's dialogs** (`probe_xam_person.log`, `probe_xam_dialogs.log`, `save_check_1.log`): a keyboard or message box
  asked for while XAM's UI is up returns 5 at once, `ERROR_ACCESS_DENIED`, and shows nothing. That includes the 0.3 to
  0.4 s after a dialog's call completes, before XN_SYS_UI says the UI closed, and the Guide being open. A message box
  with no overlapped returns 0x57; a keyboard with no overlapped showed, and its call hadn't returned 52 s after it
  closed. An accepted keyboard completes with 0, extended error 0 and length 0, its text in the buffer.
- **save_check** under title IDs 0x5853444D and 0x5853444E, a profile signed in: each made its save new, wrote,
  flushed and unmounted it, took the keyboard's text and a message box's button, 12 checks of 12 (`save_check_1.log`,
  `save_check_t2_1.log`); after a reboot, each found its own save, read it back as written and deleted it, 8 of 8
  (`save_check_2.log`, `save_check_t2_2.log`). The dashboard's storage view lists every xsdk title as an unknown game,
  the saves under it by the display names they were made with.
- **With nobody signed in,** save_check's save for user 0xFE was there after a reboot and read back as written
  (`save_check_nobody_1.log`, `save_check_nobody_2.log`). `XamContentDelete` of user 0's save fails with 0x65B while
  nobody is signed in.
- **A title's name in its `.xex`:** `tools/elf2xex.py --title-name` puts an XDBF database holding it in the first
  page, after the PE headers, as the resource named after the title ID (xenia:src/xenia/kernel/kernel_state.cc:111-125).
  The loader took it: `XexGetModuleSection` found the 118 bytes under that name (`cmake_check.log`), and 0xC0000225
  with no name (`cmake_check_noname.log`). XAM didn't copy it into a save: the title name in each package's header
  (offset 0x1691) stayed empty, as for a title with no name (`probe_xam_name.log`, title ID 0x58534450).

## Drives, time zones and Xbox Home, milestone 54 (2026-10-20)

`tests/probe_drives.c`, `tests/probe_terminate.c`, `tests/terminate_check.c` and xsdk_test on the console, with a USB
stick in and no disc or memory unit (results/2026-10-20-milestone-54/):
- **Drive roots open as folders only with their closing backslash.** `\Device\Harddisk0\Partition1\` and
  `\Device\Mass0\`, the USB stick, opened and listed; without the backslash both answered 0xC0000103, not a directory
  (`probe_drives.log`). `\Device\Mass1`, `Mass2`, `Mu0`, `Mu1`, `BuiltInMuSfc` and `BuiltInMuUsb\Storage` answered
  0xC00002B6, no device; `\Device\Cdrom0`, with no disc, 0xC0000013; the `Mass<n>PartitionFile\Storage` paths and
  `BuiltInMuMmc\Storage` 0xC000003A, no such path. `\Device\Harddisk0\Partition0` is the whole disk, 0xC000014F as a
  folder.
- **xsdk's drive names reach them.** `hdd:\` listed 48 entries and held the `.xex` `game:` ran from, the same size
  and time; `usb:` listed the stick's 5 entries, with 32,768-byte units; `dvd:` and `mu:` failed with `ENOENT`
  (`step2_xsdk_test.log`). Mapping `hdd:` to the stick failed that check alone (`step2_xsdk_test_hdd_device.log`).
- **Their sizes,** `NtQueryVolumeInformationFile`'s size class: the hard disk's data partition has 16,384-byte units,
  9,453,636 of them; the USB stick 32,768-byte units; `Partition0` 512-byte sectors. A file of 65,537 bytes, written
  and flushed, took 5 units of `game:`'s (`step1_xsdk_test.log`).
- **`pwrite`, `fsync` and `statvfs` passed** their checks; the break writing at the descriptor's position failed
  `pwrite`'s alone (`step2_xsdk_test_pwrite_position.log`).
- **The hard disk brings a file's old bytes back when its end moves out again.** A 16-byte file cut to 9 bytes and set
  to 16 with the end-of-file class read back its old bytes 9 to 15, `line 2\n`, not zeros, its sizes right
  (`step2_xsdk_test.log`). With `truncate` and `ftruncate` writing the zeros themselves after setting the end, they
  read back zeros (`step3_xsdk_test_ftruncate_zeros.log`). A write past the end leaves the same: a byte written at 16
  past a 9-byte end left bytes 9 to 15 reading `line 2\n` again (`final_xsdk_test.log`), so a write starting past the
  end, `pwrite` there or `write` after `lseek`, now grows the file to it with zeros first.
- **The time zone is XAM's `GetTimeZoneInformation`'s** (0x43F), in Win32's layout. With no zone set on the console it
  answered 0 and wrote Win32's 172 bytes, all zeros (`step2_xsdk_test.log`), as `ExGetXConfigSetting`'s user
  category settings 1-7 had read 0 (`step1_xsdk_test.log`). With US Eastern set it answered 2, daylight time, and
  wrote 172 bytes: bias 300; "EST", bias 0, from month 11, week 1, Sunday, 2:00; "EDT", bias -60, from month 3,
  week 2, Sunday, 2:00, Windows' week-in-the-month dates. xsdk made it the `TZ`
  `<EST>5:00<EDT>4:00,M3.2.0/2:00:00,M11.1.0/2:00:00`, and `localtime` ran 14,400 s behind UTC, daylight saving on to
  newlib and to XAM (`step3_xsdk_test_eastern.log`, 546 of 546); the break giving the offsets the wrong sign failed
  that check alone
  (`step3_xsdk_test_tz_sign_eastern.log`, beside `ftruncate`'s, from before its fix). `XGetLanguage` gave 1 and
  `XamGetLocaleEx(111, 43)` 36, the US in XAM's locales, while the settings' own country read 103. With Berlin set
  (2026-12-07, milestone 79) it answered 1, standard time: bias -60; "WEST", bias 0, from month 10, week 5, Sunday,
  3:00; "WEDT", bias -60, from month 3, week 5, Sunday, 2:00
  (`results/2026-12-07-milestone-79-library-checks/time-zone-unset-and-berlin.log`).
- **The title-terminate notification's routine runs on a thread of the console's,** hardware thread 3, not one the
  title made, when the title is ended from outside (`probe_terminate_registered_late.txt`):
  - every thread of the title is frozen: none counted in 1 ms, and a mutex a frozen thread held stayed held through
    20 ms of tries;
  - the title's file handles are closed, `NtWriteFile` 0xC0000008, and `game:` is gone: it wrote through
    `\Device\Harddisk0\Partition1\` instead; 54 bytes stdio held unwritten were lost;
  - it ran the 2 s it asked for and returned;
  - its r3 held 0x82070838, an address in the title's image, and r4 0. In a rebuild of the probe at both commits run,
    that's `__dso_handle`, not the registration, at 0x82070898; what the kernel passes there isn't known. Xenia's call
    of the routines, commented out, passes nothing (xenia:src/xenia/kernel/kernel_state.cc:489-504).
- **A registration left in place froze the console** as the next title, Aurora, started. With the routine taking its
  registration out before it returned, the console came back (`probe_terminate_unregistered_late.txt`). The
  registration lives in the title's memory, which the kernel frees once the routines return.
- **`xsdk_on_terminate` works so:** terminate_check's routine, the one registered last, wrote its marker through
  `\Device\Harddisk0\Partition1\` as the title was ended from outside, and the console went on to the dashboard; the
  next run read it back (`step4_terminate_check.log`). The build that never registers left no marker and failed both
  lines (`step4_terminate_check_noregister.log`).

## FATX keeps no read-only attribute, milestone 70 (2026-10-31)

xsdk_test's first console run of milestone 70's file calls failed its `chmod` and `utime` checks
(`results/2026-10-31-milestone-70/xsdk_test_chmod_utime_parts.log`). `tests/probe_attributes.c` then set each attribute
on a file and a folder in `game:` through `NtSetInformationFile`'s basic class (`probe_attributes.log`):
- **Only the hidden attribute stays.** Read-only, system and archive are taken with success and dropped:
  `NtQueryFullAttributesFile` reads the file as 0x80 and the folder as 0x10 after each, and 0x02 and 0x12 after
  hidden. A file NtCreateFile makes read-only reads 0x80 too, and opens to write. So `chmod` and `fchmod`, which set
  the read-only attribute for a mode without the owner's write bit, read it back and fail with `EPERM` there.
- **The basic class can't be read through a handle opened only to set it:** `NtQueryInformationFile` gives
  0xC000000D.
- **Times keep 2-second steps, rounded up:** a write time of 1200000000.5 s reads back as 1200000002, and one set to
  now, 1793468928 and a fraction, as 1793468930. A whole even second reads back as set.
