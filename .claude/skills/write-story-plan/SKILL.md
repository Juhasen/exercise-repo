---
name: write-story-plan
description: Turn an accepted spec into a story plan with files, functions, order and the smallest proving test per story.
---

# Write a story plan

```
# Story plan: <epic id>

Links: <spec>, <ADR>

## S1: <title>
- Criteria: AC1.1, AC1.2
- Change: <file>:<function> - <what changes>
- Order: 1. ... 2. ...
- Depends on: <other story or "none">
- Size: S | M | L
- Proving test: <test file>::<test name> - <what it asserts>
- Must not break: <behaviour> (<file:line>)

## Files
<Every file the implementation stage may create or edit, one per line, including `CMakeLists.txt` when a new test is registered. Nothing else may change.>

## Risks
```

Rules: keep the story ids of the spec (S1, S2, ...), because the implementation stage and the test plan refer to them; split a story as S2a, S2b and call a preparation step S0. Cite `file:line` for every existing function; one story fits one review; the file list is complete.
