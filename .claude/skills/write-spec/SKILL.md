---
name: write-spec
description: Write a feature spec with stories and observable acceptance criteria. Use when an epic or ADR has to become something people can accept or reject.
user-invocable: false
---

# Write a spec

```
# <epic id>: <title>

Links: <epic>, <ADR>, <knowledge note>

## Problem
<2-4 sentences in business language.>

## Scope
In: ...
Out: ...

## Solution
<How it works, in a few sentences. Link the ADR decision instead of repeating it.>

## Interface
<Exact signatures, file names, formats. Copy from the epic when it fixes them.>

## Implementation decisions
<Choices the stories rely on, each with its reason or ADR section.>

## Testing decisions
<Seams to test at, what is automated, what is manual.>

## Stories
### S1: <title>
Acceptance criteria:
- AC1.1 Given <state>, when <action>, then <observable result>.

## Non-functional requirements
<Threads, platforms, performance, logging.>

## Open questions
- [NEEDS CLARIFICATION: ...]

## Notes
- Probed: <what you checked in the code, with file:line>
- Unprobed: <what you assumed without checking>
- Decided: <what you chose and why>
```

Rules: every criterion can be checked by running something; no "correctly", "fast", "robust" without a number or an observable result; existing behaviour that must not change is listed as a criterion too.
