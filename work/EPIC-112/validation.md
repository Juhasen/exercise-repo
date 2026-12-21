# Validation: EPIC-112, story S1 (act 6)

Scope: S1 only (stable rule ID in decisions and audit log). S2a, S2b, S3 are not implemented.
Links: [story plan](story-plan.md), [test plan](test-plan.md), [spec](spec.md).
Preset: `dev` (MinGW/clang), Windows.

## Commands

| Command | Exit code |
|---|---|
| `cmake --preset dev` | 0 |
| `cmake --build --preset dev` | 0, no compiler warnings printed |
| `ctest --preset dev` | 0 (2 of 2: `smoke`, `rule_id`) |
| `build/dev/fwpe.exe eval -c samples/fwpe.ini -k samples/packets.txt` (after) | 0 |
| same command on the baseline (`git stash -u`, rebuild, run, `git stash pop`) | 0 |

Red step: before the implementation, `cmake --build --preset dev` failed on `tests/rule_id_test.cpp` with `no member named 'rule_id' in 'Decision'` (expected reason: fields missing). The tests were not run red at the assertion level, only at compile level.

## Test cases

| Case | Criterion | Result |
|---|---|---|
| T1.1 `admin_ssh_has_line_and_file` | AC1.1 | pass |
| T1.2 `included_rule_reports_include_file` | AC1.2 | pass |
| T1.3 `default_action_has_minus_one` | AC1.3 | pass |
| T1.4 `audit_line_miss_then_cached_hit` | AC1.4 | pass |
| T1.5 `log_only_rule_line_carries_its_id` | AC1.4a | pass |
| T1.6 `equal_prio_rules_keep_load_order` | AC1.5 | pass |
| T1.7 `startup_nonstrict_keeps_good_rules` | AC1.7 | pass |
| `smoke` (2 cases) | AC1.7 | pass |
| M1 sample capture diff | AC1.6 | pass, see below |
| M2 production policies tie order | AC1.5 release check | not run (no production policies in repo) |
| M3 start-up with bad line exits 0 | AC1.7 | not run by hand, covered by T1.7 |
| M4 both presets | AC3.6 | not run, `msvc` never built; only `dev` |
| M5 audit line from CLI | AC1.1-1.3 | not run as specified. `eval` with `log.matches = yes` on the sample ini printed `rule_id=13 file=samples/policy.txt` for admin-ssh (seen on stderr); partner-rule line not checked |
| M6 `config`/`dump` default action | none | not run (S2a) |
| S2a, S2b, S3 cases (T2.*, T3.*) | AC2.*, AC3.* | not run, out of scope for this act |

## M1 detail

`work/EPIC-112/eval-before.txt` and `eval-after.txt`. Comparing only the action column: exactly one packet differs, output line 10 (`tcp 198.51.100.66:41001 -> 192.168.20.12:443`, samples/packets.txt:11). `deny` (partner-globex-blocked) before, `allow` (partner-globex) after. This is the one allowed change. Rule indices in the labels moved (tie order), which the plan accepts.

## Findings

- T1.4 note in the test plan: `admin-ssh` has the `log` flag (policy.txt:13). The test saw exactly two decision lines on miss then cached hit, so the spec wording "exactly two lines" holds. Checked by the passing test.
- Baseline `eval` output showed interleaved log lines from concurrent workers (`INFO  2026-12-21 ... INFO  decision=...`). After the change, lines are whole (one buffer, one `fwrite`, mutex).
- `log_decision` no longer uses `str_scratch()`. `rule_label()` still does (CLI use only).
- `rule_table_sort` now `std::stable_sort` by (prio, seq). `rule_table_add` unchanged.

## Files changed

`src/fwtypes.h`, `src/matcher.cpp`, `src/logger.cpp`, `src/rule_table.cpp`, `CMakeLists.txt`, new `tests/rule_id_test.cpp`, new `tests/data/tie.txt`, `tests/data/tie_inc.txt`, `tests/data/bad_rule.txt`. All in the story plan file list. Also produced: `work/EPIC-112/eval-before.txt`, `eval-after.txt`.

## Not verified

- MSVC preset.
- Concurrency of the new logger under real load (S3 test not written yet).
- `rule_label` use in `report`/`stats` unchanged and not re-checked by hand beyond `eval`.
- Production policy tie order differences (M2).
- Cache hit path uses `d.rule` index from the cache; stale index after a reload is S2 scope.
