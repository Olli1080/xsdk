# Hardware results: Network, audio and the store

Part of [HARDWARE.md](../HARDWARE.md), the index. The sections are unchanged and keep their titles and dates.

## Sockets reach the LAN and the internet when marked insecure (2026-10-14)

`tests/probe_net.c` finds XAM's network exports by ordinal (xenia:src/xenia/kernel/xam/xam_table.inc:15-75) and calls
them as a title, `XNCALLER_TITLE` (xenia:src/xenia/kernel/xam/xam_net.cc:42-47). Every socket is non-blocking, and
every wait has a timeout. Each test runs on a plain socket, then on one given `SOL_SOCKET` option 0x5801, which Xenia
takes as disabling a socket's encryption (xenia:src/xenia/kernel/xsocket.cc:78-82). `tools/net_echo.py` answered on
the PC. Logs: `results/2026-10-14-networking-probe/`, one run with `NetDll_XNetStartup`'s flags at 0
(`probe_net_flags0.log`) and one at 1 (`probe_net_flags1.log`), which came out the same.
- **Starting up.** `NetDll_XNetStartup`, given its 13 bytes with either flags, and `NetDll_WSAStartup` 2.2 both
  returned 0.
- **The link.** `NetDll_XNetGetEthernetLinkStatus` returned 0x0B: active, 100 Mbit/s, full duplex (xam_net.cc:529-535).
- **The address.** `NetDll_XNetGetTitleXnAddr` returned 0x68 at once, DHCP with a gateway and DNS (xam_net.cc:429-450),
  with the console's address, 192.168.0.227, and its MAC.
- **Plain sockets reached nothing.** TCP connections to the PC and to 1.1.1.1:443 never completed, `SO_ERROR` 0, and
  UDP datagrams to the PC never came back. The PC's echo server logged nothing from them (`net_echo.log`).
- **Marked sockets reached everything.** With option 0x5801 set before connecting:
  - TCP to the PC came back byte for byte, and so did UDP;
  - a connection the PC made back to a marked listening socket was accepted, and its line read;
  - TCP to 1.1.1.1:443 connected;
  - an HTTP/1.0 request to example.com on port 80 got `HTTP/1.1 200 OK`.
- **Names resolve.** `NetDll_XNetDnsLookup` found example.com, two addresses, in about 50 ms, with no event given.
  Xenia stubs it (xam_net.cc:542-560).
- **Winsock's values hold.** `NetDll_ioctlsocket` took Winsock's `FIONBIO` (0x8004667E) without an error, and the
  plain sockets' connects returned at once, then waited out their timeouts in `NetDll_select`; the probe doesn't log
  whether they returned `WSAEWOULDBLOCK` or `WSAEINPROGRESS`.

So xsdk's sockets set option 0x5801 on each socket, and the startup flags don't matter.

## Sockets in xsdk (2026-10-14)

xsdk's POSIX sockets (`5de3f6e`, src/socket.c, src/netdb.c) run on XAM's exports, each socket marked with option 0x5801
as it's made. xsdk_test's network checks ran against `tools/net_echo.py` on the PC (logs:
`results/2026-10-14-sockets/`).
- **xsdk_test passed 295 of 295** (`xsdk_test.log`):
  - TCP to the PC and back through `send` and `recv`, and through `write`, `read` and `close`, `fstat` giving
    `S_IFSOCK`;
  - UDP through `sendto` and `recvfrom`;
  - a connection the PC made, accepted;
  - `getaddrinfo` found example.com through `NetDll_XNetDnsLookup`, waiting on an event this time;
  - a blocking connection to a closed port on the console itself got `ECONNREFUSED`;
  - a non-blocking one to the PC completed through `poll`, and `recv` with nothing there gave `EAGAIN`;
  - 1000 sockets opened and closed in turn.

  The whole run took 58 s on the console, with each check now a second at most (`232bdde`).
