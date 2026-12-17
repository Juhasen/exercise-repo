# EPIC-112: Policy hot reload with stable rule IDs

| Field | Value |
|---|---|
| Requested by | Compliance office and edge operations |
| Priority | High (audit finding AUD-2026-031, due before the Q2 audit) |
| Component | fwpe |
| Status | Ready for analysis |

## Business need

**Compliance.** The 2026 audit found that our firewall decision logs cannot be traced back to the policy that produced them. An auditor picked ten log lines and could not find the rule behind any of them in the version-controlled policy. Every decision in the audit log must cite the rule that produced it, with an ID that the auditor can look up in the policy file that was active at that moment.

**Operations.** Policy changes today need a restart of the evaluator. A restart drops the evaluations in flight and, on the replay boxes, forces a full re-run of captures that take hours. Operations want to load a new policy while the evaluator keeps running.

## What we want

1. Load a new policy into a running evaluator without a restart.
2. A failed load (syntax error, missing include) must leave the running policy untouched.
3. Every decision written to the audit log carries a stable rule ID.
4. Evaluation results must not depend on whether the evaluator was started with a policy or received it through a reload.

## Interface agreed with the platform team

The service wrapper (owned by the platform team, not part of this repository) will call:

```cpp
// src/fwpe_api.h (new)
bool fwpe_reload(const char* policyPath, std::string* error);
```

- Returns `true` when the new policy is active, `false` otherwise; `*error` then holds a readable reason.
- May be called from a thread other than the evaluation threads, while evaluations are running.

The `Decision` structure gets a new field:

```cpp
int rule_id;   // line number of the matched rule in its policy file, -1 for the default action
```

## Acceptance criteria (epic level)

- An evaluation that runs during a reload uses either the old or the new policy, never a mix of both.
- After a reload, no decision is based on the previous policy.
- The audit log line contains `rule_id=<n>` and the policy file name.
- The same policy file gives the same decisions whether it was loaded at start or by a reload.
- Behaviour is identical on the MinGW and MSVC builds.

## Out of scope

- Reload triggered by a signal or a file watcher (the service wrapper decides when to call `fwpe_reload`).
- IPv6.
- Changing the policy language.

## Notes from the kick-off

- "The Confluence pages describe a SIGHUP reload. Nobody remembers it working." (operations)
- "Rule IDs must survive a reload if the rule did not change. Auditors compare logs across days." (compliance)
- "Replay boxes run with 8 workers." (operations)
