---
name: grilling
description: Grill the user about a plan, request or idea until intent is shared. Use when the user says "grill me" or wants to stress-test a plan before work starts. Adapted from Matt Pocock's grilling skill.
disable-model-invocation: true
---

# Grilling

Adapted from the `grilling` skill in Matt Pocock's `mattpocock-skills` (MIT, https://github.com/mattpocock/skills). See `THIRD-PARTY-NOTICES.md`.

Interview the user until you reach a shared understanding. Map the request as a design tree: every decision branches into the decisions that hang off it.

Work the tree in rounds. The frontier is every decision whose prerequisites are already settled. Ask the whole frontier in one round: number each question and give your recommended answer. Then wait for the answers before the next round.

```
Q1 - <question title>: <question body>
-> <your recommended answer>
```

Word each question so "yes" accepts your recommended answer. A question that depends on another open question belongs to a later round.

Finding facts is your job: when a question needs a fact from the code or the docs, look it up (use the `code-scout` agent for wide searches) and do not ask the user. The decisions are the user's: put each to them and wait.

The session is done when every branch has been visited and nothing is silently assumed. Do not start the work until the user confirms the shared understanding.
