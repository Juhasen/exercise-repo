# fwpe – Claude Code workshop exercise repository

A fictional legacy C++ module (Firewall Policy Evaluator) used in a two-day workshop: Claude Code leads the work from a business need to a verified change, and people accept the results based on evidence.

Everything here is fictional. Do not put real company code, tasks or data into this repository.

## Before day 1

1. Clone the repository and open a terminal in its root directory (the one with `CLAUDE.md` and `.claude/`).
2. Build and run the smoke tests with one of these:

   ```
   cmake --preset dev        &&  cmake --build --preset dev        &&  ctest --preset dev
   cmake --preset msvc       &&  cmake --build --preset msvc       &&  ctest --preset msvc
   ```

   No CMake? Run `build.cmd test` from `cmd`, or `.\build.cmd test` from PowerShell.
3. Start `claude` in the repository root and check that `/act-1` shows up when you type `/act`.
4. Report problems to the instructor one day before the workshop.

## Acts

Each step of the flow is an act with its own skill. Start an act in a fresh session:

```
act.cmd 1        rem starts claude with /act-1 in the right directory
```

If the skill does not start automatically, type `/act-1` in the session.

| Act | Skill | Artifact |
|---|---|---|
| 1 Archeology | `/act-1` | `knowledge/fwpe.md`, `GLOSSARY.md` |
| 2 ADR | `/act-2` | `docs/adr/0001-*.md` |
| 3 Spec and spec review | `/act-3` | `work/EPIC-112/spec.md`, `work/EPIC-112/spec-review.md` |
| 4 Story plan | `/act-4` | `work/EPIC-112/story-plan.md` |
| 5 Test plan | `/act-5` | `work/EPIC-112/test-plan.md` |
| 6 Implementation and validation | `/act-6` | change in `src/` and `tests/`, `work/EPIC-112/validation.md` |
| 7 Two-axis review | `/act-7` | `work/EPIC-112/review.md` |

Behind schedule? `act.cmd N backup` switches to a reference state after act N on a new branch (the instructor publishes the `backup/act-N` tag when it is needed) and, if a recorded session exists, resumes it. The recorded sessions live in the folder that the environment variable `FWPE_SESSIONS` points to (files `act-N.jsonl`).

## Other skills

`/write-adr`, `/write-spec`, `/review-spec`, `/write-story-plan`, `/write-test-plan`, `/validate`, `/review-diff`, `/archeology`, `/implement`, `/write-pr`, `/retro`. For your own tickets: `/ticket-to-pr <ticket file or issue number>` (see `CLAUDE.md`). Agents: `code-scout` (Haiku, read-only) and `reviewer` (Opus, read-only).

## Optional exercise

`incidents/INC-2291-high-ports-not-blocked.md`: diagnose an incident from production with Claude leading: reproduction, hypotheses with evidence, regression test, fix, validation report.

Note for copying skills to another repo: `archeology` uses the note template in `.claude/skills/act-1/okf-concept-template.md`, so copy that file too.
