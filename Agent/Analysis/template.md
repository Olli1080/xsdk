# Template for an analysis

Copy this to `YYYY-MM-DD-<topic>.md` and fill it in. Delete this paragraph.

---

# <Topic>: <the question as a sentence>

- **Date:** YYYY-MM-DD
- **Author:** <agent or session>
- **Status:** open | answered | superseded by <link>
- **Scope:** <folders or documents looked at; what was deliberately not looked at>
- **Repository state:** commit hash, and whether the working tree held uncommitted work (say whose)

## Question

One or two sentences. What decision or task does the answer feed? Which milestone, if any (`docs/scope/NN-*.md`)?

## Method

What was read (files and line ranges, commits) and what was run (commands, with where: PC, WSL instance `xbox360-dev`,
Xenia, console). Say plainly if nothing was run.

## Findings

Numbered. Each names its evidence: `path:line`, a commit hash, a log under `results/`, a `docs/HARDWARE.md` section, an
upstream citation in the repository's form (`xenia:src/xenia/...:line`, `libxenon:...`, `xost:...`) or a console result with
its date. Keep what was observed apart from what is inferred, and mark anything not settled by the sources as
**unverified** (CODE_GUIDELINES §1.3).

1. ...
2. ...

## Result

The answer in a few lines. A recommendation is allowed; a change of scope is the user's decision.

## Not verified

What could not be checked here and what would settle it (for example "needs a console run", "Xenia cannot show this: see
CLAUDE.md", "the reference clone is not on disk").

## Follow-ups

Links to `../plans_wip/` entries, scope documents or knowledge-base files changed because of this analysis.
