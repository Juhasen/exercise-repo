/*
 * stats.cpp - evaluation counters
 *
 * Counters are plain globals (see globals.h) so that the probe
 * tools can read them from a core dump.
 */
#include "stats.h"
#include "globals.h"
#include "cache.h"
#include "logger.h"

#include <stdio.h>
#include <string.h>

void stats_format_bytes(ulong_t bytes, char* buf, int cap)
{
    static const char* units[] = { "B", "KiB", "MiB", "GiB", "TiB" };
    double v = (double)bytes;
    int u = 0;
    if (buf == NULL || cap <= 0) {
        return;
    }
    while (v >= 1024.0 && u < 4) {
        v /= 1024.0;
        u++;
    }
    if (u == 0) {
        snprintf(buf, (size_t)cap, "%lu %s", (unsigned long)bytes, units[u]);
    } else {
        snprintf(buf, (size_t)cap, "%.1f %s", v, units[u]);
    }
}

double stats_rule_share(int idx)
{
    if (idx < 0 || idx >= g_ruleCount || g_stats.evaluated == 0) {
        return 0.0;
    }
    return 100.0 * (double)g_stats.hits[idx] / (double)g_stats.evaluated;
}

/* selection of the busiest rules, highest first */
int stats_top_rules(int* idx, int maxCount)
{
    int n = 0;
    int i;
    int j;

    if (idx == NULL || maxCount <= 0) {
        return 0;
    }
    for (i = 0; i < g_ruleCount; i++) {
        if (g_stats.hits[i] == 0) {
            continue;
        }
        if (n < maxCount) {
            idx[n++] = i;
        } else if (g_stats.hits[i] > g_stats.hits[idx[n - 1]]) {
            idx[n - 1] = i;
        } else {
            continue;
        }
        for (j = n - 1; j > 0 && g_stats.hits[idx[j]] > g_stats.hits[idx[j - 1]]; j--) {
            int t = idx[j];
            idx[j] = idx[j - 1];
            idx[j - 1] = t;
        }
    }
    return n;
}

int stats_unused_rules(int* idx, int maxCount)
{
    int n = 0;
    int i;
    for (i = 0; i < g_ruleCount; i++) {
        if (g_stats.hits[i] != 0 || (g_rules[i].flags & RF_DISABLED)) {
            continue;
        }
        if (idx != NULL && n < maxCount) {
            idx[n] = i;
        }
        n++;
    }
    return n;
}

void stats_print(FILE* out)
{
    char bytes[32];
    int top[10];
    int n;
    int i;

    if (out == NULL) {
        out = stdout;
    }
    stats_format_bytes(g_stats.bytes_total, bytes, sizeof(bytes));
    fprintf(out, "packets evaluated : %lu\n", (unsigned long)g_stats.evaluated);
    fprintf(out, "  allowed         : %lu\n", (unsigned long)g_stats.allowed);
    fprintf(out, "  denied          : %lu\n", (unsigned long)g_stats.denied);
    fprintf(out, "  rejected        : %lu\n", (unsigned long)g_stats.rejected);
    fprintf(out, "  default action  : %lu\n", (unsigned long)g_stats.defaulted);
    fprintf(out, "bytes             : %s\n", bytes);
    if (cache_size() > 0) {
        fprintf(out, "cache             : %d/%d slots, %lu hits, %lu misses\n",
                cache_used(), cache_size(),
                (unsigned long)g_stats.cache_hits, (unsigned long)g_stats.cache_misses);
    } else {
        fprintf(out, "cache             : off\n");
    }
    n = stats_top_rules(top, 10);
    if (n > 0) {
        fprintf(out, "busiest rules:\n");
        for (i = 0; i < n; i++) {
            stats_format_bytes(g_stats.bytes[top[i]], bytes, sizeof(bytes));
            fprintf(out, "  %-24s %8lu hits %6.2f%%  %s\n",
                    rule_label(top[i]), (unsigned long)g_stats.hits[top[i]],
                    stats_rule_share(top[i]), bytes);
        }
    }
    n = stats_unused_rules(NULL, 0);
    fprintf(out, "rules never hit   : %d of %d\n", n, g_ruleCount);
}

int stats_save(const char* path)
{
    FILE* f;
    int i;
    if (path == NULL) {
        return 0;
    }
    f = fopen(path, "w");
    if (f == NULL) {
        set_last_error("cannot write stats file '%s'", path);
        return 0;
    }
    fprintf(f, "rule,line,name,hits,bytes\n");
    for (i = 0; i < g_ruleCount; i++) {
        fprintf(f, "%d,%d,%s,%lu,%lu\n", i, g_rules[i].line, g_rules[i].name,
                (unsigned long)g_stats.hits[i], (unsigned long)g_stats.bytes[i]);
    }
    fclose(f);
    return 1;
}
