# Agent documentation: xsdk

Index for agents working in `tools/xsdk`, a from-scratch Xbox 360 homebrew SDK (cross toolchain `powerpc-xsdk-elf`, C runtime and
POSIX layer, a GPU layer for Xenos, xost's shader compiler, the XEX packer). Written 2026-12-06 from the repository (documents,
Makefile, build script, sources' heads, `git log`); **nothing was built or run**, and the checkout was being edited by another session.
Where something could not be verified the file says so.

Entry point from the repository root: [../AGENTS.md](../AGENTS.md). **[../CLAUDE.md](../CLAUDE.md) holds the working rules and is
authoritative;** where a file here differs from it, follow `CLAUDE.md` and tell the user. The repository already documents itself
heavily, so these files are a map and a set of rules that point to those documents rather than copy them.

| Folder | What is in it |
|---|---|
| [agent_policies/](agent_policies/summary.md) | What an agent must respect: scope and milestones, evidence, code and formatting, git, testing and hardware, toolchain and environment |
| [Analysis/](Analysis/summary.md) | Index and template for future investigations (none written yet) |
| [knowledge_base/](knowledge_base/summary.md) | Documents map, `HARDWARE.md` by topic, `results/`, tests and breaks, xost and the reference clones, Xenia vs the console, known issues |
| [plans_done/](plans_done/summary.md) | Finished plans, as pointers to their scope documents and results |
| [plans_wip/](plans_wip/summary.md) | Milestone 79 and the open, paused and proposed scopes |
| [project_state/](project_state/summary.md) | Build commands, this machine, source areas, the milestone list, the current work |

## Where to look first

- "May I do this?" (build, commit, scope a feature, touch a file) → [agent_policies/summary.md](agent_policies/summary.md)
- "How do I build or run it?" → [project_state/commands.md](project_state/commands.md)
- "Where does the work stand, and how do I get running on another machine?" → [../docs/HANDOFF.md](../docs/HANDOFF.md), then
  [project_state/current-work.md](project_state/current-work.md) and `git status`
- "Which milestone covers this, and how far did it get?" → [project_state/milestones.md](project_state/milestones.md)
- "Where is X in the source?" → [project_state/source-areas.md](project_state/source-areas.md)
- "What did the console show about X?" → [knowledge_base/hardware-md-index.md](knowledge_base/hardware-md-index.md), then `results/`
- "Can I trust this Xenia result?" → [knowledge_base/xenia-vs-console.md](knowledge_base/xenia-vs-console.md)
- "Something odd happens" → [knowledge_base/known-issues.md](knowledge_base/known-issues.md)

## Keeping these files current

- Each file at 400 lines or fewer and about one aspect; split when it grows and update the folder's `summary.md`.
- Every folder has a `summary.md` linking its children; add a link when you add a file.
- Prefer a link and one line over a copy of text that lives in `CLAUDE.md`, `CODE_GUIDELINES.md`, `SCOPE.md`, `docs/` or `results/`.
- Dated facts ("checked 2026-12-06") go stale: re-check before relying on a path, a count or a status.
- Do not record secrets, credentials or the user's network details beyond what the repository already contains.
- These files are written in English, like the repository's documents.
