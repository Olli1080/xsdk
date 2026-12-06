# Evidence and sources

Every claim about the kernel, the XEX format or Xenos needs evidence, and the code or the commit says which.

## The rule

- **Allowed sources:** Xenia (and its source), libxenon, xost, other public reverse engineering, or a hardware result
  from the user's console. Say which one. ([CLAUDE.md](../../CLAUDE.md); [CODE_GUIDELINES.md](../../CODE_GUIDELINES.md)
  §1.3)
- **Not allowed:** Microsoft tooling, leaked SDK material, OpenXeChain. ([CLAUDE.md](../../CLAUDE.md); CODE_GUIDELINES
  §2; [SCOPE.md](../../SCOPE.md) "Constraints")
- **Anything else is "unverified"** until hardware settles it, and is marked so.
- **The console beats Xenia.** Where they differ the console wins, and the code says so in one line (CODE_GUIDELINES
  §10).
- **Measure, don't guess.** Performance claims need numbers from the console; an optimization that cannot show a
  measured win is reverted (CODE_GUIDELINES §1.4).
- **Behaviour no header in this repository states** gets one comment line naming its source, in `SCOPE.md`'s form:
  `// r13 holds the thread's PCR (xenia:src/xenia/cpu/thread_state.cc:55)` (CODE_GUIDELINES §11).

## Citation prefixes used in the repository

| Prefix | Means | Where it lives |
|---|---|---|
| `xenia:<path>:<line>` | Xenia source, relative to `reference/xenia/`; SCOPE.md pins commit `95a5c3e` | `xenos-toolchain/reference/xenia` (not tracked) |
| `libxenon:<path>:<line>` | libxenon, relative to `reference/libxenon/libxenon/` | `xenos-toolchain/reference/libxenon` (not tracked) |
| `xost:<path>:<line>` | the shader toolchain, relative to `xenos-toolchain/` (in git since 2026-10-14); older commits are cited by hashes of xenosworks/xenos-toolchain | `xenos-toolchain/` |
| `docs/HARDWARE.md, "<section>"` | a console result, by section title | `docs/HARDWARE.md` |
| `results/<date>-<name>/` | the logs and captures behind a result | `results/` |
| `vulkan4xenon:…`, `dusklight:…`, `xcn:…`, `gcc:…` | other projects' files cited by a short prefix; not checked out here | outside this repository |

## What is and is not on disk here (checked 2026-12-06)

- `xenos-toolchain/reference/` does **not** exist in this checkout, and neither does `xenos-toolchain.zip`. So an
  agent here cannot re-read a `xenia:` or `libxenon:` citation from the repository; do not claim to have verified one beyond the
  spot-check below. `SCOPE.md` says
  both clones came from that zip. If the user restores it, the folder stays out of git (see
  [git-and-artifacts.md](git-and-artifacts.md)).
- **Spot-check, 2026-12-06:** Xenia at `95a5c3ee250f80c3b9d139658649d9ffb6db3eec` (the commit `SCOPE.md` pins as `95a5c3e`; the same
  commit is in `xenia-project/xenia` and `xenia-canary/xenia-canary`) was fetched shallow from GitHub into a temporary folder outside
  the repository and read, not built or run. These citations were confirmed: `thread_state.cc:55` (r13 = PCR address),
  `xthread.cc:378` (a host thread per guest thread), `ppc_scanner.cc:204` (forward-branch target extends the function),
  `xboxkrnl_io.cc:102` (`share_access` is a parameter and nothing in the function uses it), `ppc_emit_memory.cc:1132-1135` (`icbi` is a
  `Nop`), `xam_net.cc:542-546` (`XNetDnsLookup` is a stub), `xevent.cc:65-68` (pulse on the host event), `xobject.cc:290-298`
  (`WaitAll` returns success), `xthread.cc:717-736` (priority in five bands), `ppc_emit_control.cc:418` (`mcrf`) and
  `ppc_emit_alu.cc:916` (`rldicx`) both `XEINSTRNOTIMPLEMENTED`, `xboxkrnl_io_info.cc:170` (rename class handled as a size only).
  **libxenon** was fetched the same way from `github.com/Free60Project/libxenon` (HEAD `f6e99c5`, 2026-06-17, **the state checked**; older states may differ, as the commit the project used is not recorded; chosen because its
  `libxenon/drivers/xenos/` layout matches the citations' `reference/libxenon/libxenon/` root; the commit the project used is not
  recorded, so line numbers could have drifted, but these matched): `xe.c:240-247` (microcode readback loop through register
  0x07E8, 0x900 words), `xe.c:21-23` (ring sizes), `xe.c:336` (`Xe_pSetup`), `xe.c:398` (`Xe_pGInit0`), `xe.c:750` (`Xe_pUnlock`),
  `xenos.c:391` (`AVIVO_D1MODE_DATA_FORMAT` 1 for interlaced).
  Not checked: the other CLAUDE.md line ranges, the remaining `libxenon:` citations, and the Xenia Canary executable (not downloaded: a
  binary from the internet is not run here). The clone is in the session's scratch folder and may be cleared; it was not added to the
  repository.
- The kernel disassembly behind `plugins/exfat/kernel_seam.md` is the author's own work (an IDB, not in the repository);
  that file says "nothing here has run on a console yet" for what it describes. Treat it as unverified.

## Source copied from Xenia or libxenon

- Code or tables taken from Xenia or libxenon keep their BSD-3 notice and name their source file (CODE_GUIDELINES §2).
  `THIRD_PARTY_NOTICES.md` lists the notices and what a game built with xsdk ships. Add to it when you add such code.
- xost's ISA tables are transcribed from Xenia's `ucode.h` under BSD-3 (`xenos-toolchain/xdis/xenos_ucode.py`).
- xost's test corpus of XDK compiler output is "of disputed provenance"; the toolchain only reads it as test vectors,
  and xsdk does not carry it (xenos-toolchain/README.md, "History").
- The command processor microcode is never committed (SCOPE.md §3.2; xsdk passes no microcode).

## Never commit

Microsoft binaries, retail executables, firmware or kernel dumps, keys, the command processor microcode, XDK compiler
output, build output (CODE_GUIDELINES §2). `local/` holds files that must stay out of git. See
[git-and-artifacts.md](git-and-artifacts.md).
