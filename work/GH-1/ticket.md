# GH-1: Policy diff is noisy: one added rule shows up as many changes

Source: https://github.com/Juhasen/exercise-repo/issues/1 (labels: none, comments: none). Same text as `epics/TICKET-diff-noise.md`.

## Triage

- **Size:** S. One function in one file: the pairing and classification loop of `policy_diff` in `src/policy_diff.cpp` (moved check compares absolute positions `j != i`, so any insert or delete above a rule makes it look moved). Plus one new test.
- **Area:** `src/policy_diff.cpp` (`find_partner`, `policy_diff`), CLI `fwpe diff` in `src/main.cpp`. Summary line and exit codes must stay as they are.
- **Business need:** clear.
- **Acceptance criteria:** clear for the four listed cases. Open points, none blocking:
  - [NEEDS CLARIFICATION: when more than two rules are reordered (for example a rotation A,B,C to C,A,B), which rules count as moved? Proposal: the smallest set of rules whose relative order changed (rules outside a longest common subsequence of paired rules).]
  - [NEEDS CLARIFICATION: unnamed rules are paired by rank among unnamed rules of the same priority. Must adding an unnamed rule above other unnamed rules of the same priority also not make them look changed? Proposal: yes, pair unnamed rules by content first.]

## Business need

The change board reviews every policy change with `fwpe diff`. When someone adds one rule near the top of a policy, the diff lists many other rules as changed or moved, although nothing happened to them. The board cannot see the one real change in the noise and has started to approve policy changes without reading the diff.

## What we want

`fwpe diff` reports a rule as:

- **added** or **removed** only when the rule really appears in just one of the two policies,
- **changed** only when the rule is still there but its match, action, priority or flags differ,
- **moved** only when two rules swapped their relative order. Both rules of the swap are listed.

Adding or removing a rule never makes the other rules look changed or moved.

## Acceptance criteria

- Old policy with rules A, B, C. New policy with a new rule X at the top and A, B, C unchanged: `1 added, 0 removed, 0 changed, 0 moved, 3 unchanged`.
- Rule B removed from the middle: `0 added, 1 removed, 0 changed, 0 moved, 2 unchanged`.
- Rules A and B swapped: `0 added, 0 removed, 0 changed, 2 moved, 1 unchanged`.
- The action of rule B changed: `0 added, 0 removed, 1 changed, 0 moved, 2 unchanged`.
- The summary line format and the exit code (0 equal, 1 different, 2 error) do not change.
