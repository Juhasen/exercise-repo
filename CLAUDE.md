# fwpe exercise repository

fwpe (Firewall Policy Evaluator) is a legacy C++ module (C-with-classes style, compiled as C++17). It reads a policy file, a configuration file and a text packet capture, and decides allow, deny or reject for every packet. Treat it like inherited production code: the documentation in `docs/` is an old Confluence export and is not reliable.

## Layout

| Path | What it is |
|---|---|
| `src/` | The module: parser, rule table, matcher, cache, stats, logger, CLI (`main.cpp`) |
| `tests/` | `tinytest.h` (single-header framework) and smoke tests |
| `docs/` | Confluence export, outdated; verify every claim against the code |
| `epics/` | Business needs: `EPIC-112` (group work), `DEMO-7` (instructor demo), `TICKET-diff-noise` (day 2 ticket for `/ticket-to-pr`) |
| `incidents/` | Incident reports with policy and capture files for replay |
| `samples/` | Example policy, include file, groups, capture, `fwpe.ini` |
| `knowledge/` | Knowledge notes in OKF format, `index.md` lists them |
| `docs/adr/` | Architecture decision records |
| `work/EPIC-112/` | Artifacts of the current epic: spec, reviews, plans, validation |
| `.claude/` | Skills (`/act-1` ... `/act-7`, `/ticket-to-pr`, artifact skills, `/tdd`, `/grilling`, `/retro`), agents, rules |
| `work/<id>/` | Artifacts of one ticket run by `/ticket-to-pr` |

## Build and test

Pick the preset for your machine and use it everywhere (also in `validation.md`):

| Machine | Configure | Build | Test |
|---|---|---|---|
| Windows, gcc/clang (MinGW) | `cmake --preset dev` | `cmake --build --preset dev` | `ctest --preset dev` |
| Windows, Visual Studio | `cmake --preset msvc` | `cmake --build --preset msvc` | `ctest --preset msvc` |

Without CMake: `build.cmd test` (picks `cl`, then `g++`, then `clang++`; output in `build\cmd\`). In PowerShell call it as `.\build.cmd test`.

Run the tool: `build/dev/fwpe.exe eval -c samples/fwpe.ini -k samples/packets.txt` (path depends on the preset). `fwpe` without arguments prints the commands.

## How we work here

- Work in acts. Each act ends with an artifact on disk; the next act starts in a fresh context and reads that artifact, not the chat history.
- Link, don't copy: an artifact links to the knowledge note, ADR or spec section it relies on instead of repeating it.
- Every claim about the code cites `file:line`. Mark what you did not check as unverified.
- Pass only if executed: a check counts as passed only when you ran the command and saw exit code 0. List everything else under *Not verified*.
- Smallest change that satisfies the test. No drive-by refactoring, no new dependencies, no network access.
- Mark gaps as `[NEEDS CLARIFICATION: question]` instead of guessing.
- Diagrams in mermaid; ASCII only as a fallback. In sequence diagrams never put `;` or `#` in message text (`;` ends the statement and breaks the parse); use a comma or a dash.
- New tests use `tests/tinytest.h` and are registered in `CMakeLists.txt` with `add_test`.

## Status updates

When asked for a status (incident, build, review), keep it short enough to scan and cover: component, exact error, time, impact, what was verified, what was not, who or what is next.

## Model routing

| Work | Model |
|---|---|
| Archeology, ADR, spec, spec review, diff review | Opus |
| Story plan, test plan, implementation, validation | Sonnet |
| Code search, build log summaries | Haiku via the `code-scout` agent |

Delegate wide searches and long build logs to `code-scout` and keep only its summary in the main context.

## Roles

| Role | Owns |
|---|---|
| Dev | spec, story plan, implementation |
| Architect / senior | ADR, review |
| Manual QA | manual part of the test plan, testability of the spec |
| Automation QA | automated part of the test plan, tests in act 6 |
| Security | risks in the ADR and the spec, gaps listed under *Not verified* |
| DevOps | build and test steps in validation |
| Everyone | gate 1 (spec) and gate 2 (validation and review): you decide on the evidence |

## Your own tickets

Use `/ticket-to-pr <ticket file or issue number>`. It runs one ticket through the same stages as the acts (archeology, spec, plans, implementation, validation, review, PR text) in `work/<id>/`, stops at gate 1 (spec) and gate 2 (review), and ends with `PR.md`. The acts `/act-1` ... `/act-7` are the guided version for EPIC-112 only.
