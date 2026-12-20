---
name: review-diff
description: Review a diff along one axis (Standards, Spec or Risk) and report findings with evidence. Read-only.
allowed-tools: Read Grep Glob Bash(git diff *)
---

# Review a diff

Current uncommitted change, for reference:

!`git diff HEAD --stat`

If you were given a patch file, review that file instead. Review only along the axis you were given:

- **Standards**: `CLAUDE.md`, `.claude/rules/`, the style of the surrounding code, and the smell baseline below.
- **Spec**: every acceptance criterion of the spec is implemented and tested; nothing extra.
- **Risk**: risks named in the spec or ADR that no test covers or that sit in *Not verified*, wrong decisions, stale state, concurrency, wrong evidence in logs, unchecked input. Judge by the artifacts and the diff summary, not by reading every line.

Smell baseline for the Standards axis (adapted from Matt Pocock's `code-review`, after Fowler's *Refactoring*, ch. 3). Each smell is a judgement call, never a hard violation, and a documented rule of this repo overrides it. Skip what tooling already enforces.

- **Mysterious Name**: a name that does not reveal what the thing does or holds. Rename it.
- **Duplicated Code**: the same logic in more than one place of the change. Extract it.
- **Feature Envy**: a function that uses another type's data more than its own. Move it.
- **Data Clumps**: the same few fields travel together. Bundle them into one type.
- **Primitive Obsession**: a primitive or string stands in for a domain concept. Give it a small type.
- **Repeated Switches**: the same switch or if-cascade on one type recurs. Share one map or use polymorphism.
- **Shotgun Surgery**: one logical change forces edits across many files. Gather what changes together.
- **Divergent Change**: one file is edited for several unrelated reasons. Split it.
- **Speculative Generality**: abstraction or parameters for needs the spec does not have. Delete it.
- **Message Chains**: long `a.b().c().d()` walks. Hide the walk behind one method.
- **Middle Man**: a function that only delegates. Call the real target.

The axes stay separate: a change can pass Standards and fail Spec or the other way round. Do not merge or rerank findings across axes.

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
