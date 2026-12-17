/*
 * main.cpp - fwpe command line tool
 *
 *   fwpe eval   -p <policy> -k <packets> [-c <ini>] [-w <workers>] [--explain] [-q]
 *   fwpe lint   -p <policy> [-c <ini>]
 *   fwpe dump   -p <policy> [-c <ini>]
 *   fwpe stats  -p <policy> -k <packets> [-c <ini>] [-o <csv>]
 *   fwpe config -c <ini>
 *   fwpe diff   -p <old policy> -n <new policy>
 *   fwpe groups -g <group file>
 *   fwpe version
 */
#include "globals.h"
#include "cache.h"
#include "config.h"
#include "eval_pool.h"
#include "groups.h"
#include "logger.h"
#include "matcher.h"
#include "packet_io.h"
#include "policy_diff.h"
#include "report.h"
#include "rule_parser.h"
#include "stats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FWPE_VERSION "2.7.3-legacy"

struct CliOptions {
    const char* command;
    const char* policy;
    const char* packets;
    const char* config;
    const char* csv;
    const char* newPolicy;
    const char* groups;
    int         workers;
    int         explain;
    int         quiet;
    int         verbose;
};

static void usage(void)
{
    fprintf(stderr,
            "usage: fwpe <command> [options]\n"
            "\n"
            "commands:\n"
            "  eval     evaluate a packet capture against a policy\n"
            "  lint     check a policy for shadowed rules\n"
            "  dump     print the rule table as the matcher sees it\n"
            "  stats    evaluate and print counters\n"
            "  config   print the effective configuration\n"
            "  diff     compare two policies (-p old, -n new)\n"
            "  groups   check an address group file (-g)\n"
            "  version  print the version\n"
            "\n"
            "options:\n"
            "  -p <file>   policy file\n"
            "  -k <file>   packet capture (text form)\n"
            "  -c <file>   configuration (fwpe.ini)\n"
            "  -w <n>      worker threads (overrides engine.workers)\n"
            "  -o <file>   write per-rule counters as CSV (stats)\n"
            "  -n <file>   new policy (diff)\n"
            "  -g <file>   address group file (groups)\n"
            "  --explain   list every matching rule per packet (eval)\n"
            "  -q          print only the summary (eval)\n"
            "  -v          verbose diagnostics on stderr\n");
}

static int parse_args(int argc, char** argv, CliOptions* o)
{
    int i;
    memset(o, 0, sizeof(*o));
    o->workers = -1;
    if (argc < 2) {
        return 0;
    }
    o->command = argv[1];
    for (i = 2; i < argc; i++) {
        const char* a = argv[i];
        const char* next = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (strcmp(a, "-p") == 0 && next != NULL) {
            o->policy = next;
            i++;
        } else if (strcmp(a, "-k") == 0 && next != NULL) {
            o->packets = next;
            i++;
        } else if (strcmp(a, "-c") == 0 && next != NULL) {
            o->config = next;
            i++;
        } else if (strcmp(a, "-o") == 0 && next != NULL) {
            o->csv = next;
            i++;
        } else if (strcmp(a, "-n") == 0 && next != NULL) {
            o->newPolicy = next;
            i++;
        } else if (strcmp(a, "-g") == 0 && next != NULL) {
            o->groups = next;
            i++;
        } else if (strcmp(a, "-w") == 0 && next != NULL) {
            o->workers = atoi(next);
            if (o->workers < 1 || o->workers > FW_MAX_WORKERS) {
                fprintf(stderr, "fwpe: -w must be between 1 and %d\n", FW_MAX_WORKERS);
                return 0;
            }
            i++;
        } else if (strcmp(a, "--explain") == 0) {
            o->explain = 1;
        } else if (strcmp(a, "-q") == 0) {
            o->quiet = 1;
        } else if (strcmp(a, "-v") == 0) {
            o->verbose = 1;
        } else {
            fprintf(stderr, "fwpe: unknown or incomplete option '%s'\n", a);
            return 0;
        }
    }
    return 1;
}

static int load_environment(const CliOptions* o, int needPolicy)
{
    ParseResult pr;

    if (!config_load(o->config)) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        return 0;
    }
    if (o->workers > 0) {
        g_config.workers = o->workers;
    }
    if (!needPolicy) {
        return 1;
    }
    if (o->policy == NULL && g_config.policy_file[0] == '\0') {
        fprintf(stderr, "fwpe: no policy file (-p or engine.policy)\n");
        return 0;
    }
    if (policy_load(o->policy != NULL ? o->policy : g_config.policy_file, &pr) < 0) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        return 0;
    }
    if (pr.errors > 0) {
        fprintf(stderr, "fwpe: %d policy line(s) rejected, first at line %d: %s\n",
                pr.errors, pr.firstErrorLine, g_lastError);
    }
    if (pr.warnings > 0 && o->verbose) {
        fprintf(stderr, "fwpe: %d policy warning(s)\n", pr.warnings);
    }
    log_msg(LOG_DEBUG, "loaded %d rules (%d includes)", pr.rules, pr.includes);
    return 1;
}

