# 0001: Reload a policy by building an immutable snapshot aside and publishing it atomically

Status: proposed
Date: 2026-12-18
Deciders: Architect / senior, Security, TL (gate 1)

## Context

EPIC-112 ([epic](../../epics/EPIC-112-policy-hot-reload.md)) asks for `fwpe_reload(path, &error)` called from a non-worker thread while evaluations run, a failed load that leaves the running policy untouched, a stable `rule_id` in every audit line, and identical decisions for start-up load and reload. How fwpe works today is in the archeology note [knowledge/fwpe.md](../../knowledge/fwpe.md); terms are in [GLOSSARY.md](../../GLOSSARY.md). The facts that force this decision:

- One rule set lives in process globals `g_rules`, `g_ruleCount`, `g_loaded`, `g_config` (globals.cpp:13-20). `policy_load` clears that table before parsing (rule_parser.cpp:377-378), so a failed parse leaves an empty or partial table (rule_parser.cpp:379-381). There is no "old" and "new" policy side by side.
- `evaluate_packet` reads policy state at six separate points: `g_config.default_action` (matcher.cpp:129, 181), `g_loaded` (matcher.cpp:136, 188), `g_ruleCount` / `g_rules` (matcher.cpp:137, 155-156, 191). A swap of the globals between two of these reads gives an evaluation that mixes two policies.
- `matcher_prepare` converts rule addresses in place, once, guarded by the static `s_prepared`, and is called lazily from every worker (matcher.cpp:23-57, 128) and from `eval_pool_run` (eval_pool.cpp:69).
- The decision cache is never cleared on load and stores the table index (config.cpp:115-118, cache.cpp:129-130). Its key drops the source address on Windows (cache.cpp:70-71, 100, fwtypes.h:15), a known defect owned by INC-2291.
- Logs identify a rule by table index `#n` (logger.cpp:117-141). `Rule.line` and `Rule.file` hold the defining line and file, include file for included rules (rule_parser.cpp:192-193).
- Equal-`prio` rules are reordered by an unstable shell sort (rule_table.cpp:69-86); include re-sorts the table (rule_parser.cpp:146-148).
- Non-strict mode drops bad lines and exits 0 (rule_parser.cpp:345-354, main.cpp:147-150). `default <action>` is never reset between loads (rule_parser.cpp:160).
- The parser tokenizer is a static (`s_tokNext`, strutil.cpp:256): two parses cannot run at the same time.
- Workers share counters, cache, `g_lastMatch` and the `str_scratch` ring with no lock (matcher.cpp:119-201, logger.cpp:112-133, strutil.cpp:312-313). Replay boxes run 8 workers (epic, kick-off notes).
- Participant decisions 1-7 after act 1 are recorded in [knowledge/fwpe.md, Decisions from people](../../knowledge/fwpe.md#decisions-from-people). They are inputs, not verified against the code.

The epic forces six decisions, D1-D6.

## Options

### D1: How a new policy replaces the old one while evaluations run

#### D1-A: Reader-writer lock around the globals

Keep the globals. `evaluate_packet` takes a shared lock (`std::shared_mutex`, C++17) for its whole body; `fwpe_reload` parses into a side table (see D4) and takes the exclusive lock only to copy or swap it in.

- Good: small diff, no change to how the matcher reaches rules.
- Bad: "never a mix" depends on every read of `g_rules`, `g_ruleCount`, `g_loaded` and `g_config.default_action` staying inside the lock, today and in every future change. A lock per packet adds contention on 8 workers (not measured). Reload waits for all in-flight evaluations, and evaluations wait for the swap.

#### D1-B: Immutable snapshot published through one atomic pointer

Bundle everything a decision depends on into one `PolicySnapshot`: rules (already prepared by `matcher_prepare` before publishing), rule count, default action, source path, per-rule counters (D5) and its cache or cache generation (D3). Publish with `std::atomic_store` on a `std::shared_ptr<const PolicySnapshot>` (C++17 free functions). `evaluate_packet` loads the pointer once at entry and uses only that snapshot. The old snapshot is freed when the last evaluation holding it ends.

- Good: "old or new, never a mix" holds by construction: one load per evaluation. Reload never blocks workers; workers never block on a parse. The failed-load case (D4) costs nothing: the new snapshot is dropped.
- Bad: larger change. `rule_table_add`, `rule_table_sort`, `rt_fixup`, `matcher_prepare` and the matcher must take a table argument instead of using `g_rules`. Start-up load must go through the same path (criterion 4). `std::atomic_load` on `shared_ptr` is lock-based in common library implementations; cost on 8 workers not measured.

#### D1-C: Quiesce the pool, then swap in place

`fwpe_reload` sets a flag; workers finish their current batch (eval_pool.cpp:28-43) and wait; the reload swaps the globals and releases them.

- Good: matcher unchanged.
- Bad: needs a barrier in `worker_main` and a way to reach an `eval_pool_run` started by another caller. Reload latency equals the slowest batch. Outside `eval_pool_run` (single `evaluate_packet` callers) there is no batch boundary to wait at.

### D2: What a rule ID is and how it stays stable

#### D2-A: `rule_id = Rule.line`, logged with `file=Rule.file`

The line of the rule in the file that defines it. For an included rule that is the include file (rule_parser.cpp:192-193). Matches the epic interface `int rule_id` and participant decisions 1 and 2.

- Good: an auditor opens the named file at the named line. No policy language change (epic out of scope).
- Bad: the ID changes when a line is inserted above an unchanged rule. That breaks the compliance wish "IDs survive a reload if the rule did not change" (epic kick-off). Accepted as a known limitation.

#### D2-B: Explicit `id=` attribute

- Good: survives edits, matches the compliance wish.
- Bad: changes the policy language, out of scope for the epic. Needs uniqueness checks that do not exist today (`name=` is not checked at load, rule_table.cpp:263-270).

#### D2-C: Hash of the normalised rule text

- Good: survives line shifts without a language change.
- Bad: not an `int` line number as the agreed interface says. An auditor cannot look it up in the file by eye. Two identical rules get the same ID.

#### D2-order: Order of rules with equal priority

Rule IDs only help an auditor when the order that produced the decision is explainable.

- Keep the shell sort: deterministic for the same input sequence, so criterion 4 holds only if reload and start-up use exactly the same insert and sort path. Order within a priority stays unexplainable from the file.
- Sort stable by `(prio, seq)` (`Rule.seq`, fwtypes.h:61): file order within a priority, same as decision 3. Bad: tie order changes once for existing policies, so production decisions can change on the first release, not only on reload.

### D3: What happens to cached decisions on reload

#### D3-A: Call `cache_reset` after publishing

- Bad: a worker that loaded the old policy before the swap can `cache_store` an old decision after the reset (matcher.cpp:188-189). That violates "after a reload, no decision is based on the previous policy". Rejected on this evidence.

#### D3-B: Cache owned by the snapshot

Each snapshot gets its own empty cache; old entries die with the old snapshot.

- Good: no stale hit is possible by construction.
- Bad: a second allocation of `cache.entries` during reload. Cold cache after every reload. The cache stays unsynchronised between workers, as today.

#### D3-C: Generation tag per entry

One global cache; every entry stores the snapshot generation; a lookup with a different generation is a miss.

- Good: no reallocation, one extra compare.
- Bad: entry layout changes (cache.cpp:14). A torn write of an unsynchronised entry can pair a new generation with an old action. Correctness depends on how the existing data race is handled.

#### D3-D: Disable the cache when reload is in use

- Good: removes stale decisions and the INC-2291 source-collision defect from the reload path at once.
- Bad: every packet scans the table. Cost on replay boxes not measured.

### D4: What happens when a load fails halfway

#### D4-A: Parse into a new table, strict, publish only on full success

The reload parses into a private table. Any rejected line or missing include fails the reload (participant decision 4); start-up keeps today's non-strict behaviour. `default_action` is taken from the policy, else from the config value, else the built-in `allow` (participant decision 5), never from the previous policy (rule_parser.cpp:160 must not leak). `matcher_prepare` runs on the new table before it is published. `*error` gets the first rejected file and line.

- Good: the running policy is never touched on failure (epic item 2). Same parse code as start-up.
- Bad: needs the parser to write into a table argument, not `g_rules`. The static tokenizer (strutil.cpp:256) forces one parse at a time: reloads must be serialised by a reload mutex, and no start-up load or `policy_diff` (policy_diff.cpp:50) may run in the same process at the same time.

#### D4-B: Back up the live table, parse in place, restore on failure

- Bad: workers see the cleared or partial table while the parse runs (rule_parser.cpp:377-378). That violates epic criterion 1 even when the load succeeds. Rejected on this evidence.

### D5: Per-rule counters on reload

- D5-A: counters live in the snapshot and start at zero (participant decision 6). Good: no index mismatch; `g_stats.hits` is indexed by table position (matcher.cpp:138, 172). Bad: operators lose totals across reloads; evaluations still running on the old snapshot add to its counters, which nobody reads any more.
- D5-B: map counters to the new rules by `file:line`. Good: continuity. Bad: the ID is not stable across edits (D2-A), so totals move to the wrong rule after an insert.

### D6: Audit log line

- D6-A: extend today's line: `decision=<action> rule=#<index>/<name> rule_id=<n> file=<Rule.file> <packet>`; `rule_id=-1` with the top-level policy path for the default action. Plus one log line per reload: `policy reloaded file=<path> rules=<n>` or `policy reload failed file=<path> error=<reason>`. Good: backwards compatible for parsers of `rule=`; an auditor can tie every decision to the reload line before it.
- D6-B: replace `rule=#<index>` by `rule_id=`. Good: no confusing index. Bad: breaks anyone parsing today's format (Operations-Runbook.md:40 already describes a different format, so current consumers are unknown).

## Diagram

Chosen and proposed options: D1-B, D4-A, D2-A, D6-A. Cache box shows D3 as open.

```mermaid
sequenceDiagram
    participant W as Service wrapper thread
    participant R as fwpe_reload
    participant P as Parser (private table)
    participant S as Active snapshot pointer
    participant E as Worker evaluate_packet
    E->>S: atomic load once per packet
    S-->>E: snapshot N (rules, default action, cache or generation)
    W->>R: fwpe_reload(path, error)
    R->>R: take reload mutex
    R->>P: parse path strict, includes, default from policy or config or allow
    alt any rejected line or missing include
        P-->>R: failure with file and line
        R-->>W: false, error set, snapshot N stays active
        R->>R: log policy reload failed
    else success
        P-->>R: new table
        R->>R: stable sort by prio then seq, rt_fixup, matcher_prepare on new table
        R->>S: atomic store snapshot N+1
        R->>R: log policy reloaded
        R-->>W: true
    end
    E->>S: next packet loads snapshot N+1
    Note over E,S: snapshot N is freed when its last evaluation ends
```

## Decision

- **D1: option B, immutable snapshot behind one atomic pointer.** Deciding reason: the matcher reads policy state at six points (matcher.cpp:129-191); one pointer load per evaluation makes "never a mix" structural instead of a rule every future change must follow. Option A stays the fallback if the snapshot refactor proves too large in the story plan.
- **D2: option A, `rule_id = Rule.line`, `file = Rule.file`.** Deciding reason: it is the only option that fits the agreed `int` interface and the out-of-scope language change. `file` is the file that holds the line, the include file for included rules; otherwise the line points into the wrong file. [NEEDS CLARIFICATION: participant decision 1 says `file=<policy file>`. Confirm this means the file that defines the rule, not the top-level policy.]
- **D2-order: stable `(prio, seq)` order**, per participant decision 3. [NEEDS CLARIFICATION: the shell sort is deterministic for the same input, so criterion 4 does not by itself require the change. The architect must accept that tie order changes for existing policies at the first release, and operations must check production policies with `fwpe dump` before and after.]
- **D3: open.** D3-A is rejected (race at matcher.cpp:188-189). [NEEDS CLARIFICATION: choose B (cache per snapshot), C (generation tag) or D (no cache with reload). Blocked by participant decision 7: the source-address collision (cache.cpp:70-71, 100) must be fixed in INC-2291 or the cache excluded first.]
- **D4: option A, private strict parse, publish only on success.** Deciding reason: B exposes a partial table to workers (rule_parser.cpp:377-378). Reloads are serialised by a reload mutex because of the static tokenizer (strutil.cpp:256).
- **D5: option A, counters reset with each snapshot**, per participant decision 6. [NEEDS CLARIFICATION: does operations need totals across reloads? If yes, it is a separate story.]
- **D6: option A, add `rule_id=` and `file=` next to today's `rule=`, plus reload success and failure lines.** [NEEDS CLARIFICATION: does compliance need a policy version (content hash or VCS revision) in the reload line to prove which file version was active? The file path alone does not.]

## Consequences

- Easier: failure handling (drop the new snapshot), reasoning about which policy decided a packet, tests that reload while workers run.
- Harder: rule table, parser fixup and matcher functions take a table argument instead of globals. Start-up `policy_load` must build a snapshot through the same path, or criterion 4 can drift. `policy_diff` (policy_diff.cpp:50) and `dump` must not overwrite the active snapshot.
- Unchanged and still open: data races on `g_stats` scalar counters, `g_lastMatch`, the cache entries and the `str_scratch` ring (matcher.cpp:133-145, strutil.cpp:312-313). This ADR does not fix them; see Risks.
- Must be tested (tinytest, registered with `add_test`):
  - reload during an 8-worker evaluation: every decision matches either the full old or the full new policy;
  - failed reload (bad line, missing include): `false`, readable error, old decisions unchanged;
  - after a successful reload no cached or computed decision comes from the old policy;
  - reload without `default`: config value, else `allow`, not the previous policy's value;
  - same policy at start and by reload: identical decisions and identical `rule_id`s;
  - included rule: `rule_id` is the include-file line, `file=` names the include file;
  - MinGW and MSVC builds both pass (epic criterion 5).

## Risks

| Risk | Who is affected | Mitigation |
|---|---|---|
| Stale decision: a cached decision or a worker still on the old snapshot allows traffic the new policy denies | Security, compliance | D3 must make stale hits impossible by construction (B or C), not by timing. Tests reload during evaluation and assert no old-policy decision after `fwpe_reload` returns. Define "after": decisions on packets that started evaluating after the return. |
| Partial policy: a reload drops rejected lines and goes live with a weaker rule set | Security | D4-A: strict for reload, any rejected line or missing include fails. Test with a bad line and a missing include. |
| Start-up stays non-strict: a bad line at start silently weakens the first policy (rule_parser.cpp:345-354) | Security, operations | Out of scope by participant decision 4. Record as accepted risk; operations check the `policy line(s) rejected` warning. |
| Log line cites the wrong rule: index from one snapshot, name or line from another, or `str_scratch` overwritten by another worker while formatting (logger.cpp:112-133, strutil.cpp:312-313) | Compliance, auditors | Take `rule_id` and `file` from the snapshot the decision used and store them in `Decision`. Format without the shared ring, or show in a test with 8 workers that lines are intact. Unverified today: no race was reproduced. |
| Rule ID moves when a line is inserted above an unchanged rule | Compliance | Documented limitation of D2-A. The reload log line names the file; a version tag (D6 open question) lets auditors open the right file version. |
| Default action leaks from the previous policy (rule_parser.cpp:160) | Security | D4-A resets it per reload; test reload without `default`. |
| Tie order change alters existing production decisions at first release | Operations, security | Diff `fwpe dump` and replay captures before and after on production policies before release. |
| Concurrent reloads or a reload during `policy_diff` corrupt the parser state (strutil.cpp:256, policy_diff.cpp:50) | Operations | Reload mutex; document that `fwpe_reload` serialises callers. |
| Memory: old and new snapshots and caches live at the same time during reload | Operations (replay boxes) | Size check with the largest production policy and `cache.entries`. Not measured. |
| Lock-based `std::atomic_load` on `shared_ptr` slows 8 workers | Operations | Measure on a replay capture with 8 workers in act 7; fall back to D1-A if needed. |
| MinGW and MSVC differ (32-bit `unsigned long`, library atomics) | Operations | Build and run the reload tests on both presets. MSVC build not run so far. |

Not verified for this ADR: performance of any D1 option, `std::atomic_load` behaviour on both toolchains, the data races listed above, and the participant decisions themselves.
