# Validation: GH-1

Date: 2026-12-21   Build/test setup: `dev` preset (MinGW)   Commit: 1b77015 plus uncommitted working-tree changes (CMakeLists.txt, src/policy_diff.cpp, tests/diff_test.cpp, tests/data/diff/)

## Commands
| Command | Exit code | Notes |
|---|---|---|
| `cmake --preset dev` | 0 | configure ok |
| `cmake --build --preset dev --clean-first` | 0 | 0 lines matching "warning" in the log; baseline in implementation.md is 0, so no new warnings |
| `ctest --preset dev` | 0 | 3/3 passed: smoke, rule_id, diff |
| `build/dev/fwpe.exe diff` manual runs | see below | M1-M4 |

## Test plan cases
| Case | Result | Evidence |
|---|---|---|
| T1-T14, T16 (automated, AC1.1-AC1.9, AC2.1-AC2.5, AC0.4, AC0.5) | not run individually | ctest `diff` test passed as one unit (exit 0), but the per-case list was not inspected; T15 and T16 are not in implementation.md (see Not verified) |
| M1 append low prio (AC1.6) | pass | `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`, exit 1 |
| M1 prio change (AC1.7) | pass | `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged`, exit 1 |
| M1 rotation (AC1.8) | pass | `0 added, 0 removed, 0 changed, 3 moved, 0 unchanged`, exit 1 |
| M1 same file twice (AC1.5) | pass | `0 added, ... 3 unchanged`, exit 0 |
| M2 missing -n (AC0.1) | pass | `fwpe: diff needs -p <old> and -n <new>`, exit 2 |
| M3 missing file (AC0.2) | pass | `fwpe: cannot open policy file 'does-not-exist.txt'`, exit 2 |
| M4 rejected line (AC0.3) | pass | exit 2, no summary line; used a temp file `/tmp/bad.txt` (`default deny` plus `this is not a rule`) because `tests/data/diff/bad_line.txt` does not exist; message `1 line(s) rejected` |
| M5 full suite, clean build warnings (AC0.6) | pass | ctest exit 0 (3/3), clean build 0 warnings vs baseline 0 |

## Not verified
- `msvc` preset and `build.cmd`: not run.
- Automated cases T15 (`rejected_line_returns_error`, AC0.3), T16 (`table_holds_new_policy`, AC0.5): implementation.md says they were not written; `tests/data/diff/bad_line.txt` is missing. AC0.3 is covered only by manual M4 with a temp file. Not checked whether diff_test.cpp contains them.
- Per-test pass list of the `diff` test was not read (only the ctest aggregate).
- `~` line text beyond count; Q2 unnamed pairing limits; `addr_spec_equal` spellings; performance at 4096 rules (all outside the plan or spec).
- Warning count by grep on build log only; a different warning wording would be missed.
