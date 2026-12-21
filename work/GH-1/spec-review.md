# Spec review: work/GH-1/spec.md

Reviewer: independent, read-only `reviewer` agent. Text saved by the coordinator.
Sources read: `work/GH-1/spec.md`, `work/GH-1/ticket.md`, `src/policy_diff.cpp`, `src/policy_diff.h`, `src/main.cpp:125-156,264-281`, `src/rule_table.cpp`, `src/rule_parser.cpp:300-385`, `src/config.cpp:122-134`, `src/fwtypes.h` (grep), `CMakeLists.txt`, `tests/smoke_test.cpp:1-30`, `docs/adr/0001-...md` (grep), `.claude/rules/cpp-src.md`.

**Result:** no blockers. One major gap, several minor ones. The spec is consistent with the code and covers every requirement in the ticket. Interface claims check out line by line. Defaults for Q1, Q3, Q5 (AC1.8, AC2.2, AC1.7) checked by hand against D1 to D3.

## Eight-point checklist

1. **Ticket coverage:** all 4 ticket ACs map to AC1.1 to AC1.4. "Format and exit code unchanged" maps to AC0.1 to AC0.4 and Interface. The invariant "Adding or removing a rule never makes the other rules look changed or moved" is only partly covered (F2, F3).
2. **Observable/testable:** mostly yes. AC2.2 needs a clearer fixture (F5). AC0.1 should name the stream (F6).
3. **Interface:** matches the code (`policy_diff.h:9-17`, `policy_diff.cpp:114-119`, `:174-175`, `:187-188`, `:193`, `:144-158`, `main.cpp:268-280`).
4. **Existing-behaviour claims:** verified. Four "Unprobed" items match: `main.cpp:264-281`, `rule_table.cpp:52-61`, `smoke_test.cpp:13`, `CMakeLists.txt:28-34`. "Today" outputs for AC1.1, AC1.2, AC2.1 traced and agree. One weak citation (F7).
5. **Concurrency:** not applicable. Single-threaded, no new global state (D7). ADR 0001 line 107 exists and says what the spec claims.
6. **Failure paths:** missing file, rejected line, missing `-n` covered. Empty policy not (F8).
7. **docs/ dependency:** none.
8. **Scope:** tight. Two decisions implied by the ticket are left unstated (F1, F3).

## Findings

### F1 (major): a swap combined with an edit hides the moved partner
- **Finding:** D3 only lets paired, unchanged rules take part. Old A,B,C and new B',A,C, where B' has a different action. B' counts as changed. A is no longer inverted with any unchanged rule, so it counts as unchanged. The board sees no reorder, but A and B swapped. In a first-match firewall that changes behaviour. D4 covers the prio case only.
- **Evidence:** spec D3 "Only pairs (i new, j old) with `same_rule` true take part". Spec D4. ticket.md:24. `policy_diff.cpp:169-178` (changed wins).
- **Confidence:** high that it follows from D3. Medium that the board needs the swap reported.
- **Missing evidence:** a board decision. No AC covers this.
- **Next check:** add open question Q7 and an AC that pins the outcome: either `1 changed, 0 moved, 2 unchanged` as accepted limitation, or inversion over all pairs where B counts only as changed and A as moved.

### F2 (minor): unnamed leftover rank pairing can pair an added rule with an edited one
- **Finding:** One change adds unnamed X at the top and edits unnamed U2 (same prio). Content pass pairs U1 and U3. Leftovers: new X (rank 0), new U2' (rank 1), old U2 (rank 0). X pairs with U2: 1 changed plus 1 added (U2'). Correct would be 1 added (X) plus 1 changed (U2). Breaks the ticket invariant in a realistic change. Identity of unnamed rules is ambiguous, so maybe acceptable, but state the limit.
- **Evidence:** spec D2. ticket.md:26.
- **Confidence:** high (hand trace).
- **Missing evidence:** how common unnamed rules are in `samples/`, `incidents/` (not checked).
- **Next check:** name the limitation under Q2, or add an AC pinning the outcome.

### F3 (minor): a prio change on an unnamed rule shows as removed plus added
- **Finding:** Ticket says changed when "match, action, priority or flags differ". For an unnamed rule with changed prio the content pass fails (`same_rule` compares prio, `policy_diff.cpp:73`), and rank pass is same-prio only. Result: removed plus added. Same as today (`policy_diff.cpp:104`), but the spec neither keeps nor fixes it on purpose. Q5 and AC1.7 cover named rules only.
- **Evidence:** spec D2 "of the same prio". `policy_diff.cpp:73,82,104`.
- **Confidence:** high.
- **Next check:** extend Q5 or Q6 to unnamed rules and state the default.