- **Broken on purpose,** `close` leaving XAM's socket open, the 24th socket of the 1000 failed with `ENOBUFS`, 33
  sockets then open, and that check failed (`xsdk_test_close_left_open.log`); the controller's two failed besides,
  disconnected for that run.
- **vulkan4xenon_test** passed 80 of 80 and **vkbench** 14 of 14, rebuilt against it (`vulkan4xenon_test.log`,
  `vkbench.log`).

What XAM does that POSIX code doesn't expect:
- **No `SO_ERROR`.** `NetDll_getsockopt` refuses it with `WSAENOPROTOOPT`. A build of the checks asking every
  `SOL_SOCKET` option from 0x0001 to 0x0100, 0x1001 to 0x1020 and in five other ranges got answers to 0x0002, 0x0004,
  0x0080 (60), 0x1001 (16384), 0x1002 (17520), 0x1008 (1), 0x5801 (1) and 0x5802 (0) only
  (`xsdk_test_option_scan.log`). None gives a failed connection's cause.
- **A failed non-blocking connection says only that it failed.** `NetDll_select` put it in the write and error sets at
  once. A build of the checks that went on to try the socket (`xsdk_test_after_connect.log`) found:
  - after the refused connection, a second `connect` in progress again, `EINPROGRESS` through xsdk, and `recv` and
    `send` giving `WSAENOTCONN`;
  - after the one that succeeded, a second `connect` giving `WSAEISCONN`, `recv` `WSAEWOULDBLOCK`, and `send` sending.

  So xsdk's `SO_ERROR` is 0 until `NetDll_select` puts the socket in its error set, and `EIO` after.
- **`NetDll_getsockname` gives 0.0.0.0** for a connected socket, with its port; the checks ask the PC what address it
  sees.

## TLS 1.2 through Mbed TLS (2026-10-14)

mbedtls-xenon (`e59cc68de` to `1500b8ac2`) builds Mbed TLS 3.6.7 for the console on xsdk's sockets, `getentropy`
and clocks, TLS 1.2 only (docs/scope/networking.md, step 3). Built with the toolchain above, its two check titles ran
on the console (logs: `results/2026-10-14-tls/`):
- **The self-tests** passed, all 30 suites, SHA-3's long known answers included (`mbedtls_selftest.log`).
- **TLS 1.2** (`mbedtls_https.log`), with Mozilla's root certificates from `cacert.pem` beside the title, all 121
  parsed, and the console's clock at 2026-10-14 08:34:34 UTC:
  - example.com shook hands in 133 ms with ECDHE-ECDSA and ChaCha20-Poly1305, its certificate checked against its
    name, and its front page answered `HTTP/1.1 200 OK`;
  - badssl.com's own certificate was accepted, in 319 ms with ECDHE-RSA and AES-128-GCM;
  - wrong.host.badssl.com, expired.badssl.com and self-signed.badssl.com were refused, each certificate for its own
    reason: another name, expired, not signed by a trusted root.
- **Broken on purpose,** a verify callback clearing the name mismatch, wrong.host.badssl.com was accepted and that
  check failed, 6 of 7 passing (`mbedtls_https_name_check_left_out.log`).
- **The random values differ between runs.** example.com's client random, its first four bytes the time, held
  `CDDF4AEE0E4B0A64...` in the first run and `7C93B7E9EBB098EF...` in the second.

## The log over the network, milestone 53 (2026-10-20)

xsdk_test's log over UDP to `tools/net_log.py` (results/2026-10-20-milestone-53/):
- **Every line arrived,** in order, the whole log byte for byte, 67,379 bytes from the first line to `exit:`, including
  the lines written as the title ended. A build dropping every 100th datagram showed each gap on the PC.
- **A port nobody listens on** costs nothing: no `sendto` failed, and the title ran as without the network log.
- **What a line costs,** 100 lines timed: 0.31 ms to the file, up to 0.13 ms more over UDP.
- **`DbgPrint` costs 3 to 7 ms a line** on this console, and was 5.6 ms of a line's 5.9 while every line went to it,
  so the log leaves it off unless `dbgprint.txt` or `xsdk_log_set_dbgprint` turns it on. Why it's slow here isn't
  known.

