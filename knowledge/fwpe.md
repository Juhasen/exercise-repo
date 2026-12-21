---
type: concept
title: fwpe as it works today (archeology for EPIC-112)
description: How fwpe turns a policy file into decisions, what is cached, global and shared between threads, and how rules are identified; for anyone designing EPIC-112.
generated: true
sources:
  - src/rule_parser.cpp
  - src/rule_table.cpp
  - src/matcher.cpp
  - src/cache.cpp
  - src/eval_pool.cpp
  - src/logger.cpp
  - src/globals.cpp
  - src/globals.h
  - src/fwtypes.h
  - src/config.cpp
  - src/main.cpp
  - src/strutil.cpp
  - src/ports.cpp
  - src/addr_spec.cpp
  - src/stats.cpp
  - src/policy_diff.cpp
  - docs/Architecture-Overview.md
  - docs/Configuration-Reference.md
  - docs/Operations-Runbook.md
  - docs/Policy-Language.md
  - epics/EPIC-112-policy-hot-reload.md
  - incidents/INC-2291-high-ports-not-blocked.md
  - "cmake --preset dev && cmake --build --preset dev && ctest --preset dev (exit 0, 1/1 passed, no warnings in log)"
  - "build/dev/fwpe.exe dump -c samples/fwpe.ini (exit 0)"
  - "build/dev/fwpe.exe eval -c samples/fwpe.ini -k samples/packets.txt --explain -w 1 (exit 0)"
  - "build/dev/fwpe.exe eval -p samples/policy.txt -k work/scratch/cache-collision.txt with work/scratch/cache-on.ini and cache-off.ini (exit 0)"
  - "build/dev/fwpe.exe eval/dump -p work/scratch/high-ports-policy.txt -k work/scratch/high-ports.txt (exit 0)"
  - "build/dev/fwpe.exe dump -p work/scratch/doc-syntax-policy.txt (exit 0)"
  - "build/dev/fwpe.exe config (exit 0)"
verified: false
verified_by:
status: draft
stale_after: the first change that implements EPIC-112 (fwpe_reload, Decision.rule_id) or touches rule_parser.cpp, rule_table.cpp, matcher.cpp or cache.cpp
---

# fwpe as it works today (archeology for EPIC-112)

## Summary

fwpe keeps exactly one rule set in process-wide globals (`g_rules`, `g_ruleCount`, `g_loaded`, `g_config`, `g_stats`, globals.cpp:13-20). `policy_load` clears that table first and then parses into it in place (rule_parser.cpp:377-378), so there is no "old" and "new" policy side by side and a failed load leaves an empty or partial table, not the previous one. Rules are evaluated in priority order (`prio=`, default 100), not file order, and rules with the same priority are reordered by an unstable shell sort (rule_table.cpp:69-86). Logs and reports identify a rule by its index in the sorted table (`#5/admin-ssh`, logger.cpp:122-133), not by its line number. The worker threads share the rule table, the decision cache, the counters and static string buffers without any lock (eval_pool.cpp:25-45, matcher.cpp:119-201).

## How it works

```mermaid
flowchart TD
    A[main: globals_init<br/>main.cpp:305] --> B[config_load -c ini<br/>main.cpp:129]
    B --> C[config_apply: cache_init + cache_reset<br/>config.cpp:115-118]
    C --> D[policy_load<br/>main.cpp:143]
    D --> E[rule_table_clear: reset g_rules, matcher_forget<br/>rule_parser.cpp:377, rule_table.cpp:153-158]
    E --> F[parse_file line by line<br/>rule_parser.cpp:315-358]
    F -->|rule| G[rule_table_add: insert sorted by prio<br/>rule_table.cpp:39-62]
    F -->|include| H[parse include file, then rule_table_sort<br/>rule_parser.cpp:105-150]
    F -->|default x| I[g_config.default_action = x<br/>rule_parser.cpp:152-161]
    G --> J[rt_fixup: port hi++ and g_loaded=1<br/>rule_table.cpp:93-116]
    H --> J
    J --> K[eval_pool_run: matcher_prepare, start N threads<br/>eval_pool.cpp:69-80]
    K --> L[evaluate_packet per packet<br/>matcher.cpp:119]
    L -->|cache hit| M[return cached action and rule index<br/>matcher.cpp:136-153]
    L -->|miss| N[scan g_rules in table order, first non-log match wins<br/>matcher.cpp:155-178]
    N --> O[cache_store, stats, log_decision<br/>matcher.cpp:188-193]
```

