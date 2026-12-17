---
name: validate
description: Run the build and tests and write a validation report where a check passes only if it was executed.
allowed-tools: Read Grep Glob Bash(cmake *) Bash(ctest *) Bash(build/*) Bash(git diff *) Bash(git status *) Bash(git rev-parse *) Write(work/**) Edit(work/**)
---

# Validate

1. Configure, build and test with the preset from `CLAUDE.md`. Record each command and its exit code.
2. Go through the test plan. Each case is *pass* (you ran it and saw the expected result), *fail* (you ran it and saw something else) or *not run* (with the reason).
3. Write the report:

```
# Validation: <epic id>

Date: <YYYY-MM-DD>   Preset: <preset>   Commit: <git hash or "uncommitted">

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
