---
name: act-3
description: Act 3 of the workshop. Writes the EPIC-112 spec from the ADR and runs an independent spec review in a fresh subagent. Ends at gate 1.
model: opus
disable-model-invocation: true
allowed-tools: Read Grep Glob Write(work/EPIC-112/**) Edit(work/EPIC-112/**) Agent Skill(write-spec) Skill(review-spec)
disallowed-tools: Edit(src/**) Edit(tests/**)
---

# Act 3: Spec and spec review

Input: the epic, `docs/adr/0001-*.md`, `knowledge/fwpe.md`, `GLOSSARY.md`.

## Steps

1. Use the `write-spec` skill to write `work/EPIC-112/spec.md`. Use the interface from the epic exactly (`fwpe_reload`, `Decision.rule_id`). Split the work into at most three stories (S1, S2, S3), each testable on its own.
2. Every acceptance criterion is observable: an input, an action, an expected output. No "should work correctly".
3. ./references/api-guide.md. 
3. Start a fresh subagent with the `reviewer` agent. Tell it to read `.claude/skills/review-spec/SKILL.md` and follow it. Give it only the file paths, not your reasoning. Save its answer as `work/EPIC-112/spec-review.md`.
4. Read the review. For each finding: accept and fix the spec, or reject with a reason in the review file. Do not silently drop findings.

## Gate 1

The act ends at a human gate. Print a 7-line status for the TL: spec path, stories, open `[NEEDS CLARIFICATION]` items, review findings accepted and rejected, what was not verified. The TL accepts or rejects the spec. Do not start the story plan.
