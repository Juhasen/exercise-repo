# Archeology: GH-1 policy diff noise

Ticket: [ticket.md](ticket.md). Existing knowledge: [knowledge/fwpe.md](../../knowledge/fwpe.md) (section "Rule identity in logs and reports", line 109, covers diff pairing in one line, taken from a code-scout summary). This note verifies and extends that line for the diff only.

## Scope

- `src/policy_diff.cpp` (all of it, 195 lines), `src/policy_diff.h` (`DiffSummary`, `policy_diff`).
- `src/main.cpp` `cmd_diff` (main.cpp:264-281) and dispatch (main.cpp:326-327).
- Inputs that shape positions: `policy_load` (rule_parser.cpp:364-385), `rule_table_add` (rule_table.cpp:40-62), `Rule` (fwtypes.h:58-72).
- Docs: docs/Operations-Runbook.md:18, docs/Policy-Language.md:21-31, 66.
- Tests: none exist for diff. `tests/smoke_test.cpp` and `tests/rule_id_test.cpp` do not call `policy_diff` (CMakeLists.txt:28-34 registers only `smoke` and `rule_id`).

Not in scope: evaluation, cache, stats, EPIC-112 reload work. `git status` shows no uncommitted change under `src/` or `tests/`, so nothing from EPIC-112 touches diff right now.

## How it works today

```mermaid
sequenceDiagram
    participant CLI as main.cpp cmd_diff
    participant D as policy_diff
    participant P as policy_load
    participant T as g_rules global table
    CLI->>CLI: check -p and -n, else exit 2
    CLI->>CLI: load_environment(o, 0)
    CLI->>D: policy_diff(old, new, stdout, sum)
    D->>P: policy_load(old)
    P->>T: rule_table_clear, parse, sort by prio, rt_fixup
    D->>D: snapshot_rules copies g_rules to oldSet
    D->>P: policy_load(new)
    P->>T: clear and refill
    D->>D: snapshot_rules copies g_rules to newSet
    loop each new rule i (table order)
        D->>D: j = find_partner(oldSet, newSet, i)
        D->>D: classify added, changed, moved (j != i) or unchanged
    end
    D->>D: old rules never paired are removed
    D-->>CLI: 0 equal, 1 different, -1 error
    CLI-->>CLI: -1 becomes exit 2 with g_lastError
```

Claims:

1. Both policies go through the normal loader. `load_snapshot` calls `policy_load` and fails if any line was rejected (policy_diff.cpp:47-58). `policy_load` clears the global table, parses and runs `rt_fixup` (rule_parser.cpp:377-382) and overwrites `g_config.policy_file` (rule_parser.cpp:383). After the diff the global table holds the NEW policy (policy_diff.cpp:124).
2. Rule positions are indexes in the prio-sorted table, not file lines. `rule_table_add` inserts each rule after all rules with prio <= its own (rule_table.cpp:52-61), so equal-prio rules keep file order and lower prio moves a rule up. `snapshot_rules` copies that table as is (policy_diff.cpp:24-38).
3. Pairing (`find_partner`, policy_diff.cpp:89-112):
   - Named rule: first rule in the other set with the same name (policy_diff.cpp:94-101). Names are not unique (knowledge/fwpe.md:108, rule_table.cpp:263-270 per that note, not re-read).
   - Unnamed rule: the rule with the same rank among unnamed rules of the same prio (`unnamed_rank`, policy_diff.cpp:77-87, 102-111). Content is not looked at.
   - A partner is searched for every new rule independently; `seen` only marks old rules for the removed pass and is not checked in pairing (policy_diff.cpp:168), so two new rules can pair with the same old rule.
4. Classification loop (policy_diff.cpp:161-180), in this order:
   - no partner: `+` line, `added` (161-166);
   - partner differs by `same_rule`: `-` old and `+` new line, `changed` (169-172);
   - else partner index `j != i`: `~ <name> moved from position j to i`, `moved` (173-176). **This is the root cause in the ticket: absolute table positions are compared**, so any add, remove or prio change above a rule shifts `i` and makes it "moved";
   - else `unchanged` (177-178).
   Old rules never marked in `seen` become `-` lines, `removed` (181-186).
