# Story plan: EPIC-112

Links: [spec](spec.md), [ADR 0001](../../docs/adr/0001-policy-reload-via-immutable-snapshot.md), [knowledge note](../../knowledge/fwpe.md)

## Design in one paragraph

The parser keeps writing into `g_rules` / `g_ruleCount` (rule_parser.cpp:140-147, rule_table.cpp:39-62, 93-116). From S2a on, `g_rules` is only a **staging area**, touched under one build mutex. After a parse the staged rules are copied into a new `PolicySnapshot`, prepared for the matcher (`prepare_rule`, matcher.cpp:23-33), and published with `std::atomic_store` on a `std::shared_ptr`. No evaluator or report reads `g_rules` any more. This is the lazy form of ADR 0001 D1-B: the parser signatures stay as they are, which keeps the diff in `rule_parser.cpp` and `rule_table.cpp` small. If review wants the parser to take a table argument, that is a separate refactor. Start-up `policy_load` and `fwpe_reload` call the same `snapshot_load` (spec, "Snapshot publish").

New header `src/snapshot.h` (names fixed here, the spec left them to this plan):

```cpp
struct PolicySnapshot {
    std::vector<Rule>    rules;            // prepared (network order), count = rules.size()
    int                  default_action;   // policy default, else g_config.default_action
    char                 path[FW_MAX_PATH];// top-level policy path
    std::vector<ulong_t> hits, bytes;      // per rule, start at 0 (D5-A)
    FwCache*             cache;            // owned, nullptr when cache.entries == 0 (D3-B)
};
std::shared_ptr<PolicySnapshot> snapshot_get(void);   // one atomic_load, nullptr = nothing loaded
void snapshot_reset(void);                            // publish nullptr, used by globals_init
int  snapshot_load(const char* path, int failOnAnyError, ParseResult* res, std::string* error);
```

`snapshot_load` returns the rule count or -1. With `failOnAnyError == 0` (start-up) it behaves like today's `policy_load`: bad lines are dropped, `strict_parse` still stops the parse early and returns -1 (rule_parser.cpp:350-353). With `failOnAnyError == 1` (reload) it fails when `res->errors > 0` or the rule count is 0. Reload never needs to change `g_config.strict_parse`: errors are counted after the parse, and an early strict stop fails the same way.

## S1: Stable rule ID in decisions and audit log

- Criteria: AC1.1, AC1.2, AC1.3, AC1.4, AC1.4a, AC1.5, AC1.6 (manual CLI part), AC1.7
- Change:
  - `src/fwtypes.h` (`struct Decision`, fwtypes.h:85-89): add `int rule_id; char file[FW_MAX_PATH];`. No STL include.
  - `src/matcher.cpp` (`evaluate_packet`, matcher.cpp:119-202): new static `set_origin(Decision*, int idx)`. It sets `rule_id = g_rules[idx].line`, `file = g_rules[idx].file`; for `idx < 0` it sets `rule_id = -1`, `file = g_config.policy_file` when `g_loaded`, else `""`. Call it at the initial default (129-131), the cache hit (136-143, index from `d.rule`, because the cache keeps only action and index, cache.cpp:129-130), the log-only `ld` (160-164), the matched rule (169-171) and the not-found default (180-184).
  - `src/logger.cpp`:
    - `log_decision` (135-142): format without `str_scratch` into a local buffer. Add a static `format_label(char*, size_t, idx)` with the logic of `rule_label` (122-133); `rule_label` calls it. New line: `decision=<action>[(cached)] rule=<label> rule_id=<n> file=<file|-> <packet>`.
    - `log_msg` (92-108): format prefix and body into one local buffer and write it with one `fwrite` under a static `std::mutex`. `s_lines++` goes inside the lock.
  - `src/rule_table.cpp` (`rule_table_sort`, 69-86): replace the shell sort with `std::stable_sort` by `(prio, seq)`. `rule_table_add` (39-62) stays; its strict `>` is already stable.
- Order:
  1. Red test for AC1.5 (tie order) and AC1.1-AC1.3. Then add the `Decision` fields and `set_origin`.
  2. Stable sort. Run `smoke`.
  3. Logger: buffer, mutex, new line format. Then AC1.4 and AC1.4a.
  4. Manual: AC1.6 diff of `fwpe eval -c samples/fwpe.ini -k samples/packets.txt` before and after. The only difference allowed is packet 11 (samples/packets.txt:11).
