---
name: write-pr
description: Write the pull request text from the ticket, the spec and the validation report. Does not push or open the pull request.
allowed-tools: Read Grep Glob Skill(mattpocock-skills:pr) Write(work/**) Bash(git diff *) Bash(git log *) Bash(git status *)
---

# Write the PR text

Input: `work/<id>/ticket.md`, `spec.md`, `validation.md`, `review.md`. Output: `work/<id>/PR.md`.

```
# <ticket id>: <what changed, as a short sentence>

Closes: <issue link or ticket id>

## Why
<The business need in two or three sentences. Link the spec.>

## Summary
<The smallest view that makes the point: pseudocode of the logic, a call tree, a shallow file tree or a diff-sketch. Behaviour first, then the files. Link the spec and the ADR instead of repeating them.>

## Evidence
- **Before:** <the failing test run or output, with the command>
  **After:** <the passing test run or output, with the command>
  Execution-based evidence only: copy it from `validation.md`.

## Merge danger
**Door:** one-way or two-way (can the change be rolled back cheaply?)
**Blast radius:** <one word, then who or what is affected>

## How it was checked
| Command | Exit code | Result |
|---|---|---|
<Copy from validation.md. Never write "tests pass" without the command.>

## Not verified
<Copy from validation.md and review.md.>

## Review notes
<Findings that were accepted, fixed or rejected, one line each, with the decision.>
```

If the skill `mattpocock-skills:pr` is available, call the Skill tool with it for the Summary, Evidence and Merge danger sections and keep the other sections below. If not, use the structure here, which is adapted from the same skill (MIT, see `THIRD-PARTY-NOTICES.md`). Skip preambles, keep prose brief and use the words of `GLOSSARY.md`.

Rules: facts only from the artifacts; no claim the validation report does not support; no secrets or internal host names. Do not run `git push` or `gh pr create`. Return a status of at most 7 lines.
