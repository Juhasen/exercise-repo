# Review: EPIC-112, story S1 (act 7)

Base: `7176150`. Inputs: [spec](spec.md), [story plan](story-plan.md), [test plan](test-plan.md), [validation](validation.md), [change summary](change-summary.md). Three reviewers (Standards, Spec, Risk) read the artifacts without a shell. They ran no build or test. Every pass below is what `validation.md` claims, not something re-run in this act.

Scope under review: S1 only. S2a, S2b, S3 are not implemented ([validation.md](validation.md) line 3).

## Decision table

| # | Finding | Axis | Decision | Reason |
|---|---|---|---|---|
| 1 | Tie-order change flips packet 11 deny to allow, no sign-off, M2 not run | Risk | fix (before merge) | Spec assumption A6 is owned by Architect, operations, Security and is unconfirmed. ADR still "proposed". Record sign-off, run M2 or list it as Not verified in the PR. |
| 2 | Test log written to repo root, `FWPE_TEST_TMP` from the plan not done | Standards, Spec | fix | Two axes agree. Stray file in the source tree on a crash. Small fix in `CMakeLists.txt` and `tests/rule_id_test.cpp:17`. |
| 3 | MSVC preset never built (M4, AC3.6) | Spec, Risk | fix or record | Spec and Risk agree. Build `msvc`, or list under Not verified in the PR. Blocks only if the gate needs epic criterion 5 per story. |
| 4 | Tests never seen red at assertion level (T1.4, T1.6) | Spec, Risk | fix | Cheap: revert `rule_table.cpp` and `matcher.cpp:158` once, expect failures. |
| 5 | Audit lines missing on cache hits and for log-only rules when `log.matches = no` | Risk | accept as is | Risk called this a possible blocker pending a baseline diff. `git diff 7176150 -- src/matcher.cpp` shows S1 only added `set_origin` calls. The `log_matches` gate and the skipped log-only loop are unchanged. It is pre-existing. Raise as a separate ticket against AUD-2026-031. |
| 6 | "Lines are whole" claimed without an executed check | Standards, Risk | fix | Move the claim to Not verified, or run an 8-worker check. Contradicts validation.md Not verified. |
| 7 | AC1.5 checked on in-memory table, not `fwpe dump` | Spec | accept as is | T1.6 asserts the order that `dump` prints. M2 stays under Not verified. |
| 8 | AC1.7 exit code not checked from the CLI (M3 "covered by T1.7") | Spec | fix | T1.7 calls `policy_load` only. Run the one-line CLI check, or correct the M3 note. |
| 9 | M5 only partly run, partner line not seen | Spec | fix | Run M5 as written, save the output. |
| 10 | M1 marked pass with no comparison command | Standards | fix | Add the `Compare-Object` command and its output to validation.md. |
| 11 | "No compiler warnings" has no log, test target has no `-Wall` | Standards | fix | Rebuild clean, record the grep. Add warning flags to `rule_id_test` or state why not. |
| 12 | Validation code claims lack file:line | Standards | fix | Add citations (logger.cpp, rule_table.cpp). |
| 13 | No concurrency statement for new global reads (`set_origin`, `format_label`) | Standards, Risk | fix | One line: reads are read-only during eval, no reload in S1. Required by `.claude/rules/cpp-src.md`. |
| 14 | Logger mutex and flush now apply to every log line, not only audit lines | Spec | accept as is | Within the spirit of the spec. Throughput (A9) is measured in a later act. |
| 15 | S2 and S3 criteria (17 of 25 gating ACs) not built | Spec, Risk | accept as is | Valid only if the PR says S1 only. Do not claim epic items 1, 2, 4, 5. |
| 16 | Stale cache index after reload, partial policy, `log_open` race, ADR cross-snapshot label | Risk | accept as is | No reload code exists in S1. Tracked for S2 and S3. |
| 17 | INC-2291 cache collision now yields a plausible wrong `rule_id` | Risk | accept as is | Out of scope by spec. Add to the PR as a known limitation. |
| 18 | Story plan test names differ from the implemented names | Standards | fix | Update `story-plan.md:44-46`. |
| 19 | `work/EPIC-112/*` artifacts not in the plan's file list | Standards | accept as is | Process artifacts. Reword validation.md "All in the story plan file list". |
| 20 | Spec has no "Not verified" heading (has "Unprobed") | Standards | accept as is | Same content, different name. |
| 21 | `rule_table_sort` doc comment sits above a helper | Standards | fix | Move the comment, trivial. |
| 22 | change-summary and test line counts stale | Standards, Spec | reject | Measurement artifact. I counted with `Measure-Object -Line`, which skips blank lines. Real counts: `tests/rule_id_test.cpp` 175, `validation.md` 60. The summary is corrected. |

