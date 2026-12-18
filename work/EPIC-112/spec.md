# EPIC-112: Policy hot reload with stable rule IDs

Links: [epic](../../epics/EPIC-112-policy-hot-reload.md), [ADR 0001](../../docs/adr/0001-policy-reload-via-immutable-snapshot.md), [knowledge note](../../knowledge/fwpe.md), [glossary](../../GLOSSARY.md)

## Problem

Auditors cannot trace a firewall decision in the log back to a line in the version-controlled policy: logs name a rule by its position in a sorted table, not by file and line (finding AUD-2026-031). Operations must restart the evaluator to change the policy, which drops evaluations in flight and forces hours-long capture re-runs on the replay boxes. We need a stable rule ID in every audit line and a policy reload that never leaves the evaluator with a broken or mixed policy.

## Scope

In:
- `Decision.rule_id` and `file=` in every audit log line (epic item 3).
- `fwpe_reload(policyPath, &error)` in new `src/fwpe_api.h`, callable from a non-worker thread while workers evaluate (epic items 1, 2, 4).
- Stable tie order for rules with equal `prio` (ADR 0001, D2-order).
- Reload log lines for success and failure (ADR 0001, D6).
- Per-rule hit counters reset on reload (ADR 0001, D5).

Out:
- Reload by signal or file watcher; the platform team's service wrapper (epic, out of scope).
- IPv6, policy language changes, an `id=` attribute (epic, out of scope; ADR 0001 D2-B).
- The cache source-address collision and the port-65535 wrap (INC-2291, participant decision 7 in the knowledge note).
- Strict parsing at start-up: start-up stays non-strict (participant decision 4).
- Fixing the existing data races on `g_stats` scalar counters and `g_lastMatch` (ADR 0001, Consequences). The audit log line is the exception: see AC3.3.
- A CLI command that triggers a reload. `fwpe_reload` is a library entry point only.

## Solution

