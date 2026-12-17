/*
 * globals.cpp - definitions of the process wide state
 *
 * Everything lives here so the probe tools can link against
 * a single object file. Do not add statics to other modules.
 */
#include "globals.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

Rule     g_rules[FW_MAX_RULES];
int      g_ruleCount = 0;
int      g_loaded = 0;
FwConfig g_config;
FwStats  g_stats;
int      g_lastMatch = -1;
int      g_verbose = 0;
char     g_lastError[256];

static const char* s_actionNames[ACT__COUNT] = {
    "allow",
    "deny",
    "reject",
    "log"
};

void globals_init(void)
{
    memset(&g_config, 0, sizeof(g_config));
    g_config.cache_entries = 1024;
    g_config.log_level = 2;
    g_config.workers = 1;
    g_config.batch_size = 64;
    g_config.strict_parse = 0;
    g_config.log_matches = 0;
    strcpy(g_config.log_file, "");
    strcpy(g_config.policy_file, "");
    strcpy(g_config.config_file, "");

    globals_reset_rules();
    globals_reset_stats();
    g_lastMatch = -1;
    g_lastError[0] = '\0';
}

void globals_reset_rules(void)
{
    memset(g_rules, 0, sizeof(g_rules));
    g_ruleCount = 0;
    g_loaded = 0;
}

void globals_reset_stats(void)
{
    memset(&g_stats, 0, sizeof(g_stats));
}

void set_last_error(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_lastError, sizeof(g_lastError), fmt, ap);
    va_end(ap);
    if (g_verbose) {
        fprintf(stderr, "fwpe: %s\n", g_lastError);
    }
}

const char* action_name(int action)
{
    if (action < 0 || action >= ACT__COUNT) {
        return "?";
    }
    return s_actionNames[action];
}

int action_from_name(const char* s)
{
    int i;
    if (s == NULL) {
        return -1;
    }
    for (i = 0; i < ACT__COUNT; i++) {
        if (strcmp(s, s_actionNames[i]) == 0) {
            return i;
        }
    }
    /* accepted spellings from the 1.x policy files */
    if (strcmp(s, "permit") == 0 || strcmp(s, "pass") == 0) {
        return ACT_ALLOW;
    }
    if (strcmp(s, "drop") == 0 || strcmp(s, "block") == 0) {
        return ACT_DENY;
    }
    return -1;
}