Contradictions settled: Risk rated finding 5 a possible blocker, Spec and Standards did not see it. The diff shows it is not caused by S1, so it is accepted for this merge. Standards and Spec both flagged finding 22 as stale. It is my counting error, so rejected as a defect and fixed in the summary.

## Findings

### Tie-order change flips a production-relevant decision without sign-off
- Finding: Stable sort moves packet 11 from `deny` (`partner-globex-blocked`) to `allow` (`partner-globex`). Assumption A6 has no recorded sign-off. M2 on production policies not run.
- Evidence: `eval-before.txt:10` vs `eval-after.txt:10`. validation.md M1 detail and M2 row. spec.md A6 (line 154). ADR 0001 status "proposed".
- Confidence: high
- Missing evidence: written Security and operations approval, M2 output.
- Next check: test-plan M2 (lines 361-365), then record sign-off in the PR.

### Test log file lands in the repo root
- Finding: `rule_id_test` writes `rule_id_test.log` to the working dir, which ctest sets to `${CMAKE_SOURCE_DIR}`. The plan asked for `FWPE_TEST_TMP`.
- Evidence: `tests/rule_id_test.cpp:17`, `CMakeLists.txt:32-34`, story-plan.md:156, test-plan.md:18. A `git status` grep found no stray `rule_id_test.log` now, so the test cleans up on a normal run.
- Confidence: high
- Missing evidence: whether a stray file remains after a crash.
- Next check: add `target_compile_definitions(rule_id_test PRIVATE FWPE_TEST_TMP="${CMAKE_BINARY_DIR}")`, use it for `LOG_PATH`, run `ctest --preset dev` and `git status --short`.

### MSVC preset not built
- Finding: S1 built and tested on `dev` only. New `<mutex>` and `<algorithm>` use unchecked on MSVC.
- Evidence: validation.md M4 row and Not verified.
- Confidence: high
- Missing evidence: MSVC build log and ctest output.
- Next check: `cmake --preset msvc; cmake --build --preset msvc; ctest --preset msvc`

### Tests not seen failing on an assertion
- Finding: Red step was a compile error only. T1.6 and T1.4 might pass for the wrong reason.
- Evidence: validation.md line 17.
- Confidence: medium
- Missing evidence: red run of `equal_prio_rules_keep_load_order` against the old sort and of `audit_line_miss_then_cached_hit` without `matcher.cpp:158`.
- Next check: revert each change once, run `ctest --preset dev -R rule_id --output-on-failure`, expect the named test to fail.

### Whole-line logging claimed, not executed
- Finding: validation.md states lines are whole after the change, but names no check, and lists concurrency under Not verified.
- Evidence: validation.md lines 46 and 57.
- Confidence: high
- Missing evidence: a multi-worker run with every line matched against the AC3.3 pattern.
- Next check: run `eval` with `log.matches = yes` and 8 workers, match each line of the log against `^.*decision=\S+ rule=\S+ rule_id=-?\d+ file=\S+ .+$`.

