# TICKET-diff-noise: policy diff is noisy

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
