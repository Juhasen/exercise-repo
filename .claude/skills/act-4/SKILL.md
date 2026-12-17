---
name: act-4
description: Act 4 of the workshop. Turns the accepted EPIC-112 spec into a story plan with the exact files, functions and order of changes.
model: sonnet
disable-model-invocation: true
allowed-tools: Read Grep Glob Write(work/EPIC-112/story-plan.md) Edit(work/EPIC-112/story-plan.md) Agent Skill(write-story-plan)
disallowed-tools: Edit(src/**) Write(src/**) Edit(tests/**) Write(tests/**)
---

# Act 4: Story plan

Input: `work/EPIC-112/spec.md` accepted at gate 1, the ADR, the knowledge note. If the spec still has open `[NEEDS CLARIFICATION]` items that block a story, stop and list them.

## Steps

1. Use the `write-story-plan` skill to write `work/EPIC-112/story-plan.md`.
2. For each story: the files to change or create (`src/fwpe_api.h` is new), the functions involved with `file:line`, the order of changes, and the smallest test that proves the story.
3. Name the existing behaviour each story must not break, with the code location that implements it.
4. Add a *Files* section: the complete list of files act 6 may edit. Act 6 refuses to touch anything else.

## End of act

7-line status: plan path, stories, files listed, risks, what was not verified. Next: act 5 in a fresh session.
