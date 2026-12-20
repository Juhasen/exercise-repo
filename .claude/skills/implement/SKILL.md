---
name: implement
description: Implement one story of an accepted spec test-first (follows the tdd skill), only in the files of the story plan. Stops after three failed attempts.
allowed-tools: Read Grep Glob Edit Write Skill(mattpocock-skills:tdd) Bash(cmake *) Bash(ctest *) Bash(build/*) Bash(git diff *) Bash(git status *)
---

# Implement one story

Input: `work/<id>/spec.md`, `story-plan.md`, `test-plan.md`. The story id comes from the caller; without one, take the first story that is not done.

Done when: `ctest --preset <preset>` exits 0 and runs the new tests of the story.

0. If the skill `mattpocock-skills:tdd` is available, call the Skill tool with it and follow it. If it is not available (no plugin, no network), read `.claude/skills/tdd/SKILL.md` and `tdd/tests.md` instead: that is an adapted copy of the same skill. Either way, follow it for steps 2 and 3, with the seams taken from the test plan and not asked of a human: tests only at the seams named in the test plan, one vertical slice at a time (one test, one minimal change), red before green, no tautological tests.
1. Read the story in the plan: files, order, proving test, behaviour that must not break.
2. Write the automated tests of the story from the test plan, register them in `CMakeLists.txt` when needed, build and run them. They must fail for the expected reason. Quote that failure.
3. Implement the smallest change that makes them pass. Edit only the files listed in the *Files* section of the plan. If another file must change, stop and report it.
4. Run the whole suite with the preset from `CLAUDE.md`. Fix regressions you caused.
5. After three failed attempts at the same test, stop. Write what you tried and the last error to `work/<id>/implementation.md` and report that you are blocked.
6. Write `work/<id>/implementation.md`: story, files changed, tests added, command and exit code of the last full run, anything the plan did not foresee.

No new dependencies, no network, no changes to `docs/`. Say in `implementation.md` which `tdd` you used (plugin or local copy). Return a status of at most 7 lines.
