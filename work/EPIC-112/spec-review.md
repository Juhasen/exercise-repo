# Review: EPIC-112 spec (work/EPIC-112/spec.md)

Reviewer: independent `reviewer` agent, fresh context, read-only, given file paths only. Report condensed by the spec author; evidence and next checks kept. Nothing was built or run by the reviewer.

Result: 0 blocker, 7 major, 8 minor. Reviewer verdict: Gate 1 should not pass the spec as written (AC1.1, AC3.1, AC3.2, AC3.3 broken or blocked; failure handling incomplete).

Holds up (reviewer): interface matches the epic word for word; every epic item and criterion maps to an AC; no reliance on `docs/`; expected values in AC1.1-AC1.3 correct for `samples/`.

Disposition: **accept** = spec fixed, **reject** = reason given. All 15 findings accepted, none dropped. Spec sections changed are named per finding.

## Major

### M1. `Decision` has no field for the rule's file; AC1.1, AC1.2 uncheckable, a pointer would dangle
Evidence: fwtypes.h:85-89 (only `action`, `rule`, `cached`); epic:35 (one new field); fwtypes.h:4-6 (no STL); `Decision` arrays outlive evaluation (main.cpp:185-195).
**Accept.** Spec: Interface gets `char file[FW_MAX_PATH]` in `Decision`, copied from `Rule.file` (lifetime-safe, 260 bytes per decision, no STL). New open question: platform team must accept a second new field. AC1.1, AC1.2, AC1.3 read `Decision.file`.

### M2. AC3.3 needs a logger fix the spec never designs; log-only lines contradict it
Evidence: strutil.cpp:307-318 (2 scratch buffers, no lock); logger.cpp:112, 124, 140-141 (two buffers per line); logger.cpp:101-105 (prefix, body, newline as three stdio calls); matcher.cpp:160-167 (log-only line uses its own rule index); samples/policy.txt:28.
**Accept.** Spec: new implementation decision: `log_decision` formats the full line into a local buffer without `str_scratch` and writes it with one call under a logger mutex. Log-only lines carry the `rule_id` and `file` of the log rule itself. AC3.3 split: decision lines match the packet's tuple, log-only lines must name a rule of A or B.

### M3. With cache on, AC3.1 and AC3.2 can fail for reasons outside the epic
Evidence: cache.cpp:126-131 (plain field-by-field stores), cache.cpp:100 and 70-71, fwtypes.h:15 (source dropped, INC-2291), knowledge/fwpe.md:118.
**Accept.** Spec: AC3.1 and AC3.2 run with `cache.entries = 0`. A cache-on variant (AC3.7) is gated on the D3 decision and INC-2291; capture design rule added: no two packets differ only in source address. New open question: is cache-on concurrency in scope.

### M4. Strict reload misses over-long lines; partial policy can go live
Evidence: rule_parser.cpp:329-338 (error counted, `continue`, no strict check) against rule_parser.cpp:345-353. Confirmed by reading the code.
**Accept.** Spec: reload fails when `ParseResult.errors > 0`, not on the early return. New AC2.3 (d): line of 512 characters or more fails the reload with `:L:` in `*error`.

### M5. Empty or truncated policy reloads successfully
Evidence: rule_parser.cpp:315-357 (zero rules is success), :384, globals.cpp:31 (default `allow`).
**Accept.** Spec: new AC2.12 proposing that a policy with 0 rules fails the reload, marked `[NEEDS CLARIFICATION]` together with the question whether the wrapper replaces files atomically.

### M6. Tie-order change flips a sample packet from deny to allow
Evidence: partners.txt:3-4; knowledge/fwpe.md:115; samples/packets.txt:11 (verified by me: `tcp 198.51.100.66:41001 -> 192.168.20.12:443`); rule_table.cpp:80.
**Accept.** Spec: AC1.6 names packet 11 as an expected difference (deny today, allow after S1). Security added as required sign-off in the open question. Release check covers include files.

### M7. Other readers of the global table not covered
Evidence: logger.cpp:127-128; report.cpp:51-52, 88-89, 120; stats.cpp:36-141; matcher.cpp:229-230; main.cpp:195, 202, 209-210; rule_table.cpp:139-179.
**Accept.** Spec: new implementation decision: `g_rules`, `g_ruleCount` and `g_stats.hits` are no longer read by any module; `rule_label`, `dump`, `stats`, `--explain` and `lint` read one snapshot each, loaded once per call. AC2.8 reads counters through the same path as `stats`. The exact accessor is left to the story plan (act 4).

## Minor

### m1. Insert position is already stable
Evidence: rule_table.cpp:52 uses strict `>` (read by me); only the shell sort (rule_table.cpp:80, `>=`) reorders ties.
**Accept.** Spec: tie-order decision drops the insert change; only the sort changes.

### m2. AC3.2 cannot be observed through `eval_pool_run`
Evidence: eval_pool.cpp:25-45 has no hook.
**Accept.** Spec: AC3.2 uses test-owned threads that call `evaluate_packet` directly and take a sequence number before each call.

### m3. Forbidden concurrent callers incomplete
Evidence: config.cpp:168-169 (static tokenizer), globals.cpp:20, 60-65 (`g_lastError`).
**Accept.** Spec: NFR adds `config_load`; `*error` is copied while the reload mutex is held.

### m4. AC1.4 line count breaks on rerun
Evidence: logger.cpp:29 `fopen(path, "a")`.
**Accept.** Spec: the test deletes the log file first.

### m5. Epic criterion 4 has an unstated exception
Evidence: spec start-up non-strict, reload strict.
**Accept.** Spec: AC2.2 limited to policies with no rejected lines.

### m6. Include path can be read from the code
Evidence: rule_parser.cpp:64-90 (`resolve_include` joins the parent directory and the name; I re-read it). Parent `samples/policy.txt` gives `samples/partners.txt`.
**Accept.** Spec: AC1.2 checks the exact string `samples/partners.txt`; moved from Unprobed to Probed (by reading, not by running).

### m7. `file=\S+` breaks on spaces and on empty path
Evidence: rule_parser.cpp:193, globals.cpp:39.
**Accept.** Spec: paths containing spaces are unsupported in the audit line (documented limitation, test paths have none); with no policy loaded `file=-`.

### m8. Default action shown by `config` and `dump` undefined
Evidence: config.cpp:200, report.cpp:120.
**Accept.** Spec: `fwpe config` prints the configured value, `fwpe dump` prints the active snapshot's value.

## Unsupported (reviewer, no action)

- `std::atomic_load` cost and behaviour on MSVC and MinGW: already unverified in spec and ADR.
- Error text longer than 256 characters cut by `g_lastError[256]` (globals.cpp:20) may lose `:L:`. **Accept as note:** added to Unprobed in the spec; the story plan must size the error buffer.

## Checklist summary (reviewer)

1. Epic coverage: complete, gaps M5 and M2. 2. Testability: M1, m2, M2, m4. 3. Interface: matches epic, file field undefined (M1). 4. Code claims: correct except m1. 5. Concurrency: M2, M3, m3. 6. Failure paths: M4, M5. 7. Dependence on `docs/`: none. 8. Scope: M7, M6.
