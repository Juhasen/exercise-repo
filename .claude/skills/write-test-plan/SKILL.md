---
name: write-test-plan
description: Write a test plan traced to acceptance criteria, split into automated and manual cases.
---

# Write a test plan

```
# Test plan: <epic id>

Links: <spec>, <story plan>

## Coverage
| Criterion | Cases |
|---|---|

## Automated
### T1: <name>
- Criterion: AC1.1
- Seam: <function or CLI command the test drives>
- Test: tests/<file>.cpp :: <test name>
- Command: ctest --preset <preset> -R <test name>
- Input: <files or data>
- Expected: <observable result>
- Failure looks like: <message or wrong value>

## Manual
### M1: <name>
- Criterion: ...
- Steps: <fwpe commands with samples/ files>
- Expected: ...

## Not covered
<Criteria without a case, and why.>
```