- Depends on: none
- Size: M
- Proving test: `tests/rule_id_test.cpp`
  - `rule_id_admin_ssh` (AC1.1), `rule_id_include_file` (AC1.2), `rule_id_default` (AC1.3, also checks `rule_id=-1 file=samples/policy.txt` in the log).
  - `audit_line_cached_and_logonly` (AC1.4, AC1.4a): log file read back after deleting it first.
  - `equal_prio_keeps_file_order` (AC1.5): rules from policy.txt:7-10 are in `g_rules` in line order 7, 8, 9, 10.
  - AC1.7 stays covered by `smoke`. The "bad line, non-strict, still loads" case is a test in the same file.
- Must not break:
  - `smoke` unchanged (tests/smoke_test.cpp:10-35).
  - Non-strict start-up with a bad line loads the rest and exits 0 (rule_parser.cpp:345-354, main.cpp:147-150).
  - Log-only rules still log even when `log.matches = no` (matcher.cpp:160-167).
  - `RF_LOG` rules do not log twice (matcher.cpp:174-176, 191).
  - `rule_label` output for the CLI `eval` listing (main.cpp:195).

## S2a: Snapshot refactor, no behaviour change

- Criteria: none new. Guard: AC1.1-AC1.7 and `smoke` stay green. This is the preparation step for S2b and is kept apart so one review covers one concern (the matcher reads one pointer).
- Change:
  - New `src/snapshot.h`, `src/snapshot.cpp`: `PolicySnapshot`, `snapshot_get` / `snapshot_reset` / `snapshot_load`, a build mutex, a static `std::shared_ptr`. `snapshot_load`: lock, `rule_table_clear`, `g_policyDefault = -1`, `parse_file`, `rt_fixup`, copy `g_rules[0..g_ruleCount)` into the snapshot, `prepare_rule` each, `cache_create(g_config.cache_entries)`, publish, `rule_table_clear` again.
  - `src/globals.h` / `globals.cpp`: add `int g_policyDefault` (-1 = no `default` line). Remove `g_loaded` (globals.h:37, globals.cpp:15, 52). Remove `FwStats.hits` and `.bytes` (globals.h:31-32). `globals_init` (29-46) calls `snapshot_reset()`.
  - `src/rule_parser.cpp`: `handle_default` (152-162) writes `g_policyDefault`, no longer `g_config.default_action` (this is what keeps the configured value apart, spec "Failed reload"). `policy_load` (364-385) becomes a wrapper over `snapshot_load(path, 0, res, nullptr)` and still sets `g_config.policy_file` at start-up. `parse_file` is exported to `snapshot.cpp` as a non-static function (or `snapshot_load` lives next to it, decided by the implementer, one file only).
  - `src/rule_parser.h` (`ParseResult`): add `char firstError[512]`. `parse_file` copies `g_lastError` into it at both error sites (rule_parser.cpp:333-337, 346-349) when `firstErrorLine == 0`. This avoids the 256-character cut of `g_lastError` (globals.cpp:20) and gives the first error, not the last.
  - `src/rule_table.cpp`: `rt_fixup` (93-116) no longer sets `g_loaded`. `rule_table_clear` (153-158) no longer calls `matcher_forget`. `rule_table_lint` (239-274) and `rule_table_count_enabled` (160-170) take `(const Rule*, int count)`. `rule_table_find`, `rule_table_disable`, `rule_table_merge` have no callers outside this file (grep) and stay staging-only; leave them.
  - `src/cache.h` / `cache.cpp`: instance based. `struct FwCache; FwCache* cache_create(int entries); void cache_destroy(FwCache*);` `cache_lookup`, `cache_store`, `cache_size`, `cache_used` take `FwCache*`. Remove `cache_init`, `cache_free`, `cache_reset` and the statics (cache.cpp:23-25). `cache_key` unchanged (INC-2291 stays out of scope).
  - `src/matcher.cpp` / `matcher.h`: `evaluate_packet` does `auto s = snapshot_get();` once and uses only `s`: default action, rule count, rules, cache, `s->hits[i]++`, `s->bytes[i] += p->bytes`. If `s` is null: default action from `g_config.default_action`, no cache, no counters. `matcher_trace` (221-238) loads the snapshot once and returns indices into it. Delete `matcher_prepare`, `matcher_forget`, `s_prepared` (matcher.cpp:35-57, 128, 228; matcher.h:14-15).
  - `src/eval_pool.cpp:69`: drop `matcher_prepare()`.
  - `src/config.cpp` (`config_apply`, 109-120): drop `cache_init` / `cache_reset`; keep `log_set_level` and `log_open`.
  - `src/logger.cpp` (`rule_label`, 122-133): `snapshot_get()` once for the name. `src/stats.cpp`: `stats_print`, `stats_save`, `stats_top_rules`, `stats_unused_rules`, `stats_rule_share` read one snapshot per call (stats.cpp:34-145); the helpers take a `const PolicySnapshot*` (update `stats.h`). `src/report.cpp`: `report_dump_rules`, `report_summary`, `report_lint` read one snapshot per call (report.cpp:42-138); `report_summary` prints the snapshot's default action and path (line 110, 120).
  - `src/main.cpp`: line 202 reads the rule line from `snapshot_get()`; line 334 drops `cache_free()`. `fwpe config` keeps printing `g_config.default_action` (config.cpp:200).
  - `src/policy_diff.cpp` (`snapshot_rules`, 24-38): copy from `snapshot_get()->rules` instead of `g_rules`. Still must not run in the same process at the same time as a reload.
