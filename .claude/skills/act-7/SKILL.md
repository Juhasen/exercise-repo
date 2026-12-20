---
name: act-7
description: Act 7 of the workshop. Two-axis review of the EPIC-112 change by three independent reviewers (Standards, Spec, Risk) that read the artifacts and the evidence trail, not the code line by line. Ends at gate 2.
model: opus
disable-model-invocation: true
allowed-tools: Read Grep Glob Bash(git diff *) Bash(git log *) Bash(git status *) Write(work/EPIC-112/**) Edit(work/EPIC-112/review.md) Agent
disallowed-tools: Edit(src/**) Edit(tests/**)
---

# Act 7: Review of the evidence

Input: `work/EPIC-112/spec.md`, `story-plan.md`, `test-plan.md`, `validation.md`, `CLAUDE.md`, `.claude/rules/`. Nobody reads the code line by line here. The question is whether the artifacts prove that the change does what the spec asks.

## Steps

1. Save the change summary: `git status --short` and `git diff --stat <base>` (base: the commit before act 6, ask if unsure) into `work/EPIC-112/change-summary.md`. Reviewers read this list of files, not the chat.
2. Start three `reviewer` subagents in parallel. Give each only the file paths and its axis:
   - **Standards**: do the artifacts follow `CLAUDE.md` (every claim cites `file:line`, links instead of copies, pass only with command and exit code, `Not verified` present)? Are the changed files exactly the files in the *Files* section of the story plan? Is every changed note in `knowledge/` valid OKF (`type`, `generated`, `sources`, `verified: true` only with `verified_by`)?
   - **Spec**: trace every acceptance criterion of the spec to a case in the test plan and to a result in `validation.md`. List criteria without a case, cases marked *not run*, and anything in the change summary that the spec does not ask for.
   - **Risk**: which risks in the spec and ADR (stale decisions, partial policy, wrong rule in a log line, threads) have no test case or are listed under *Not verified*? What would a person check before merge?
3. Merge the results into `work/EPIC-112/review.md`. Every finding uses this format:

   ```
   ### <short title>
   - Finding: <what is wrong>
   - Evidence: <artifact and section, file:line, or command output>
   - Confidence: <high | medium | low>
   - Missing evidence: <what would confirm or refute it>
   - Next check: <the command or test that settles it>
   ```

4. Drop findings without evidence into a separate *Unsupported* section; do not mix them with real findings.
5. Put one decision table at the top of `review.md`: finding, axis, decision (fix, accept as is, reject), reason. When reviewers contradict each other, settle it in the table and say why.

## Gate 2

7-line status for the reader: findings per axis, blockers, validation result, what was not verified, recommendation: merge or not. The human reader decides.