### Policy file to rule table

- `policy_load` zeroes the result, clears the table and resets `s_nextSeq` (rule_parser.cpp:372-377, rule_table.cpp:153-158), parses the file (rule_parser.cpp:378), runs `rt_fixup` (rule_parser.cpp:382) and stores the path in `g_config.policy_file` (rule_parser.cpp:383).
- Each rule records `line` and `file` of the line that defined it (rule_parser.cpp:192-193). For rules from an include, `file` is the include file and `line` is the line inside it (rule_parser.cpp:193, confirmed by `--explain`: `matches #21/partner-acme (line 2)`).
- `rule_table_add` inserts behind every rule with the same or lower `prio` (rule_table.cpp:51-58). After an include that added rules, the whole table is re-sorted with a shell sort (rule_parser.cpp:146-148, rule_table.cpp:69-86).
- `include <file> prio=<n>` sets `prio=n` on every rule flagged `RF_FROM_INCLUDE` whose `prio` is still 100, which includes rules from earlier includes (rule_parser.cpp:139-145).
- `default <action>` in a policy file writes `g_config.default_action` (rule_parser.cpp:160). `policy_load` never resets it.
- Non-strict mode (default, globals.cpp:36) skips a bad line, counts it and continues (rule_parser.cpp:345-354). The CLI prints a warning and still exits 0 (main.cpp:147-150; scratch run: `2 policy line(s) rejected`, exit 0).
- `rt_fixup` turns the inclusive port upper bound into an exclusive one with `hi++` on a `ushort_t` (rule_table.cpp:103-108, fwtypes.h:53-57); `port_ok` tests `port < hi` (matcher.cpp:64).

### Evaluation order

- Table order: ascending `prio`, ties in whatever order the sort leaves them (rule_table.cpp:52, 80). File order is not kept; see the facts table.
- First matching rule with action other than `log` decides; `log` rules write a log line and the scan continues (matcher.cpp:155-178).
- Disabled rules are kept in the table and skipped by `rule_matches` (matcher.cpp:72-74).
- No match: `g_config.default_action`, `rule = -1` (matcher.cpp:180-184).
- `matcher_prepare` converts the rule addresses in place with `host_to_net` once per load, guarded by the static `s_prepared` (matcher.cpp:23-57). `matcher_forget` is called only from `rule_table_clear` (rule_table.cpp:156).

### Cache

- Direct mapped, one global array `s_entries` (cache.cpp:23-25), sized by `cache.entries` (config.cpp:65-66, default 1024 globals.cpp:32).
- Allocated and cleared only in `config_apply` (config.cpp:115-118). `policy_load` and `rule_table_clear` do not touch it (rule_parser.cpp:364-385, rule_table.cpp:153-158).
- Entry stores action and rule index (cache.cpp:129-130). A cached index from a previous policy would point at a different rule after a load.
- Key: `(src << 16 << 16) | dst` in `ulong_t` (cache.cpp:70-71). `ulong_t` is `unsigned long` (fwtypes.h:15), 32-bit on Windows, so `src` is shifted out and the lookup only compares `key` and `dst` (cache.cpp:100). Two flows that differ only in source share an entry.

### Global state and threads

