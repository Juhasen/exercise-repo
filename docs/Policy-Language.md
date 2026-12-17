# Policy Language (fwpe 2.x)

> Exported from Confluence, space NETSEC, page "fwpe – Policy Language".
> Last updated: 2014-03-18 by the edge platform team. Page status: **Approved**.

## Overview

A policy file is a plain text file with one statement per line. Lines starting with `#` are comments. The evaluator reads the file from top to bottom and builds the rule table.

## Rule evaluation order

Rules are evaluated **from the top of the file to the bottom. The first rule that matches a packet decides.** Rule order in the file is therefore the only thing that matters; keep specific rules above generic ones.

The optional `prio=` attribute is kept for compatibility with the 1.x policy files and has no effect on evaluation order.

## Statements

### Rules

```
<action> [<proto>] from <address> [port <ports>] to <address> [port <ports>] [log] [name=<id>]
```

| Element | Values |
|---|---|
| action | `allow`, `deny`, `reject`, `log` (1.x spellings `permit`, `pass`, `drop`, `block` are accepted) |
| proto | `tcp`, `udp`, `icmp`, `any` or an IANA protocol number; default `any` |
| address | `any`, `a.b.c.d`, `a.b.c.d/len`, `a.b.c.d/mask`, `!<address>` for negation, or `@<group>` for an address group (see below) |
| ports | `any`, a number, a service name (`ssh`, `https`, ...) or a range `<low>:<high>` |
| log | write a log line when the rule decides |
| name | free text identifier shown in the logs |

Example:

```
allow tcp from 10.10.0.0/16 to 192.168.10.0/24 port 22 log name=admin-ssh
deny udp from any to any port 137:139 name=netbios
```

### `log` rules

A rule with the action `log` writes a log line and the evaluation continues with the next rule.

### Address groups

Address groups are defined in a group file (see Configuration Reference, key `groups.file`) and referenced as `@name`:

```
allow tcp from @admins to 192.168.10.0/24 port ssh
```

### Includes

```
include <file>
```

The included file is read in place, as if its lines were written at the position of the `include` statement. Paths are relative to the including file.

### Default action

When no rule matches, the packet is **denied**. There is no way to change this from a policy file; operators who need a different default set it in the configuration file.

## Rule identifiers

Every log line and every report identifies a rule by its **rule ID, which is the line number of the rule in the policy file**. Auditors use this ID to find the rule in the version-controlled policy. Named rules additionally show their name.

## Changing a policy in production

See the Operations Runbook. Policies are reloaded without a restart by sending `SIGHUP` to the evaluator process.
