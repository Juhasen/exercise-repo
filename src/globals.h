/*
 * globals.h - process wide state of the evaluator
 */
#ifndef FWPE_GLOBALS_H
#define FWPE_GLOBALS_H

#include "fwtypes.h"

struct FwConfig {
    int   default_action;           /* FwAction used when no rule matches */
    int   cache_entries;            /* 0 disables the decision cache */
    int   log_level;                /* see logger.h */
    int   workers;                  /* evaluation threads */
    int   batch_size;               /* packets per worker batch */
    int   strict_parse;             /* 1: abort on the first bad rule */
    int   log_matches;              /* log every decision, not only RF_LOG rules */
    char  log_file[FW_MAX_PATH];
    char  policy_file[FW_MAX_PATH];
    char  config_file[FW_MAX_PATH];
};

struct FwStats {
    ulong_t evaluated;
    ulong_t allowed;
    ulong_t denied;
    ulong_t rejected;
    ulong_t defaulted;
    ulong_t cache_hits;
    ulong_t cache_misses;
    ulong_t bytes_total;
    ulong_t hits[FW_MAX_RULES];
    ulong_t bytes[FW_MAX_RULES];
};

extern Rule     g_rules[FW_MAX_RULES];
extern int      g_ruleCount;
extern int      g_loaded;
extern FwConfig g_config;
extern FwStats  g_stats;
extern int      g_lastMatch;
extern int      g_verbose;
extern char     g_lastError[256];

void globals_init(void);
void globals_reset_rules(void);
void globals_reset_stats(void);
void set_last_error(const char* fmt, ...);
const char* action_name(int action);
int action_from_name(const char* s);

#endif /* FWPE_GLOBALS_H */