Follow [ADR 0001, Decision](../../docs/adr/0001-policy-reload-via-immutable-snapshot.md#decision): every policy, at start-up and by reload, is built into a private immutable snapshot (rules, count, default action, source path, counters, cache state), prepared for the matcher, and published through one atomic `shared_ptr`. `evaluate_packet` loads that pointer once and uses only that snapshot. A failed reload discards the private snapshot. Each `Decision` carries `rule_id = Rule.line` of the matched rule and the rule's file; the audit line prints both.

## Interface

Fixed by the epic:

```cpp
// src/fwpe_api.h (new)
bool fwpe_reload(const char* policyPath, std::string* error);
```

- Returns `true` when the new policy is active, `false` otherwise; `*error` then holds a readable reason.
- May be called from a thread other than the evaluation threads, while evaluations are running.

```cpp
// src/fwtypes.h, struct Decision, new fields
int  rule_id;              // line number of the matched rule in its policy file, -1 for the default action
char file[FW_MAX_PATH];    // Rule.file of the matched rule, top-level policy path for the default action, "" if nothing is loaded
```

`rule_id` is fixed by the epic. `file` is added by this spec so a `Decision` stays valid after its snapshot is freed (a pointer would dangle) and `fwtypes.h` stays free of the STL. Assumption A7: the platform team accepts the second field (see Open questions).

Decided by this spec (ADR 0001, D6-A):

- Audit line: `decision=<action>[(cached)] rule=#<index>[/<name>] rule_id=<n> file=<file> <packet>`. `<file>` is `Decision.file`: `Rule.file` of the matched rule (the include file for included rules), or the top-level policy path when `rule_id=-1`, or `-` when no policy is loaded. Paths containing spaces are not supported in this field (known limitation, test paths have none).
- A log-only rule (`ACT_LOG_ONLY`) writes its own `decision=log ...` line (matcher.cpp:160-167) carrying the `rule_id` and `file` of that log rule.
- Reload success line: `policy reloaded file=<path> rules=<n>`.
- Reload failure line: `policy reload failed file=<path> error=<reason>`.
- `*error` on failure names the file and line of the first rejected line (`<file>:<line>: <reason>`), or the file that could not be opened. `error == nullptr` is allowed; the reason is then only logged.
- `fwpe_reload` with `policyPath == nullptr` or `""` returns `false` and sets `*error`.

`fwtypes.h` must stay free of STL includes (fwtypes.h:4-6); `std::string` appears only in `fwpe_api.h`.

## Implementation decisions

- **Snapshot publish (ADR 0001, D1-B).** One `std::atomic_load` per `evaluate_packet` call. Start-up `policy_load` builds a snapshot through the same code path as `fwpe_reload`, so epic criterion 4 cannot drift (ADR 0001, Consequences).
- **Rule ID (ADR 0001, D2-A).** `rule_id = Rule.line`, `file = Rule.file` (set at rule_parser.cpp:192-193). The ID changes when a line is inserted above an unchanged rule; accepted limitation.
- **Tie order (ADR 0001, D2-order).** Sort stable by `(prio, seq)`, replacing the shell sort (rule_table.cpp:69-86). The insert (rule_table.cpp:51-58) is already stable (strict `>`) and stays. Within a priority, rules run in load order. This changes the tie order of existing policies once, at the first release. Known effect on the sample: `198.51.100.66 -> 192.168.20.12:443` (samples/packets.txt:11) is denied today by `partner-globex-blocked` (partners.txt:4) and is allowed after the change by `partner-globex` (partners.txt:3). Security and operations must sign off (see Open questions).
- **Readers of the rule table (all modules).** After S2 no module outside the snapshot code reads `g_rules`, `g_ruleCount`, `g_loaded` or `g_stats.hits` directly. `rule_label`, `dump`, `stats`, `--explain` (`matcher_trace`), `lint` and the report each load the active snapshot once per call and use only it. `fwpe config` prints the configured default action, `fwpe dump` prints the active snapshot's. The accessor names are left to the story plan.
- **Audit line formatting (needed by AC3.3).** `log_decision` formats the whole line into a local buffer without `str_scratch` (strutil.cpp:307-318) and writes it with one call under a logger mutex, so lines of different workers neither share buffers nor interleave (logger.cpp:101-105 writes prefix, body and newline separately today). The existing races on `g_stats` scalars and `g_lastMatch` stay out of scope.
- **Strict reload counts every error.** A reload fails when `ParseResult.errors > 0` after parsing, not on the parser's early return: the over-long-line path counts the error and continues even in strict mode (rule_parser.cpp:329-338 against 345-353).
- **Reload error text.** `*error` is copied from the parser's last error while the reload mutex is held. [Story plan: `g_lastError` holds 256 characters (globals.cpp:20); a long path plus reason must not lose the `:<line>:` part.]
- **Cached decisions (ADR 0001, D3-B).** Each snapshot owns its own empty cache; old entries die with the old snapshot, so a stale hit is impossible by construction. Assumption A1: D3-B, taken from the ADR-side proposal, the ADR itself still lists D3 as open. The cache stays unsynchronised between workers, as today. On a cache hit `rule_id` and `file` are taken from the snapshot's rule at the cached index, because the cache stores only action and index (cache.cpp:129-130).
- **Failed reload (ADR 0001, D4-A).** Reload parses strict regardless of `engine.strict`: any rejected line or missing include fails. Default action: the policy's `default`, else `engine.default_action` from the configuration, else `allow`. Never the previous policy's value (rule_parser.cpp:160 writes `g_config.default_action`, config.cpp:97 writes the same field, so the configured value must be kept apart from the policy value).
- **Serialised reloads.** A reload mutex serialises `fwpe_reload` callers because the tokenizer is static (strutil.cpp:256).
- **Counters (ADR 0001, D5-A).** Per-rule hits and bytes live in the snapshot and start at zero.
- **First load by reload.** `fwpe_reload` works when no policy was loaded at start-up; it then acts as the first load. Decided here because the wrapper may start the evaluator without a policy.

## Testing decisions

- Seam: library level. New tinytest file(s) under `tests/` link `fwpe_core` and call `globals_init`, `config_set`/`config_load`, `policy_load`, `fwpe_reload`, `evaluate_packet` and `eval_pool_run` directly, as `tests/smoke_test.cpp:10-35` does. Each is registered with `add_test` in `CMakeLists.txt` (today only `smoke`, CMakeLists.txt:28-30).
- Test policies and captures live in `tests/data/` (new). Tests run from the repository root (CMakeLists.txt:30).
- Log lines are checked by pointing `log.file` at a file in the build directory and reading it back.
- Automated: every AC below. Manual: AC1.6 (CLI output read by a human), the release check in AC1.5, and running the suite on the MSVC preset when the tester's machine has no Visual Studio.
- Tests that read the log delete the log file first; the logger opens it in append mode (logger.cpp:29).
- Concurrency tests (S3) run with `cache.entries = 0`. The cache-on variant (AC3.7) waits for INC-2291 and a concurrency fix of the cache entries. Cache-on behaviour at reload is still tested single-threaded in AC2.7. Capture rule for every S3 capture: no two packets differ only in source address.
- AC3.2 uses test-owned threads that call `evaluate_packet` directly and take a sequence number before each call; `eval_pool_run` offers no such hook (eval_pool.cpp:25-45).
- Existing `smoke` test must keep passing unchanged.

## Stories

### S1: Stable rule ID in decisions and audit log

No reload yet. Start-up load only. Testable on its own with today's CLI and a tinytest.

Acceptance criteria:
- AC1.1 Given `samples/policy.txt` loaded at start-up, when packet `tcp 10.10.1.5:51000 -> 192.168.10.20:22` is evaluated, then `Decision.action == allow`, `Decision.rule_id == 13` and `Decision.file` equals `samples/policy.txt` (rule `admin-ssh`, policy.txt:13).
- AC1.2 Given `samples/policy.txt`, when packet `tcp 203.0.113.5:40000 -> 192.168.20.12:443` is evaluated, then `Decision.rule_id == 2` and `Decision.file` equals `samples/partners.txt` (rule `partner-acme`, partners.txt:2; path joined by `resolve_include`, rule_parser.cpp:64-90).
- AC1.3 Given `samples/policy.txt`, when packet `tcp 172.16.0.9:40000 -> 192.168.99.1:9999` is evaluated, then `action == deny`, `rule == -1`, `rule_id == -1`, `Decision.file` equals `samples/policy.txt`, and the audit line contains `rule_id=-1 file=samples/policy.txt`.
- AC1.4 Given `log.matches = yes`, `log.file` set to a freshly deleted file and `cache.entries = 4096`, when the AC1.1 packet is evaluated twice, then the log file has exactly two decision lines, both containing `rule=#<index>/admin-ssh rule_id=13 file=samples/policy.txt`, and the second contains `decision=allow(cached)`.
- AC1.4a Given the same setup and packet `tcp 10.99.9.9:50000 -> 192.168.20.99:3389` (matches log-only rule `rdp-watch`, policy.txt:28, then a later rule or the default), when it is evaluated, then the log contains a line `decision=log rule=#<index>/rdp-watch rule_id=28 file=samples/policy.txt`.
- AC1.5 Given a policy with four rules of equal `prio=10` on lines 7, 8, 9, 10 (as policy.txt:7-10), when it is loaded, then `fwpe dump` lists them in line order 7, 8, 9, 10 (today: 10, 9, 8, 7, knowledge note, facts table). Release check (manual): `fwpe dump` and `fwpe eval -k samples/packets.txt` diffed before and after on each production policy, differences reviewed by operations.
- AC1.6 Given `samples/fwpe.ini` and `samples/packets.txt`, when `fwpe eval -c samples/fwpe.ini -k samples/packets.txt` runs, then it exits 0 and every packet's action equals the action before this change, except where AC1.5 reorders ties; each difference is listed in the validation report. Expected difference: packet 11 (`tcp 198.51.100.66:41001 -> 192.168.20.12:443`, samples/packets.txt:11) goes from `deny` (`partner-globex-blocked`) to `allow` (`partner-globex`). Any other difference fails the criterion.
- AC1.7 Existing behaviour: `smoke` test passes unchanged; start-up with `engine.strict = no` and a policy with a bad line still loads the remaining rules and exits 0 (main.cpp:147-150).

### S2: `fwpe_reload` with a single thread

Snapshot, publish, failure handling, default action, cache, counters, reload log lines. Workers do not run during the reload in this story.

Acceptance criteria:
- AC2.1 Given policy A loaded at start-up, when `fwpe_reload(B)` is called with a valid policy B, then it returns `true`, `*error` is empty, and every packet in the test capture gets the action, `rule_id` and file that a fresh start-up with B gives.
- AC2.2 Given policy A with no rejected lines (a start-up load of a file with a bad line is non-strict and the same file fails a reload, AC2.4), loaded at start-up and the same file A reloaded, when the test capture and `samples/packets.txt` are evaluated before and after, then actions, `rule_id`s and files are identical (epic criterion 4).
- AC2.3 Given policy A active, when `fwpe_reload` is called with (a) a path that does not exist, (b) a policy with one bad rule line at line L, (c) a policy whose `include` names a missing file, (d) a policy with a line of 512 characters or more at line L (FW_MAX_LINE, fwtypes.h:22), then each call returns `false`, `*error` is non-empty and for (b) and (d) contains `:L:`, and every packet of the test capture still gets A's decision.
- AC2.4 Given (b) of AC2.3 and `engine.strict = no`, then the reload still fails: strictness of reload does not depend on the config.
- AC2.5 Given policy A with `default deny` active and no `engine.default_action` in the config, when policy B without a `default` line is reloaded, then a packet that matches no rule of B gets `allow`, `rule_id == -1`.
- AC2.6 Given the same as AC2.5 but `engine.default_action = reject` in the config, then that packet gets `reject`.
- AC2.7 Given `cache.entries = 4096`, policy A that allows packet P, and P evaluated once under A, when policy B that denies P is reloaded and P is evaluated again, then the decision is `deny` with B's `rule_id`, and `cached == 0`.
- AC2.8 Given P evaluated 3 times under A, when B is reloaded, then the per-rule hit count of every rule in B is 0 and P evaluated once under B gives a hit count of 1 for its matching rule.
- AC2.9 Given `log.file` set, when a reload succeeds, then the log contains `policy reloaded file=<B path> rules=<n>` with n equal to B's rule count; when a reload fails, it contains `policy reload failed file=<path> error=` followed by the same reason as `*error`.
- AC2.10 Given no policy loaded at start-up, when `fwpe_reload(A)` is called, then it returns `true` and decisions equal a start-up with A.
- AC2.11 Given `fwpe_reload(nullptr, &err)` or `fwpe_reload("", &err)`, then it returns `false` and `err` is non-empty; the active policy is unchanged. `fwpe_reload(A, nullptr)` does not crash.
- AC2.12 (assumption A5) Given policy A active, when `fwpe_reload` is called with an empty file or a file with only comments (0 rules), then it returns `false`, `*error` names the file and says it has no rules, and every packet still gets A's decision. Reason: a truncated file would otherwise go live with the default action `allow`.

### S3: Reload while workers evaluate

Concurrency guarantees of epic criteria 1 and 2.

Acceptance criteria:
- AC3.1 Given policies A and B that give different `(action, rule_id, file)` for every packet of a test capture of at least 1000 packets, and 8 workers running `eval_pool_run` on that capture in a loop, when another thread alternates `fwpe_reload(A)` / `fwpe_reload(B)` 200 times, then every decision equals exactly A's or exactly B's tuple for that packet, and every `fwpe_reload` call returns `true`.
- AC3.2 Given policies A and B as in AC3.1 and 8 test-owned threads that call `evaluate_packet` directly, each taking a sequence number before every call, when `fwpe_reload(B)` returns `true` and the sequence number is read right after the return, then every packet whose sequence number is higher gets B's tuple. Cache off (`cache.entries = 0`).
- AC3.3 Given 8 workers, `log.matches = yes`, a freshly deleted log file, a capture and policies A and B without log-only rules, and the AC3.1 reload loop, when the run ends, then every decision line in the log file matches `^.*decision=\S+ rule=\S+ rule_id=-?\d+ file=\S+ .+$` and its `rule_id`/`file` pair is the one of A or of B for the packet on that line. With log-only rules in A and B, every `decision=log` line carries a `rule_id`/`file` pair that is a log rule of A or of B, and every other line still meets the first condition.
- AC3.7 (assumption A2, not a gate for S3) Given AC3.1 and AC3.2 repeated with `cache.entries = 4096`, then they pass the same way. Becomes a gate only after INC-2291 fixes the cache key and the cache entries are made safe for concurrent workers (torn entries, cache.cpp:126-131); both are outside this epic.
- AC3.4 Given two threads calling `fwpe_reload` 100 times each (one with A, one with B) while 8 workers evaluate, then all 200 calls return `true`, the process does not crash, and the final active policy gives A's or B's decisions for every packet.
- AC3.5 Given a reload that fails (AC2.3 (b)) during the AC3.1 loop, then the decisions before and after the failed call come from the policy that was active before it.
- AC3.6 Given the MinGW preset (`dev`) and the MSVC preset (`msvc`), when `ctest --preset <preset>` runs, then all S1-S3 tests pass on both (epic criterion 5).

## Non-functional requirements

- Threads: up to 8 workers in tests, `FW_MAX_WORKERS = 16` (fwtypes.h:24) must still work. One reload at a time, serialised by a mutex.
- Platforms: MinGW (`dev`) and MSVC (`msvc`) presets, C++17, standard library only, zero new warnings (`.claude/rules/cpp-src.md`).
- Performance (assumption A9): `eval` with 8 workers takes at most 10% more wall time than before the change on `samples/packets.txt` repeated to 100 000 packets. Measured in act 7, not a gate for S1-S3. If it fails, fall back to ADR 0001 D1-A.
- Memory: during a reload, old and new snapshots live at once; peak is two rule tables plus, under D3-B, two caches. Not measured.
- Logging (assumption A10): reload success line at `info` level, failure line at `error` level.
- Callers: `policy_diff` (policy_diff.cpp:50), `dump` and `config_load` (static tokenizer, config.cpp:168-169; global `g_lastError`, globals.cpp:60-65) must not run in the same process at the same time as a reload; documented in `fwpe_api.h`. Also documented there (assumption A5): the caller replaces policy files atomically (write to a temporary name, then rename), so a reload never reads a half-written file.

## Open questions

No `[NEEDS CLARIFICATION]` markers remain. Each former question was answered by applying the recommended answer. These are **assumptions, not confirmations**: the named owner has not answered. The TL confirms or overturns each one at gate 1.

| # | Question | Assumed answer | Owner to confirm | If wrong |
|---|---|---|---|---|
| A1 | D3 cache option (ADR 0001) | D3-B, cache owned by the snapshot. Stale hits impossible by construction. Not blocked by INC-2291 for the reload logic itself. | Architect | D3-C or D3-D: AC2.7 stays valid, implementation changes |
| A2 | Cache-on concurrency in scope for S3? | No. AC3.7 is not a gate. Cache entries are unsynchronised (cache.cpp:126-131) and the key defect is INC-2291 (participant decision 7). | Architect, Security | Fix the cache first, then AC3.7 becomes a gate |
| A3 | `file=` is which file (participant decision 1 says "policy file") | The file that defines the rule: include file for included rules. Otherwise `rule_id` points into the wrong file. | Compliance | Log both the rule's file and the top-level policy path |
| A4 | Policy version (hash or VCS revision) in the reload line | No. File path only. Reload lines tie each decision to the policy by time and path. Add a version in a later story if compliance asks. | Compliance | New story: hash of the file content in `policy reloaded` |
| A5 | Reject a 0-rule policy on reload? Atomic file replacement by the wrapper? | Yes, reject (AC2.12). Yes, the caller replaces files atomically, documented in `fwpe_api.h`. | Platform team, Security | Drop AC2.12, document the risk of a truncated file going live with `allow` |
| A6 | Tie-order change at first release, including packet 11 deny to allow (AC1.5, AC1.6) | Accepted, with the manual release check of AC1.5 on every production policy. This is a security-relevant change in decisions. | Architect, operations, Security | Keep the shell sort, give up criterion "same order everywhere" |
| A7 | Second new field `Decision.file` | Accepted. | Platform team | Lookup API instead of a field, AC1.1-AC1.3 rewritten |
| A8 | Per-rule totals across reloads | No. Counters reset per reload (ADR 0001 D5-A, participant decision 6). | Operations | Separate story, not in EPIC-112 |
| A9 | Performance budget | At most 10% more wall time, 8 workers, measured in act 7. | Operations | Fall back to ADR 0001 D1-A |
| A10 | Log levels of reload lines | `info` for success, `error` for failure. | Operations | Change two constants |

## Notes

- Probed:
  - `Decision` has `action`, `rule`, `cached` only (fwtypes.h:85-89); `Rule.line`, `Rule.file`, `Rule.seq` exist (fwtypes.h:59-72).
  - Audit line format today: `decision=%s rule=%s %s` (logger.cpp:140-141); label from `g_rules[idx]` (logger.cpp:122-133).
  - `evaluate_packet` reads globals at matcher.cpp:128-191; cache-hit path returns index only (matcher.cpp:136-153); `RF_LOG` rules log even when `log.matches = no` (matcher.cpp:174-176, 191).
  - `policy_load` clears then parses in place (rule_parser.cpp:377-384); strict stop at rule_parser.cpp:350-353; `default` writes `g_config.default_action` (rule_parser.cpp:160); config writes the same field (config.cpp:92-98).
  - Rule line and file set at rule_parser.cpp:192-193; include re-sort at rule_parser.cpp:146-148; shell sort at rule_table.cpp:69-86.
  - `eval_pool_run` calls `matcher_prepare` before starting threads (eval_pool.cpp:69).
  - Sample data: `admin-ssh` at samples/policy.txt:13, bogons at policy.txt:7-10 with prio 10, `partner-acme` at samples/partners.txt:2; `samples/fwpe.ini` has `strict = no`, `cache entries = 4096`, `log matches = no`.
  - Only one test registered today (CMakeLists.txt:28-30).
- Unprobed:
  - A run of `fwpe eval --explain` showing `Rule.file` for an included rule; AC1.2's `samples/partners.txt` comes from reading `resolve_include` (rule_parser.cpp:64-90), not from a run.
  - Whether `samples/packets.txt` contains the AC1.2 partner packet; tests build their own packets with `packet_make`.
  - The per-rule counter read API used in AC2.8 (`g_stats.hits`, globals.h:31-32, or the stats report).
  - `std::atomic_load` on `shared_ptr` on MSVC; MSVC build never run.
  - Data races in `str_scratch` (strutil.cpp:312-313) and torn cache entries; none reproduced. AC3.3 is designed to expose the first, AC3.7 the second.
  - `g_lastError` holds 256 characters (globals.cpp:20): a long path plus reason may cut the `:<line>:` part of `*error`.
  - Which reader of `g_rules` / `g_stats.hits` needs which accessor (story plan, act 4).
- Decided:
  - Three stories: S1 adds rule IDs without reload so the compliance part can ship and be tested first; S2 adds reload without concurrency; S3 proves the concurrency guarantees. Each is testable alone.
  - `fwpe_reload` accepted as first load (AC2.10), null path rejected (AC2.11), null `error` allowed: the epic does not say, and these are the cheapest safe answers.
  - Reload strict regardless of `engine.strict` (AC2.4), per participant decision 4.
  - Review findings M1-M7, m1-m8 all accepted: see [spec-review.md](spec-review.md).
  - All former open questions answered with the recommended answer, recorded as assumptions A1-A10 in Open questions, on the author's instruction to apply the recommendations. No owner confirmed them yet.