5. `same_rule` compares proto, src, dst, sport, dport (`same_match_part`, policy_diff.cpp:60-67), action, prio and only the `RF_LOG` and `RF_DISABLED` flags (policy_diff.cpp:69-75). Name, file, line and `RF_FROM_INCLUDE` are ignored (flags at fwtypes.h:41-45).
6. Output: per-rule lines via `describe` (`%c prio=%-5d %-6s %-5s file:line name`, policy_diff.cpp:114-119), the moved line (174-175, 0-based table indexes), then the summary `%d added, %d removed, %d changed, %d moved, %d unchanged` (187-188). Return 1 if added, removed, changed or moved is non-zero, else 0 (193); -1 on load or allocation error (144-158).
7. CLI: missing `-p` or `-n` prints `fwpe: diff needs -p <old> and -n <new>` and returns 2 (main.cpp:268-271); environment failure returns 2 (272-274); `policy_diff` -1 prints `fwpe: <g_lastError>` and returns 2 (276-279); otherwise the 0 or 1 is the exit code (280). `-c` is optional.
8. Global state: `policy_diff` writes `g_rules`, `g_ruleCount` and `g_config.policy_file` and uses the static tokenizer through the parser (knowledge/fwpe.md:100, strutil.cpp:256 per that note). It is single-threaded in the CLI; ADR 0001 already lists it as unsafe to run next to a reload (docs/adr/0001-policy-reload-via-immutable-snapshot.md:107, 189).

### Reproduced by running the tool

Build and tests: `cmake --preset dev`, `cmake --build --preset dev`, `ctest --preset dev`: exit 0, 2/2 tests passed. Policies with three named prio=50 rules A, B, C (`fwpe diff -c samples/fwpe.ini -p old -n new`):

| Case (ticket criterion) | Today's summary | Exit | Ticket expects |
|---|---|---|---|
| X added at top | `1 added, 0 removed, 0 changed, 3 moved, 0 unchanged` | 1 | 1 added, 3 unchanged |
| B removed | `0 added, 1 removed, 0 changed, 1 moved, 1 unchanged` (C "moved 2 to 1") | 1 | 1 removed, 2 unchanged |
| A and B swapped | `0 added, 0 removed, 0 changed, 2 moved, 1 unchanged` | 1 | same (already correct) |
| B action changed | `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged` | 1 | same (already correct) |
| identical files | `... 0 moved, 3 unchanged` | 0 | - |
| rotation A,B,C to C,A,B | `0 added, 0 removed, 0 changed, 3 moved, 0 unchanged` | 1 | open question 1 |
| X added at bottom of file but `prio=10` | `1 added, ..., 3 moved, 0 unchanged` | 1 | 1 added, 3 unchanged (positions are table order, claim 2) |
| unnamed rules, unnamed X added at top | `1 added, 0 removed, 3 changed, 0 moved, 0 unchanged` | 1 | open question 2 |
| same file twice, two rules both `name=D` | `0 added, 1 removed, 1 changed, 0 moved, 1 unchanged` | 1 | should be equal (claim 3, third bullet) |
| missing new file | `fwpe: cannot open policy file '...'` | 2 | unchanged |
| no `-n` | `fwpe: diff needs -p <old> and -n <new>` | 2 | unchanged |

## Discrepancies with the docs

| Doc | Claim | Code | Verdict |
|---|---|---|---|
| docs/Operations-Runbook.md:18 | "Run `fwpe diff -p <old> -n <new>` and attach the output" | main.cpp:264-281 accepts exactly that, `-c` optional | consistent |
| docs/Policy-Language.md:31 | `name` is "free text identifier shown in the logs" | diff uses it as the pairing key (policy_diff.cpp:94-101); duplicates break pairing (run above) | doc silent on diff role and uniqueness |
| docs/Policy-Language.md:66 | rule ID is the file line number | diff positions are 0-based table indexes after prio sort (policy_diff.cpp:174-175, rule_table.cpp:52-61); `describe` prints `file:line` (policy_diff.cpp:116-118) | moved line uses a different notion of position than the docs |
| knowledge/fwpe.md:109 | pairing at policy_diff.cpp:82-111 | pairing is policy_diff.cpp:77-112; the moved check `j != i` (173) is not mentioned | note imprecise, corrected below |
| policy_diff.cpp:4-6 (header comment) | paired by name, unnamed by position among same-prio unnamed rules | matches 89-112 | consistent |

