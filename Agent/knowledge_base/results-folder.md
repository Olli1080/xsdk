# `results/`: the evidence record

207 folders, about 1,770 files, about 73 MB at the time of writing (2026-12-06, counted from the working tree).
`results/` is committed on purpose: it is where "the console showed this" lives, and `docs/HARDWARE.md` cites it. Do not
delete, rename or "clean" it; add to it.

## Naming

`results/<YYYY-MM-DD>-<description>/`. The date is the day of the run. What the description names:

| Pattern | Examples | Count (approx.) |
|---|---|---|
| `milestone-NN[-step-K]`, with `-2`, `-3` for repeat runs | `2026-10-10-milestone-5-3`, `2026-10-17-milestone-44-step-1`, `2026-12-06-milestone-79-step-1` | 104 |
| `probe-<name>[-N]` | `2026-10-10-probe-ring-4`, `2026-10-10-probe-resolve-8`, `2026-10-10-probe-720p-5` | 46 |
| `vulkan4xenon-milestone-NN` | `2026-10-16-vulkan4xenon-milestone-28`: facts found while building vulkan4xenon on xsdk | 9 |
| a topic | `abi-probe`, `clocks`, `kernel-entry`, `sdl-check-N`, `gpu-allocations`, `malloc-16` | the rest |

197 folders are from October 2026, 8 from November, 2 from December. A suffix `-2`, `-3` is a later run of the same thing
(often after a fix); read the highest one for the outcome and the earlier ones for the path.

## What is inside a folder

- `README.md` in **49 of the 207 folders** (158 hold logs only; the milestone's `docs/HARDWARE.md` entry then says what they show):
  what ran, from which commit and build target, what it showed, what is left to run. Early READMEs can be **stale**: for example
  `2026-10-20-milestone-55/README.md` says M55 is not console-ready, while `2026-10-21-milestone-55-acceptance/README.md` records
  the pass with diagnostics v4. Read the newest folder for a milestone.
- `*.log` (about 1,400 files): the title's log, copied from the console, named after the `.xex` or the case. Raw output;
  never "tidy" it.
- Captures (`*.png`, 48 files), patches that built the run (`*.patch`), generated headers or scripts (`*.c`, `*.py`, `*.sh`, `*.S`),
  data (`*.json`, `*.txt`) and a few binaries (`*.xex`, `*.bin`).
- `SHA256SUMS` in acceptance folders (for example `2026-10-21-milestone-55-acceptance/`, `2026-10-21-milestone-58/acceptance/`)
  lists the hashes of unchanged logs; keep those logs byte-identical.
- READMEs refer to `local/...` and `Z:\Xbox-360-SDK\local\...` for raw runs. `local/` is git-ignored and not in this
  checkout: those paths cannot be followed here.

## How to add one

1. The run is the user's: ask for the log (and capture), unmodified.
2. Create `results/<date>-<milestone-or-probe>/`, put the logs there, and write a `README.md`: the commit and build target, the
   command or title that ran, what each log shows, what remains.
3. Cite the folder from `docs/HARDWARE.md` (the section for the fact), the scope document's step, and the commit message.
4. Do it in the commit that records the run; don't commit logs for runs that did not happen.

## Where to start

- A milestone: its row in [../project_state/milestones.md](../project_state/milestones.md), then `docs/scope/NN-*.md`, then the
  folders `results/*milestone-NN*`.
- A console fact: `docs/HARDWARE.md` by topic ([hardware-md-index.md](hardware-md-index.md)); its entry names the results.
- Milestone 79: `results/2026-12-06-milestone-79-step-1/` (compiler/configure/link views of 71 library features; nothing ran on the
  console) and `results/2026-12-06-milestone-79-step-2-spike/` (a 64-bit `off_t` spike; `probe_large_file` awaits a console run).