## XAM's sockets and loader, milestone 56 (2026-10-21)

Step 1 of docs/scope/56-store-networking.md, probe_net and probe_launch on the console
([results](../../results/2026-10-21-milestone-56/README.md)).

**Sockets,** against tools/net_echo.py:
- The link read `0000000B` and the address 192.168.0.152 1 ms after `NetDll_XNetStartup`, `XNetGetTitleXnAddr`'s
  status `00000068`: no wait for the address on a wired console that's been on.
- With every setting 0, `NetDll_XNetGetOpt(1)` reads XAM's defaults: 32 stream sockets, 8 datagram, 16 KB buffers. The
  33rd TCP socket and the 9th UDP one fail with 10055 (WSAENOBUFS). Asking for 64 and 16 with 64 KB buffers gives 64
  and 16 with 63 KB; asking for 255 of each gives 232 of each, still 63 KB.
- On one socket, `SO_RCVBUF` asked for 64 KB reads 65536 and for 256 KB 261120; `SO_SNDBUF` reads 64512 above that.
- `SO_RCVTIMEO` in Winsock's milliseconds holds: a blocking `recv` from a silent PC returned -1 after 500 ms with
  10060 (WSAETIMEDOUT), twice on one socket. `SO_SNDTIMEO` reads back as set, but the probe's sends never filled the
  window (17,844 bytes went at once), so when a send times out isn't settled.
- `SO_LINGER` is Winsock's: two 16-bit fields in 4 bytes, the on/off first; unset, it reads `0000003C`. Winsock's
  {1, 0} reads back `00010000`, and after `closesocket` net_echo.py found the connection still open, neither reset
  nor closed. POSIX's 8-byte {1, 0}, as it comes, reads 1 and closes with a FIN.
- Binding 127.0.0.1 fails with 10049 (WSAEADDRNOTAVAIL), the socket marked insecure or not; a listener on 0.0.0.0
  takes connections to 127.0.0.1 and to the console's own address.
- `NetDll_XNetCleanup` and a second `NetDll_XNetStartup` take new settings: 64 and 16 sockets and 63 KB buffers read
  back, 64 TCP sockets open, and an echo through the PC works after.

**The loader,** probe_launch and probe_launch_t2, title IDs 0x5853444B and 0x58534451:
- `XamLoaderLaunchTitle` takes `game:\probe_launch_t2.xex` and the bare `probe_launch_t2.xex`. Given
  `\Device\Harddisk0\Partition1\xsdk\m56\probe_launch_t2.xex` or `\Device\Mass0\probe_launch_t2.xex`, it doesn't
  return and the console goes to the stock dashboard, the title never starting. Given a `.xex` that isn't there, it
  doesn't return either, and the title ends.
- It launches alike with the GPU and the display handed back first, as `exit` does, and with them still held.
- `XamLoaderSetLaunchData` returns 0 for every size up to the probe's 64 KB, but the launched title reads 1020 bytes at
  most, the data's first 1020, whole. Once read, `XamLoaderGetLaunchDataSize` returns 0x490 (ERROR_NOT_FOUND): the
  title it launches back gets none, and none is left after the dashboard.
- `ExLoadedCommandLine` holds the image's name and nothing else, in quotes (`"probe_launch.xex"`), whether the agent,
  another title or Aurora launched it. A title's arguments travel in launch data.

## Milestone 56 on the console (2026-10-21)

The checks of docs/scope/56-store-networking.md passed, each break failing its own
([results](../../results/2026-10-21-milestone-56-acceptance/README.md)). What they showed beyond step 1's probes:
- **XAM launches through a link the title makes:** `\??\launch:` linked to `\Device\Harddisk0\Partition1\...` with
  `ObCreateSymbolicLink`, `XamLoaderLaunchTitle("launch:\launch_target.xex")` starts it, where the device path itself
  goes to the stock dashboard.