### F4 (minor): the added line can point at the wrong rule when content is duplicated
- **Finding:** Inserted unnamed rule duplicating existing unnamed U1, placed above U1. Content-first greedy pass pairs the inserted copy with old U1. Real U1 in the new file prints as `+` with its own `file:line`. Summary (1 added) is correct, but the `+` line names the wrong file line.
- **Evidence:** spec D2. `policy_diff.cpp:116-118`; lint flags only shadowing, not equality (`rule_table.cpp:251`).
- **Confidence:** medium.
- **Missing evidence:** whether duplicates occur in real policies.
- **Next check:** accept and note, or no action.

### F5 (minor): the AC2.2 fixture is underspecified
- **Finding:** "today: 1 removed, 1 changed" only holds if the two D rules differ in content. If equal, today gives `1 removed, 1 moved`. New code passes either way, but the "today" baseline may be wrong.
- **Evidence:** `policy_diff.cpp:95-98`, `:169-176`.
- **Confidence:** high.
- **Next check:** add "the two D rules differ in content" to AC2.2.

### F6 (minor): AC0.1 says "stderr or stdout"
- **Finding:** Code writes to stderr only (`main.cpp:269`). AC is looser than behaviour.
- **Confidence:** high.
- **Next check:** change AC to stderr.

### F7 (minor): AC0.5 and D7 cite a comment, not code
- **Finding:** `policy_diff.cpp:124` is the doc comment. Behaviour comes from `policy_load` calling `rule_table_clear()` then loading the new file last.
- **Evidence:** `rule_parser.cpp:377`, `policy_diff.cpp:147`.
- **Confidence:** high.
- **Next check:** cite `rule_parser.cpp:377` and `policy_diff.cpp:147`.

### F8 (minor): no AC for an empty old or new policy, and a calloc(0) trap
- **Finding:** `seen` is allocated only when `oldSet.count > 0` (`policy_diff.cpp:151`). `snapshot_rules` returns NULL rules for an empty table (`:27-30`). New scratch arrays need the same guard, else `calloc(0)` may return NULL (treated as OOM) or NULL is dereferenced. No AC covers an empty file.
- **Confidence:** medium (implementation dependent).
- **Missing evidence:** whether an empty policy file loads without error (not checked).
- **Next check:** add ACs: empty old plus 3-rule new (`3 added`, return 1), and the reverse.

### F9 (minor): open points the code already answers
- (a) NFR "largest policy?" answered by `FW_MAX_RULES 4096` (`fwtypes.h:19`): O(n^2) is about 16M comparisons.
- (b) Test working dir: existing tests use `WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}` (`CMakeLists.txt:30,34`). Copy that, use repo-relative fixture paths.
- (c) Testing decisions mention only `globals_init`, but smoke test also calls `config_load(nullptr)` (`smoke_test.cpp:14`, `config.cpp:129-130`). `g_config.strict_parse` changes the rejected-line path (`rule_parser.cpp:350-353`).
- **Confidence:** high for (a), (b). Medium for (c).
- **Missing evidence:** whether `globals_init` already sets config defaults.
- **Next check:** replace the clarification with the 4096 bound. Pin working dir and `config_load(nullptr)` in testing decisions.

## Checked and fine
- AC1.6, AC1.7: prio-sorted insert (`rule_table.cpp:53`) gives expected order. Unchanged pairs with different prio never invert, so only same-prio reorders count as moved.
- AC1.8: C, A, B marked, 3 moved. Matches.
- Reason for rejecting the triage LCS proposal is correct (swap leaves 1 rule outside the subsequence).
- AC0.2: message from `rule_parser.cpp:323` via `main.cpp:277`. `config_load(NULL)` succeeds without `-c`.
- AC0.3: rejected lines return -1 in non-strict (`policy_diff.cpp:53-56`) and strict mode (`rule_parser.cpp:350-353`).

## Not verified
- `work/GH-1/archeology.md`, `knowledge/fwpe.md`: not read.
- Current behaviour by execution: ran nothing, all traces by hand.
- `addr_spec_equal` semantics for groups and CIDR spellings.
- `globals_init` contents.
- Whether real policies use unnamed or duplicate-named rules.
- `msvc` preset and `build.cmd`.

---

# Triage of findings (coordinator)

| # | Decision | Reason |
|---|---|---|
| F1 | Accept, becomes Q7 for the human at gate 1 | Real behaviour choice the board owns. Default in spec: inversion over all paired rules, so a changed rule stays `changed` and its swapped partner counts `moved` (reorder is never hidden). Add AC. |
| F2 | Accept | State the limit under Q2. No algorithm change. |
| F3 | Accept | Extend Q5/Q6: unnamed rule with changed prio is removed plus added, kept as today, stated. |
| F4 | Accept as note only | Summary is right, rare case, state under Q2. |
| F5 | Accept | Fixture detail. |
| F6 | Accept | Tighten to stderr. |
| F7 | Accept | Fix citations. |
| F8 | Accept | Add empty-policy ACs and the zero-count guard to D7. |
| F9 | Accept | Replace NFR clarification, pin working dir and `config_load(nullptr)`. |
