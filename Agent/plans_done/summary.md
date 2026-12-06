# Plans done

xsdk keeps its finished plans where the project itself keeps them: **scope documents in `docs/scope/`, `SCOPE.md` §4 for milestones 1
to 35, console results in `results/` and `docs/HARDWARE.md`**. This folder does not copy them; it points. No separate plan
write-ups have been made here yet. When an agent finishes a plan of its own, add a short file here (what was agreed, what shipped, the
commits, what was left out) and link it below.

## Finished work, by where to read it

| Work | Plan | Evidence |
|---|---|---|
| Milestones 1 to 10: loader, runtime, C++23 runtime, command processor, cleared screen, triangle, texture, render to texture, pacing, 720p | `SCOPE.md` §4 items 1 to 10 | HARDWARE.md ([hardware-md-index.md](../knowledge_base/hardware-md-index.md)); `results/2026-10-10-*` |
| Milestones 11 to 35: GPU state, throughput, memcpy, Dusklight platform, calling convention, hardware-thread placement, MSAA, fences, HiZ, unrolling | `SCOPE.md` §4 items 11 to 35 | HARDWARE.md sections of the same names; `results/2026-10-1*` |
| Milestones 36 to 39, 41, 44 to 58 | [docs/scope/](../../docs/scope/) `36-` to `58-` (not 40, 42) | "Agreed and done" lines in `SCOPE.md` §4; `results/*milestone-NN*` |
| Standing scope: networking (sockets, TLS 1.2) | [docs/scope/networking.md](../../docs/scope/networking.md) | done 2026-10-14; HARDWARE.md "Sockets in xsdk", "TLS 1.2 through Mbed TLS" |
| Milestones 61, 63, 64, 70 | `61-fast3d`, `63-homebrew-store`, `64-starship-rom-extraction`, `70-mono` | commits "Record milestone N on the console ..."; HARDWARE.md 2026-10-22 to 25, 2026-10-31 |
| Milestone 77 steps 1 to 4, 78 steps 1 and 2 (exFAT; **unconfirmed**, derived from documents and git log) | `77-exfat`, `78-exfat-hdd` | commits of 2026-11-14 to 16; `results/2026-11-1*` (steps beyond these: read the documents) |
| Milestone 79 step 1 (inventory) and the step 2 spike | [79-cpp-library.md](../../docs/scope/79-cpp-library.md) | `results/2026-12-06-milestone-79-step-*` |

Status rules: "done" means the scope document or SCOPE.md says so, or a "recorded on the console" commit exists; the full table with
caveats is [../project_state/milestones.md](../project_state/milestones.md). A milestone is done only when the console passed its test
(CODE_GUIDELINES §12), not when Xenia did.
