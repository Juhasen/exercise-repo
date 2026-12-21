# GH-1: Policy diff reports only real changes

Links: [ticket](ticket.md) (= `epics/TICKET-diff-noise.md`, not compared), [archeology](archeology.md), [knowledge/fwpe.md](../../knowledge/fwpe.md) section "Rule identity in logs and reports". No ADR (STATE.md stage 2 skipped).

## Problem

The change board reviews every policy change with `fwpe diff`. One rule added near the top makes the diff list the other rules as moved or changed, so the one real change is lost in noise and the board has stopped reading the diff. The diff must report a rule only when something happened to that rule.

## Scope

In:
- Pairing and classification in `policy_diff` (`src/policy_diff.cpp:89-112`, `161-186`).
- A new tinytest for `policy_diff` with policy fixtures, registered in `CMakeLists.txt`.

Out:
- Summary line format, exit codes, `describe` line format, `policy_diff` signature and `DiffSummary` fields (archeology "Behaviour that must not change").
- What counts as "changed": the fields compared by `same_rule` (`policy_diff.cpp:69-75`) stay as they are.
- `addr_spec_equal` semantics, include handling, lint duplicate-name check, `src/main.cpp`.
- Docs update for the diff output (none exists today, archeology "Discrepancies").

## Solution

Two changes, both inside `policy_diff.cpp`:

1. **Pairing** stops depending on positions of other rules. A new rule pairs with at most one old rule and an old rule with at most one new rule. Named rules pair by name occurrence, unnamed rules by content first, then by rank among the still unpaired ones (details under Implementation decisions).
2. **Moved** is decided by relative order, not absolute position (root cause: `j != i` at `policy_diff.cpp:173`, archeology claim 4). A paired, unchanged rule is moved when there is at least one other paired rule with the same prio in old and new whose order relative to it is different in old and new. Added and removed rules never take part, and neither do rules whose prio changed (D4), so an insert or delete cannot make other rules look moved. A changed rule with the same prio does take part, so a swap combined with an edit is not hidden (D3, Q7).

Classification per new rule, in this order (same as today): no partner = added, partner differs by `same_rule` = changed, involved in an order inversion = moved, else unchanged. Unpaired old rules = removed.

## Interface

Unchanged, listed so the review can check it:

- `int policy_diff(const char* oldPath, const char* newPath, FILE* out, DiffSummary* sum)` and `DiffSummary` (`src/policy_diff.h:9-17`).
- Summary line: `%d added, %d removed, %d changed, %d moved, %d unchanged` (`policy_diff.cpp:187-188`).
- Return 0 equal, 1 different, -1 load or allocation error (`policy_diff.cpp:193`, `144-158`). CLI exit 0, 1, 2 (`src/main.cpp:268-280`).
- Added and removed lines via `describe`: `%c prio=%-5d %-6s %-5s %s:%d %s` (`policy_diff.cpp:114-119`).
- Moved line: `~ <name> moved from position <j> to <i>` with 0-based table indexes (`policy_diff.cpp:174-175`), kept as is.

New files:
- `tests/diff_test.cpp` (tinytest), registered with `add_test` in `CMakeLists.txt`.
- Fixtures under `tests/data/diff/` (archeology risk: `policy_load` takes a path, `rule_parser.cpp:364`).

## Implementation decisions

