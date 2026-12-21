# Implementation: GH-1

tdd used: local copy `.claude/skills/tdd/SKILL.md` (the plugin was not invoked).

## Seams (from test-plan.md)
- `policy_diff(old, new, out, &sum)` return value and `DiffSummary` fields: catches wrong counts and exit class; misses CLI exit mapping (manual M1-M4).
- Captured `out` stream (`tmpfile`, `rewind`, read back): catches summary text and `+`/`-`/`~` line counts; misses `~` line text beyond count.

## S0: Test scaffold and fixtures
Files changed:
- `CMakeLists.txt`: `diff_test` executable, linked to `fwpe_core`, `add_test(NAME diff ...)` with `WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}` (same shape as lines 32-34).
- `tests/diff_test.cpp` (new): `globals_init()` + `config_load(nullptr)`, helper `run_diff` (tmpfile capture), helper `count_lines_starting`, test `identical_files` (AC1.5).
- `tests/data/diff/abc.txt` (new): fixture with default deny and rules A, B, C (prio 50, named).

No src change. `identical_files` is green by design (harness check per story plan), so there was no red step for S0. The only red state was the unbuilt harness before the files existed.

## Baseline warnings (test plan M5)
`cmake --build --preset dev --clean-first` before any change: 0 warnings (grep -i warning count 0). After S0: 0 warnings.

## Commands
| Command | Exit |
|---|---|
| `cmake --preset dev` (baseline) | 0 |
| `cmake --build --preset dev --clean-first` (baseline) | 0 |
| `ctest --preset dev` (baseline, smoke and rule_id) | 0 |
| `cmake --preset dev` (after S0) | 0 |
| `cmake --build --preset dev` (after S0) | 0 |
| `ctest --preset dev` (after S0: smoke, rule_id, diff, 3/3 passed) | 0 |

## Not verified
- Clean-rebuild warning count after S0 (incremental build only, 0 warnings seen).
- `msvc` preset, `build.cmd`.
- Table order of fixtures vs file order (needed from S1 for AC1.6, AC1.7).
- Further fixtures are created in the story that needs them (S1, S2).

## S1: Pairing and moved detection without noise
Files changed:
- `src/policy_diff.cpp`: `policy_diff` split into pair, moved detection, print; new static `mark_moved` (pairwise inversion among same-prio paired rules, O(n^2) with `ponytail:` comment); local `partner` and `moved` arrays, allocated only when count > 0, freed on every return path. `find_partner` untouched. Line endings of the file kept CRLF as in the working copy.
- `tests/diff_test.cpp`: helper `check_diff`, tests `insert_at_top_is_one_added`, `remove_one_line`, `swap_marks_both`, `edit_action_is_changed`, `append_low_prio`, `prio_change_is_changed_only`, `rotation_three_moved`, `swap_plus_edit`.
- `tests/data/diff/*.txt`: `insert_top_new`, `remove_one_new`, `swap_new`, `edit_action_new`, `append_low_new`, `prio_change_new`, `rotation_new`, `swap_edit_new` (old is always `abc.txt`).
`CMakeLists.txt` unchanged in S1.

Red (before src change, `ctest --preset dev -R diff`, exit non-zero, 4 of 9 failed): `insert_at_top_is_one_added`, `remove_one_line`, `append_low_prio`, `prio_change_is_changed_only` failed on the summary text and the `~` line count (today they report moved, not added/removed/unchanged). `swap_marks_both`, `rotation_three_moved`, `edit_action_is_changed`, `swap_plus_edit` were already green (regression pins; swap_plus_edit is green today by position inequality).

Green: after the change `ctest --preset dev` 3/3 passed.

| Command | Exit |
|---|---|
| `cmake --build --preset dev` (red state) | 0 |
| `ctest --preset dev -R diff` (red, 4 failed) | 1 |
| `cmake --build --preset dev --clean-first` (green, 0 warnings counted by grep) | 0 |
| `ctest --preset dev` (green, smoke, rule_id, diff, 3/3) | 0 |

Not verified: `msvc` preset, `build.cmd`; AC0.3 test (`rejected_line_returns_error`) and AC0.4/0.5 tests not written (not in the S1 proving list); manual cases M1-M4; `~` line text beyond count.

## S2: Unnamed and duplicate-named rules
tdd used: local copy `.claude/skills/tdd/SKILL.md`.

Files changed:
- `src/policy_diff.cpp`: `find_partner` and `unnamed_rank` replaced by `pair_rules` (three passes: named k-th with k-th, unnamed by content, unnamed leftovers by prio and order; each old rule once). Header comment updated. Arrays stay allocated only when count > 0, so empty old or new never touches a NULL array.
- `tests/diff_test.cpp`: `unnamed_insert_not_changed`, `duplicate_names_identical_files`, `unnamed_edit_rank_pairing`, `empty_old_all_added`, `empty_new_all_removed`.
- `tests/data/diff/`: `unnamed_old`, `unnamed_insert_new`, `dup`, `unnamed2_old`, `unnamed2_new`, `empty` (all .txt). `CMakeLists.txt` unchanged in S2.

Red (`ctest --preset dev -R diff`, exit 8 failures counted: 2 tests failed): `unnamed_insert_not_changed` (summary not `1 added ... 3 unchanged`, `+`/`-` line counts wrong, today 3 changed) and `duplicate_names_identical_files` (return not 0, summary wrong). AC2.3, AC2.4, AC2.5 were green before the change (pins, as planned).

Green: all 3 ctest tests pass (14 diff tests incl. S0 and S1).

| Command | Exit |
|---|---|
| `ctest --preset dev -R diff` (red, 2 failed) | non-zero |
| `cmake --build --preset dev --clean-first` (0 warnings after fixing a NUL char literal slip) | 0 |
| `ctest --preset dev` (3/3 passed) | 0 |

Not verified: `msvc` preset, `build.cmd`; manual cases M1-M4; AC0.3/AC0.4/AC0.5-on-S1 tests not written; Q2 limits (a), (b) have no test by plan.
