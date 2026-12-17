---
name: act-7
description: Act 7 of the workshop. Two-axis review of the EPIC-112 change by three independent reviewers (Standards, Spec, Security). Ends at gate 2.
model: opus
disable-model-invocation: true
allowed-tools: Read Grep Glob Bash(git diff *) Bash(git log *) Bash(git add -N *) Write(work/EPIC-112/**) Edit(work/EPIC-112/review.md) Agent Skill(review-diff)
disallowed-tools: Edit(src/**) Write(src/**) Edit(tests/**) Write(tests/**)
---

# Act 7: Two-axis review

Input: the change from act 6, `work/EPIC-112/spec.md`, `work/EPIC-112/validation.md`, `CLAUDE.md`, `.claude/rules/`.

## Steps

1. Save the change: `git add -N src tests` (so new files show up), then `git diff <base> > work/EPIC-112/diff.patch` (base: the commit before act 6, ask if unsure). Reviewers read this file, not the chat.
2. Start three `reviewer` subagents in parallel. Tell each to read `.claude/skills/review-diff/SKILL.md`, follow it and review `work/EPIC-112/diff.patch` along one axis:
   - **Standards**: does the change follow `CLAUDE.md` and `.claude/rules/`?
   - **Spec**: does the change do what `spec.md` asks, all criteria, nothing more?
   - **Security**: can the change produce a wrong allow, a decision based on a stale policy, or an audit line that cites the wrong rule?
   Give each only the file paths and its axis.
3. Merge the results into `work/EPIC-112/review.md`. Every finding uses this format:

   ```
   ### <short title>
   - Finding: <what is wrong>
   - Evidence: <file:line in the diff or the code, or command output>
   - Confidence: <high | medium | low>
   - Missing evidence: <what would confirm or refute it>
   - Next check: <the command or test that settles it>
   ```

4. Drop findings without evidence into a separate *Unsupported* section; do not mix them with real findings.
5. Put one decision table at the top of `review.md`: finding, axis, decision (fix, accept as is, reject), reason. When reviewers contradict each other, settle it in the table and say why.

## Gate 2

7-line status for the TL: findings per axis, blockers, validation result, what was not verified, recommendation: merge or not. The TL decides.
