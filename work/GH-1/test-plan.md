# Test plan: GH-1

Links: [spec](spec.md), [story plan](story-plan.md), [archeology](archeology.md)

Preset: `dev` (MinGW). Test registered as `diff` (story plan S0), so every ctest command is `ctest --preset dev -R diff`. Individual tinytest cases are named below; a failing case prints its name and the expected and actual value. All automated cases call `policy_diff(old, new, out, &sum)` after `globals_init()` and `config_load(nullptr)` (spec Testing decisions), fixtures in `tests/data/diff/`. Fixtures: A, B, C named, `prio=50`, same action, unless stated. Fixture syntax is copied from `samples/policy.txt` when written (unverified here).

## Coverage

| Criterion | Cases |
|---|---|
| AC1.1 | T1 |
| AC1.2 | T2 |
| AC1.3 | T3 |
| AC1.4 | T4 |
| AC1.5 | T5 |
| AC1.6 | T6, M1 |
| AC1.7 | T7, M1 |
| AC1.8 | T8, M1 |
| AC1.9 | T9 |
| AC2.1 | T10 |
| AC2.2 | T11 |
| AC2.3 | T12 |
| AC2.4 | T13 |
| AC2.5 | T14 |
| AC0.1 | M2 |
| AC0.2 | M3 |
| AC0.3 | T15, M4 |
| AC0.4 | T1, T2 (line format check), T10 |
| AC0.5 | T13, T14, T16 |
| AC0.6 | M5 (executed at validation) |

## Automated

Common to all: Seam `policy_diff` return value and `DiffSummary` fields (`added, removed, changed, moved, unchanged`); line counts (`+`, `-`, `~`) read back from the captured `out` stream. Test file `tests/diff_test.cpp`. Command `ctest --preset dev -R diff`. "Failure looks like": a tinytest assertion naming the case and the wrong value.

### T1: insert at top is one added
- Criterion: AC1.1, AC0.4
- Test: `tests/diff_test.cpp :: insert_at_top_is_one_added`
- Input: old A,B,C; new X,A,B,C (`insert_top_old.txt`, `insert_top_new.txt`)
- Expected: return 1; `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`; one `+` line matching `%c prio=%-5d %-6s %-5s %s:%d %s`; no `~` line
- Failure looks like: `moved == 3` and `unchanged == 0` (today's behaviour, red before S1)

### T2: remove one rule
- Criterion: AC1.2, AC0.4
- Test: `remove_one_line`
- Input: old A,B,C; new A,C
- Expected: return 1; `0 added, 1 removed, 0 changed, 0 moved, 2 unchanged`; exactly one `-` line, naming B, format as AC0.4
- Failure looks like: `moved == 1`, or two `-` lines

### T3: swap marks both
- Criterion: AC1.3
- Test: `swap_marks_both`
- Input: old A,B,C; new B,A,C
- Expected: return 1; `0 added, 0 removed, 0 changed, 2 moved, 1 unchanged`; two `~` lines, one for A, one for B
- Failure looks like: `moved == 1` (LCS style) or `~` count not 2

### T4: edit action is changed
- Criterion: AC1.4
- Test: `edit_action_is_changed`
- Input: old A,B,C; new A,B',C (B' differs in action)
- Expected: return 1; `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged`
- Failure looks like: `moved` above 0 or `changed == 0`

### T5: identical files
- Criterion: AC1.5
- Test: `identical_files`
- Input: same file as old and new
- Expected: return 0; `0 added, 0 removed, 0 changed, 0 moved, 3 unchanged`
- Failure looks like: return 1 or any non-zero count other than `unchanged`. Green before any src change (harness check).

### T6: append low priority rule
- Criterion: AC1.6
- Test: `append_low_prio`
- Input: old A,B,C; new A,B,C plus X `prio=10` at end of file (sorts first in the table)
- Expected: return 1; `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`
- Failure looks like: `moved == 3`. Verify table order by running before trusting the count (story plan risk).

### T7: prio change is changed only
- Criterion: AC1.7
- Test: `prio_change_is_changed_only`
- Input: old A,B,C; new same but B has `prio=10`
- Expected: return 1; `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged`
- Failure looks like: `moved` above 0 (prio-changed pair taking part in inversions, D4)

### T8: rotation, three moved
- Criterion: AC1.8
- Test: `rotation_three_moved`
- Input: old A,B,C; new C,A,B
- Expected: return 1; `0 added, 0 removed, 0 changed, 3 moved, 0 unchanged`
- Failure looks like: `moved == 1` or `2`

### T9: swap plus edit
- Criterion: AC1.9
- Test: `swap_plus_edit`
- Input: old A,B,C; new B',A,C (B' differs in action only, same prio)
- Expected: return 1; `0 added, 0 removed, 1 changed, 1 moved, 1 unchanged`; exactly one `~` line, for A
- Failure looks like: `0 moved, 2 unchanged` (swap hidden, the original D3 flaw)