- **A {1, 0} linger closes without a FIN or a reset reaching the PC:** tools/net_echo.py found the connection still
  open after `close`, as in step 1, where a close without the linger sends a FIN.
- **Buffers of 63 KB in `NetDll_XNetStartup` read back as 65700 bytes** of `SO_RCVBUF` on a new socket.
- **Download rates,** curl_check over the wired 100 Mbit/s link, 8 MB from the PC in nine runs and 5 MB from
  speed.cloudflare.com, with XAM's 16 KB buffers and with `SO_RCVBUF` raised to 255 KB:

  | Download | XAM's buffers | Raised |
  |---|---|---|
  | HTTP from the PC, into memory | 10.9 to 11.6 MB/s | 11.4 to 11.6 MB/s |
  | HTTP from the PC, onto `hdd:` | 1.6 to 3.2 MB/s | 5.6 to 8.2 MB/s |
  | HTTPS from the PC, TLS-ECDHE-ECDSA-WITH-AES-256-GCM-SHA384, into memory | 1.84 to 1.87 MB/s | 1.86 to 1.87 MB/s |
  | The same onto `hdd:` | 0.80 to 1.04 MB/s | 0.86 to 1.22 MB/s |
  | HTTPS from Cloudflare, TLS-ECDHE-ECDSA-WITH-CHACHA20-POLY1305-SHA256, into memory | 1.06 to 1.19 MB/s | 5.3 to 8.0 MB/s |

  Plain HTTP into memory runs at the link. Raised buffers speed up what waits on the disk or a far host. HTTPS with
  AES-256-GCM stays at 1.9 MB/s whatever the buffers, where ChaCha20-Poly1305 reaches 5 to 8: the cipher, on the
  console's CPU, is what holds it back.

## Milestone 57 on the console (2026-10-21)

xsdk's text and imgui-xenon's checks passed, each break failing its own
([results](../../results/2026-10-21-milestone-57/README.md)). What they showed:
- **Text, point sampled from an R8 atlas, is pixel-exact:** all 1,188 glyphs at scale 1, and scales 2 and 3, came out
  with 0 pixels wrong, as did blending over grey, the scissor and the vertex ring under a GPU held at each frame's
  start.
- **What text costs:** a 1280x720 screen of 4,608 glyphs, 36 strings, queued in 613 us of CPU and drew in 369 us of
  GPU. It first took 1,308 us: writing each glyph's 64 bytes as four 16-byte `vec_st` stores instead of sixteen 32-bit
  ones, and working out its atlas coordinates once rather than turning integers into floats each time, which goes
  through memory on this CPU, halved it.
- **Xenos's linear filter isn't exact at a texel's centre.** ImGui's font check drew its glyphs on whole pixels at one
  texel a pixel, which the check confirmed, so every pixel centre is a texel centre; sampled linearly, eight pixels
  still came out off by up to 8 of 255: 0xFF read 0xF7 and 0xFB beside 0, 0 read 0x03, 0xD8 read 0xD2, each pulled
  1/64 to 1/32 of the way toward the texel above or to the left, the same in two runs
  ([log](../../results/2026-10-21-milestone-57/imgui/imgui_check_linear.log)). Point sampling gives the texels exactly, so
  the font check now samples point; ImGui titles keep linear filtering, as D3D9 titles on this GPU do.

## Audio's feeding, milestone 58 (2026-10-21)

Steps 1 and 2 of docs/scope/58-audio.md ([results](../../results/2026-10-21-milestone-58/README.md)).

**Dusklight's crackling is late refills.** Over its title scene's 320 s, SDL-xenon's driver handed the kernel 634 silent
frames and clipped no sample. 599 came in three windows, 13 to 15, where Dusklight's `GetNewAudio` took up to 27.7 ms
and an `SDL_Delay(1)` up to 22 ms, against a ring of 3 frames, 16 ms, ahead; the device thread waited up to 7.8 ms for
Dusklight's JAS mutex there. The device thread ran on hardware thread 0, beside the game's main thread.

