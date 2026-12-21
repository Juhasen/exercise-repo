# Change summary: EPIC-112 (act 6)

Base: `7176150` (kj day 2: story plan and test plan). The act 6 changes are not committed yet, so the diff is the working tree against the base.

## `git status --short`

```
 M CMakeLists.txt
 M src/fwtypes.h
 M src/logger.cpp
 M src/matcher.cpp
 M src/rule_table.cpp
?? tests/data/
?? tests/rule_id_test.cpp
?? work/EPIC-112/eval-after.txt
?? work/EPIC-112/eval-before.txt
?? work/EPIC-112/validation.md
```

## `git diff --stat 7176150` (tracked files)

```
 CMakeLists.txt     |  4 ++++
 src/fwtypes.h      |  2 ++
 src/logger.cpp     | 55 ++++++++++++++++++++++++++++++++++++++++--------------
 src/matcher.cpp    | 18 ++++++++++++++++++
 src/rule_table.cpp | 30 ++++++++++++-----------------
 5 files changed, 77 insertions(+), 32 deletions(-)
```

## New files (untracked, not in the diff stat)

| File | Lines |
|---|---|
| `tests/rule_id_test.cpp` | 175 |
| `tests/data/bad_rule.txt` | 5 |
| `tests/data/tie.txt` | 11 |
| `tests/data/tie_inc.txt` | 2 |
| `work/EPIC-112/eval-before.txt` | 20 |
| `work/EPIC-112/eval-after.txt` | 20 |
| `work/EPIC-112/validation.md` | 60 |
| `work/EPIC-112/change-summary.md` | this file |
| `work/EPIC-112/review.md` | act 7 output |

No file in `knowledge/` or `docs/adr/` changed.
