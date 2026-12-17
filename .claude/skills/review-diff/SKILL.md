---
name: review-diff
description: Review a diff along one axis (Standards, Spec or Security) and report findings with evidence. Read-only.
allowed-tools: Read Grep Glob Bash(git diff *)
---

# Review a diff

Current uncommitted change, for reference:

!`git diff HEAD --stat`

If you were given a patch file, review that file instead. Review only along the axis you were given:

- **Standards**: `CLAUDE.md`, `.claude/rules/`, the style of the surrounding code.
- **Spec**: every acceptance criterion of the spec is implemented and tested; nothing extra.
- **Security**: wrong allow decisions, stale or mixed policies, data races, audit lines that cite the wrong rule, unchecked input.

For every finding:

```
### <short title>
- Finding: ...
- Evidence: <file:line or command output>
- Confidence: high | medium | low
- Missing evidence: ...
- Next check: ...
```

On every axis: a changed note in `knowledge/` must keep valid OKF frontmatter (`type`, `generated`, `sources`; `verified: true` only with `verified_by`).

No finding without evidence. Say "no findings" when there are none. Do not edit files.
