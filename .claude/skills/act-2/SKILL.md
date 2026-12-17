---
name: act-2
description: Act 2 of the workshop. Writes the architecture decision record for EPIC-112 from the verified knowledge note.
model: opus
disable-model-invocation: true
allowed-tools: Read Grep Glob Write(docs/adr/**) Edit(docs/adr/**) Edit(knowledge/index.md) Agent Skill(write-adr)
disallowed-tools: Edit(src/**) Write(src/**) Edit(tests/**) Write(tests/**)
---

# Act 2: ADR

Input: `knowledge/fwpe.md`, `GLOSSARY.md`, `epics/EPIC-112-policy-hot-reload.md`. If the knowledge note is missing, stop and say which act to run first.

## Steps

1. Read the inputs. Do not repeat the archeology; link to the note.
2. List the decisions the epic forces. At least: how a new policy replaces the old one while evaluations run, what a rule ID is and how it stays stable, what happens to cached decisions on reload, what happens when a load fails halfway.
3. For each decision give at least two options with consequences. Use evidence from the note (`file:line`).
4. Use the `write-adr` skill to write `docs/adr/0001-<short-title>.md` with status `proposed`.
5. In *Risks*, name the security and operations risks explicitly (stale decisions, partial policy, log lines that cite the wrong rule).
6. Link the ADR from `knowledge/index.md`.

## Stop rule

Choose an option only when the evidence supports it; otherwise mark it `[NEEDS CLARIFICATION: ...]` for the architect. No code changes.

## End of act

7-line status: ADR path, decisions made, decisions left open, risks, what was not verified. Then: review the ADR with the architect and Security role, start act 3 in a fresh session.
