/*
 * policy_diff.cpp - compare two policy files
 *
 * Used by the change board before a policy goes live. Rules are
 * paired by name; unnamed rules are paired by their position among
 * the unnamed rules of the same priority.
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

static int unnamed_rank(const RuleSet* set, int idx)
{
    int i;
    int rank = 0;
    for (i = 0; i < idx; i++) {
        if (set->rules[i].name[0] == '\0' && set->rules[i].prio == set->rules[idx].prio) {
            rank++;
        }
    }
    return rank;
}

static int find_partner(const RuleSet* in, const RuleSet* from, int idx)
{
    const Rule* r = &from->rules[idx];
    int i;
    int rank;
    if (r->name[0] != '\0') {
        for (i = 0; i < in->count; i++) {
            if (strcmp(in->rules[i].name, r->name) == 0) {
                return i;
            }
        }
        return -1;
    }
    rank = unnamed_rank(from, idx);
    for (i = 0; i < in->count; i++) {
        if (in->rules[i].name[0] == '\0' && in->rules[i].prio == r->prio) {
            if (rank == 0) {
                return i;
            }
            rank--;
        }
    }
    return -1;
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
        if (seen == NULL) {
            free_rules(&oldSet);
            free_rules(&newSet);
            set_last_error("out of memory");
            return -1;
        }
    }

    for (i = 0; i < newSet.count; i++) {
        int j = find_partner(&oldSet, &newSet, i);
        if (j < 0) {
            describe(out, '+', &newSet.rules[i]);
            sum->added++;
            continue;
        }
        seen[j] = 1;
        if (!same_rule(&oldSet.rules[j], &newSet.rules[i])) {
            describe(out, '-', &oldSet.rules[j]);
            describe(out, '+', &newSet.rules[i]);
            sum->changed++;
        } else if (j != i) {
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
    free_rules(&oldSet);
    free_rules(&newSet);
    return (sum->added || sum->removed || sum->changed || sum->moved) ? 1 : 0;
}
