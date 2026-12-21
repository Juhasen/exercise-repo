# Story plan: GH-1

Links: [spec](spec.md) (Decisions table accepted, D1-D7), [archeology](archeology.md), [knowledge/fwpe.md](../../knowledge/fwpe.md) section "Rule identity in logs and reports". No ADR (STATE.md stage 2 skipped).

Style: C-style, 4 spaces, function braces on new lines (`.claude/rules/cpp-src.md`). Global state: `policy_diff` still loads through the global table and leaves the NEW policy in it (D7); CLI is single-threaded, no new globals or statics.

## S0: Test scaffold and fixtures
- Criteria: AC0.6 (test registered and passes)
- Change: `CMakeLists.txt:35` (append after `rule_id`) - `add_executable(diff_test tests/diff_test.cpp)`, `target_link_libraries(diff_test PRIVATE fwpe_core)`, `add_test(NAME diff COMMAND diff_test WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})`, same shape as `CMakeLists.txt:32-34`. `tests/diff_test.cpp` (new) - `main` calls `globals_init()` then `config_load(nullptr)` (as `tests/smoke_test.cpp:13-14`, spec Testing decisions), helper `run_diff(old, new, DiffSummary*)` that calls `policy_diff(old, new, tmpfile(), &sum)` and returns its value; a helper that reads the captured stream back, used once for the summary text and the `+`/`-`/`~` line counts. Fixtures in `tests/data/diff/*.txt`, opened by repo-relative path (ctest working dir `CMakeLists.txt:30,34`). Fixture syntax copied from `samples/policy.txt` (exact syntax: check there when writing, not verified here).
- Order: 1. register in CMake. 2. one fixture pair + AC1.5 (identical files) test, which passes on today's code and proves the harness. 3. add the remaining fixtures in the story that needs them.
- Depends on: none
- Size: S
- Proving test: `tests/diff_test.cpp::identical_files` - AC1.5, `0 added, 0 removed, 0 changed, 0 moved, 3 unchanged`, return 0. Green before any src change (harness check).
- Must not break: `smoke` and `rule_id` registrations (`CMakeLists.txt:28-34`).

## S1: Pairing and moved detection without noise
- Criteria: AC1.1 to AC1.9, AC0.3, AC0.4, AC0.5
- Change: `src/policy_diff.cpp:policy_diff` (126-194) - split the loop at 161-180 into three phases (D6): (a) pair, (b) moved detection, (c) print per new rule, then removed old rules, then summary. Scratch arrays local, `int* partner` (size newSet.count) and `char* moved` (size newSet.count), each allocated only when count > 0, freed on every return path (D7). New static `mark_moved(const RuleSet* o, const RuleSet* n, const int* partner, char* moved)` - D3: for every pair of new indexes p<q with both partnered and `o.rules[partner].prio == n.rules[i].prio`, if `partner[p] > partner[q]` set both `moved`. Mark with a `ponytail:` comment, O(n^2), ceiling `FW_MAX_RULES` 4096 (`src/fwtypes.h:19`). Classification in print phase stays in the order added, changed (`same_rule`, 69-75), moved, unchanged (D4). Moved line text and `describe` (114-119, 174-175) unchanged.
  - `find_partner` (89-112) kept as is in S1. Pairing is made one-to-one only in S2. Phase (a) in S1 just calls it per new rule and fills `seen` and `partner`.
- Order: 1. write red tests for AC1.1, 1.2, 1.6, 1.8 and 1.9 plus the already-green AC1.3, 1.4, 1.7 (regression pin). 2. add `partner`/`moved` arrays and `mark_moved`, replace `j != i` (173) with `moved[i]`. 3. green, run `ctest --preset dev`.
- Depends on: S0
- Size: M
- Proving test: `tests/diff_test.cpp::insert_at_top_is_one_added` - AC1.1 summary `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`, return 1 (red today: `3 moved`). Plus `swap_marks_both`, `rotation_three_moved`, `swap_plus_edit` (AC1.9, one `~` line), `prio_change_is_changed_only` (AC1.7), `remove_one_line` (AC1.2, exactly one `-` line), `append_low_prio` (AC1.6).
- Must not break: summary line format and return value (`policy_diff.cpp:187-193`); load failure -1 on a rejected line (`policy_diff.cpp:53-56`); table holds NEW policy after return (`policy_diff.cpp:147`, `src/rule_parser.cpp:377`).

## S2: Unnamed and duplicate-named rules
- Criteria: AC2.1 to AC2.5, AC0.5
- Change: `src/policy_diff.cpp:find_partner` (89-112) - replaced by a pairing pass `pair_rules(const RuleSet* o, const RuleSet* n, int* partner, char* seen)` called from phase (a) (D1, D2). Pass 1 named: the k-th new rule named N pairs with the k-th old rule named N, using per-pass scan with `seen` to skip used old rules (D1). Pass 2 unnamed, content: first unpaired unnamed old rule with `same_rule` true (D2). Pass 3 unnamed leftovers: rank among still unpaired unnamed old rules of same prio, reusing the idea of `unnamed_rank` (77-87) restricted to unpaired rules (D2). Each old rule paired at most once. `unnamed_rank` is removed if unused. Zero-count guard (D7): `partner`, `moved` and `seen` allocated only when the relevant count is above zero; code paths indexing them are guarded by the loop bounds, so empty old or new (AC2.4, AC2.5) never touch a NULL array.
  - Header comment `policy_diff.cpp:4-6` updated to describe the new pairing.
- Order: 1. fixtures and red tests for AC2.1, AC2.2 (red today), AC2.3, AC2.4, AC2.5 (green today, pin the guard). 2. implement `pair_rules`, drop `find_partner`. 3. green, rerun all S1 tests.
- Depends on: S1
- Size: M
- Proving test: `tests/diff_test.cpp::unnamed_insert_not_changed` - AC2.1 `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`, return 1 (red today: `3 changed`). Plus `duplicate_names_identical_files` (AC2.2, return 0), `unnamed_edit_rank_pairing` (AC2.3), `empty_old_all_added` (AC2.4), `empty_new_all_removed` (AC2.5, `g_ruleCount` is 0).
- Must not break: all S1 tests; `+`/`-` line format (`policy_diff.cpp:114-119`); `same_rule` fields (69-75) untouched.

## Files
- `src/policy_diff.cpp`
- `tests/diff_test.cpp` (new)
- `tests/data/diff/*.txt` (new fixtures)
- `CMakeLists.txt`

Nothing else may change: not `policy_diff.h`, not `main.cpp`, not `tests/smoke_test.cpp`, not docs.

## Risks
- Both stories edit `policy_diff.cpp`; S2 rewrites the pairing S1 keeps. Keep S1 one review: do not touch `find_partner` there.
- Fixture syntax and file-vs-table positions: AC1.6 and AC1.7 need `prio=` lines; verify the table order by running before trusting the expected count (hand-traced only in spec, not executed).
- Reading back captured output: `tmpfile()` and `rewind()` on MinGW; if unreliable, write to `tests/data/diff/out.tmp` is NOT allowed to be left in the repo, so delete it in the test. Unverified.
- `g_config.strict_parse` default needed (spec Testing decisions); skipping `config_load(nullptr)` changes the rejected-line path.
- `msvc` preset and `build.cmd` not run; only `dev` preset checked at validation.
- Q2 limits (a) and (b) are accepted heuristics with no AC; do not add tests for them.
