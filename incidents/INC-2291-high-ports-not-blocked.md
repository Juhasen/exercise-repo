# INC-2291: High ports not blocked after policy update

| Field | Value |
|---|---|
| Severity | P2 (security) |
| Detected | 2026-11-03 09:40 by the SOC (beaconing alert) |
| Site | KRK-1 edge |
| Status | Open, root cause unknown |
| Files | `incidents/INC-2291/policy-2026-11-02.txt`, `incidents/INC-2291/capture-2026-11-03.txt` |

## Summary

Change CHG-8812 (2026-11-02) added a rule that blocks outbound TCP connections from the internal networks to ports 1024-65535. On 2026-11-03 the SOC saw a host in 10.4.7.0/24 beaconing to 185.220.101.4 on port 4444. The connection was allowed. The replay of the capture on the analysis box shows the same result.

## Timeline

| Time (UTC) | Event |
|---|---|
| 2026-11-02 18:05 | CHG-8812 deployed, policy lint clean, evaluator restarted |
| 2026-11-03 09:12 | First beacon from 10.4.7.21 to 185.220.101.4:4444 |
| 2026-11-03 09:40 | SOC alert, ticket opened |
| 2026-11-03 10:15 | On-call replays the capture: `fwpe eval -p policy-2026-11-02.txt -k capture-2026-11-03.txt` |
| 2026-11-03 10:30 | Replay shows `allow` for the beacon. On-call suspects the decision cache and restarts the evaluator with `[cache] entries = 0`. No change. |
| 2026-11-03 11:00 | Workaround: host 10.4.7.21 isolated at the switch. Rule still ineffective. |

## Observations

- The replay shows the beacon allowed by `outbound-tcp`, not denied by `block-high-ports`.
- `fwpe lint` reports no findings for the new policy.
- The SSH rule with `log` in the same policy writes log lines as expected; `block-high-ports` never logs.
- A test rule `deny tcp from 10.0.0.0/8 to any port 4000-5000` blocks port 4444 as expected.

## Questions for the investigation

1. Why does `block-high-ports` not match?
2. Which other policies in production are affected?
3. Which regression test would have caught this before CHG-8812?
