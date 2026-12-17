# fwpe Architecture Overview

> Exported from Confluence, space NETSEC, page "fwpe – Architecture".
> Last updated: 2013-11-02. Page status: **Draft** (review pending since 2013).

## Purpose

fwpe (Firewall Policy Evaluator) decides for every packet whether it is allowed, denied or rejected according to the site policy. It runs on the edge appliances and, in replay mode, on the analysis boxes that evaluate captured traffic.

## Components

```
              +------------------+
 policy.txt ->|   Policy reader  |---+
              +------------------+   |      +--------------+
                                     +----->|  Rule table  |
              +------------------+   |      +--------------+
 fwpe.ini --->|  Config reader   |---+             |
              +------------------+                 v
                                           +--------------+      +---------+
 packets ------------------------------->  |   Matcher    |----->|  Cache  |
                                           +--------------+      +---------+
                                                  |
                                     +------------+-----------+
                                     v                        v
                                +---------+             +-----------+
                                |  Stats  |             |  Logger   |
                                +---------+             +-----------+
```

| Component | Source | Notes |
|---|---|---|
| Policy reader | `rule_parser.cpp` | Builds the rule table in file order. |
| Rule table | `rule_table.cpp` | Fixed size table, 4096 rules. |
| Matcher | `matcher.cpp` | First match wins. |
| Decision cache | `cache.cpp` | Remembers decisions per flow. Cleared on every policy reload. |
| Stats | `stats.cpp` | Counters per rule and per action. |
| Logger | `logger.cpp` | Log lines with the rule ID (line number). |
| Worker pool | `eval_pool.cpp` | Parallel evaluation in replay mode. |

## Concurrency

The evaluator is **thread-safe**. The rule table is read-only during evaluation and all counters are updated atomically, so any number of worker threads can call the matcher concurrently. The worker count is set with `workers` in the configuration file.

## Data representation

Addresses are kept as 32-bit integers. Ports are kept as 16-bit integers. All counters are 64-bit so they never wrap in practice.

## Known limitations

- IPv6 is not supported.
- No stateful inspection (the `RF_STATEFUL` flag is reserved).
