# Scope and milestones: agree first, build only that

Why it matters: xsdk is built milestone by milestone, each agreed with the user and proven on the console. An agent
that builds ahead of the agreed scope, or drops part of it quietly, breaks the project's main working rule.

## The rules

| Rule | Source |
|---|---|
| Agree on scope before starting a feature. Build only what was agreed and don't build ahead. The agreed scope is `SCOPE.md`. | [CLAUDE.md](../../CLAUDE.md), "Working rules" |
| Implement a kernel import, runtime piece or GPU feature when a milestone in `SCOPE.md` or a test needs it, not before. No speculative options, flags or extension points. | [CODE_GUIDELINES.md](../../CODE_GUIDELINES.md) §1.2 |
| One exception, parity: a feature that gives a title something the XDK does may come before any title needs it, **if** it comes with a test that exercises all of it on the console (agreed with the user, 2026-10-15). | CODE_GUIDELINES §1.2 |
| The hypervisor stays out: no HV or HVX calls. | CODE_GUIDELINES §1.2 |
| No abstraction, helper layer or generic mechanism until at least three real call sites need it. | CODE_GUIDELINES §1.1 |
| Be honest about support: never fake success. Anything not implemented fails with an error (`STATUS_NOT_IMPLEMENTED`, `ENOSYS`). | CODE_GUIDELINES §1.5 |
| If a rule gets in the way of correct code, change the rule in `CODE_GUIDELINES.md` first, in its own commit. Don't quietly break it. If a request conflicts with the guidelines, say so before writing code. | CODE_GUIDELINES intro; CLAUDE.md |
| Don't silently drop a feature or a scope item; ask first. (User rule, recorded by the parent project's [AGENTS.md](../../../../AGENTS.md); not stated in xsdk's own files.) | parent `AGENTS.md`, rule 2 |

## How a milestone is run (observed pattern, not written down as a rule)

This is read from `docs/scope/79-cpp-library.md`, `SCOPE.md` section 4 and `git log`. It is how the user and earlier
sessions have worked; follow it unless the user says otherwise.

1. **Propose in writing.** A scope document `docs/scope/NN-<name>.md` says why, what it takes (numbered steps), how it
   is verified, when it is done, and the decisions. Milestones 1 to 35 are only in `SCOPE.md` section 4; from 36 on
   each has a file (some milestones have none: see [../project_state/milestones.md](../project_state/milestones.md)).
2. **The user agrees.** The document then says "Agreed on <date>" and lists the decisions (for example
   `79-cpp-library.md`, "Decisions", 1 to 9). Items left out are listed "for the user to confirm", never dropped.
   Commits record it ("Agree milestone 79's scope", "Scope milestone 65 ...").
3. **Work in steps.** Each step builds, runs on the console where it touches the loader, the kernel ABI or the GPU,
   and leaves evidence in `results/<date>-<name>/` with a `README.md` that says what ran and what it showed (see
   [../knowledge_base/results-folder.md](../knowledge_base/results-folder.md)).
4. **Record what the console settled** in `docs/HARDWARE.md` in the same commit as the code that depends on it
   (CODE_GUIDELINES §10). Update `docs/GUIDE.md` and `docs/PARITY.md` for what a title gets, and take closed items
   out of `TODO.md` (79's "Done when").
5. **Each feature has a small test** in `tests/` that writes a pass/fail line to the test log, and a "break" that makes
   it fail on purpose (see [testing-and-hardware.md](testing-and-hardware.md)).
6. **Every commit builds** and is one logical change (see [git-and-artifacts.md](git-and-artifacts.md)).

## Traps for an agent

- `SCOPE.md` is the scope *and* a source list: its sections 2 and 3 are design recommendations with evidence, written
  before the code. Where `docs/HARDWARE.md` later settled a question, the HARDWARE entry wins (for example the
  microcode question, `SCOPE.md` section 3.2 "Answer").
- `TODO.md` items are "none scoped or started; each needs agreeing before work begins". Don't pick one up on your own.
- A scope document written in the first person ("the defaults below are mine", `66-ppsspp.md`, `67-flycast.md`) holds
  defaults an earlier session chose, to be changed at the user's word.
- Work for other repositories (the ports) is scoped here too (milestones 61, 64 to 73) but lives in forks such as
  `libultraship-xenon`; `CODE_GUIDELINES.md` §14 governs those.
