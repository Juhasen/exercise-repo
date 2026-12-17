/*
 * rule_table.cpp - the active rule set
 *
 * The table lives in g_rules (see globals.cpp) and is kept ordered
 * by priority so the matcher can stop at the first hit.
 */
#include "rule_table.h"
#include "globals.h"
#include "matcher.h"
#include "ports.h"

#include <stdio.h>
#include <string.h>

static int s_nextSeq = 0;

void rule_init_defaults(Rule* r)
{
    if (r == NULL) {
        return;
    }
    memset(r, 0, sizeof(*r));
    r->prio = 100;
    r->action = ACT_DENY;
    r->proto = FW_PROTO_ANY;
    r->src.addr = 0;
    r->src.mask = 0;
    r->dst.addr = 0;
    r->dst.mask = 0;
    port_spec_any(&r->sport);
    port_spec_any(&r->dport);
    r->flags = RF_NONE;
}

/*
 * Inserts the rule behind every rule with the same or a better
 * priority. Returns the index or -1 when the table is full.
 */
int rule_table_add(const Rule* r)
{
    int pos;
    int i;

    if (r == NULL) {
        return -1;
    }
    if (g_ruleCount >= FW_MAX_RULES) {
        set_last_error("rule table full (%d rules)", FW_MAX_RULES);
        return -1;
    }
    pos = g_ruleCount;
    while (pos > 0 && g_rules[pos - 1].prio > r->prio) {
        pos--;
    }
    for (i = g_ruleCount; i > pos; i--) {
        g_rules[i] = g_rules[i - 1];
    }
    g_rules[pos] = *r;
    g_rules[pos].seq = s_nextSeq++;
    g_ruleCount++;
    return pos;
}

/*
 * Re-sorts the table after priorities were changed in place.
 * qsort() was too slow on the appliance CPU for big policies,
 * so this is a plain shell sort with the Ciura gap sequence.
 */
void rule_table_sort(void)
{
    static const int gaps[] = { 701, 301, 132, 57, 23, 10, 4, 1 };
    int g;
    int i;
    int j;

    for (g = 0; g < (int)(sizeof(gaps) / sizeof(gaps[0])); g++) {
        int gap = gaps[g];
        for (i = gap; i < g_ruleCount; i++) {
            Rule tmp = g_rules[i];
            for (j = i; j >= gap && g_rules[j - gap].prio >= tmp.prio; j -= gap) {
                g_rules[j] = g_rules[j - gap];
            }
            g_rules[j] = tmp;
        }
    }
}

/*
 * Final pass after a policy was read: converts the parsed values
 * into the form the matcher works with and drops leftovers of
 * half parsed rules.
 */
void rt_fixup(void)
{
    int i;
    int out = 0;

    for (i = 0; i < g_ruleCount; i++) {
        Rule* r = &g_rules[i];
        if (r->action < 0 || r->action >= ACT__COUNT) {
            continue;
        }
        if (!r->sport.any) {
            r->sport.hi++;
        }
        if (!r->dport.any) {
            r->dport.hi++;
        }
        if (out != i) {
            g_rules[out] = *r;
        }
        out++;
    }
    g_ruleCount = out;
    g_loaded = 1;
}

int rule_table_merge(const Rule* rules, int count)
{
    int i;
    int added = 0;
    if (rules == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (g_ruleCount >= FW_MAX_RULES) {
            set_last_error("rule table full while merging");
            break;
        }
        g_rules[g_ruleCount] = rules[i];
        g_rules[g_ruleCount].seq = s_nextSeq++;
        g_ruleCount++;
        added++;
    }
    rule_table_sort();
    return added;
}

int rule_table_find(const char* name)
{
    int i;
    if (name == NULL || *name == '\0') {
        return -1;
    }
    for (i = 0; i < g_ruleCount; i++) {
        if (strcmp(g_rules[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void rule_table_clear(void)
{
    globals_reset_rules();
    matcher_forget();
    s_nextSeq = 0;
}

int rule_table_count_enabled(void)
{
    int i;
    int n = 0;
    for (i = 0; i < g_ruleCount; i++) {
        if (!(g_rules[i].flags & RF_DISABLED)) {
            n++;
        }
    }
    return n;
}

int rule_table_disable(int idx)
{
    if (idx < 0 || idx >= g_ruleCount) {
        return 0;
    }
    g_rules[idx].flags |= RF_DISABLED;
    return 1;
}

static void lint_append(char* report, size_t cap, size_t* used, const char* fmt, int a, int b)
{
    int n;
    if (report == NULL || *used >= cap) {
        return;
    }
    n = snprintf(report + *used, cap - *used, fmt, a, b);
    if (n > 0) {
        *used += (size_t)n;
        if (*used > cap) {
            *used = cap;
        }
    }
}

static int rule_covers(const Rule* a, const Rule* b)
{
    if (a->proto != FW_PROTO_ANY && a->proto != b->proto) {
        return 0;
    }
    if (a->src.negate || a->dst.negate || b->src.negate || b->dst.negate) {
        return 0;
    }
    if ((a->src.mask & b->src.mask) != a->src.mask) {
        return 0;
    }
    if ((b->src.addr & a->src.mask) != a->src.addr) {
        return 0;
    }
    if ((a->dst.mask & b->dst.mask) != a->dst.mask) {
        return 0;
    }
    if ((b->dst.addr & a->dst.mask) != a->dst.addr) {
        return 0;
    }
    if (!a->dport.any) {
        if (b->dport.any) {
            return 0;
        }
        if (b->dport.lo < a->dport.lo || b->dport.hi > a->dport.hi) {
            return 0;
        }
    }
    if (!a->sport.any) {
        if (b->sport.any) {
            return 0;
        }
        if (b->sport.lo < a->sport.lo || b->sport.hi > a->sport.hi) {
            return 0;
        }
    }
    return 1;
}

/*
 * Reports rules that can never fire because an earlier rule
 * covers them, and duplicate names. Returns the warning count.
 */
int rule_table_lint(char* report, size_t cap)
{
    size_t used = 0;
    int warnings = 0;
    int i;
    int j;

    if (report != NULL && cap > 0) {
        report[0] = '\0';
    }
    for (i = 0; i < g_ruleCount; i++) {
        if (g_rules[i].flags & RF_DISABLED) {
            continue;
        }
        for (j = 0; j < i; j++) {
            if (g_rules[j].flags & RF_DISABLED) {
                continue;
            }
            if (rule_covers(&g_rules[j], &g_rules[i])) {
                lint_append(report, cap, &used, "rule %d is shadowed by rule %d\n", i, j);
                warnings++;
                break;
            }
        }
        if (g_rules[i].name[0] != '\0') {
            for (j = 0; j < i; j++) {
                if (strcmp(g_rules[i].name, g_rules[j].name) == 0) {
                    lint_append(report, cap, &used, "rule %d reuses the name of rule %d\n", i, j);
                    warnings++;
                    break;
                }
            }
        }
    }
    return warnings;
}
