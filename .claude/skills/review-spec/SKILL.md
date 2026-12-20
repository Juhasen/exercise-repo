---
name: review-spec
description: Adversarial read-only review of a spec against the code and the epic. Use in a fresh context, never by the author of the spec.
allowed-tools: Read Grep Glob
---

# Review a spec

You did not write this spec. Look for what will break in implementation or acceptance. Check eight points:

1. Every requirement of the epic is covered by a criterion.
2. Every criterion is observable and testable as written.
3. The interface matches the epic exactly (names, types, files).
4. Claims about existing behaviour match the code (cite `file:line`).
5. Concurrency: only if the ticket touches shared state or threads; otherwise write "not applicable".
6. Failure paths: partial input, missing files, invalid data.
7. Nothing in the spec depends on `docs/` without checking the code.
8. Scope: nothing outside the epic, nothing missing from it.

For each finding use: Finding, Evidence (`file:line` or quote), Confidence (high, medium, low), Missing evidence, Next check. Severity: blocker, major, minor. "No material findings" is a valid result; do not invent findings to fill the list.

Return the review as your answer; the caller saves it. Do not edit the spec.
