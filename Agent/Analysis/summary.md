# Analysis

Home for investigations: a question about the repository, the toolchain, the console or a port, answered with evidence and
kept so the next agent does not repeat it. **No analyses have been written yet.** Do not add one that was not done.

| File | What it is |
|---|---|
| [template.md](template.md) | The skeleton for an analysis: question, method, findings with evidence, result, what was not verified |

## How to use this folder

- One analysis per file, named `YYYY-MM-DD-<topic>.md`. Add it to the table above in the same change.
- **Not here:** hardware results go to `docs/HARDWARE.md` and `results/<date>-<name>/` (the project's evidence record, see
  [../knowledge_base/results-folder.md](../knowledge_base/results-folder.md)); a milestone's design findings go to its
  `docs/scope/NN-*.md` or `NN-findings.md` (as `docs/scope/79-findings.md` does). An analysis here is for what is not
  part of a milestone: a code-reading question, an audit, a "why does X behave so" for the next session.
- If an analysis shows a rule or a fact an agent will need again, add it to [../knowledge_base/](../knowledge_base/summary.md)
  or [../agent_policies/](../agent_policies/summary.md) and link to the analysis.
- A change of scope is the user's decision: an analysis may recommend, never agree. Ask.
