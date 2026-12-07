# Open scopes and backlog

Milestones 65 to 67, 71 to 73, 77 and 78 are **unconfirmed**: their state is derived from scope documents and `git log`, and the user
could not confirm it (2026-12-06). Milestones 43, 59, 60, 62, 74 to 76 have no documents in the repository, and their status is unknown.

Read from `SCOPE.md` §4, `docs/scope/*.md` and `TODO.md` on 2026-12-06. Statuses are as those documents record them; check the
document and `git log --grep='milestone NN'` before acting.

## Paused, proposed or only scoped

| # | Document | State | Note |
|---|---|---|---|
| 40 | [40-fault-handler](../../docs/scope/40-fault-handler.md) | paused 2026-10-15 after its probe | HARDWARE.md "How the kernel hands a title its faults"; TODO.md: traps never reach the handler on the user's console, stack overflow hangs it |
| 42 | [42-target-formats](../../docs/scope/42-target-formats.md) | proposed, not agreed | README says its formats came with vulkan4xenon milestone 25 |
| 65 | [65-retroarch](../../docs/scope/65-retroarch.md) | agreed 2026-10-25 | work in forks; xsdk has the scope commit |
| 66, 67 | [66-ppsspp](../../docs/scope/66-ppsspp.md), [67-flycast](../../docs/scope/67-flycast.md) | started at the user's word; defaults "mine, to be changed" | PowerPC recompiler backends |
| 68 | [68-gamecube](../../docs/scope/68-gamecube.md) | agreed 2026-10-26 | JIT machine |
| 69 | [69-usb-ethernet](../../docs/scope/69-usb-ethernet.md) | agreed 2026-10-28 | plugin DashLaunch loads |
| 71 | [71-gamecube-static-recompiler](../../docs/scope/71-gamecube-static-recompiler.md) | paused (per 73) | |
| 72, 73 | [72-thp-movies](../../docs/scope/72-thp-movies.md), [73-colosseum-native](../../docs/scope/73-colosseum-native.md) | proposed 2026-11-03; 73 agreed as proposed | |
| 77, 78 | [77-exfat](../../docs/scope/77-exfat.md), [78-exfat-hdd](../../docs/scope/78-exfat-hdd.md) | steps 1 to 4 and 1 to 2 committed | later steps: read the documents. 78: the user's drive is swapped for a spare before any format; tell them before the first one |

SCOPE.md also lists "Waiting for a use": render targets of 64 bits and resolves into other formats, 128-bit textures, clearing eDRAM
without a copy, memory export from shaders, each a milestone only when something needs it or as XDK parity with a console test.

## `TODO.md` backlog (unscoped)

See [../knowledge_base/known-issues.md](../knowledge_base/known-issues.md) for its sections. Milestone 79 has closed 32-bit `off_t`,
`remove_all` on folders within folders, mutexes holding their critical section, `__clear_cache`, `char16_t` in C and
`std::stacktrace` names on the console (2026-12-07). Everything else needs agreeing before work begins.

## For the XbStore parent project

Known needs from the parent that depend on this repository: files over 2 GiB and `std::filesystem::space` (milestone 79); the
parent's notes are in its own `Agent/knowledge_base/xsdk-docs-map.md`.
