# Review: GH-1 (policy diff noise)

Base: HEAD `1b77015`. Diff = uncommitted working tree: `src/policy_diff.cpp`, `CMakeLists.txt`, `knowledge/fwpe.md` (modified), `tests/diff_test.cpp`, `tests/data/diff/*` (new).
Reviewers: three read-only `reviewer` agents (Standards with smell baseline, Spec, Risk), then the Pocock `code-review` cross-check. The reviewers had no shell, so none of them ran `git diff`, a build or tests. They read current file contents. Axes are kept separate and not reranked.

## Coordinator summary for gate 2

- **Code vs spec:** Spec axis found D1-D7, Q1-Q7 and the Interface implemented as written. No scope creep in `src/`.
- **Executed by coordinator:** Risk F1 (false `moved` from pass-3 pairing). Probe: old unnamed U1(.10), U2(.11), new V(.99), U1(.10), all prio 50. Result: `- ... o.txt:3`, `+ ... n.txt:2`, `~ (unnamed) moved from position 0 to 1`, then `0 added, 0 removed, 1 changed, 1 moved, 0 unchanged`, exit 1. The untouched rule U1 is listed as moved, which is the noise the ticket wants gone, in the unnamed-rule corner that Q2 accepted as heuristic. Q2 limits (a) and (b) do not mention this third effect.
- **Stale knowledge note (4 of 4 reviewers):** `knowledge/fwpe.md:109` describes the OLD algorithm (`j != i`, `policy_diff.cpp:173`, first-name match). Correct before this change, false after. The edit is also outside the story-plan file list.
- **Test gaps against the test plan:** T15 (AC0.3, `bad_line.txt`), T16 (AC0.5 after return 0 or 1), AC0.4 line format, and rule names in AC1.2, AC1.3, AC1.9 are not asserted.
- **Not verified by anyone:** `msvc` preset, `build.cmd`, timing at 4096 rules, per-case tinytest output, `git diff` hunks, CRLF handling in the index.

---

# Axis 1: Standards (with smell baseline)

Standards checked against `CLAUDE.md`, `.claude/rules/cpp-src.md`, surrounding style, smell baseline. Verdict: no blockers, one major (stale knowledge note), rest minor.

- **F1 (major): knowledge note stale.** `knowledge/fwpe.md:109` still says pairing "by name (first match)" and moved via `j != i` at `policy_diff.cpp:173`. After the change lines 77-112 are `pair_rules`, moved is `mark_moved` at 114-139, line 173 is `load_snapshot(oldPath, ...)`. `stale_after` (`knowledge/fwpe.md:39`) does not list `policy_diff.cpp`. Breaks the "every claim cites file:line" rule. Next: rewrite the bullet for D1-D3 with new line numbers, add `policy_diff.cpp` to `stale_after`.
- **F2 (minor): `//` comment.** `src/policy_diff.cpp:119` `// ponytail: ...` is the only `//` comment in `src/`; `cpp-src.md:9` "Keep the existing style". Move into the `/* */` block at 114-118. The `ponytail:` tag is a personal marker, not a repo convention.
- **F3 (minor): dense pass selection in `pair_rules`.** `policy_diff.cpp:95` `(pass == 1) != (r->name[0] != '\0')` and `:103-104` nested ternary on `pass`. Parameters `o`, `n` opaque (`n` usually a count); nearby code uses `oldSet`/`newSet`. Suggest a `matches(pass, q, r)` helper or three loops.
- **F4 (minor): duplicated cleanup.** `policy_diff.cpp:189-193` and `229-233` both free five things. D7 asks for every array freed on every path, which this duplication puts at risk.
- **F5 (minor): test helper hard-codes the old file.** `tests/diff_test.cpp:72-84` `check_diff` always uses `abc.txt`; six tests repeat setup inline (`:51-67`, `126-178`). Add an `oldFile` parameter. Inline tests skip the `+`/`-`/`~` count asserts.
- **F6 (minor): one-letter macro `D`**, `tests/diff_test.cpp:69`, defined mid-file; first test uses the literal at `:58`. `rule_id_test.cpp:17` uses a named constant.
- **F7 (minor): headers.** `diff_test.cpp:4-9` uses `<stdio.h>` and puts system headers first, `rule_id_test.cpp` does the reverse with `<cstdio>`. `memset` at `:19` relies on `tinytest.h:16`.
- **F8 (minor): summary assert is a substring match** (`diff_test.cpp:80`), could match `10 added...`. `DiffSummary` fields are not asserted in `check_diff` although `spec.md:56` names them.
- **F9 (minor, low confidence): `tmpfile()`** (`diff_test.cpp:14`) can fail on some Windows CRTs. Fails loudly (-99). `msvc` not run.
- **Rule checklist:** C-style, snake_case, 4 spaces met. No third-party library. No new globals. Tinytest registered at `CMakeLists.txt:36-38`. Zero new warnings is claimed by `validation.md:9`, not re-run.
- **Not verified:** real `git diff` hunks, build and tests, CRLF in the index, nine fixtures not opened, `msvc`/`build.cmd`, algorithm correctness (other axes).

