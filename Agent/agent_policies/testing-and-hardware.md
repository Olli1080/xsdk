# Testing, Xenia and hardware runs

## The rules

- **The console is the source of truth.** A feature is done when it builds without warnings, runs on the RGH console,
  and its test passes. Xenia Canary counts only as a **crash and smoke check**. (CODE_GUIDELINES §12; CLAUDE.md)
- **Hardware runs are the user's.** The user copies the `.xex` to the console over FTP, launches it from the dashboard
  and sends back the log. **Ask for a run only when a milestone or a question about the real kernel needs one**, and say
  what to copy, what to start and what you expect to see. Never claim a console result you have not been given. (CLAUDE.md)
- **Something that touches the loader, the kernel ABI or the GPU isn't proven until it runs on the console.**
  (CODE_GUIDELINES §10)
- **Each feature has a small test** in `tests/` that exercises it and writes a pass/fail line to the test log. Tests
  share one title (`xsdk_test`), so a hardware check is one upload and one launch. Bring-up questions that need their own
  title are `tests/probe_*.c`; checks that need a person at the console or another title are `*_check.c`. (CODE_GUIDELINES §12;
  [../knowledge_base/tests-probes-and-breaks.md](../knowledge_base/tests-probes-and-breaks.md))
- **Break it on purpose once.** Milestone scopes require each check to fail when the thing it checks is broken
  (79's "Verification": "each broken on purpose once"; `tests/breaks/` holds the patches and `tests/breaks/build.sh`
  builds the broken titles). A check that cannot fail proves nothing; Xenia's blind spots (below) are exactly where one
  can pass broken.
- **Timing limits are loose on the console:** short sleeps run about 2 ms long (docs/PARITY.md; 79's "Verification":
  within 10 ms of the limit, never early).
- **Hardware results go to `results/<date>-<description>/`** (CODE_GUIDELINES §12) and the facts to `docs/HARDWARE.md`,
  each entry with what ran, what happened and the date.

## Running the title and reading the log

- `build/xsdk_test.xex` runs every test and writes one pass/fail line each to `game:\xsdk_test.log`. **Every title's
  log is named after its `.xex`** (docs/HARDWARE.md, "Each title's log is named after its .xex"; README "Testing").
- The log can be read while the title runs (milestone 27); with a `net_log.txt` beside the `.xex` (PC address and port) it
  is sent as UDP datagrams to `tools/net_log.py`.
- **Network checks:** `xsdk_test`'s network checks talk to `tools/net_echo.py` on the PC. `net_host.txt` beside the `.xex`
  holds the PC's address and the port, as `192.168.0.125 7370`. Without both those checks fail. (CLAUDE.md) The address is
  the user's; ask for it, don't invent one.
- A step-by-step on reading logs is in docs/GETTING_STARTED.md §6 and §7.

## Xenia Canary: crash and smoke checks only

CLAUDE.md lists in detail what Xenia cannot check (time base, heap statistics, hardware-thread placement, file sharing,
renames, GPU registers and fence waits, `getaddrinfo`, parts of milestone 55's threads and waits, loops in shaders, the
`icbi` no-op, and more). **Read that list before trusting any Xenia result;** a summary by topic is in
[../knowledge_base/xenia-vs-console.md](../knowledge_base/xenia-vs-console.md). The operating rules:

- Launch it with the `.xex` path; it stays open after the title exits, so stop it after a few seconds.
- The title's log lands in its `cache` folder (`cache\xsdk_test.log`); `DbgPrint` output in `xenia.log`, and only with a
  `dbgprint.txt` beside the `.xex`.
- GPU tests need `--readback_resolve=full` and `--async_shader_compilation=false`.
- Xenia has no display controller, so display checks fail there. Xenia skips unimplemented instructions silently; every
  link runs `tools/xenia_scan.py` to list them.
- **Not available here:** CLAUDE.md names `C:\Users\Mena\Downloads\xenia_canary\xenia_canary.exe` ("may be moved"). That
  path does not exist on this machine (checked 2026-12-06), so Xenia runs are not possible unless the user supplies a path.
  The parent project says Xenia is "not used for XbStore so far".

## Host-side checks that run without the console

These are not console evidence for kernel questions; they check bookkeeping and tools (all need the WSL toolchain; see
[../project_state/commands.md](../project_state/commands.md)):

- `make m55_host_check`, `m55_flush_check`, `m55_heap_check` (milestone 55; CLAUDE.md: "cannot establish priority share,
  hardware-thread placement, or physical pages returned").
- `make exfat_check` (`tests/exfat_host/`): needs `mkfs.exfat`, `fsck.exfat`, `fuse-exfat` and loop devices, runs as root in WSL.
- `tests/check_store_catalogue.py`, `make store_catalogue_check`; `xenos-toolchain/tests/*.py` (one file at a time, in WSL).

## Milestone 55 specifics (from CLAUDE.md)

`NtQueryVirtualMemory(address, information, 0)` works on allocated virtual regions but returns `C000000D` for title code and
`.jit` (`results/2026-10-20-milestone-55/probe_query_memory.log`); use `MmQueryAddressProtect` for image protection. Only a zero
third argument is established. Xenia's `icbi` is a no-op, so JIT rewrite checks may fail there; GCC's cache-flush work is in
TODO.md; milestone 79 lifts that reservation for itself ([toolchain-and-environment.md](toolchain-and-environment.md), item 7).
