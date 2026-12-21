# GH-1: fwpe diff reports only real changes

Closes: https://github.com/Juhasen/exercise-repo/issues/1 (GH-1)

## Why
The change board reads `fwpe diff` for every policy change. One added rule near the top made other rules look changed or moved, so the board stopped reading the diff. Spec: [spec.md](spec.md).

## Summary
Root cause: moved was decided by absolute position (`j != i`), and unnamed rules were paired by rank, so any insert or delete shifted everything below it.

```
policy_diff(old, new):
  pair_rules:  pass 1 named rules, k-th occurrence with k-th occurrence
               pass 2 unnamed rules by content
               pass 3 leftover unnamed rules by prio and order
               each old rule paired at most once
  mark_moved:  rule is moved if a paired same-prio rule has the opposite
               relative order in old and new (prio-changed pairs excluded,
               added and removed rules never take part)
  print:       classify per new rule: added, changed, moved, unchanged; rest removed
```

Files:
- `src/policy_diff.cpp`: `find_partner` and `unnamed_rank` replaced by `pair_rules`, new `mark_moved`
- `tests/diff_test.cpp` + `tests/data/diff/*.txt`: 14 tinytest cases, `diff` registered in `CMakeLists.txt`
- `knowledge/fwpe.md`: one-line edit (outside the story-plan file list, see Merge danger)
- `.claude/skills/write-spec/SKILL.md`: also modified in the working tree, not part of this ticket (unverified, not reviewed here)

Unchanged: summary line format, exit codes 0/1/2, `policy_diff` signature, `DiffSummary`, `main.cpp`.

## Evidence
- **Before** (`ctest --preset dev -R diff` after writing the tests, before the `src` change, from implementation.md): exit 1. S1: 4 of 9 diff tests failed (`insert_at_top_is_one_added`, `remove_one_line`, `append_low_prio`, `prio_change_is_changed_only`). S2: 2 tests failed (`unnamed_insert_not_changed`, `duplicate_names_identical_files`).
- **After** (`ctest --preset dev`, validation.md): exit 0, 3/3 passed (smoke, rule_id, diff).
- Manual `build/dev/fwpe.exe diff`: add one rule gives `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged` (exit 1); prio change gives `1 changed` (exit 1); same file twice gives `3 unchanged` (exit 0); missing `-n`, missing file and a rejected line give exit 2.

## Merge danger
**Door:** two-way. Internal diff algorithm only, no data, format or exit code change. Revert the commit to roll back.
**Blast radius:** small. `fwpe diff` output on policies with inserts, deletes or unnamed rules. Open findings the human accepted at gate 2 as is:

1. **False `moved` for unnamed rules (review Risk F1, executed, confirmed).** Old unnamed U1(.10), U2(.11), new V(.99), U1(.10), all prio 50: output `1 changed, 1 moved, 0 unchanged`, with the untouched U1 listed as `~ (unnamed) moved from position 0 to 1`. True change is U2 removed, V added. This is the noise the ticket wants gone, in the unnamed-rule corner. Spec Q2 limits (a) and (b) do not cover it. Not fixed. Cause: pass-3 pairs a leftover unnamed rule with a content-different one, and `mark_moved` only checks prio (`src/policy_diff.cpp:103-104,125,129-130`).
2. **Stale knowledge note.** `knowledge/fwpe.md:109` still describes the old algorithm (`j != i`, first name match, `policy_diff.cpp:173`), and `stale_after` (`knowledge/fwpe.md:39`) does not list `policy_diff.cpp`. The edit is outside the story-plan file list. Not corrected.
3. **Test gaps.** T15 (AC0.3, rejected line returns -1; `tests/data/diff/bad_line.txt` missing) and T16 (AC0.5 after return 0) are not written. AC0.4 `+`/`-` line format is not asserted. AC1.2, AC1.3, AC1.9 tests count lines but do not check which rule is named. `validation.md:16` wrongly lists AC0.4 as covered. AC0.3 is covered only by manual run M4 on a temp file.
4. **Merge conflict with EPIC-112.** ADR 0001 (`docs/adr/0001-policy-reload-via-immutable-snapshot.md`) plans to change `policy_diff` to stop writing the global table. GH-1 restructures the same function and keeps global loading, so expect a conflict.
5. **Line endings.** `src/policy_diff.cpp` keeps CRLF, `.gitattributes:1` covers only `*.cmd`. Git warned `CRLF will be replaced by LF` on `git diff`. A different `core.autocrlf` could make this a whole-file diff.
6. **Not run:** `msvc` preset, `build.cmd`, timing at 4096 rules (O(n^2), `FW_MAX_RULES`).

## How it was checked
| Command | Exit code | Result |
|---|---|---|
| `cmake --preset dev` | 0 | configure ok |
| `cmake --build --preset dev --clean-first` | 0 | 0 lines matching "warning" (baseline 0) |
| `ctest --preset dev` | 0 | 3/3 passed: smoke, rule_id, diff |
| `build/dev/fwpe.exe diff` manual M1-M4 | 0 or 1 or 2 as expected | pass, see validation.md |

## Not verified
- `msvc` preset and `build.cmd`: not run.
- T15 and T16 not written; AC0.4 not asserted; AC0.3 only by manual run on a temp file. Per-case result of the `diff` test not read (ctest aggregate only). Warning count by grep only.
- Q2 limits, `addr_spec_equal` spellings, `~` line text beyond count.
- Performance at 4096 rules.
- Tie order after an `include` re-sort (unstable sort) could give a false `moved`.
- Table state after `policy_diff` returns -1 is a partial new policy (review Risk F3, pre-existing, matters for EPIC-112 reload).
- Line endings in the index, merge-base comparison with `main`.
- Review ran without a shell (read-only agents); only Risk F1 was executed by the coordinator.

## Review notes
- Risk F1 false `moved` (unnamed): open, accepted at gate 2, listed in Merge danger.
- Standards F1 / Spec F6 stale `knowledge/fwpe.md:109`: open, accepted, listed.
- Spec F1 AC0.4 untested and `validation.md:16` wrong: open, accepted.
- Spec F2 / Risk F2 T15 missing: open, accepted.
- Spec F3 T16 missing, Spec F4 rule names not asserted: open, accepted.
- Risk F6 EPIC-112 conflict and CRLF: open, accepted.
- Risk F4 timing, Risk F7 and Standards F9 `msvc`-only risks: not run, accepted.
- Standards F2-F8 (`//` comment style, dense pass selection, duplicated cleanup, `check_diff` hard-coded `abc.txt`, macro `D`, headers, substring summary asserts): minor style, not changed, accepted.
- Spec axis: code matches D1-D7, all AC with a summary line map to a test.