- Order:
  1. `cache.*` instance-based, and `snapshot.*` with `snapshot_load`, with the matcher still reading `g_rules` (build compiles, tests green).
  2. Switch `evaluate_packet` and `matcher_trace` to the snapshot; delete `matcher_prepare`, `g_loaded`.
  3. Switch logger, stats, report, main, policy_diff.
  4. Move `default` handling to `g_policyDefault`.
  5. After each step: `ctest --preset dev`.
- Depends on: S1
- Size: L (kept as one story because half-converted readers would read an empty `g_rules`; review by reader file)
- Proving test: no new behaviour, so `tests/rule_id_test.cpp` and `smoke` are the proof, plus one new case `tests/reload_test.cpp::startup_policy_default_does_not_touch_config` (policy `default deny`, then `g_config.default_action` still equals the configured value).
- Must not break:
  - Every S1 criterion and `smoke`.
  - `fwpe eval`, `stats`, `lint`, `dump`, `diff`, `config` output (main.cpp:175-281) on `samples/`: compare before and after by hand.
  - `fwpe diff` keeps pairing rules by name/rank (policy_diff.cpp:60-112).
  - Start-up strictness: `engine.strict = yes` still returns -1 on the first bad line (rule_parser.cpp:350-353).
  - Cache-off path (`cache.entries = 0`) and `eval_pool_run` with 1 and 16 workers (eval_pool.cpp:60-80).

## S2b: `fwpe_reload` with a single thread

- Criteria: AC2.1 - AC2.12
- Change:
  - New `src/fwpe_api.h`: `bool fwpe_reload(const char* policyPath, std::string* error);` plus the documented caller rules (no concurrent `policy_diff`, `dump`, `config_load`; atomic file replacement), spec "Non-functional requirements".
  - `src/snapshot.cpp`: `fwpe_reload` = null or empty path -> false with message; `snapshot_load(path, 1, ...)`; on failure copy `res.firstError` (or `g_lastError` for open errors) into `*error`, log `policy reload failed file=<path> error=<reason>` at `LOG_ERROR`; on 0 rules the message is `<path>: policy has no rules`; on success log `policy reloaded file=<path> rules=<n>` at `LOG_INFO`. `error == nullptr` is allowed. Default action rule: `g_policyDefault >= 0 ? g_policyDefault : g_config.default_action`.
  - `snapshot_load` publishes only on full success when `failOnAnyError == 1`; the private snapshot is dropped otherwise.
- Order:
  1. Red tests AC2.1, AC2.2, AC2.3 (a-d), AC2.4.
  2. `fwpe_reload` skeleton, failure paths, 0-rule check.
  3. AC2.5/2.6 (default action), AC2.7 (cache), AC2.8 (counters via `snapshot_get()->hits`), AC2.9 (log lines), AC2.10, AC2.11.
- Depends on: S2a
- Size: M
- Proving test: `tests/reload_test.cpp`, one `TT_TEST` per AC (`reload_valid_policy_matches_startup`, `reload_same_file_is_identical`, `reload_failures_keep_old_policy`, `reload_ignores_engine_strict`, `reload_default_from_policy_else_config_else_allow`, `reload_drops_cached_decisions`, `reload_resets_counters`, `reload_log_lines`, `reload_as_first_load`, `reload_null_args`, `reload_rejects_empty_policy`). Test policies in `tests/data/` (new); the 512-character line (AC2.3d) is generated at run time into `FWPE_TEST_TMP`.
- Must not break:
  - A failed reload never changes the active snapshot (single publish point in `snapshot_load`).
  - Start-up load keeps non-strict behaviour (rule_parser.cpp:345-354).
  - The static tokenizer: one parse at a time, hence the build mutex (strutil.cpp:256).
  - `fwpe_reload` must not write `g_config.policy_file` (racy with readers).

## S3: Reload while workers evaluate