---

# Axis 2: Spec

Checked against `spec.md` (all ACs, D1-D7, Decisions), `ticket.md`, `story-plan.md`, `test-plan.md`. Verdict: code matches the spec. Gaps are in tests.

Checked and OK:
- D1 `policy_diff.cpp:92-108`, D2 pass 2 and 3 (`:104`), `unnamed_rank` and `find_partner` removed.
- D3 prio-changed pairs excluded (`:125,129`), same-prio changed pairs take part. Extra condition at `:130` is redundant, no behaviour change.
- D4 `same_rule` before `moved[i]` (`:208-212`). D5, D6 output order (`:203-227`).
- D7 zero-count guards (`:180-188`), frees on every path (`:174,177,189-195,229-233`), no new global.
- Interface unchanged (`:226`, `:141-146`, `:234`). `policy_diff.h`, `main.cpp` untouched.
- All 14 ACs with a summary line map to a test (AC1.1-1.9, AC2.1-2.5).

Findings:
- **F1 (major): AC0.4 line format is not tested.** The test plan puts a format check in T1, T2, T10 (`test-plan.md:28,40,47,103`). `count_lines_starting` (`diff_test.cpp:34-49`) checks only the first char. `validation.md:16` lists AC0.4 as covered, which is wrong. Next: assert one full `+` line in T1 after checking padding against a real run, then fix `validation.md:16`.
- **F2 (major): T15 (AC0.3, rejected line returns -1) not written, `bad_line.txt` missing.** Only evidence is a manual run on a temp file outside the repo (`validation.md:23`). `implementation.md:54,74` says not written. Spec itself does not demand automation (`spec.md:59`), so this breaks the test plan, not the spec.
- **F3 (minor): T16 (AC0.5) missing.** After return 1 with non-empty new policy it is covered by `empty_old_all_added` (`diff_test.cpp:166`). After return 0 not checked.
- **F4 (minor): AC1.2, AC1.3, AC1.9 name the rule, tests count lines only** (`diff_test.cpp:93,98,123`). A wrong-rule pairing with right counts would pass.
- **F5 (minor): substring match on the summary** (`diff_test.cpp:80,133,145,155,165,176`). Same as Standards F8.
- **F6 (minor): `knowledge/fwpe.md` outside the story-plan file list** (`story-plan.md:36-42`, "not docs") and now stale. Update it or revert it and record in PR text.
- **Not verified:** no `git diff`, no build, `empty.txt` giving `g_ruleCount == 0`, tie ordering after an `include` re-sort (unstable sort, `knowledge/fwpe.md:46`) could give false `moved`, CLI exit codes AC1.6-1.8 and AC0.1-0.3 rely on `validation.md` manual runs.

---

# Axis 3: Risk