**The render driver,** from probe_audio:
- Its callback runs on hardware thread 4, in a kernel thread of its own, with the processor control region's DPC flag
  clear (0x150, xenia:src/xenia/kernel/xthread.h:73-86).
- It asks for a frame every 5.33 ms, 4.4 to 6.3 ms apart, and none before registering returns: 10 in the first 50 ms,
  the first after 1.2 ms. A second client registers too, and the two are called alike.
- `XAudioGetSpeakerConfig` returned 0 and the word `00010001` with the dashboard's audio at Dolby Digital 5.1, and
  `00000001` at stereo ([log](../../results/2026-10-21-milestone-58/step7_speakers_stereo.log)): bit 16 is 5.1.

**Waking a feeder beside a busy thread** on hardware thread 1:
- Two busy threads at one priority share it in turns of 20 ms: each went up to 19,997 us without running.
- A feeder at the default priority woke up to 19.5 ms late after a 1 ms sleep, and 19.9 ms after a 5 ms periodic
  timer. At +1, +2 or 16, a 1 ms sleep woke within 1.9 ms and the timer within 5.9 ms, the busy thread losing 0.1%.
- **Set from the callback:** `NtSetEvent` on the title's handle returns 0xC0000008 there, as the callback's thread is
  outside the title's handles. `KeSetEvent` on the event's object, from `ObReferenceObjectByHandle`, works: a feeder at
  +1 or above woke within 3 us of each frame the kernel took, once a frame, the busy thread losing nothing measurable.
  At the default priority it still waited up to 19.9 ms.