- **D1 Named pairing by occurrence.** The k-th rule named N in new (table order) pairs with the k-th rule named N in old. With unique names this is today's behaviour (`policy_diff.cpp:94-101`); with duplicates it stops two new rules pairing with one old rule (archeology claim 3, third bullet).
- **D2 Unnamed pairing by content first.** An unnamed new rule first pairs with the first unpaired unnamed old rule for which `same_rule` holds. Remaining unnamed new rules pair by rank among the remaining unpaired unnamed old rules of the same prio (today's `unnamed_rank` idea, `policy_diff.cpp:77-87`, applied to leftovers only). Reason: today one inserted unnamed rule gives `3 changed` (archeology run table).
- **D3 Moved = involved in an inversion.** Every pair (i new, j old) whose old and new rule have the same prio takes part, whether `same_rule` holds or not (Q7 default). Pairs whose prio differs do not take part. Rule p is moved if some other taking-part rule q has `i_p < i_q` and `j_p > j_q` or the reverse; p is then reported as moved only if it is not changed (classification order, Solution). A swap of A and B marks both (ticket "both rules of the swap are listed"). A swap where one partner was also edited gives the edited one `changed` and the other `moved` (AC1.9). O(n^2) over rules, at most 4096 rules (`FW_MAX_RULES`, `src/fwtypes.h:19`), about 16M comparisons; mark with a `ponytail:` comment naming the ceiling.
- **D4 Changed wins over moved.** A rule with a different prio moves in the prio-sorted table (`rule_table.cpp:52-61`) but is counted once, as changed, and does not mark others as moved (excluded from inversions by D3). A changed rule with the same prio is also counted once, as changed, but can mark others as moved (D3, Q7).
- **D5 Positions are table order** (archeology claim 2). Not file order. The moved line keeps printing table indexes.
- **D6 Output order.** Pairing and moved detection run before printing; then lines are printed per new rule in table order, then removed old rules in table order, then the summary. Same order as today.
- **D7 No global state change.** `policy_diff` still loads both files through the global table and leaves the NEW policy in it: `policy_load` calls `rule_table_clear()` before parsing (`src/rule_parser.cpp:377`) and the new file is loaded last (`policy_diff.cpp:147`). New scratch arrays are local and freed on every return path. Each one is allocated only when its rule count is above zero, like `seen` (`policy_diff.cpp:151`), because `snapshot_rules` leaves `rules` NULL for an empty table (`policy_diff.cpp:27-30`) and `calloc(0)` may return NULL, which would be taken as out of memory (AC2.4, AC2.5). Single-threaded CLI only; ADR 0001 already lists diff as unsafe next to a reload (`docs/adr/0001-policy-reload-via-immutable-snapshot.md:107`).

## Testing decisions

- Seam: `policy_diff(old, new, out, &sum)` called from `tests/diff_test.cpp`, asserting the `DiffSummary` fields and return value. `out` goes to a temp file or `stdout`; the summary line text is asserted once via a captured stream (story plan picks how).
- Test calls `globals_init()` and then `config_load(nullptr)` first, like `tests/smoke_test.cpp:13-14`, so `g_config.strict_parse` has its default (`src/config.cpp:129-130`); it changes the rejected-line path (`src/rule_parser.cpp:350-353`).
- The new test is registered like the existing ones, `add_test(... WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})` (`CMakeLists.txt:30,34`), and opens fixtures by repo-relative paths such as `tests/data/diff/<name>.txt`.
- Automated: every AC below that names a summary line.
- Manual (CLI, exit code): AC1.6, AC1.7, AC1.8 by running `fwpe diff` and `echo $LASTEXITCODE`. Can be automated with `add_test` on the exe if the test plan wants; not required.
- Fixtures: rules A, B, C named, `prio=50`, same action, unless the AC says otherwise.

## Stories

### S1: Pairing and moved detection without noise

Acceptance criteria (summary line exact, return value of `policy_diff` and CLI exit code):

- AC1.1 Given old A, B, C and new X, A, B, C (X new at top), when diffed, then summary is `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged` and exit 1. (today: `3 moved, 0 unchanged`)
- AC1.2 Given old A, B, C and new A, C, when diffed, then `0 added, 1 removed, 0 changed, 0 moved, 2 unchanged`, exit 1, and the output has exactly one `-` line, for B. (today: `1 moved`)
- AC1.3 Given old A, B, C and new B, A, C, when diffed, then `0 added, 0 removed, 0 changed, 2 moved, 1 unchanged`, exit 1, and two `~` lines, one for A and one for B. (unchanged from today)
- AC1.4 Given old A, B, C and new A, B', C where B' differs from B only in action, when diffed, then `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged` and exit 1. (unchanged from today)
- AC1.5 Given the same file as old and new, when diffed, then `0 added, 0 removed, 0 changed, 0 moved, 3 unchanged` and exit 0.
- AC1.6 Given old A, B, C and new A, B, C plus X with `prio=10` at the end of the file, when diffed, then `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged` and exit 1 (table order, D5).
- AC1.7 Given old A, B, C and new A, B, C where B has `prio=10` (so it sorts first), when diffed, then `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged` and exit 1 (D4).
- AC1.8 Given old A, B, C and new C, A, B (rotation), when diffed, then `0 added, 0 removed, 0 changed, 3 moved, 0 unchanged` and exit 1 (D3, Q1).
- AC1.9 Given old A, B, C and new B', A, C where B' differs from B only in action (same prio), when diffed, then `0 added, 0 removed, 1 changed, 1 moved, 1 unchanged`, exit 1, and exactly one `~` line, for A (D3, D4, Q7). (same counts as today, `policy_diff.cpp:169-178`, traced by hand; the original D3 with only unchanged pairs would have given `0 moved, 2 unchanged`)

### S2: Unnamed and duplicate-named rules

- AC2.1 Given old with three unnamed `prio=50` rules U1, U2, U3 of different content and new with an unnamed X of different content at the top followed by U1, U2, U3, when diffed, then `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged` and exit 1 (D2, Q2). (today: `3 changed`)
- AC2.2 Given the same file as old and new with two rules both named D that differ in content (for example different action) and one other rule, when diffed, then `0 added, 0 removed, 0 changed, 0 moved, 3 unchanged` and exit 0 (D1, Q3). (today: `1 removed, 1 changed`)
- AC2.3 Given old unnamed U1, U2 and new U1, U2' where U2' differs from U2 only in action, when diffed, then `0 added, 0 removed, 1 changed, 0 moved, 1 unchanged` and exit 1 (D2 leftover rank pairing).
- AC2.4 Given an empty old policy file (no rules) and new A, B, C, when diffed, then `policy_diff` returns 1, summary `3 added, 0 removed, 0 changed, 0 moved, 0 unchanged`, exit 1 (D7 zero-count guard).
- AC2.5 Given old A, B, C and an empty new policy file, when diffed, then `policy_diff` returns 1, summary `0 added, 3 removed, 0 changed, 0 moved, 0 unchanged`, exit 1, and `g_ruleCount` is 0 (D7 zero-count guard, AC0.5).

### Unchanged behaviour (regression criteria)

- AC0.1 Given `fwpe diff -p <old>` without `-n`, when run, then stderr shows `fwpe: diff needs -p <old> and -n <new>` and exit 2 (`main.cpp:268-271`, written to stderr at `main.cpp:269`).
- AC0.2 Given `-n` pointing to a missing file, when run, then `fwpe: cannot open policy file '<path>'` and exit 2 (archeology run table).
- AC0.3 Given a policy with a rejected line, when diffed, then `policy_diff` returns -1 and the CLI exits 2 (`policy_diff.cpp:53-56`, `main.cpp:276-279`).
- AC0.4 Every `+` and `-` line in AC1.x and AC2.x matches the `describe` format `%c prio=%-5d %-6s %-5s %s:%d %s`.
- AC0.5 After `policy_diff` returns 0 or 1, `g_ruleCount` equals the rule count of the new policy (`src/rule_parser.cpp:377`, `policy_diff.cpp:147`).
- AC0.6 `ctest --preset dev` passes `smoke`, `rule_id` and the new diff test, exit 0, with no new compiler warnings.

## Non-functional requirements

- Single-threaded, CLI only (D7). No new global or static state.
- Standard library only, C-style code per `.claude/rules/cpp-src.md`.
- Performance: O(n^2) in rule count for D3 and pairing. The table holds at most `FW_MAX_RULES` = 4096 rules (`src/fwtypes.h:19`), so at most about 16M pair comparisons per diff. Not measured.
- Platforms: `dev` preset (MinGW). `msvc` preset and `build.cmd` unverified.

## Decisions

Gate 1 questions Q1 to Q7 resolved by recommendation, gate 1 itself is not approved yet. All defaults kept.

| Q | Decision | Reason |
|---|---|---|
| Q1 | Rotation (A,B,C to C,A,B): every rule involved in at least one order inversion is moved, so 3 moved (AC1.8). | The LCS alternative gives 1 moved for a swap, which contradicts the ticket "both rules of the swap are listed" (AC1.3). |
| Q2 | Unnamed rules pair by content first, then by rank among leftovers (D2, AC2.1). Two known limits are accepted and have no AC: (a) leftover rank pairing can pair an added unnamed rule with an edited one of the same prio (new X on top plus U2 edited): counts stay `1 added, 1 changed`, but the `+` line names U2' instead of X. (b) An inserted unnamed rule identical to an existing one, placed above it, pairs with the old copy: summary `1 added` is right, the `+` line shows the `file:line` of the original. | Unnamed rules have no identity, so any pairing is a heuristic. Content-first removes the `3 changed` noise (archeology run table) and keeps the code small. |
| Q3 | Identical files with duplicate names compare equal: k-th occurrence pairs with k-th occurrence (D1, AC2.2). | Today the same file against itself reports `1 removed, 1 changed` (archeology), a false alarm for the board. |
| Q4 | Moved line text stays `~ <name> moved from position <j> to <i>` with 0-based table indexes (Interface). | The ticket says format is unchanged. Switching to file lines is a separate ticket. |
| Q5 | A named rule whose prio changed is `changed` only and does not make others moved (D4, AC1.7). An unnamed rule whose prio changed shows as 1 removed plus 1 added, as today (`same_rule` compares prio, `policy_diff.cpp:73`, D2 rank pairing is same-prio only, `policy_diff.cpp:104`). | Ticket lists priority as a reason for `changed`. Unnamed rules have no identity to follow across a prio change. |
| Q6 | A renamed rule with the same content shows as 1 removed plus 1 added. | Names are the identity of named rules. The ticket does not ask for rename detection. |
| Q7 | A swap combined with an edit (old A,B,C to new B',A,C) reports B' as changed and A as moved: `0 added, 0 removed, 1 changed, 1 moved, 1 unchanged` (D3, AC1.9). | In a first-match firewall the order change alters behaviour, so a reorder must not be hidden. Same counts as today (`policy_diff.cpp:169-178`). |

## Notes

- Probed: `src/policy_diff.cpp` read in full in this stage; pairing `89-112`, classification `161-186`, moved check `173`, summary `187-188`, return `193`. Run table of current behaviour taken from archeology (executed there, not re-run here).
- Unprobed: `src/main.cpp:264-281`, `rule_table.cpp:52-61`, `smoke_test.cpp:13`, `CMakeLists.txt:28-34` taken from archeology, not re-read. Exact fixture syntax and how the test finds `tests/data/` (working directory of ctest) left to the story plan. `addr_spec_equal` for groups and CIDR spellings may still give false `changed` (archeology "Not verified").
- Probed after spec review: `rule_parser.cpp:364-384` (`policy_load` clears the table at 377), `policy_diff.cpp:24-30,47-57,144-158`, `fwtypes.h:19`, `CMakeLists.txt:26-34`, `smoke_test.cpp:10-16`. AC1.1 to AC1.9 and AC2.1 to AC2.5 counts traced by hand against the revised D3 (not executed).
- Probed at decision time: an empty policy file loads without error. Run: `fwpe diff -p <empty file> -n samples/policy.txt` printed `30 added, 0 removed, 0 changed, 0 moved, 0 unchanged`, exit 1. Run: `fwpe diff -p samples/policy.txt -n <empty file>` printed `0 added, 30 removed, 0 changed, 0 moved, 0 unchanged`. Reverse run exit code: 1. With the current code both cases already work, the new code must keep it (D7 guard). `config.cpp:129-130` taken from the spec review.
- Decided: inversion-based moved over LCS because AC1.3 requires both swapped rules listed (Q1). Content-first pairing only for unnamed rules; named rules keep name identity (Q6). Kept moved line text to stay inside "format unchanged" (Q4). D3 widened from unchanged pairs to all same-prio pairs so a swap plus edit is not hidden (spec review F1, Q7); prio-changed pairs stay out so AC1.7 still gives 0 moved.
