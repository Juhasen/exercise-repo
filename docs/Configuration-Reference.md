# fwpe Configuration Reference

> Exported from Confluence, space NETSEC, page "fwpe – Configuration".
> Last updated: 2014-01-27. Page status: **Approved**.

The configuration file uses INI syntax. Comments start with `;`.

| Section | Key | Default | Meaning |
|---|---|---|---|
| `[engine]` | `policy` | none | Policy file used when `-p` is not given. |
| `[engine]` | `workers` | 1 | Evaluation threads (1–16). |
| `[engine]` | `batch` | 64 | Packets per worker batch. |
| `[engine]` | `strict` | no | Stop reading the policy at the first bad line. |
| `[engine]` | `default_action` | deny | Action when no rule matches (`allow`, `deny`, `reject`). |
| `[cache]` | `cache_size` | 1024 | Number of decision cache entries; 0 disables the cache. |
| `[log]` | `level` | info | `error`, `warn`, `info`, `debug`. |
| `[log]` | `file` | stderr | Log file. |
| `[log]` | `matches` | no | Log every decision, not only rules with `log`. |
| `[groups]` | `file` | none | Address group file for `@group` references in rules. |

Unknown keys are reported as errors when the file is loaded.

Example:

```ini
[engine]
policy = /etc/fwpe/policy.txt
workers = 4

[cache]
cache_size = 4096

[log]
level = info
```
