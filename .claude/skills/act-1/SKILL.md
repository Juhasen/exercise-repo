---
name: act-1
description: Act 1 of the workshop. Archeology of the fwpe module before any change for EPIC-112. Produces a verified knowledge note and a glossary.
model: opus
disable-model-invocation: true
allowed-tools: Read Grep Glob Write(knowledge/**) Write(GLOSSARY.md) Write(work/scratch/**) Edit(knowledge/**) Edit(GLOSSARY.md) Bash(cmake *) Bash(ctest *) Bash(build/*) Agent
disallowed-tools: Edit(src/**) Write(src/**) Edit(tests/**) Write(tests/**)
---

# Act 1: Archeology

Goal: before anyone designs EPIC-112 (`epics/EPIC-112-policy-hot-reload.md`), the team knows how fwpe really works today, and the knowledge is on disk with evidence.

## Steps

1. Read `CLAUDE.md` and the epic. Do not read `docs/` yet.
2. Map the module from the code. Use the `code-scout` agent for wide searches and keep only its summary. Cover: how a policy file becomes the rule table, the order in which rules are evaluated, what is cached and when the cache is cleared, which state is global, which code runs on several threads, how a rule is identified in logs and reports.
3. Now read every page in `docs/`. For each claim that matters for the epic, check it against the code. Record each discrepancy with the doc line and the code `file:line`.
4. Build and run the smoke tests with the preset from `CLAUDE.md`. Run `fwpe` (`build/<preset>/fwpe.exe`) on `samples/` with `--explain` to confirm at least two findings by execution. Put any extra input files you need under `work/scratch/`.
5. Write `knowledge/fwpe.md` from `.claude/skills/act-1/okf-concept-template.md` with `generated: true` and every source in `sources`. Leave `verified: false`: only a person sets it after checking the note. Every statement has a source (`file:line`, command output or doc page). Unchecked statements go under *Open questions*.
6. Write `GLOSSARY.md` in the repository root: the domain terms of fwpe and the epic (rule, rule ID, priority, include, default action, decision, cache entry, reload), one line each, with the code name in backticks.
7. Add a line for the note to `knowledge/index.md`.

## Stop rule

Do not propose a design. Do not change `src/` or `tests/`. When a question needs a decision from people, write it under *Open questions* with `[NEEDS CLARIFICATION: ...]`.

## End of act

Print a status of at most 7 lines: files written, number of verified findings, number of discrepancies with the docs, open questions, what was not verified. Then tell the participant to review the note and start act 2 in a fresh session.
