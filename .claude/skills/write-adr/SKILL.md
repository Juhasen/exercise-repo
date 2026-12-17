---
name: write-adr
description: Write an architecture decision record in docs/adr/. Use when a design decision with real alternatives must be recorded.
---

# Write an ADR

Write an ADR only when the decision is hard to reverse, surprising without context and the result of a real trade-off. If it is not, say so and stop.

File: `docs/adr/NNNN-<kebab-title>.md`, next free number.

```
# NNNN: <decision as a short sentence>

Status: proposed | accepted | superseded by NNNN
Date: <YYYY-MM-DD>
Deciders: <roles>

## Context
<Forces and facts. Link the knowledge note; cite file:line. No history lessons.>

## Options
### A: <name>
<How it works. Consequences, good and bad.>
### B: <name>
...

## Diagram
<mermaid diagram of the chosen option: components, data flow or sequence.>

## Decision
<Chosen option and the one reason that decided it. Or [NEEDS CLARIFICATION: ...].>

## Consequences
<What becomes easier, what becomes harder, what must be tested.>

## Risks
| Risk | Who is affected | Mitigation |
|---|---|---|
```

Rules: at least two real options; consequences in both directions; no option invented to lose.
