# Xenia vs the console: where a Xenia result cannot be trusted

**[CLAUDE.md](../../CLAUDE.md) holds the full, cited list and is authoritative; this is an index by topic so an agent knows when
to look.** A "fails in Xenia" or "passes in Xenia" line says nothing about the console in these areas. Xenia is for crash and smoke
checks only ([../agent_policies/testing-and-hardware.md](../agent_policies/testing-and-hardware.md)).

| Area | What Xenia does differently | Effect on a check |
|---|---|---|
| Display | no display controller | display checks fail there |
| Time base | runs at 50 MHz, the console at 49.875 MHz (docs/HARDWARE.md, "The time base runs at 49.875 MHz") | the check that the SDK's clock keeps the kernel's time fails |
| Memory statistics | `MmQueryStatistics` guesses reserved bytes, counts free pages in physical heaps only | heap reservation and growth checks fail |
| Threads | one host thread per guest thread (`xthread.cc:378`), no hardware-thread sharing; `KeSetBasePriorityThread` picks one of five bands | placement and priority checks fail; M55's priority sweep fails, so `m55_check` ends before the semaphore, page and written-code checks |
| File sharing | ignores `NtCreateFile`'s share access | "log can be read while open" passes even broken on purpose; `remove_all`'s open-folder behaviour cannot be probed |
| Renames | `NtSetInformationFile` takes the rename class and renames nothing | rename checks fail |
| GPU registers | hold what was last written | the fence-wait counter never counts; "a wait returns soon after its fence", the GPU clock and "leaving a hardware loop early costs nothing" fail |
| GPU shaders | control flow as one loop on the address; leaves a hardware loop pixel by pixel | the raster check of samples in loops' passes (derivative and LOD) fails in blue |
| GPU runs | needs `--readback_resolve=full` and `--async_shader_compilation=false` | otherwise the CPU sees stale resolves or skipped draws |
| DNS | `NetDll_XNetDnsLookup` is a stub | the `getaddrinfo` check fails |
| Sync objects (M55) | manual-reset pulse, non-owner mutant release and pending wait-all are wrong | those three checks fail |
| Virtual memory query | ignores the third argument of `NtQueryVirtualMemory`; image results are not console evidence | use `MmQueryAddressProtect`; only a zero third argument is established |
| Instruction cache | `icbi` is a no-op | JIT rewrite checks may fail; not console evidence |
| Missing instructions | skips `mcrf` and `rldic` (and others) silently | `tools/xenia_scan.py` lists them on every link; results through those functions are unreliable |
| Function boundaries | scans for a function's end; a forward `b` makes it take everything up to the target | the toolchain turns off tail calls and hot/cold splitting; `src/xsdk.ld` puts import stubs first |
| XEX checks | skips them | a broken XEX can run there (milestone 1's checks need the console, `tests/xex_checks.py`) |

Also in CLAUDE.md: the log and `DbgPrint` locations, launch rules and the `net_host.txt` convention. Xenia Canary's path in
CLAUDE.md does not exist on this machine.

Spot-checked against Xenia's source at `95a5c3e` on 2026-12-06: the list's DNS, `icbi`, `mcrf`/`rldic`, share-access, event-pulse, wait-all, priority-band and
host-thread rows ([../agent_policies/evidence-and-sources.md](../agent_policies/evidence-and-sources.md)). The rest is as CLAUDE.md states it.
