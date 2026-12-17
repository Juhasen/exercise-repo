/*
 * strutil.cpp - small string helpers shared by the parsers
 *
 * These helpers work in place on caller owned buffers. None of
 * them allocate. Callers must pass NUL terminated strings.
 */
#include "strutil.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

char* str_ltrim(char* s)
{
    if (s == NULL) {
        return s;
    }
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    return s;
}

void str_rtrim(char* s)
{
    size_t n;
    if (s == NULL) {
        return;
    }
    n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) {
        s[n - 1] = '\0';
        n--;
    }
}

char* str_trim(char* s)
{
    s = str_ltrim(s);
    str_rtrim(s);
    return s;
}

void str_lower(char* s)
{
    if (s == NULL) {
        return;
    }
    for (; *s != '\0'; s++) {
        *s = (char)tolower((unsigned char)*s);
    }
}

int str_ieq(const char* a, const char* b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

int str_starts(const char* s, const char* prefix)
{
    size_t n;
    if (s == NULL || prefix == NULL) {
        return 0;
    }
    n = strlen(prefix);
    return strncmp(s, prefix, n) == 0;
}

int str_ends(const char* s, const char* suffix)
{
    size_t ls, lx;
    if (s == NULL || suffix == NULL) {
        return 0;
    }
    ls = strlen(s);
    lx = strlen(suffix);
    if (lx > ls) {
        return 0;
    }
    return strcmp(s + ls - lx, suffix) == 0;
}

int str_empty_or_comment(const char* s)
{
    if (s == NULL) {
        return 1;
    }
    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    return *s == '\0' || *s == '#' || *s == ';';
}

void str_strip_comment(char* s)
{
    char* p;
    if (s == NULL) {
        return;
    }
    p = strchr(s, '#');
    if (p != NULL) {
        *p = '\0';
    }
}

int str_is_digits(const char* s)
{
    if (s == NULL || *s == '\0') {
        return 0;
    }
    for (; *s != '\0'; s++) {
        if (!isdigit((unsigned char)*s)) {
            return 0;
        }
    }
    return 1;
}

int str_to_long(const char* s, long* out)
{
    char* end = NULL;
    long v;
    if (s == NULL || *s == '\0') {
        return 0;
    }
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return 0;
    }
    if (out != NULL) {
        *out = v;
    }
    return 1;
}

int str_to_int(const char* s, int* out)
{
    long v = 0;
    if (!str_to_long(s, &v)) {
        return 0;
    }
    if (v < INT_MIN || v > INT_MAX) {
        return 0;
    }
    if (out != NULL) {
        *out = (int)v;
    }
    return 1;
}

size_t str_copy(char* dst, const char* src, size_t cap)
{
    size_t n = 0;
    if (dst == NULL || cap == 0) {
        return 0;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return 0;
    }
    while (src[n] != '\0' && n + 1 < cap) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = '\0';
    return n;
}

/* split in place, returns the number of parts; empty parts are kept */
int str_split(char* s, char sep, char** parts, int maxParts)
{
    int n = 0;
    char* p;
    if (s == NULL || parts == NULL || maxParts <= 0) {
        return 0;
    }
    parts[n++] = s;
    for (p = s; *p != '\0'; p++) {
        if (*p == sep) {
            *p = '\0';
            if (n >= maxParts) {
                break;
            }
            parts[n++] = p + 1;
        }
    }
    return n;
}

int str_count(const char* s, char c)
{
    int n = 0;
    if (s == NULL) {
        return 0;
    }
    for (; *s != '\0'; s++) {
        if (*s == c) {
            n++;
        }
    }
    return n;
}

/* "key=value" -> returns key, *value points to value (or NULL) */
char* str_find_kv(char* token, char** value)
{
    char* eq;
    if (value != NULL) {
        *value = NULL;
    }
    if (token == NULL) {
        return NULL;
    }
    eq = strchr(token, '=');
    if (eq == NULL) {
        return token;
    }
    *eq = '\0';
    if (value != NULL) {
        *value = eq + 1;
    }
    return token;
}

void str_replace_char(char* s, char from, char to)
{
    if (s == NULL) {
        return;
    }
    for (; *s != '\0'; s++) {
        if (*s == from) {
            *s = to;
        }
    }
}

/*
 * Tokenizer used by the policy and config readers. Works like
 * strtok() with a fixed separator set (blanks, tabs, commas) so
 * that "tcp,udp" and "tcp udp" parse the same way.
 * Pass the buffer on the first call and NULL afterwards.
 */
static char* s_tokNext = NULL;

static int is_tok_sep(char c)
{
    return c == ' ' || c == '\t' || c == ',' || c == '\r' || c == '\n';
}

char* str_next_tok(char* s)
{
    char* start;
    if (s != NULL) {
        s_tokNext = s;
    }
    if (s_tokNext == NULL) {
        return NULL;
    }
    while (*s_tokNext != '\0' && is_tok_sep(*s_tokNext)) {
        s_tokNext++;
    }
    if (*s_tokNext == '\0') {
        s_tokNext = NULL;
        return NULL;
    }
    start = s_tokNext;
    while (*s_tokNext != '\0' && !is_tok_sep(*s_tokNext)) {
        s_tokNext++;
    }
    if (*s_tokNext != '\0') {
        *s_tokNext = '\0';
        s_tokNext++;
    } else {
        s_tokNext = NULL;
    }
    return start;
}

/* rest of the line after the last token, trimmed; NULL when empty */
char* str_rest_of_line(void)
{
    char* r = s_tokNext;
    s_tokNext = NULL;
    if (r == NULL) {
        return NULL;
    }
    r = str_trim(r);
    return *r == '\0' ? NULL : r;
}

/*
 * Scratch buffers for short formatted values (names, numbers).
 */
#define STR_SCRATCH_COUNT 2
#define STR_SCRATCH_SIZE  128

char* str_scratch(void)
{
    static char bufs[STR_SCRATCH_COUNT][STR_SCRATCH_SIZE];
    static int next = 0;
    char* b = bufs[next];
    next = (next + 1) % STR_SCRATCH_COUNT;
    b[0] = '\0';
    return b;
}

size_t str_scratch_size(void)
{
    return STR_SCRATCH_SIZE;
}
