---
name: act-5
description: Act 5 of the workshop. Writes the EPIC-112 test plan with automated and manual cases traced to the acceptance criteria.
model: sonnet
disable-model-invocation: true
allowed-tools: Read Grep Glob Write(work/EPIC-112/test-plan.md) Edit(work/EPIC-112/test-plan.md) Agent Skill(write-test-plan)
disallowed-tools: Edit(src/**) Write(src/**) Edit(tests/**) Write(tests/**)
---

# Act 5: Test plan

Input: `work/EPIC-112/spec.md` and the knowledge note. Act 4 runs in parallel: read `work/EPIC-112/story-plan.md` only if it already exists, and do not wait for it.

## Steps

1. Use the `write-test-plan` skill to write `work/EPIC-112/test-plan.md`.
2. Every acceptance criterion has at least one case. Every case names its criterion.
3. Split cases into *Automated* (tinytest, registered in CMake; name the test file and test name) and *Manual* (steps a manual QA runs with the `fwpe` CLI and the files in `samples/`).
4. Include cases for the facts in the knowledge note that surprised people: if the code behaves differently from the docs, test what the spec requires, not what the docs say.
5. For every case: input files or data, command, expected output, and how a failure looks.

## End of act

7-line status: plan path, number of cases per criterion, gaps, what was not verified. Next: act 6 in a fresh session.
