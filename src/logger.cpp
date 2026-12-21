/*
 * logger.cpp - log output
 *
 * Lines go to the log file when one is open, otherwise to stderr.
 * Format: "<timestamp> <LEVEL> <message>".
 */
#include "logger.h"
#include "globals.h"
#include "packet_io.h"
#include "strutil.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <mutex>

static FILE*         s_log = NULL;
static int           s_level = LOG_INFO;
static unsigned long s_lines = 0;
static std::mutex    s_logMutex;

static const char* s_levelNames[] = { "ERROR", "WARN", "INFO", "DEBUG" };

int log_open(const char* path)
{
    log_close();
    if (path == NULL || *path == '\0') {
        return 1;
    }
    s_log = fopen(path, "a");
    if (s_log == NULL) {
        set_last_error("cannot open log file '%s'", path);
        return 0;
    }
    return 1;
}

void log_close(void)
{
    if (s_log != NULL) {
        fclose(s_log);
        s_log = NULL;
    }
}

void log_set_level(int level)
{
    if (level < LOG_ERROR) {
        level = LOG_ERROR;
    }
    if (level > LOG_DEBUG) {
        level = LOG_DEBUG;
    }
    s_level = level;
}

int log_get_level(void)
{
    return s_level;
}

int log_level_from_name(const char* s)
{
    int i;
    int v = 0;
    if (s == NULL) {
        return -1;
    }
    for (i = 0; i <= LOG_DEBUG; i++) {
        if (str_ieq(s, s_levelNames[i])) {
            return i;
        }
    }
    if (str_to_int(s, &v) && v >= LOG_ERROR && v <= LOG_DEBUG) {
        return v;
    }
    return -1;
}

static void format_prefix(char* buf, size_t cap, int level)
{
    char ts[32];
    time_t now = time(NULL);
    struct tm* tmv = localtime(&now);
    if (tmv != NULL) {
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", tmv);
    } else {
        strcpy(ts, "0000-00-00 00:00:00");
    }
    snprintf(buf, cap, "%s %-5s ", ts, s_levelNames[level]);
}

/*
 * One line is formatted into a local buffer and written with one
 * fwrite under a mutex, so lines of concurrent workers do not mix.
 */
void log_msg(int level, const char* fmt, ...)
{
    char line[FW_MAX_LINE + 512];
    size_t n;
    va_list ap;

    if (level > s_level || level < LOG_ERROR) {
        return;
    }
    format_prefix(line, sizeof(line), level);
    n = strlen(line);
    va_start(ap, fmt);
    vsnprintf(line + n, sizeof(line) - n - 1, fmt, ap);
    va_end(ap);
    n = strlen(line);
    line[n++] = '\n';

    std::lock_guard<std::mutex> lock(s_logMutex);
    FILE* out = s_log != NULL ? s_log : stderr;
    fwrite(line, 1, n, out);
    fflush(out);
    s_lines++;
}

const char* decision_str(const Decision* d)
{
    char* b = str_scratch();
    if (d == NULL) {
        str_copy(b, "?", str_scratch_size());
        return b;
    }
    snprintf(b, str_scratch_size(), "%s%s", action_name(d->action),
             d->cached ? "(cached)" : "");
    return b;
}

static void format_label(char* b, size_t cap, int idx)
{
    if (idx < 0) {
        str_copy(b, "default", cap);
    } else if (idx < g_ruleCount && g_rules[idx].name[0] != '\0') {
        snprintf(b, cap, "#%d/%s", idx, g_rules[idx].name);
    } else {
        snprintf(b, cap, "#%d", idx);
    }
}

const char* rule_label(int idx)
{
    char* b = str_scratch();
    format_label(b, str_scratch_size(), idx);
    return b;
}

/*
 * Does not use str_scratch(): workers log concurrently.
 * Line: decision=<action>[(cached)] rule=<label> rule_id=<n> file=<file|-> <packet>
 */
void log_decision(const Packet* p, const Decision* d)
{
    char act[32];
    char label[FW_MAX_NAME + 16];
    if (p == NULL || d == NULL) {
        return;
    }
    snprintf(act, sizeof(act), "%s%s", action_name(d->action), d->cached ? "(cached)" : "");
    format_label(label, sizeof(label), d->rule);
    log_msg(LOG_INFO, "decision=%s rule=%s rule_id=%d file=%s %s",
            act, label, d->rule_id, d->file[0] != '\0' ? d->file : "-",
            format_packet(p).c_str());
}

unsigned long log_lines_written(void)
{
    return s_lines;
}