No doc describes the diff output format, the meaning of "moved" or the exit codes. The only spec of exit codes is policy_diff.cpp:121-125 and main.cpp:276-280.

## Behaviour that must not change

- Summary line text and order: policy_diff.cpp:187-188 (ticket acceptance criterion 5).
- Exit codes: 0 equal, 1 different, 2 for usage, environment or load error (main.cpp:268-280, policy_diff.cpp:193).
- `describe` line format for `+` and `-` (policy_diff.cpp:114-119); the board attaches this output to tickets (Operations-Runbook.md:18). The moved line text (174-175) is not covered by the ticket: [NEEDS CLARIFICATION: below].
- What counts as "changed": the fields in `same_rule` (policy_diff.cpp:69-75), matching the ticket ("match, action, priority or flags").
- Load failure on any rejected line (policy_diff.cpp:53-56).
- Table holds the NEW policy afterwards (policy_diff.cpp:124); nothing in the CLI depends on it after `cmd_diff` (main.cpp:275-280), other callers unverified (only caller found is main.cpp:275).
- `policy_diff` signature and `DiffSummary` fields (policy_diff.h:9-17).

## Risks for this ticket

- Positions are table order, not file order (claim 2). A fix that compares relative order must use table order consistently, or a prio change will show as moved (it already shows as changed via `same_rule`, policy_diff.cpp:73, so a rule must not be counted twice).
- Duplicate names pair two new rules to one old rule (policy_diff.cpp:94-101, 168). Any order-based algorithm built on top inherits this; reproduced above.
- Unnamed rules paired by rank produce `changed` noise, not `moved` noise (run above). The ticket's "never makes other rules look changed" wording covers this case; fixing only `j != i` leaves it.
- Rotation: counting rules outside a longest common subsequence gives 1 moved for A,B,C to C,A,B, today gives 3. Any choice changes the `moved` count users see.
- No test exists for diff; a new tinytest must load policies from files (policy_load takes a path, rule_parser.cpp:364), so test fixtures under `tests/data/` are needed.
- Global table: a test that calls `policy_diff` leaves the new policy in `g_rules`; tests must call `globals_init` like smoke_test.cpp:13.

## Open questions

- [NEEDS CLARIFICATION: rotation of more than two rules, which rules count as moved? (from ticket triage)]
- [NEEDS CLARIFICATION: must unnamed rules be paired by content so an inserted unnamed rule does not make others "changed"? (from ticket triage, reproduced: 3 changed today)]
- [NEEDS CLARIFICATION: duplicate names: should identical files with two rules of the same name compare equal? Today they report 1 removed, 1 changed.]
- [NEEDS CLARIFICATION: the moved line shows 0-based table indexes. Keep the text, or show file lines like `describe`? Not covered by criterion 5.]
- [NEEDS CLARIFICATION: a rule whose prio changed is "changed" today. Must it ever also be "moved"? Ticket implies no.]

## Not verified

- MSVC preset and `build.cmd`: not run.
- `rule_table.cpp:263-270` lint duplicate-name check and `strutil.cpp:256` tokenizer: taken from knowledge/fwpe.md, not re-read.
- `rt_fixup` dropping half-parsed rules (rule_table.cpp:84+) and its effect on positions: not read past line 95.
- `addr_spec_equal` semantics for groups (`@name`) and equivalent CIDR spellings: not read; may cause false `changed`.
- Includes: rules from an include file carry another `file` and `RF_FROM_INCLUDE`; diff with includes not run.
- `epics/TICKET-diff-noise.md` assumed identical to the ticket (ticket.md:3), not compared.