- Criteria: AC3.1 - AC3.6 (AC3.7 is not a gate)
- Change: tests only, plus fixes if a test fails. Likely fix areas: `src/snapshot.cpp` (publish), `src/logger.cpp` (line integrity), `src/matcher.cpp` (one load per call). Anything else a test exposes goes back to the spec before it is edited here.
- Order:
  1. Capture of at least 1000 packets, none differing only in source address; policies A and B giving different `(action, rule_id, file)` for each packet; expected tuples computed single-threaded first.
  2. AC3.1, AC3.4, AC3.5 with `eval_pool_run` (8 workers) and a reload thread.
  3. AC3.2 with test-owned threads and a sequence counter.
  4. AC3.3: log lines read back with the regex from the spec.
  5. AC3.6: run both presets; MSVC when the machine has Visual Studio, else list as not verified.
- Depends on: S2b
- Size: M
- Proving test: `tests/concurrency_test.cpp`: `workers_see_old_or_new_never_mixed` (AC3.1), `decisions_after_reload_return_are_new` (AC3.2), `audit_lines_intact_under_reload` (AC3.3), `two_reloaders` (AC3.4), `failed_reload_during_run` (AC3.5). Cache off (`cache.entries = 0`) in all of them.
- Must not break: S1 and S2 tests; `smoke`; `FW_MAX_WORKERS = 16` still works (fwtypes.h:24, eval_pool.cpp:60-62).

## Files

Act 6 may create or edit exactly these files:

```
CMakeLists.txt
src/fwtypes.h
src/globals.h
src/globals.cpp
src/snapshot.h
src/snapshot.cpp
src/fwpe_api.h
src/rule_parser.h
src/rule_parser.cpp
src/rule_table.h
src/rule_table.cpp
src/cache.h
src/cache.cpp
src/matcher.h
src/matcher.cpp
src/eval_pool.cpp
src/config.cpp
src/logger.cpp
src/stats.h
src/stats.cpp
src/report.cpp
src/main.cpp
src/policy_diff.cpp
tests/rule_id_test.cpp
tests/reload_test.cpp
tests/concurrency_test.cpp
tests/data/*            (new policy files, one per test case; no existing sample is edited)
```

`CMakeLists.txt`: one `add_executable` + `add_test` per new test file, `WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}` as at CMakeLists.txt:30, and `FWPE_TEST_TMP` as a compile definition. `src/*.cpp` is globbed (CMakeLists.txt:10), so the new `snapshot.cpp` needs no list edit. Not editable: `samples/`, `docs/`, `tests/tinytest.h`, `tests/smoke_test.cpp`, every other `src/` file.

## Risks

- **S2a is large.** It touches 14 files in one story. Mitigation: ordered steps with a green `ctest` after each; if review rejects the size, split by reader (matcher+cache, then logger/stats/report/main).
- **Staging in `g_rules`.** Deviation from ADR 0001 D1-B wording ("table argument"). Safe only while no code reads `g_rules` outside `snapshot_load`; the build mutex covers the parser. Grep for `g_rules` after S2a must show only rule_parser.cpp, rule_table.cpp, snapshot.cpp, globals.*.
- **`globals.cpp` calls `snapshot_reset()`.** The comment at globals.cpp:3-5 says the probe tools link only this object. If those C tools still exist, they no longer link. No probe tool is in this repo; unverified for the outside world.
- **Counters and `g_stats` scalars stay racy** (spec, Out of scope). Per-rule `hits`/`bytes` vectors are plain integers, same as today.
- **Cache entries are unsynchronised** (cache.cpp:126-131). S3 runs cache-off; AC3.7 is not a gate.
- **`format_packet` thread safety.** It returns `std::string` (logger.cpp:141) but packet_io.cpp was not read. If it uses a static buffer, AC3.3 will show it; fix in `packet_io.cpp` needs a spec change (not in the file list).
- **Tie-order change** alters decisions once (packet 11). The manual release check in AC1.5 is not part of act 6.
- **`std::atomic_load` on `shared_ptr` is deprecated in C++20 and lock based**; fine for C++17. MSVC behaviour and the 10% performance budget are unmeasured (act 7).
- **Strict error text.** `firstError` is 512 characters. A path near `FW_MAX_PATH` plus reason fits; longer is truncated by `snprintf`, not overflowed.

## Not verified

- Nothing in this plan was built or run. All `file:line` references were read in this session.
- `packet_io.cpp`, `addr_spec.cpp`, `ports.cpp`, `groups.cpp`, `inventory.cpp`, `tests/tinytest.h` were not read; callers of the changed functions were found by grep over `src/`, `tests/`, `CMakeLists.txt`, not by build.
- Whether any tool outside this repo links `globals.cpp` or the removed `cache_*` / `matcher_prepare` functions.
- MSVC preset: never run.