- Process-wide: `g_rules`, `g_ruleCount`, `g_loaded`, `g_config`, `g_stats`, `g_lastMatch`, `g_verbose`, `g_lastError` (globals.cpp:13-20).
- Module statics: `s_entries/s_size/s_used` (cache.cpp:23-25), `s_prepared`, `s_trace` (matcher.cpp:16, 35), `s_nextSeq` (rule_table.cpp:15), `s_log/s_level/s_lines` (logger.cpp:17-19), `s_tokNext` tokenizer (strutil.cpp:256), `str_scratch` ring buffers (strutil.cpp:312-313), config section and unknown-key list (config.cpp:21-23), group table (groups.cpp:38-39).
- Threads: only `eval_pool_run` creates threads, 1 to 16 (`FW_MAX_WORKERS`, fwtypes.h:24, eval_pool.cpp:57-80). Only the batch cursor and decided count are atomic (eval_pool.cpp:21-22).
- Every worker runs `evaluate_packet`, which writes `g_stats` with plain `++` (matcher.cpp:133-134, 138-139, 142, 166, 172-173, 183, 100-111), writes the cache (matcher.cpp:189), writes `g_lastMatch` (matcher.cpp:145, 186), may call `matcher_prepare` (matcher.cpp:128) and formats log lines through the shared `str_scratch` ring (logger.cpp:112, 124). No mutex exists in `src/` (grep `mutex|atomic|signal|reload`: only eval_pool.cpp:12, 21, 22).
- The policy parser uses the static tokenizer `s_tokNext` (strutil.cpp:256), so two parses cannot run at the same time.

### Rule identity in logs and reports

- `Decision.rule` is the table index, -1 for the default action (fwtypes.h:85-89, matcher.cpp:170).
- Log line: `decision=<action>[(cached)] rule=#<index>[/<name>] <packet>` (logger.cpp:117-141). No file name, no line number.
- `eval` output uses the same label (main.cpp:195); `--explain` adds `(line N)` without the file (main.cpp:202).
- Stats counters are indexed by table index (matcher.cpp:138, 172, globals.h:31-32); the CSV writes index, line and name (stats.cpp:138-141, from code-scout summary, not read by me).
- `name=` is free text with no uniqueness check at load; `lint` reports reuse (rule_table.cpp:263-270).
- `policy_diff` pairs rules by name (first match), otherwise by rank among unnamed rules of the same prio (policy_diff.cpp:77-112). It reports an otherwise unchanged rule as "moved" when its partner's table index differs (`j != i`, policy_diff.cpp:173), so an insert above a rule makes it look moved; positions are prio-sorted table indexes, not file lines. It loads both policies through `policy_load`, so it overwrites the global table (policy_diff.cpp:50). Details and runs: work/GH-1/archeology.md.

## Facts that surprise people

