/*
 * config.cpp - fwpe.ini reader
 *
 *   [section]
 *   key = value      ; comment
 *
 * Keys are addressed as "section.key". Unknown keys are kept for
 * forward compatibility with newer appliance images.
 */
#include "config.h"
#include "globals.h"
#include "cache.h"
#include "logger.h"
#include "strutil.h"

#include <stdio.h>
#include <string.h>

#define CFG_MAX_UNKNOWN 32

static char s_section[64];
static char s_unknown[CFG_MAX_UNKNOWN][96];
static int  s_unknownCount = 0;

static int set_int(const char* value, int* out, int lo, int hi)
{
    int v = 0;
    if (!str_to_int(value, &v) || v < lo || v > hi) {
        return 0;
    }
    *out = v;
    return 1;
}

static int set_bool(const char* value, int* out)
{
    if (str_ieq(value, "1") || str_ieq(value, "yes") || str_ieq(value, "true") || str_ieq(value, "on")) {
        *out = 1;
        return 1;
    }
    if (str_ieq(value, "0") || str_ieq(value, "no") || str_ieq(value, "false") || str_ieq(value, "off")) {
        *out = 0;
        return 1;
    }
    return 0;
}

static void remember_unknown(const char* key)
{
    if (s_unknownCount < CFG_MAX_UNKNOWN) {
        str_copy(s_unknown[s_unknownCount], key, sizeof(s_unknown[0]));
        s_unknownCount++;
    }
}

/*
 * Sets one value. Returns 1 when the key was known and the value
 * valid, 0 for a bad value, 2 for an unknown key.
 */
int config_set(const char* key, const char* value)
{
    if (key == NULL || value == NULL) {
        return 0;
    }
    if (strcmp(key, "cache.entries") == 0) {
        return set_int(value, &g_config.cache_entries, 0, 1 << 20);
    }
    if (strcmp(key, "log.level") == 0) {
        int lv = log_level_from_name(value);
        if (lv < 0) {
            return 0;
        }
        g_config.log_level = lv;
        return 1;
    }
    if (strcmp(key, "log.file") == 0) {
        str_copy(g_config.log_file, value, sizeof(g_config.log_file));
        return 1;
    }
    if (strcmp(key, "log.matches") == 0) {
        return set_bool(value, &g_config.log_matches);
    }
    if (strcmp(key, "engine.workers") == 0) {
        return set_int(value, &g_config.workers, 1, FW_MAX_WORKERS);
    }
    if (strcmp(key, "engine.batch") == 0) {
        return set_int(value, &g_config.batch_size, 1, 65536);
    }
    if (strcmp(key, "engine.strict") == 0) {
        return set_bool(value, &g_config.strict_parse);
    }
    if (strcmp(key, "engine.default_action") == 0) {
        int a = action_from_name(value);
        if (a < 0 || a == ACT_LOG_ONLY) {
            return 0;
        }
        g_config.default_action = a;
        return 1;
    }
    if (strcmp(key, "engine.policy") == 0) {
        str_copy(g_config.policy_file, value, sizeof(g_config.policy_file));
        return 1;
    }
    remember_unknown(key);
    return 2;
}

/* applies values that need a side effect */
int config_apply(void)
{
    log_set_level(g_config.log_level);
    if (!log_open(g_config.log_file)) {
        return 0;
    }
    if (!cache_init(g_config.cache_entries)) {
        return 0;
    }
    cache_reset();
    return 1;
}

int config_load(const char* path)
{
    FILE* f;
    char line[FW_MAX_LINE];
    int lineNo = 0;
    int errors = 0;

    if (path == NULL || *path == '\0') {
        return config_apply();
    }
    f = fopen(path, "r");
    if (f == NULL) {
        set_last_error("cannot open config file '%s'", path);
        return 0;
    }
    s_section[0] = '\0';
    s_unknownCount = 0;
    while (fgets(line, sizeof(line), f) != NULL) {
        char* p;
        char* key;
        char* value;
        char full[160];
        int rc;

        lineNo++;
        p = strchr(line, ';');
        if (p != NULL) {
            *p = '\0';
        }
        p = str_trim(line);
        if (*p == '\0' || *p == '#') {
            continue;
        }
        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end == NULL) {
                set_last_error("%s:%d: unterminated section", path, lineNo);
                errors++;
                continue;
            }
            *end = '\0';
            str_copy(s_section, str_trim(p + 1), sizeof(s_section));
            str_lower(s_section);
            continue;
        }
        str_replace_char(p, '=', ' ');
        key = str_next_tok(p);
        value = str_rest_of_line();
        if (key == NULL || value == NULL) {
            set_last_error("%s:%d: expected 'key = value'", path, lineNo);
            errors++;
            continue;
        }
        str_lower(key);
        if (s_section[0] != '\0') {
            snprintf(full, sizeof(full), "%s.%s", s_section, key);
        } else {
            str_copy(full, key, sizeof(full));
        }
        rc = config_set(full, value);
        if (rc == 0) {
            set_last_error("%s:%d: bad value for '%s'", path, lineNo, full);
            errors++;
        }
    }
    fclose(f);
    str_copy(g_config.config_file, path, sizeof(g_config.config_file));
    if (!config_apply()) {
        return 0;
    }
    return errors == 0;
}

void config_dump(void)
{
    int i;
    printf("config file      : %s\n", g_config.config_file[0] ? g_config.config_file : "(none)");
    printf("policy file      : %s\n", g_config.policy_file[0] ? g_config.policy_file : "(none)");
    printf("default action   : %s\n", action_name(g_config.default_action));
    printf("cache entries    : %d\n", g_config.cache_entries);
    printf("workers          : %d\n", g_config.workers);
    printf("batch size       : %d\n", g_config.batch_size);
    printf("strict parse     : %s\n", g_config.strict_parse ? "yes" : "no");
    printf("log level        : %d\n", g_config.log_level);
    printf("log file         : %s\n", g_config.log_file[0] ? g_config.log_file : "(stderr)");
    printf("log every match  : %s\n", g_config.log_matches ? "yes" : "no");
    for (i = 0; i < s_unknownCount; i++) {
        printf("ignored key      : %s\n", s_unknown[i]);
    }
}
