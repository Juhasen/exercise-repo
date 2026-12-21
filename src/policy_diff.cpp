/*
 * policy_diff.cpp - compare two policy files
 *
 * Used by the change board before a policy goes live. Rules are
 * paired one-to-one: by name (k-th with k-th), then unnamed rules by
 * content, then leftover unnamed rules by priority and order.
 *
 * The rule table is a single global, so both files are loaded one
 * after the other and the first one is kept in a private copy.
 */
#include "policy_diff.h"
#include "globals.h"
#include "rule_parser.h"
#include "addr_spec.h"

#include <stdlib.h>
#include <string.h>

struct RuleSet {
    Rule* rules;
    int   count;
};

static int snapshot_rules(RuleSet* set)
{
    set->count = g_ruleCount;
    set->rules = NULL;
    if (g_ruleCount == 0) {
        return 1;
    }
    set->rules = (Rule*)malloc((size_t)g_ruleCount * sizeof(Rule));
    if (set->rules == NULL) {
        set_last_error("out of memory while copying %d rules", g_ruleCount);
        return 0;
    }
    memcpy(set->rules, g_rules, (size_t)g_ruleCount * sizeof(Rule));
    return 1;
}

static void free_rules(RuleSet* set)
{
    free(set->rules);
    set->rules = NULL;
    set->count = 0;
}

static int load_snapshot(const char* path, RuleSet* set)
{
    ParseResult pr;
    if (policy_load(path, &pr) < 0) {
        return 0;
    }
    if (pr.errors > 0) {
        set_last_error("%s: %d line(s) rejected", path, pr.errors);
        return 0;
    }
    return snapshot_rules(set);
}

static int same_match_part(const Rule* a, const Rule* b)
{
    return a->proto == b->proto &&
           addr_spec_equal(&a->src, &b->src) &&
           addr_spec_equal(&a->dst, &b->dst) &&
           a->sport.any == b->sport.any && a->sport.lo == b->sport.lo && a->sport.hi == b->sport.hi &&
           a->dport.any == b->dport.any && a->dport.lo == b->dport.lo && a->dport.hi == b->dport.hi;
}

static int same_rule(const Rule* a, const Rule* b)
{
    return same_match_part(a, b) &&
           a->action == b->action &&
           a->prio == b->prio &&
           (a->flags & (RF_LOG | RF_DISABLED)) == (b->flags & (RF_LOG | RF_DISABLED));
}

/*
 * Pairs every new rule with at most one old rule (each old rule once).
 * 1. named: k-th new rule named N with k-th old rule named N
 * 2. unnamed: first free unnamed old rule with the same content
 * 3. unnamed leftovers: first free unnamed old rule of the same priority
 * partner[i] is the old index or -1; seen[j] is set for paired old rules.
 */
static void pair_rules(const RuleSet* o, const RuleSet* n, int* partner, char* seen)
{
    int i;
    int j;
    int pass;
    for (i = 0; i < n->count; i++) {
        partner[i] = -1;
    }
    for (pass = 1; pass <= 3; pass++) {
        for (i = 0; i < n->count; i++) {
            const Rule* r = &n->rules[i];
            if (partner[i] >= 0 || (pass == 1) != (r->name[0] != '\0')) {
                continue;
            }
            for (j = 0; j < o->count; j++) {
                const Rule* q = &o->rules[j];
                if (seen[j]) {
                    continue;
                }
                if (pass == 1 ? strcmp(q->name, r->name) == 0 :
                    q->name[0] == '\0' && (pass == 2 ? same_rule(q, r) : q->prio == r->prio)) {
                    partner[i] = j;
                    seen[j] = 1;
                    break;
                }
            }
        }
    }
}

/*
 * Marks both rules of every pair of same-priority rules whose relative
 * order differs between the files. Rules with a different priority never
 * take part (their change is reported as changed).
 */
