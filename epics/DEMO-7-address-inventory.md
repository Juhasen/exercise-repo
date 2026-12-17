# DEMO-7: Address inventory export

| Field | Value |
|---|---|
| Requested by | Network inventory team |
| Priority | Medium |
| Component | fwpe |
| Size | Small |

## Business need

The network inventory team maintains the list of networks that our firewalls reference. Today they copy addresses from the policy files by hand and make mistakes with includes and masks. They want fwpe to export the addresses of every active rule in a fixed text format that their import tool reads.

## What we want

A function in `src/inventory.cpp` (declared in `src/inventory.h`):

```cpp
std::string rule_addresses(const Rule& r);
```

It returns the source and destination of a loaded rule as `"<source> -> <destination>"`, each in CIDR notation:

| Rule in the policy file | Expected result |
|---|---|
| `allow tcp from 10.1.2.0/24 to 192.168.0.5 port https` | `10.1.2.0/24 -> 192.168.0.5/32` |
| `deny any from any to 172.16.0.0/12` | `0.0.0.0/0 -> 172.16.0.0/12` |
| `allow udp from !10.0.0.0/8 to 192.168.30.53 port dns` | `!10.0.0.0/8 -> 192.168.30.53/32` |

The import tool rejects anything that is not exactly this format.

## Acceptance criteria

- `fwpe eval --inventory` also writes the export: one line per rule in the rule table.
- All three examples above give the expected result.
- No change to the policy language or to the rule table.
