# Glossary

Domain terms of fwpe and EPIC-112. Details and evidence: [knowledge/fwpe.md](knowledge/fwpe.md).

- **Policy**: text file of rules and directives, loaded by `policy_load` into the global rule table (`g_rules`).
- **Rule**: one policy line with action, protocol, addresses and ports; struct `Rule` (src/fwtypes.h:59).
- **Rule table**: the active, priority-sorted array of rules; `g_rules` / `g_ruleCount` (src/globals.cpp:13-14).
- **Rule index**: position of a rule in the sorted table, what logs show today as `#n`; `Decision.rule` (src/fwtypes.h:87).
- **Rule ID**: EPIC-112 term, the line number of a rule in its policy file; future `Decision.rule_id`, today only `Rule.line` (src/fwtypes.h:62).
- **Rule name**: optional free text `name=` attribute, not unique; `Rule.name` (src/fwtypes.h:70).
- **Priority**: `prio=` value, lower runs first, default 100; `Rule.prio` (src/fwtypes.h:60).
- **Sequence**: order in which a rule was added while loading; `Rule.seq` (src/fwtypes.h:61).
- **Include**: `include <file> [prio=n]` statement that reads another policy file; `handle_include`, flag `RF_FROM_INCLUDE` (src/rule_parser.cpp:105).
- **Default action**: action used when no rule matches; `g_config.default_action` (src/globals.h:10), set by `default <action>` or `engine.default_action`.
- **Action**: allow, deny, reject or log; `FwAction` (src/fwtypes.h:32).
- **Log rule**: rule with action `log`, writes a line and lets the scan continue; `ACT_LOG_ONLY` (src/fwtypes.h:36).
- **Decision**: result for one packet: action, rule index, cached flag; struct `Decision` (src/fwtypes.h:85).
- **Cache entry**: remembered decision per flow in the direct-mapped decision cache; `CacheEntry` (src/cache.cpp:14).
- **Packet**: one line of a text capture; struct `Packet` (src/fwtypes.h:74).
- **Worker**: evaluation thread of the pool; `worker_main` (src/eval_pool.cpp:25), count `g_config.workers`.
- **Reload**: EPIC-112 term, loading a new policy into a running evaluator; future `fwpe_reload`, no code exists today.
- **Audit log**: log line written per decision; `log_decision` (src/logger.cpp:135).