### T10: unnamed insert is not changed
- Criterion: AC2.1, AC0.4
- Test: `unnamed_insert_not_changed`
- Input: old unnamed U1,U2,U3 (different content, `prio=50`); new unnamed X, U1,U2,U3
- Expected: return 1; `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`; one `+` line, format as AC0.4
- Failure looks like: `3 changed` (today)

### T11: duplicate names, identical files
- Criterion: AC2.2
- Test: `duplicate_names_identical_files`
- Input: one file with two rules named D (different action) plus one other rule, used as old and new
- Expected: return 0; `0 added, 0 removed, 0 changed, 0 moved, 3 unchanged`
- Failure looks like: `1 removed, 1 changed` (today), return 1

### T12: unnamed edit, rank pairing
- Criterion: AC2.3
- Test: `unnamed_edit_rank_pairing`
- Input: old unnamed U1,U2; new U1,U2' (action differs)
- Expected: return 1; `0 added, 0 removed, 1 changed, 0 moved, 1 unchanged`
- Failure looks like: `1 added, 1 removed` (content-only pairing without the leftover rank pass)

### T13: empty old policy
- Criterion: AC2.4, AC0.5
- Test: `empty_old_all_added`
- Input: old empty file; new A,B,C
- Expected: return 1 (not -1); `3 added, 0 removed, 0 changed, 0 moved, 0 unchanged`; `g_ruleCount == 3` after the call
- Failure looks like: return -1 (NULL from a zero-size allocation taken as out of memory, D7) or a crash

### T14: empty new policy
- Criterion: AC2.5, AC0.5
- Test: `empty_new_all_removed`
- Input: old A,B,C; new empty file
- Expected: return 1; `0 added, 3 removed, 0 changed, 0 moved, 0 unchanged`; `g_ruleCount == 0`
- Failure looks like: return -1, crash, or `g_ruleCount` not 0

### T15: rejected line gives -1
- Criterion: AC0.3
- Test: `rejected_line_returns_error`
- Input: new file with one syntactically bad rule line (`bad_line.txt`); old any valid fixture
- Expected: `policy_diff` returns -1; no summary line written
- Failure looks like: return 0 or 1. Relies on `strict_parse` default from `config_load(nullptr)`.

### T16: table holds new policy after diff
- Criterion: AC0.5
- Test: `table_holds_new_policy`
- Input: old A,B,C; new X,A,B,C (reuse T1 fixtures)
- Expected: after return 1, `g_ruleCount == 4`
- Failure looks like: `g_ruleCount == 3` (old policy left in table)

## Manual

Binary: `build/dev/fwpe.exe`. Build first: `cmake --preset dev` then `cmake --build --preset dev`. Fixtures are those of the automated cases. Read exit code in PowerShell with `$LASTEXITCODE`.

### M1: CLI exit code and summary
- Criterion: AC1.6, AC1.7, AC1.8 (CLI exit code, spec Testing decisions); also an end-to-end cross-check of T6, T7, T8
- Steps: for each pair of fixtures (append low prio, prio change, rotation) run `build/dev/fwpe.exe diff -p tests/data/diff/<old>.txt -n tests/data/diff/<new>.txt`, then `echo $LASTEXITCODE`
- Expected: summary lines `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`, `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged`, `0 added, 0 removed, 0 changed, 3 moved, 0 unchanged`; exit 1 each. Also run one pair with the same file twice (AC1.5): exit 0.

### M2: missing -n
- Criterion: AC0.1
- Steps: `build/dev/fwpe.exe diff -p samples/policy.txt`; `echo $LASTEXITCODE`
- Expected: stderr `fwpe: diff needs -p <old> and -n <new>`; exit 2

### M3: missing file
- Criterion: AC0.2
- Steps: `build/dev/fwpe.exe diff -p samples/policy.txt -n does-not-exist.txt`; `echo $LASTEXITCODE`
- Expected: `fwpe: cannot open policy file 'does-not-exist.txt'`; exit 2

### M4: rejected line, CLI
- Criterion: AC0.3
- Steps: `build/dev/fwpe.exe diff -p tests/data/diff/<old>.txt -n tests/data/diff/bad_line.txt`; `echo $LASTEXITCODE`
- Expected: exit 2, no summary line

### M5: full suite
- Criterion: AC0.6
- Steps: `ctest --preset dev`, then rebuild from clean and read the compiler output for warnings
- Expected: `smoke`, `rule_id`, `diff` pass, exit 0; no new warnings versus baseline (baseline not yet recorded, capture it before S0 changes)

## Not covered

- Q2 limits (a) and (b) (unnamed pairing heuristics): accepted in spec, no AC, no test (story plan Risks).
- `addr_spec_equal` false `changed` for group or CIDR spellings: out of scope, unverified (spec Notes).
- Performance at 4096 rules (about 16M comparisons): not measured, no AC.
- `msvc` preset and `build.cmd`: not run, `dev` preset only.
- AC0.4 is checked by line-format assertions in T1, T2 and T10 only; `~` line text is not asserted beyond count and rule name.
