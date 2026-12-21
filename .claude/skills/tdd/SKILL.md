---
name: tdd
description: Test-first loop (red, then green) with tests worth keeping. Use when implementing a story or fixing a bug test-first. Adapted from Matt Pocock's tdd skill.
allowed-tools: Read Grep Glob Edit Write Bash(cmake *) Bash(ctest *) Bash(build/*) Bash(git diff *) Bash(git status *)
---

# Test-driven development

Adapted from the `tdd` skill in Matt Pocock's `mattpocock-skills` (MIT, https://github.com/mattpocock/skills). See `THIRD-PARTY-NOTICES.md`.

TDD is the red, then green loop. This skill says what a good test is, where tests go, which tests to avoid and what the rules of the loop are. Read it before the first cycle and keep to it in every cycle.

Read `GLOSSARY.md` so test names use the project's words, and respect the ADRs in the area you touch.

## What a good test is

A good test checks behaviour through a public interface, not implementation details. The code may change completely and the test still holds. It reads like a specification. See `tests.md` for C++ examples.

## Seams: where tests go

A seam is the public boundary where you observe behaviour without reaching inside. Tests live at seams, never against internals.

- The seams are the ones named in `work/<id>/test-plan.md`. Write them down at the top of `implementation.md` before the first test.
- Do not write a test at a seam that the test plan does not name. If you need one, stop and report it: a human decides.
- Give each seam one line: what it catches and what it misses.

## Anti-patterns

- **Implementation-coupled**: tests a private function, mocks your own classes, or checks the result through a side channel. The tell: the test breaks on a refactor although behaviour did not change.
- **Tautological**: the expected value is computed the way the code computes it, so the test passes by construction. Take expected values from the spec, a worked example or a known literal.
- **Horizontal slicing**: all tests first, then all code. Work in vertical slices: one test, one minimal implementation, repeat. Each test is a tracer bullet that reacts to what the last cycle taught you.

## Rules of the loop

- **Red before green.** Write the failing test first and run it. Quote the failure and check that it fails for the expected reason. Then write only enough code to pass it. No speculative features.
- **One slice at a time.** One seam, one test, one minimal change per cycle.
- **Refactoring is not part of the loop.** It belongs to the review stage.
- Run the single new test often, the whole suite once at the end.
- Mock only at system boundaries (time, files, network). Never mock your own code. This project has no network and no new dependencies.