| Fact | Evidence (file:line or command) | Verified by execution? |
|---|---|---|
| Rules run in `prio` order, not file order; equal `prio` rules are reordered (bogons appear as lines 10, 9, 8, 7; partners as 5, 4, 3, 2) | rule_table.cpp:52, 69-86; `fwpe dump -c samples/fwpe.ini` | yes |
| Log and eval output identify a rule by table index (`rule=#5/admin-ssh` for line 13) | logger.cpp:122-141; `fwpe eval ... --explain` | yes |
| Include rules report the line in the include file, with no file name in the output (`#21/partner-acme (line 2)`) | rule_parser.cpp:192-193, main.cpp:202; `fwpe eval ... --explain` | yes |
| Cache key drops the source address on Windows: `10.99.1.5 -> 192.168.10.20:22` gets `allow(cached) #5/admin-ssh` with cache on, `deny #6/admin-ssh-other` with cache off | cache.cpp:70-71, 100, fwtypes.h:15; scratch run with `work/scratch/cache-collision.txt` | yes |
| A port range ending at 65535 never matches: `hi++` wraps to 0, `dump` shows `1024..-1`, port 4444 and 65535 fall to the default (root cause candidate for INC-2291) | rule_table.cpp:103-108, matcher.cpp:64; scratch run with `work/scratch/high-ports-policy.txt` | yes |
| Built-in default action is `allow` (`memset` gives 0 = `ACT_ALLOW`); the sample policy sets `default deny` itself | globals.cpp:31, fwtypes.h:33, rule_parser.cpp:152-161; `fwpe config` prints `default action : allow` | yes |
| Bad policy lines are dropped, the run continues and exits 0 (`2 policy line(s) rejected`) | rule_parser.cpp:345-354, main.cpp:147-150; `fwpe dump -p work/scratch/doc-syntax-policy.txt` | yes |
| `policy_load` clears the live table before parsing, so a failed load leaves no policy (`g_loaded = 0`) | rule_parser.cpp:377-381, globals.cpp:48-53 | no (code read) |
| A `default` from a previous load survives a load of a policy without `default` | rule_parser.cpp:160, 364-385 (no reset) | no (code read, CLI loads only once) |
| The decision cache is not cleared when a policy is loaded and stores table indexes | config.cpp:115-118, cache.cpp:129-130, rule_parser.cpp:364-385 | no (code read) |
| `include ... prio=n` also changes rules from earlier includes that still have prio 100 | rule_parser.cpp:139-145 | no (code read) |
| Counters are `unsigned long`, 32-bit on Windows | globals.h:22-33, fwtypes.h:15 | no (inferred, cache test shows the 32-bit shift) |
| Worker threads share counters, cache, `g_lastMatch` and `str_scratch` with no lock | matcher.cpp:119-201, logger.cpp:112-133, strutil.cpp:312-313 | no (code read, no race reproduced) |

## Documentation that is wrong

| Doc page and claim | What the code does | Evidence |
|---|---|---|
| Policy-Language.md:12-14, Architecture-Overview.md:33: rules evaluated top to bottom in file order, `prio=` has no effect | Sorted by `prio`, unstable within a prio | rule_table.cpp:52, 69-86; `fwpe dump` |
| Policy-Language.md:66, Operations-Runbook.md:28, Architecture-Overview.md:38: rule ID is the line number | Table index `#n`, optional name | logger.cpp:122-141; `fwpe eval --explain` |
| Operations-Runbook.md:40: log format `rule=<rule ID>` meaning line | `rule=#<index>/<name>` | logger.cpp:140-141 |
| Policy-Language.md:62: default is deny and cannot be changed in a policy file | Built-in default is allow; `default <action>` statement sets it | globals.cpp:31, rule_parser.cpp:152-161; `fwpe config` |
| Configuration-Reference.md:14: `default_action` default deny | Default 0 = allow | globals.cpp:31, fwtypes.h:33; `fwpe config` |
| Policy-Language.md:29, 37: port range `<low>:<high>` | Range separator is `-`; `137:139` is rejected | ports.cpp:105; `fwpe dump -p work/scratch/doc-syntax-policy.txt` |
| Policy-Language.md:28, 46-50: `@group` in rules | Rule address parser has no `@` branch; `@admins` rule rejected; groups load only in `fwpe groups` | addr_spec.cpp:30-70, main.cpp:283-298; same scratch run |
| Configuration-Reference.md:19: `[groups] file` key | No such key | config.cpp:60-105 |
| Configuration-Reference.md:15: `[cache] cache_size` | Key is `cache.entries` | config.cpp:65; samples/fwpe.ini:10 |
| Configuration-Reference.md:21: unknown keys are errors | Remembered and reported, load continues | config.cpp:104-105 |
| Policy-Language.md:58: include read in place, as if written there | Include rules are re-sorted by prio, and `include prio=` rewrites rules of earlier includes | rule_parser.cpp:139-148 |
| Policy-Language.md:70, Operations-Runbook.md:20-21: SIGHUP reload with atomic swap and `policy reloaded` log line | No signal handling, no reload code anywhere in `src/` | grep `signal|SIGHUP|reload` in src: no hits |
| Operations-Runbook.md:23: failed reload keeps the old policy | Load clears the table first; non-strict mode drops bad lines and keeps going | rule_parser.cpp:345-354, 377 |
| Architecture-Overview.md:36: cache cleared on every policy reload | Cache only reset in `config_apply` | config.cpp:115-118 |
| Architecture-Overview.md:43: thread-safe, read-only table, atomic counters | Plain `++` on shared counters, unsynchronized cache and buffers, lazy in-place `matcher_prepare` | matcher.cpp:23-57, 119-201, strutil.cpp:312-313 |
| Architecture-Overview.md:47, Operations-Runbook.md:33: counters are 64-bit | `unsigned long`, 32-bit on Windows | fwtypes.h:15, globals.h:22-33 |

