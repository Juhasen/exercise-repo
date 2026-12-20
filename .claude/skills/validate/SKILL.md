---
name: validate
description: Build and test a change with the commands the repo documents, then write a validation report where a check passes only if it was executed. Works for any repo.
allowed-tools: Read Grep Glob Bash(cmake *) Bash(ctest *) Bash(build/*) Bash(git diff *) Bash(git status *) Bash(git rev-parse *) Write(work/**) Edit(work/**)
---

# Validate

1. Find how this repo builds and tests: `CLAUDE.md` or `AGENTS.md`, then `README`, then CI config or build files (`CMakePresets.json`, `package.json`, `Makefile`, `pyproject.toml` and similar). Use the documented commands, never invent them. If nothing documents them, stop and ask. The `allowed-tools` above only pre-approve the C++ commands of this sample repo; other commands need your approval. Run configure, build and test, and record each command and its exit code.
2. Go through the test plan (or the acceptance criteria of the spec when there is no test plan). Each case is *pass* (you ran it and saw the expected result), *fail* (you ran it and saw something else) or *not run* (with the reason).
3. Write the report:

```
# Validation: <ticket or epic id>

Date: <YYYY-MM-DD>   Build/test setup: <preset, script or command set>   Commit: <git hash or "uncommitted">

## Commands
| Command | Exit code | Notes |
|---|---|---|

## Test plan cases
| Case | Result | Evidence |
|---|---|---|

## Not verified
<Everything that was not executed. Never empty without saying so.>
```

4. If the change touches `knowledge/`, check the frontmatter of every changed note: `type` is present, `generated` and `sources` are filled, and `verified: true` only where a person is named in `verified_by`.

Never mark a case as passed from reading the code.
