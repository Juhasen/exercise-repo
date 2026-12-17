---
name: act-6
description: Act 6 of the workshop. Implements the EPIC-112 stories test-first, only in the files from the story plan, and writes the validation report.
model: sonnet
disable-model-invocation: true
allowed-tools: Read Grep Glob Edit Write Bash(cmake *) Bash(ctest *) Bash(build/*) Bash(git diff *) Bash(git status *) Bash(git rev-parse *) Agent Skill(validate)
---

# Act 6: Implementation and validation

Input: `work/EPIC-112/story-plan.md` (the *Files* section), `work/EPIC-112/test-plan.md`, the spec.

Story: $ARGUMENTS. Without an argument, implement S1 only.

Done when: `ctest --preset <preset>` exits 0 and includes the new tests of the story.

## Rules

- Edit only the files listed in the *Files* section of the story plan. If another file must change, stop and ask.
- Test first: for each story write the automated tests from the test plan, run them, see them fail for the expected reason, then implement.
- Build and test with the preset from `CLAUDE.md` (`cmake --build --preset <preset>` and `ctest --preset <preset>`).
- After three failed attempts at the same test, stop. Write what you tried and the last error into `work/EPIC-112/validation.md` and ask for help.
- No new dependencies, no network, no changes to `docs/`.

## Steps

1. For the story: tests, red, implementation, green. Keep the change small.
2. Run the full test suite at the end.
3. Use the `validate` skill to write `work/EPIC-112/validation.md`: every command with its exit code, every test case from the test plan with pass, fail or not run.

## Gate 2 (part 1)

7-line status: story done, tests added, suite result with exit code, cases not run, files changed. Next: act 7 in a fresh session.