**A 5 s wait on a thread's handle timed out within milliseconds**
([log](../../results/2026-10-21-milestone-58/xsdk_test_join_timeout.log), xsdk_test at `aac0931`, which counted
the kernel's calls in `audio.c`). Each audio check opened the API, started a feeder on hardware thread 0, slept 100 ms
and then waited on the feeder's handle with `NtWaitForSingleObjectEx`, `USER_MODE`, not alertable, and a relative
timeout of 5 s:
- Each such wait returned `STATUS_TIMEOUT`, but the time base, read on hardware thread 0 before and after, advanced only
  0.66 ms, 12.6 ms and 0.51 ms over them; the ring check's feeder had ended 76 ms before its wait began.
- The kernel called back at its rate throughout, on hardware thread 4, with no failed submit, no call before the driver
  was stored, and the callback never caught inside: 18 or 19 calls in the first 100 ms, 18 to 21 over a 12.6 ms wait.
  The checks closed the device straight after the wait, which ended the calls, so they failed for want of time, not of
  calls.
- The closing check, whose main thread slept 50 ms instead, passed, as did sdl_check, faudio_check and Dusklight.

Why the wait timed out early isn't known. The audio checks now poll a thread's handle with a zero timeout and sleep
1 ms between.

## Milestone 58 on the console (2026-10-21)

xsdk's audio API, SDL-xenon on it and FAudio-xenon passed their checks, each break failing its own
([results](../../results/2026-10-21-milestone-58/acceptance/README.md)). What they showed:
- **Dusklight no longer crackles:** its title scene, which handed the kernel 634 silent frames on SDL's polling driver,
  played 60,065 frames through `xsdk_audio_*` with none silent. The ring of 8 never fell below 5 queued, the longest a
  freed slot waited was 18.9 ms, and the scene ran 1,150.0 frames a second summed over its 32 windows, as before
  (1,150.1 to 1,151.0).
- **The API's own checks:** 95 frames in 500 ms with none silent; a feeder stopped 95 ms gave 9 silent frames of the 10
  due; beside a busy thread on its hardware thread, no frame silent, each freed slot refilled within 8 us, and the busy
  thread lost nothing; a close woke the waiting feeder within 4 us.
- **SDL3** opens the device as 6 channels of float at 48 kHz and mixes there without converting; its tone played 376
  frames, none silent.
- **FAudio** mixed 32 voices from 44.1 kHz into 5.1 in 1.37 ms of each 10 ms tick on average, 1.37 ms at most, its
  levels and its resampling exact (0.5000, 375.00 Hz), 413 frames with none silent.

## Zero runs in a .xex, milestone 63 (2026-10-24)

Step 2 of docs/scope/63-homebrew-store.md: tools/elf2xex.py leaves an image's 4 KB pages of zeros out of the file, as
basic compression's `{data_size, zero_size}` blocks (xenia:src/xenia/kernel/util/xex2_info.h:345-348). xsdk_test's
10.94 MB image, packed five ways and run from `hdd:\XSDK\m63` by the console agent (logs:
`results/2026-10-24-milestone-63-step-1/`):
- **One raw block,** the packing before (`x_raw`): 634 passed, from 10.95 MB.
- **4 KB runs, the last block ending in the 6.6 MB of zeros at the image's end:** the launch returned as any does, then
  nothing; no log was made and the console was back on Aurora.
- **XexTool's** (`-c u`, its "uncompressed (no zeroed data)", from the file before; `x_tool`): two blocks, runs at
  32 KB, and the blocks stop short of the image's end, the last with no zeros: 634 passed.
- **32 KB runs as XexTool's, the zeros at the end in the last block:** nothing, as the second.
- **4 KB runs, the zeros at the end in no block** (`x_tail`): 634 passed, from 3.93 MB.

So the loader takes runs at 4 KB and fills what the blocks leave of the image with zeros, and starts no title whose
last block ends in zeros. Whether it's that block's place or its 6.6 MB run that it refuses isn't settled: the runs
between data blocks here were 44 KB at most, and SwanStation's 264 KB. elf2xex now ends the last block at its data.
So packed, xsdk_test passed 634 (`xsdk_test`; the 2 failures, as ever, the controller's with nobody at it), SwanStation
started from 4.97 MB, 31.98 MB of image, and read its games folder (`swanstation`), and curl_check downloaded a packed
launch_target and launched it (below). Xenia loads xsdk_test so packed: it zero-fills the whole image before copying the
blocks in (xenia:src/xenia/cpu/xex_module.cc:564-648).

## A store's update and its downloads, milestone 63 (2026-10-24)

Step 1 of docs/scope/63-homebrew-store.md, from `hdd:\XSDK\m63` and `m63c` (logs:
`results/2026-10-24-milestone-63-step-1/`):
- **A running title replaces its own `.xex`:** probe_replace is one ELF packed as "xsdk probe_replace 1" and "2". Started
  as version 1 with version 2 beside it as `probe_replace.new`, it opened its own `.xex` to read and to write, renamed
  the new one over it, and launched that path; what started there carried version 2's name (`probe_replace`). Started
  without the new one, it said so and launched nothing (`probe_replace_nonew`). The store updates itself as it updates
  any app, no second title needed.
- **A folder renames** with its files in it, as on 2026-10-14 ("Files renamed on the console").
- **A GitHub release's asset comes at 9 MB/s:** curl_check fetched Dusklight's 21.4 MB beta zip from github.com, which
  redirects to release-assets.githubusercontent.com, into memory with `SO_RCVBUF` raised: 2.32 s, 9006 KB/s, over
  TLS-ECDHE-RSA-WITH-CHACHA20-POLY1305-SHA256. Mbed TLS offers ChaCha20-Poly1305 first
  (mbedtls-xenon:library/ssl_ciphersuites.c:51-54), and from the PC (OpenSSL, TLS 1.2) both hosts take whichever of
  ChaCha20-Poly1305 and AES-GCM is offered first. One run, beside Cloudflare's 7.9 MB/s in the same run; curl_check's 13
  checks passed (`curl_check`).

## The store's catalogue and screenshots, milestone 63 (2026-10-24)

Step 4 of docs/scope/63-homebrew-store.md: the Homebrew App Store and its store_check, from `hdd:\XSDK\m63s` and
`m63u`, against tools/net_http.py `--site` serving the store's test site (logs:
`results/2026-10-24-milestone-63-step-4/`):
- **Mbed TLS takes tools/store_catalogue.py's signatures:** the catalogue signed by the tool's standard-library ECDSA,
  P-256 with RFC 6979's nonces, verifies with `mbedtls_pk_verify` on the console, and one with a byte changed or signed
  with another key doesn't. store_check passed 12 of 12, each of the seven breaks of the store's tests/breaks.py
  failing the checks it names.
- **A catalogue kept on `hdd:` through `.part`, `fsync` and `rename` comes back** when the address answers nothing, an
  older signed one is refused, and a signed new address is followed on the next fetch.
- **stb_image 2.30 decodes a 1280x720 PNG on the console,** which the store scales to 768x432 and keeps, so the next
  showing reads it off the disk without the network; one whose SHA-256 isn't the signed one is never decoded.
- **The store draws its three screens at 720 lines** with Archivo through imgui-xenon, identical frames on two runs
  (`store/`), and shows the kept catalogue and screenshot with a notice when the address answers nothing
  (`store_offline/`).

## Installing, updating and removing, milestone 63 (2026-10-24)

Step 5 of docs/scope/63-homebrew-store.md: the store's store_check from `hdd:\XSDK\m63s` against tools/net_http.py
`--site`, and the store from `m63v` (logs: `results/2026-10-24-milestone-63-step-5/`):
- **miniz 3.1.2 unzips on the console** from memory, its byte order set big-endian, each file streamed to its `.part`
  through a SHA-256 checked against the catalogue's; a package whose SHA-256 isn't the signed one is never opened, and
  one file signed with a wrong hash leaves nothing of the install behind.
- **A download cut at half is taken up with a Range:** curl's `CURLOPT_RESUME_FROM_LARGE` from what the writer thread
  had put in the `.part`, net_http.py answering 206 for the other 134 of 268 bytes.
- **The journal holds:** `app.json.pending` renamed `app.json.part` is the commit point; a cut install laid out before
  it is taken back on the next start and one after it finished, the rename replacing app.json and each file as on
  2026-10-14 ("Files renamed on the console").
- **`remove` takes an empty folder as well as a file,** newlib's `remove` reaching xsdk's `unlinkat` without
  `AT_REMOVEDIR` (src/path.c); xsdk has no `rmdir`, and a folder with something left in it stays, its unlink failing
  with 0xC0000101, `STATUS_DIRECTORY_NOT_EMPTY`.
- store_check passed 21 of 21, each of the fourteen breaks of the store's tests/breaks.py failing the checks it names.

## Launching, and the store updating itself, milestone 63 (2026-10-24)

Step 6 of docs/scope/63-homebrew-store.md: store_check from `hdd:\XSDK\m63s`, the store from `m63ya` and `m63z`
(logs: `results/2026-10-24-milestone-63-step-6/`):
- **An app the store installed starts from its own folder with the store's path as launch data:** `xsdk_launch` of
  `game:\apps\launch-target\launch_target.xex`, a folder inside the store's, with `ExLoadedImageName` and its 0, 63
  bytes; launch_target found the path and launched the store back by it, and the store started again with launch data.
  Dropped to no data, launch_target can't come back and says so.
- **A running title updates itself:** store_check 0.0.0.1 installed 0.0.0.2 over the .xex it ran from, through the
  `.part` files and the `app.json.pending` to `app.json.part` journal, then `xsdk_launch` of its own
  `ExLoadedImageName` started the new one, which read 0.0.0.2 from its .xex; the store did the same from 0.1.0.0 to
  0.2.0.0, its page then saying Running. Step 1 had shown the rename over a running .xex.
- store_check passed 23 of 23 over its three starts, each of the seventeen breaks of the store's tests/breaks.py
  failing the checks it names.
