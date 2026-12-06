# Known issues, gaps and workarounds

A map of where the repository records its own open problems, with the ones an agent is most likely to hit. **Nothing here is
new:** each item names its source. Items in `TODO.md` are unscoped; do not start one without agreeing it with the user.

## Open items in [TODO.md](../../TODO.md) (255 lines)

| Section | Items (headline only) |
|---|---|
| Runtime and display | `off_t` is 32 bits (milestone 79 closes it); stack overflow hangs the console; traps never reach the fault handler; `std::stacktrace` has no names; emulated TLS only; 720p on interlaced outputs; mutexes leak their critical section; a folder removed while open (`remove_all`); small GPU allocations take a 64 KiB page each; the Guide beyond milestone 37; a sharper scaler at 1080p; a second colour of text in a frame scatters it (milestone 64) |
| Toolchain | `__builtin___clear_cache` does nothing; a bare scalar uniform on xost's OpenGL path; Vulkan recording 10-12% slower since the calling-convention switch; C code can't name `char16_t`; xost's assembler off Python |
| GPU features left out of 11 to 18 | several multisampled targets; more target formats; cube/3D rest; occlusion sample counts; filtering of 10-10-10-2 and 16-bit float textures |
| GPU gaps | destination alpha; primitive restart; draws over 65535 indices; YCbCr borders; views of some mip levels; more texture formats; resolving part of a target; mipped linear textures |
| Costs measured but not chased | pushed draw's extra submit cost; constants between draws hold the GPU; Starship's scene loads stall audio |
| Tried and reverted | a ring the GPU loads push constants from |
| Questions the console hasn't answered | a 5 s wait that timed out in ms; the console's state after a long session; depth-bias slope; point mip filtering at halfway; linear filtering precision; predicate execs; partial constant writes that hang the GPU; vertex texture fetches; derivative of a quad vs a row |

## Known pitfalls for code written for the console

[docs/PITFALLS.md](../../docs/PITFALLS.md) (143 lines), each with "looks like / do / evidence". Headlines: big-endian data; plain
stores to GPU memory (use `volatile` 32-bit); writes the GPU doesn't see (`xsdk_gpu_invalidate`); constants in groups of four;
64 KiB GPU allocations; a mutex locked after it's freed corrupts the heap; sleeps take twice as long; open files can't be removed or
renamed; absolute POSIX paths; xost's GLSL subset; floats at unaligned addresses; colours in an enum; data held in LR; stack
overflows; ending under the Guide; Xenia's differences.

## Workarounds and facts that live in code or CLAUDE.md

- **GCC and `-fno-gcse`:** GCC 15.3's RTL PRE miscompiles 32-bit code with `-mpowerpc64` (drops a copy, passes a pointer as 0);
  `build.sh` turns it off.
- **Xenia function scanning:** no tail calls, no hot/cold splitting, import stubs first.
- **Write-combined memory:** 32-bit `volatile` stores only (`std` faults); copy with xsdk's own `memcpy`.
- **LR:** keep 32-bit values (see [../agent_policies/code-and-formatting.md](../agent_policies/code-and-formatting.md)).
- **`NtQueryVirtualMemory`** on title code and `.jit` returns `C000000D`; use `MmQueryAddressProtect`.
- **Network checks** need `net_host.txt` and `tools/net_echo.py` running on the PC.
- **A title ending by itself with the Guide open hangs** (TODO.md, "The Guide, beyond milestone 37").

## Stale or inconsistent documents (found while writing this, 2026-12-06)

- `CLAUDE.md` and `docs/GETTING_STARTED.md` use the author's paths (`/mnt/z/Xbox-360-SDK`, `wsl -d Debian`, `C:\Users\Mena\...`).
- `README.md` says every milestone "up to 58 has passed ... as of 2026-10-21"; later milestones came after it
  (`SCOPE.md` itself stops listing at 61).
- `docs/PARITY.md` states it is out of date wherever `SCOPE.md` or `TODO.md` disagree with it.
- `results/2026-10-20-milestone-55/README.md` says M55 is not console-ready; the later acceptance folder records the pass.
- `docs/scope/` has no document for milestones 43, 59, 60, 62, 74, 75, 76: no documents in the repo, status unknown (1 to 35 live in `SCOPE.md`).

## Milestone 79's findings

`docs/scope/79-findings.md` (298 lines; F1 to F20) records problems found by reading libstdc++, newlib and xsdk: time zones, the
configure macros libstdc++ skips for a newlib target, `<uchar.h>`, the mutex, the stacktrace link, the build split. Read it
before touching `std::filesystem`, `<chrono>` or `<stacktrace>` ([../project_state/current-work.md](../project_state/current-work.md)).