// ponytail: O(n^2), ceiling FW_MAX_RULES (4096); sort-based inversion count if it matters
static void mark_moved(const RuleSet* o, const RuleSet* n, const int* partner, char* moved)
{
    int p;
    int q;
    for (p = 0; p < n->count; p++) {
        if (partner[p] < 0 || o->rules[partner[p]].prio != n->rules[p].prio) {
            continue;
        }
        for (q = p + 1; q < n->count; q++) {
            if (partner[q] < 0 || o->rules[partner[q]].prio != n->rules[q].prio ||
                n->rules[q].prio != n->rules[p].prio) {
                continue;
            }
            if (partner[p] > partner[q]) {
                moved[p] = 1;
                moved[q] = 1;
            }
        }
    }
}

static void describe(FILE* out, char tag, const Rule* r)
{
    fprintf(out, "%c prio=%-5d %-6s %-5s %s:%d %s\n", tag, r->prio,
            action_name(r->action), proto_name(r->proto), r->file, r->line,
            r->name[0] ? r->name : "(unnamed)");
}

/*
 * Prints the differences and fills 'sum'. Returns 0 when both
 * policies are equal, 1 when they differ, -1 on a load error.
 * The rule table holds the NEW policy afterwards.
 */
int policy_diff(const char* oldPath, const char* newPath, FILE* out, DiffSummary* sum)
{
    RuleSet oldSet;
    RuleSet newSet;
    DiffSummary local;
    char* seen = NULL;
    int* partner = NULL;
    char* moved = NULL;
    int i;

    if (out == NULL) {
        out = stdout;
    }
    if (sum == NULL) {
        sum = &local;
    }
    memset(sum, 0, sizeof(*sum));
    oldSet.rules = NULL;
    newSet.rules = NULL;

    if (!load_snapshot(oldPath, &oldSet)) {
        return -1;
    }
    if (!load_snapshot(newPath, &newSet)) {
        free_rules(&oldSet);
        return -1;
    }
    if (oldSet.count > 0) {
        seen = (char*)calloc((size_t)oldSet.count, 1);
    }
    if (newSet.count > 0) {
        partner = (int*)malloc((size_t)newSet.count * sizeof(int));
        moved = (char*)calloc((size_t)newSet.count, 1);
    }
    if ((oldSet.count > 0 && seen == NULL) ||
        (newSet.count > 0 && (partner == NULL || moved == NULL))) {
        free(seen);
        free(partner);
        free(moved);
        free_rules(&oldSet);
        free_rules(&newSet);
        set_last_error("out of memory");
        return -1;
    }

    /* (a) pair */
    pair_rules(&oldSet, &newSet, partner, seen);
    /* (b) moved detection */
    mark_moved(&oldSet, &newSet, partner, moved);
    /* (c) print */
    for (i = 0; i < newSet.count; i++) {
        int j = partner[i];
        if (j < 0) {
            describe(out, '+', &newSet.rules[i]);
            sum->added++;
        } else if (!same_rule(&oldSet.rules[j], &newSet.rules[i])) {
            describe(out, '-', &oldSet.rules[j]);
            describe(out, '+', &newSet.rules[i]);
            sum->changed++;
        } else if (moved[i]) {
            fprintf(out, "~ %s moved from position %d to %d\n",
                    newSet.rules[i].name[0] ? newSet.rules[i].name : "(unnamed)", j, i);
            sum->moved++;
        } else {
            sum->unchanged++;
        }
    }
    for (i = 0; i < oldSet.count; i++) {
        if (!seen[i]) {
            describe(out, '-', &oldSet.rules[i]);
            sum->removed++;
        }
    }
    fprintf(out, "%d added, %d removed, %d changed, %d moved, %d unchanged\n",
            sum->added, sum->removed, sum->changed, sum->moved, sum->unchanged);

    free(seen);
    free(partner);
    free(moved);
    free_rules(&oldSet);
    free_rules(&newSet);
    return (sum->added || sum->removed || sum->changed || sum->moved) ? 1 : 0;
}