### AC1.7 exit code and M5 partner line not checked from the CLI
- Finding: T1.7 covers `policy_load` only. M3 marked covered but is not. M5 saw only the admin-ssh line.
- Evidence: spec.md:101, `tests/rule_id_test.cpp:159-167`, validation.md M3 and M5 rows.
- Confidence: high
- Missing evidence: exit code 0 from the CLI with a bad line, saved audit output for the partner rule.
- Next check: `build/dev/fwpe.exe eval -p tests/data/bad_rule.txt -k samples/packets.txt; echo $LASTEXITCODE`, then test-plan M5 as written.

### Standards gaps in validation.md
- Finding: M1 pass without a command. Warnings claim without a log and `rule_id_test` has no warning flags. Code claims without file:line. No concurrency statement for the new global reads.
- Evidence: validation.md lines 12, 31, 41, 46-48. `CMakeLists.txt:17-21` vs `32-33`. `.claude/rules/cpp-src.md` lines 11 and 14.
- Confidence: high for citations and M1, medium for warnings and concurrency.
- Missing evidence: build log from a clean rebuild, the comparison output.
- Next check: `cmake --build --preset dev --clean-first 2>&1 | Select-String warning`, `Compare-Object (Get-Content work/EPIC-112/eval-before.txt) (Get-Content work/EPIC-112/eval-after.txt)`.

### Audit lines skipped on cache hits when log.matches is off (pre-existing)
- Finding: On a cache hit the decision is logged only if `log_matches` is set, and log-only rules are not visited. With `samples/fwpe.ini` an `RF_LOG` rule is audited on its first packet only. May conflict with AUD-2026-031.
- Evidence: `src/matcher.cpp:161` and the loop from 170. `git diff 7176150 -- src/matcher.cpp` shows no control-flow change, only `set_origin` calls.
- Confidence: high that it is pre-existing, low on whether compliance needs per-packet lines.
- Missing evidence: compliance requirement text.
- Next check: open a ticket. Test with cache 4096, `log.matches = no`, same admin-ssh packet twice, expect two lines.

### Deferred risks (S2, S3, out of scope)
- Finding: No tests for stale cache after reload (T2.7, T3.2), partial policy (T2.3a-e, T2.4, T2.12), cross-snapshot label, `log_open` against workers, concurrent reload (T3.*), memory peak, `atomic_load` cost. INC-2291 collision now shows a wrong but plausible `rule_id`.
- Evidence: validation.md lines 37 and 56-60. `src/cache.cpp:98-107`, `src/logger.cpp:28-46,116-119`, `src/matcher.cpp:117-126,158`. ADR 0001 risks section.
- Confidence: high
- Missing evidence: none for S1.
- Next check: list as deferred in PR.md. Do not claim epic items 1, 2, 4, 5.

### Minor plan and doc drift
- Finding: Story plan test names differ from the code. `work/EPIC-112/*` outside the plan's list. `rule_table_sort` comment above a helper. Spec heading "Unprobed" instead of "Not verified".
- Evidence: story-plan.md:44-46 vs `tests/rule_id_test.cpp`. rule_table.cpp:65-80. spec.md:171.
- Confidence: high
- Missing evidence: none
- Next check: `rg "TT_TEST" tests/rule_id_test.cpp`, update the plan, move the comment.

## Unsupported

- ctest passes and "no compiler warnings" are taken from validation.md, no raw output attached. Reviewers had no shell.
- `format_prefix` calls `localtime` outside the mutex (`src/logger.cpp:86`). Probably safe on the Windows CRT, not checked.
- `log_msg` truncation: newline at `sizeof(line)-2` without NUL, `fwrite` uses length. Looks harmless, not tested.
- `policy_diff` (`src/policy_diff.cpp:50`) followed by evaluation in one process could hit the stale cache. No CLI path traced.
- All 18 deleted lines in `rule_table.cpp` belong to the old sort: not confirmed line by line.
