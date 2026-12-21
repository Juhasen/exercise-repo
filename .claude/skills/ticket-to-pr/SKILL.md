---
name: ticket-to-pr
description: Take one ticket through the whole flow (intake, archeology, spec, spec review, test and story plans, implementation, validation, review, PR text) with two human gates. Only on request, as /ticket-to-pr <ticket file or GitHub issue number>.
argument-hint: <ticket file | issue number>
disable-model-invocation: true
model: opus
allowed-tools: Read Grep Glob Write(work/**) Edit(work/**) Skill(mattpocock-skills:code-review) Bash(gh issue view *) Bash(git status *) Bash(git diff *) Bash(git log *) Bash(git rev-parse *) Agent
---

# Ticket to PR

You are the coordinator. You do not write the stage artifacts yourself. For every stage you start a subagent in a fresh context, give it the skill file to follow plus the ticket directory, and read back only its 7-line status. The one exception: the `reviewer` agent is read-only, so for stages 4 and 9 you save the text it returns to the artifact path, and for stage 9 you merge the per-axis reports into one `review.md`. Artifacts on disk are the memory of the flow, not this chat.

Ticket: $ARGUMENTS

## Ticket directory and state

1. Pick the id. Issue number `42` gives `GH-42`. A file path gives the file name without extension, upper-cased. Directory: `work/<id>/`.
2. If `work/<id>/STATE.md` exists, read it and continue at the first stage that is not `done`. Otherwise create it from the table below, every stage `todo`.
3. After every stage update its row: `done`, `blocked` or `skipped`, with the artifact path. Never mark `done` for an artifact that is not on disk.

## Stages

| # | Stage | Skill file the subagent follows | Model | Artifact in `work/<id>/` |
|---|---|---|---|---|
| 0 | Intake | (you, below) | opus | `ticket.md` |
| 1 | Archeology | `.claude/skills/archeology/SKILL.md` | opus | `archeology.md` |
| 2 | ADR, only if needed (skip for size S unless the ticket forces a hard-to-reverse choice; write the reason in STATE.md) | `.claude/skills/write-adr/SKILL.md` | opus | `docs/adr/NNNN-*.md` (outside `work/<id>/`, record the path in STATE.md) or a one-line reason in STATE.md |
| 3 | Spec | `.claude/skills/write-spec/SKILL.md` | opus | `spec.md` |
| 4 | Spec review | `.claude/skills/review-spec/SKILL.md`, run by the `reviewer` agent | opus | `spec-review.md` |
| | **Gate 1**: human accepts the spec | | | line in STATE.md |
| 5 | Story plan | `.claude/skills/write-story-plan/SKILL.md` | sonnet | `story-plan.md` |
| 6 | Test plan | `.claude/skills/write-test-plan/SKILL.md` | sonnet | `test-plan.md` |
| 7 | Implementation, one story per run (the row stays `todo` until every story in `story-plan.md` is done; write `S1 done, S2 todo` in its note) | `.claude/skills/implement/SKILL.md` (which follows `.claude/skills/tdd/SKILL.md`) | sonnet | code and tests, `implementation.md` |
| 8 | Validation | `.claude/skills/validate/SKILL.md` | sonnet | `validation.md` |
| 9 | Review | `.claude/skills/review-diff/SKILL.md`, one `reviewer` agent per axis (Standards with the smell baseline, Spec, Risk). Also call the Skill tool with `mattpocock-skills:code-review` and run it on the diff since the base commit and append its two reports to `review.md` under "Cross-check: Pocock code-review", unmerged | opus | `review.md` |
| | **Gate 2**: human decides merge or not | | | line in STATE.md |
| 10 | PR text | `.claude/skills/write-pr/SKILL.md` (summary, evidence, merge danger) | sonnet | `PR.md` |

## Stage 0: intake (you)

- Argument is a file: copy it to `work/<id>/ticket.md`.
- Argument is a number and `gh` is allowed in this environment: run `gh issue view <number> --json title,body,labels,comments` and write the result as readable Markdown to `ticket.md`. If `gh` is blocked or fails, say so and ask for a ticket file. Do not try other ways to reach the network.
- Add a triage block at the top of `ticket.md`: size (S, M, L), the area of the code it touches, whether the business need and the acceptance criteria are clear. Unclear points become `[NEEDS CLARIFICATION: question]`. If any of them blocks the work, stop and hand the questions to the human.

## Running a stage

Start one subagent per stage with the model from the table. Prompt: the skill file path, the ticket directory, the artifact to write, the exact input files, and "return a status of at most 7 lines". Stages 4 and 9 use the read-only `reviewer` agent and give it only file paths, never your reasoning. After stage 4, the author subagent of stage 3 (or you) accepts or rejects each finding in `spec-review.md` with a reason.

## Gates

At each gate print a status of at most 7 lines (artifacts, open `[NEEDS CLARIFICATION]`, findings accepted and rejected, what was not verified), write `GATE <n>: waiting` in STATE.md and stop. Continue only after the human writes approval in the chat; then write `GATE <n>: approved by <role>`. A rejection sends the flow back to the stage the human names.

## Limits

- Implementation touches only the files listed in `story-plan.md`. After three failed attempts at the same test, the implementer stops and writes what it tried; you stop the flow and ask the human.
- Test first. A check counts as passed only if it was run and its exit code was 0; the rest goes under *Not verified*.
- Never push, merge, or open a pull request. Stage 10 writes `PR.md`. Run `gh pr create` only when the human asks for it and `gh` is allowed.
- One ticket per run. If the ticket splits into several stories, implement them one at a time (`/ticket-to-pr <ticket>` again continues with the next).
