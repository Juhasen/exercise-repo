/*
 * report.cpp - human readable views of the rule table
 *
 * "dump" is a debugging aid for the network team: it prints the
 * table exactly as the matcher sees it.
 */
#include "report.h"
#include "globals.h"
#include "rule_parser.h"
#include "rule_table.h"

#include <string.h>

static void flags_to_text(unsigned flags, char* buf, size_t cap)
{
    buf[0] = '\0';
    if (flags & RF_LOG) {
        strncat(buf, "log ", cap - strlen(buf) - 1);
    }
    if (flags & RF_DISABLED) {
        strncat(buf, "disabled ", cap - strlen(buf) - 1);
    }
    if (flags & RF_FROM_INCLUDE) {
        strncat(buf, "incl ", cap - strlen(buf) - 1);
    }
    if (buf[0] == '\0') {
        strncat(buf, "-", cap - 1);
    }
}

static void port_to_text(const PortSpec* ps, char* buf, size_t cap)
{
    if (ps->any) {
        snprintf(buf, cap, "any");
    } else if ((int)ps->hi - 1 == (int)ps->lo) {
        snprintf(buf, cap, "%u", (unsigned)ps->lo);
    } else {
        snprintf(buf, cap, "%u..%d", (unsigned)ps->lo, (int)ps->hi - 1);
    }
}

void report_dump_rules(FILE* out)
{
    int i;
    if (out == NULL) {
        out = stdout;
    }
    fprintf(out, "%-4s %-5s %-6s %-5s %-21s %-21s %-11s %-11s %-14s %s\n",
            "idx", "prio", "action", "proto", "src(raw)", "dst(raw)",
            "sport", "dport", "flags", "name / origin");
    for (i = 0; i < g_ruleCount; i++) {
        const Rule* r = &g_rules[i];
        char src[32];
        char dst[32];
        char sp[16];
        char dp[16];
        char fl[32];
        snprintf(src, sizeof(src), "%s0x%08x/0x%08x", r->src.negate ? "!" : "",
                 (unsigned)r->src.addr, (unsigned)r->src.mask);
        snprintf(dst, sizeof(dst), "%s0x%08x/0x%08x", r->dst.negate ? "!" : "",
                 (unsigned)r->dst.addr, (unsigned)r->dst.mask);
        port_to_text(&r->sport, sp, sizeof(sp));
        port_to_text(&r->dport, dp, sizeof(dp));
        flags_to_text(r->flags, fl, sizeof(fl));
        fprintf(out, "%-4d %-5d %-6s %-5s %-21s %-21s %-11s %-11s %-14s %s (%s:%d)\n",
                i, r->prio, action_name(r->action), proto_name(r->proto),
                src, dst, sp, dp, fl, r->name[0] ? r->name : "-", r->file, r->line);
    }
}

void report_summary(FILE* out)
{
    int perAction[ACT__COUNT];
    int tcp = 0;
    int udp = 0;
    int icmp = 0;
    int anyProto = 0;
    int other = 0;
    int incl = 0;
    int disabled = 0;
    int logged = 0;
    int i;

    if (out == NULL) {
        out = stdout;
    }
    memset(perAction, 0, sizeof(perAction));
    for (i = 0; i < g_ruleCount; i++) {
        const Rule* r = &g_rules[i];
        if (r->action >= 0 && r->action < ACT__COUNT) {
            perAction[r->action]++;
        }
        switch (r->proto) {
        case FW_PROTO_TCP:  tcp++; break;
        case FW_PROTO_UDP:  udp++; break;
        case FW_PROTO_ICMP: icmp++; break;
        case FW_PROTO_ANY:  anyProto++; break;
        default:            other++; break;
        }
        if (r->flags & RF_FROM_INCLUDE) {
            incl++;
        }
        if (r->flags & RF_DISABLED) {
            disabled++;
        }
        if (r->flags & RF_LOG) {
            logged++;
        }
    }
    fprintf(out, "policy           : %s\n", g_config.policy_file[0] ? g_config.policy_file : "(none)");
    fprintf(out, "rules            : %d (%d enabled, %d disabled)\n",
            g_ruleCount, rule_table_count_enabled(), disabled);
    fprintf(out, "from includes    : %d\n", incl);
    fprintf(out, "with logging     : %d\n", logged);
    for (i = 0; i < ACT__COUNT; i++) {
        fprintf(out, "action %-9s : %d\n", action_name(i), perAction[i]);
    }
    fprintf(out, "protocols        : tcp %d, udp %d, icmp %d, any %d, other %d\n",
            tcp, udp, icmp, anyProto, other);
    fprintf(out, "default action   : %s\n", action_name(g_config.default_action));
}

int report_lint(FILE* out)
{
    char buf[8192];
    int warnings;
    if (out == NULL) {
        out = stdout;
    }
    warnings = rule_table_lint(buf, sizeof(buf));
    if (warnings == 0) {
        fprintf(out, "no findings\n");
    } else {
        fputs(buf, out);
        fprintf(out, "%d finding(s)\n", warnings);
    }
    return warnings;
}
