---
name: archeology
description: Map the part of the code a ticket touches, compare it with the docs and write down what is true, with evidence. Use before designing any change.
allowed-tools: Read Grep Glob Write(work/**) Write(knowledge/**) Edit(knowledge/**) Bash(cmake *) Bash(ctest *) Bash(build/*) Agent
disallowed-tools: Edit(src/**) Edit(tests/**)
---

# Archeology for a ticket

Input: `work/<id>/ticket.md` and `CLAUDE.md`. Output: `work/<id>/archeology.md`.

1. If a note for the area exists in `knowledge/` (see `knowledge/index.md`), read it first and reuse it: link it, do not repeat it. Verify only the parts the ticket depends on.
2. Read the ticket. Do not read `docs/` yet. Map the code the ticket touches: entry points, data flow, global state, threads, and how values are represented at module boundaries. Use the `code-scout` agent for wide searches and keep only its summary.
3. Now read the docs that mention that area. For each claim that matters for the ticket, check it against the code. Record each discrepancy with the doc line and the code `file:line`.
4. Build and run the existing tests with the preset from `CLAUDE.md`. Reproduce at least one finding by running the tool, not just by reading.
5. Write `work/<id>/archeology.md`: *Scope*, *How it works today* (a mermaid diagram, claims with `file:line`), *Discrepancies with the docs*, *Behaviour that must not change*, *Risks for this ticket*, *Open questions* as `[NEEDS CLARIFICATION: ...]`, *Not verified*.
6. If the note in `knowledge/` is new or wrong, create or update it from `.claude/skills/act-1/okf-concept-template.md` with `generated: true`, every source listed and `verified: false`. Only a person sets `verified`.

Do not propose a design and do not change `src/` or `tests/`. Return a status of at most 7 lines.