Verdict: memory handling and zero-count guards correct, CLI and exit codes unchanged. One major logic risk.

- **F1 (major): pass-3 heuristic pair produces a false `moved`.** Pass 3 pairs a leftover unnamed new rule with any free unnamed old rule of the same prio, even when content differs (`policy_diff.cpp:103-104`). In `mark_moved` only prio is checked (`:125,129-130`), so that pair joins inversions. Trace: old U1, U2 (prio 50), new V (new content), U1. Result `1 changed, 1 moved, 0 unchanged`, U1 listed as `~ moved`. True change: U2 removed, V added. Confidence was medium (hand trace). **Executed by coordinator, confirmed** (see summary above). Spec Q2(a) accepts a wrong `+` line, not a third rule marked moved. Next: keep content-differing pass-3 pairs out of `mark_moved`, or add it as a third accepted limit under Q2 and decide at gate 2.
- **F2 (minor): AC0.3 path has no automated test.** Same as Spec F2. Rejected-line cleanup (old snapshot freed, `newSet.rules` NULL, `policy_diff.cpp:53-56,176-179`) reads correct but is unexecuted in both orders.
- **F3 (minor): table after `-1` is a partial new policy.** `policy_load` clears, parses, overwrites `g_config.policy_file` before `load_snapshot` rejects (`rule_parser.cpp:377-383`, `policy_diff.cpp:50-55`). No CLI impact (exit 2). Matters for a library caller such as EPIC-112 reload. Pre-existing. Next: state "after -1 the table is undefined" in spec or knowledge, no code change.
- **F4 (minor): O(n^2) at 4096 rules not measured.** Up to three passes of about 16M comparisons plus about 8M in `mark_moved` (`policy_diff.cpp:92-111,119-139`, `fwtypes.h:19`). `addr_spec_equal` is three integer compares (`addr_spec.cpp:96-102`). Likely well under a second. `ponytail:` comment only on `mark_moved`.
- **F5 (minor): stale `knowledge/fwpe.md:109`.** Same as Standards F1.
- **F6 (minor): merge risk with EPIC-112.** ADR 0001 (`docs/adr/0001-policy-reload-via-immutable-snapshot.md:107,167,189`) plans to change `policy_diff` to stop writing the global table. GH-1 restructures the same function and keeps global loading (D7), so expect a conflict. `implementation.md:38` says the file keeps CRLF, `.gitattributes:1` covers only `*.cmd`; a different `core.autocrlf` could turn the change into a whole-file diff. Next: `git diff HEAD --stat` and `git ls-files --eol src/policy_diff.cpp`.
- **F7 (minor, low confidence): `memset` via transitive include** (`diff_test.cpp:19`, `tinytest.h:16`). `msvc` unbuilt.
- **Checked, no finding:** zero counts and every `calloc` guard, frees on OOM, success, old-load-fail and new-load-fail paths, bounds of `partner`/`seen`/`moved`, `strcmp` safety (`str_copy`, `rule_parser.cpp:273`), stable table order (`rule_table.cpp:53,79`), CLI and exit codes (`main.cpp:264-281` untouched), table holds new policy after success (`diff_test.cpp:166,177`), CMake registration.
- **Not verified:** real hunks, F1 original trace (since executed by coordinator), timing, `msvc`/`build.cmd`, line endings in index, per-test results inside `diff`, merge-base comparison with `main`.

---

# Cross-check: Pocock code-review

Fixed point `1b77015` equals HEAD, so `git diff 1b77015...HEAD` is empty. The sub-agents used `git diff 1b77015` (working tree) plus the untracked files. No spec-source commit references, so the spec is `work/GH-1/spec.md` and `ticket.md`. Reports are unmerged and not reranked.

## Standards

Hard violations of documented standards: none. Met: tinytest registered via `add_test`, every behaviour change has a case (13 cases), no third-party library, global-state behaviour unchanged. Zero new warnings: not checked (no build).

