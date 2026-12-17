# fwpe Operations Runbook

> Exported from Confluence, space NETSEC, page "fwpe – Runbook".
> Last updated: 2015-06-09 by the on-call rotation. Page status: **Approved**.

## Start

```
fwpe eval -c /etc/fwpe/fwpe.ini -k <capture>
```

On the appliances the evaluator runs as a service; in replay mode it is started by hand.

## Policy change

1. Get the change approved by the policy review board.
2. Run `fwpe lint -p <new policy>` and fix every finding.
3. Run `fwpe diff -p <old> -n <new>` and attach the output to the change ticket.
4. Copy the new policy to `/etc/fwpe/policy.txt`.
5. Reload: `kill -HUP $(pidof fwpe)`. The evaluator re-reads the policy, swaps the rule table atomically and clears the decision cache. Running evaluations are not interrupted.
6. Check the log for `policy reloaded, N rules`.

If the new policy has a syntax error, the reload is refused and the old policy stays active.

## Investigating a decision

- `fwpe eval -p <policy> -k <capture> --explain` lists every rule that matches each packet.
- The rule ID in the log is the line number in the policy file (see Policy Language).
- `fwpe dump -p <policy>` prints the rule table.

## Statistics

`fwpe stats -p <policy> -k <capture> -o counters.csv` writes the hit counters per rule. Counters are 64-bit.

## Logs

Log lines have the format:

```
<date> <time> <LEVEL> decision=<action> rule=<rule ID> <packet>
```

## Escalation

Edge platform team, queue NETSEC-EDGE.