## Decisions from people

Answers given by the participant after act 1 (pasted into the chat, not checked against the code by Claude). They are inputs for act 2 and act 3, not a design. `verified` stays false.

| # | Question | Answer |
|---|---|---|
| 1 | `rule_id` for included rules | Line in the include file, plus the file name: `rule_id=<n>` and `file=<policy file>` in the log. Matches `Rule.line` (src/fwtypes.h:62, rule_parser.cpp:192-193). |
| 2 | Line number or stable ID | `file:line` is enough for this epic. Known limitation for the ADR: the ID changes when a line is added above an unchanged rule, while compliance wants it to survive. An `id=` attribute needs a policy language change, which is out of scope. |
| 3 | Priority order or file order | Keep priority order as today. Tie order must be made stable (for example file order), because the unstable tie order breaks epic criterion 4. The docs are wrong here (see Documentation that is wrong, first row). |
| 4 | Rejected lines on reload | Any rejected line or missing include fails the reload. Strict mode applies to reload only. Start-up with an existing policy stays as it is. |
| 5 | Reload without `default` | Default action comes from the policy. If the directive is missing, use the configuration value, and if there is none, the built-in `allow`. The old value must not leak from the previous policy. |
| 6 | `g_stats.hits` after reload | Reset to zero (the counters are indexed by table position, which changes). Continuity is to be settled with operations if anyone needs it. |
| 7 | Cache and port-65535 defects | Out of scope for EPIC-112, handled in INC-2291. Exception: the cache defect must be fixed or excluded before the ADR decides on cache use after a reload (ADR decision D3). |

## Open questions

- (answered, decision 1) [was: EPIC-112 defines `rule_id` as "line number of the matched rule in its policy file". For rules from an include, is that the line in the include file (what `Rule.line` holds today, rule_parser.cpp:192-193) or the line of the `include` statement? The audit log must also name the file.]
- (answered, decision 2) [was: Compliance wants IDs that survive a reload "if the rule did not change". A line number changes when a line is added above an unchanged rule. Is a line number acceptable, or is a different stable ID needed?]
- (answered, decision 3) [was: Is the current priority-sorted, tie-unstable order the behaviour production relies on, or the file order the docs promise? EPIC-112 criterion "same decisions at start and after reload" needs one defined order.]
- (answered, decision 4) [was: Should a reload accept a policy that has rejected lines in non-strict mode, or count any rejected line as a failed load (epic item 2)?]
- (answered, decision 5) [was: Does a reload that omits `default` keep the old default action, fall back to the config value, or fall back to the built-in `allow`?]
- (answered, decision 6) [was: Are per-rule counters (`g_stats.hits`, indexed by table index) expected to survive a reload, reset, or be mapped to the new rules?]
- (answered, decision 7) [was: Are the cache-key and port-65535 defects in scope for EPIC-112 or handled separately (INC-2291)? Both change decisions.]
- Unverified: data races between workers were not reproduced; MSVC build not run; `stats.cpp` CSV columns and `policy_diff.cpp` pairing taken from the code-scout summary; groups.cpp not read by me.

## Related

- Epic: [EPIC-112](../epics/EPIC-112-policy-hot-reload.md)
- Incident: [INC-2291](../incidents/INC-2291-high-ports-not-blocked.md)
- Glossary: [GLOSSARY.md](../GLOSSARY.md)