Judgement calls:
1. `src/policy_diff.cpp:119` `// ponytail: O(n^2), ceiling FW_MAX_RULES (4096); ...`: only `//` comment in the file, goes against `cpp-src.md` "Keep the existing style". The `ponytail:` tag is a personal marker. Use `/* */` without the tag.
2. `/* (a) pair */ /* (b) moved detection */ /* (c) print */` repeat the function names. Minor.

Baseline smells (judgement only):
- Mysterious Name: `pair_rules(const RuleSet* o, const RuleSet* n, ...)`, `mark_moved(... int p; int q;)`, `q` means different things in the two functions. Use `oldSet`/`newSet`. In tests `#define D "tests/data/diff/"` is a one-letter macro defined halfway through the file.
- Repeated Switches / readability: `(pass == 1) != (r->name[0] != '\0')` and `pass == 1 ? strcmp(...) == 0 : q->name[0] == '\0' && (pass == 2 ? same_rule(q, r) : q->prio == r->prio)`. Three strategies packed into nested ternaries on `pass`. A `matches(pass, q, r)` helper or three loops.
- Duplicated Code, `tests/diff_test.cpp`: `identical_files`, `unnamed_insert_not_changed`, `duplicate_names_identical_files`, `unnamed_edit_rank_pairing`, `empty_old_all_added`, `empty_new_all_removed` each repeat the `check_diff` block. `check_diff` hardcodes `abc.txt`. An `oldFile` parameter collapses about six bodies.
- Data Clumps (mild): `oldSet, newSet, partner, seen, moved` travel together through `pair_rules` and `mark_moved` and the OOM cleanup. Acceptable in this C style, bundle only if more passes appear.

No smell: `CMakeLists.txt` follows the `rule_id_test` pattern. `knowledge/fwpe.md` edit cites file:line and links `work/GH-1/archeology.md`, but the sub-agent did not check that the line numbers match the edited source (they do not, see Axis 1 F1).

## Spec

(a) Missing or partial:
1. Which rule is named is never checked. AC1.2 "exactly one `-` line, for B", AC1.3 "two `~` lines, one for A and one for B", AC1.9 "exactly one `~` line, for A". Tests only count lines (`diff_test.cpp:431-443` as cited by the agent).
2. AC0.4 has no automated check ("Every `+` and `-` line ... matches the `describe` format").
3. AC0.5 checked only for empty files (`diff_test.cpp:525,536` as cited).
4. No tests for AC0.1 to AC0.3. Spec does not mark them manual, so open gap. AC1.6-1.8 exit codes are manual by spec, fine.
5. AC0.6 not verified (agent did not build).

(b) Scope creep:
1. `knowledge/fwpe.md` edit: outside Scope "In". The note text describes the old behaviour this diff removes (`j != i` at `:173`, "first match") and is stale on landing. Update or drop.
2. OOM path rewritten into a combined guard. Acceptable under D7, but restructured.
3. Header comment rewritten. Harmless.

(c) Looks implemented, possibly wrong:
1. D2 rank pairing: pass 3 takes the first free unnamed old rule of the same prio (`policy_diff.cpp:77-78` as cited). With new rules walked in table order this equals rank pairing. Correct.
2. D3 matches the spec. `mark_moved` excludes prio-changed pairs and allows changed same-prio pairs. AC1.7 and AC1.9 hold.
3. `diff_test.cpp` calls `memset` (agent cited line 378) without `<string.h>`, compiles through `tinytest.h`. Minor.
4. Style: `// ponytail:` is the only `//` comment in `src/`. Nit.

No other logic defects found by this agent. (Note: Risk F1 above found one in pass 3 that this agent did not.)

## One-line summary (Pocock)

Standards: 0 hard violations, 2 judgement calls and 4 smells, worst: `//` comment style and nested-ternary pass selection. Spec: 5 missing or partial, 3 scope notes, 4 correctness notes, worst: no tests for AC0.1-0.4 and stale `knowledge/fwpe.md`.