static int load_packets(const CliOptions* o, PacketList* pl)
{
    if (o->packets == NULL) {
        fprintf(stderr, "fwpe: no packet file (-k)\n");
        return 0;
    }
    packet_list_init(pl);
    if (packets_load(o->packets, pl) < 0) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        return 0;
    }
    if (pl->badLines > 0) {
        fprintf(stderr, "fwpe: skipped %d bad packet line(s)\n", pl->badLines);
    }
    return 1;
}

static int cmd_eval(const CliOptions* o)
{
    PacketList pl;
    Decision* out;
    EvalSummary sum;
    int i;

    if (!load_environment(o, 1) || !load_packets(o, &pl)) {
        return 2;
    }
    out = (Decision*)calloc((size_t)(pl.count > 0 ? pl.count : 1), sizeof(Decision));
    if (out == NULL) {
        fprintf(stderr, "fwpe: out of memory\n");
        packet_list_free(&pl);
        return 2;
    }
    eval_pool_run(&pl, out, g_config.workers, &sum);

    if (!o->quiet) {
        for (i = 0; i < pl.count; i++) {
            printf("%-6s %-24s %s\n", decision_str(&out[i]), rule_label(out[i].rule),
                   format_packet(&pl.items[i]).c_str());
            if (o->explain) {
                int idx[16];
                int n = matcher_trace(&pl.items[i], idx, 16);
                int j;
                for (j = 0; j < n && j < 16; j++) {
                    printf("         matches %s (line %d)\n", rule_label(idx[j]), g_rules[idx[j]].line);
                }
            }
        }
    }
    printf("%d packet(s), %d decided by a rule, %d by the default action, %d worker(s), %.3f s\n",
           sum.packets, sum.decided, sum.packets - sum.decided, sum.workers, sum.seconds);
    if (g_lastMatch >= 0) {
        printf("last decision by rule %s\n", rule_label(g_lastMatch));
    }
    free(out);
    packet_list_free(&pl);
    return 0;
}

static int cmd_stats(const CliOptions* o)
{
    PacketList pl;
    EvalSummary sum;

    if (!load_environment(o, 1) || !load_packets(o, &pl)) {
        return 2;
    }
    globals_reset_stats();
    eval_pool_run(&pl, NULL, g_config.workers, &sum);
    stats_print(stdout);
    if (o->csv != NULL && !stats_save(o->csv)) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        packet_list_free(&pl);
        return 2;
    }
    packet_list_free(&pl);
    return 0;
}

static int cmd_lint(const CliOptions* o)
{
    if (!load_environment(o, 1)) {
        return 2;
    }
    report_summary(stdout);
    return report_lint(stdout) > 0 ? 1 : 0;
}

static int cmd_dump(const CliOptions* o)
{
    if (!load_environment(o, 1)) {
        return 2;
    }
    report_dump_rules(stdout);
    return 0;
}

static int cmd_config(const CliOptions* o)
{
    if (!load_environment(o, 0)) {
        return 2;
    }
    config_dump();
    return 0;
}

static int cmd_diff(const CliOptions* o)
{
    DiffSummary sum;
    int rc;
    if (o->policy == NULL || o->newPolicy == NULL) {
        fprintf(stderr, "fwpe: diff needs -p <old> and -n <new>\n");
        return 2;
    }
    if (!load_environment(o, 0)) {
        return 2;
    }
    rc = policy_diff(o->policy, o->newPolicy, stdout, &sum);
    if (rc < 0) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        return 2;
    }
    return rc;
}

static int cmd_groups(const CliOptions* o)
{
    int n;
    if (o->groups == NULL) {
        fprintf(stderr, "fwpe: groups needs -g <file>\n");
        return 2;
    }
    n = groups_load(o->groups);
    if (n < 0) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
        return 1;
    }
    groups_dump(stdout);
    printf("%d group(s)\n", n);
    return 0;
}

int main(int argc, char** argv)
{
    CliOptions o;
    int rc;

    globals_init();
    if (!parse_args(argc, argv, &o)) {
        usage();
        return 2;
    }
    g_verbose = o.verbose;

    if (strcmp(o.command, "version") == 0) {
        printf("fwpe %s\n", FWPE_VERSION);
        return 0;
    }
    if (strcmp(o.command, "eval") == 0) {
        rc = cmd_eval(&o);
    } else if (strcmp(o.command, "stats") == 0) {
        rc = cmd_stats(&o);
    } else if (strcmp(o.command, "lint") == 0) {
        rc = cmd_lint(&o);
    } else if (strcmp(o.command, "dump") == 0) {
        rc = cmd_dump(&o);
    } else if (strcmp(o.command, "config") == 0) {
        rc = cmd_config(&o);
    } else if (strcmp(o.command, "diff") == 0) {
        rc = cmd_diff(&o);
    } else if (strcmp(o.command, "groups") == 0) {
        rc = cmd_groups(&o);
    } else {
        usage();
        rc = 2;
    }
    cache_free();
    log_close();
    return rc;
}
