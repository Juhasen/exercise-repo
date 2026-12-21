/*
 * matcher.cpp - packet evaluation
 *
 * Walks the rule table in order and stops at the first rule that
 * matches. "log" rules only write a log line and the scan goes on.
 */
#include "matcher.h"
#include "globals.h"
#include "cache.h"
#include "ip_util.h"
#include "logger.h"
#include "ports.h"
#include "strutil.h"

#include <string.h>

static int s_trace = 0;

void matcher_set_trace(int on)
{
    s_trace = on;
}

static void prepare_rule(Rule* r)
{
    r->src.addr = host_to_net(r->src.addr);
    r->src.mask = host_to_net(r->src.mask);
    r->dst.addr = host_to_net(r->dst.addr);
    r->dst.mask = host_to_net(r->dst.mask);
    if (r->proto == FW_PROTO_ICMP) {
        port_spec_any(&r->sport);
        port_spec_any(&r->dport);
    }
}

static int s_prepared = 0;

/*
 * Brings the rule table into the form rule_matches() expects. Cheap
 * when nothing changed. eval_pool_run() calls it before the workers
 * start.
 */
void matcher_prepare(void)
{
    int i;
    if (s_prepared) {
        return;
    }
    for (i = 0; i < g_ruleCount; i++) {
        prepare_rule(&g_rules[i]);
    }
    s_prepared = 1;
}

void matcher_forget(void)
{
    s_prepared = 0;
}

static int port_ok(const PortSpec* ps, ushort_t port)
{
    if (ps->any) {
        return 1;
    }
    return port >= ps->lo && port < ps->hi;
}

int rule_matches(const Rule* r, const Packet* p)
{
    if (r == NULL || p == NULL) {
        return 0;
    }
    if (r->flags & RF_DISABLED) {
        return 0;
    }
    if (r->proto != FW_PROTO_ANY && r->proto != p->proto) {
        return 0;
    }
    if (!addr_match(&r->src, p->src)) {
        return 0;
    }
    if (!addr_match(&r->dst, p->dst)) {
        return 0;
    }
    if (p->proto == FW_PROTO_TCP || p->proto == FW_PROTO_UDP) {
        if (!port_ok(&r->sport, p->sport)) {
            return 0;
        }
        if (!port_ok(&r->dport, p->dport)) {
            return 0;
        }
    } else if (!r->sport.any || !r->dport.any) {
        /* port rules never match port-less protocols */
        return 0;
    }
    return 1;
}

static void count_action(int action)
{
    switch (action) {
    case ACT_ALLOW:
        g_stats.allowed++;
        break;
    case ACT_DENY:
        g_stats.denied++;
        break;
    case ACT_REJECT:
        g_stats.rejected++;
        break;
    default:
        break;
    }
}

/* Fills rule_id and file from the rule at idx, or for the default action when idx < 0. */
static void set_origin(Decision* d, int idx)
{
    if (idx >= 0 && idx < g_ruleCount) {
        d->rule_id = g_rules[idx].line;
        str_copy(d->file, g_rules[idx].file, sizeof(d->file));
    } else {
        d->rule_id = -1;
        str_copy(d->file, g_loaded ? g_config.policy_file : "", sizeof(d->file));
    }
}

/*
 * Evaluates one packet. Returns 1 when a rule decided, 0 when the
 * default action applied.
 */
int evaluate_packet(const Packet* p, Decision* out)
{
    Decision d;
    int i;
    int found = 0;

    if (p == NULL) {
        return 0;
    }
    matcher_prepare();
    d.action = g_config.default_action;
    d.rule = -1;
    d.cached = 0;
    set_origin(&d, -1);

    g_stats.evaluated++;
    g_stats.bytes_total += p->bytes;

    if (g_loaded && g_config.cache_entries > 0 && cache_lookup(p, &d)) {
        if (d.rule >= 0 && d.rule < g_ruleCount) {
            g_stats.hits[d.rule]++;
            g_stats.bytes[d.rule] += p->bytes;
            found = 1;
        } else {
            g_stats.defaulted++;
        }
        set_origin(&d, d.rule);
        count_action(d.action);
        g_lastMatch = d.rule;
        if (g_config.log_matches) {
            log_decision(p, &d);
        }
        if (out != NULL) {
            *out = d;
        }
        return found;
    }

    for (i = 0; i < g_ruleCount; i++) {
        const Rule* r = &g_rules[i];
        if (!rule_matches(r, p)) {
            continue;
        }
        if (r->action == ACT_LOG_ONLY) {
            Decision ld;
            ld.action = ACT_LOG_ONLY;
            ld.rule = i;
            ld.cached = 0;
            set_origin(&ld, i);
            log_decision(p, &ld);
            g_stats.hits[i]++;
            continue;
        }
        d.action = r->action;
        d.rule = i;
        set_origin(&d, i);
        found = 1;
        g_stats.hits[i]++;
        g_stats.bytes[i] += p->bytes;
        if (r->flags & RF_LOG) {
            log_decision(p, &d);
        }
        break;
    }

    if (!found) {
        d.action = g_config.default_action;
        d.rule = -1;
        set_origin(&d, -1);
        g_stats.defaulted++;
    }
    count_action(d.action);
    g_lastMatch = d.rule;

    if (g_loaded && g_config.cache_entries > 0) {
        cache_store(p, &d);
    }
    if (g_config.log_matches && !(found && (g_rules[d.rule].flags & RF_LOG))) {
        log_decision(p, &d);
    }
    if (s_trace) {
        log_msg(LOG_DEBUG, "trace: packet decided by rule %d (%s)",
                d.rule, action_name(d.action));
    }
    if (out != NULL) {
        *out = d;
    }
    return found;
}

int evaluate_batch(const Packet* pkts, Decision* out, int count)
{
    int i;
    int decided = 0;
    if (pkts == NULL || count <= 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        decided += evaluate_packet(&pkts[i], out != NULL ? &out[i] : NULL);
    }
    return decided;
}

/*
 * Lists every rule that would match the packet, in table order,
 * ignoring the cache. Used by "fwpe eval --explain".
 */
int matcher_trace(const Packet* p, int* ruleIdx, int maxRules)
{
    int i;
    int n = 0;
    if (p == NULL) {
        return 0;
    }
    matcher_prepare();
    for (i = 0; i < g_ruleCount; i++) {
        if (rule_matches(&g_rules[i], p)) {
            if (ruleIdx != NULL && n < maxRules) {
                ruleIdx[n] = i;
            }
            n++;
        }
    }
    return n;
}
