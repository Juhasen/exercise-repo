/*
 * rule_parser.cpp - policy file reader
 *
 * Grammar (one statement per line, '#' starts a comment):
 *
 *   default <action>
 *   include <file> [prio=<n>]
 *   [prio=<n>] <action> [<proto>] from <addr> [port <ports>]
 *              to <addr> [port <ports>] [log] [disabled] [name=<id>]
 *
 * See docs/Policy-Language.md for the full description.
 */
#include "rule_parser.h"
#include "globals.h"
#include "rule_table.h"
#include "addr_spec.h"
#include "ports.h"
#include "strutil.h"

#include <stdio.h>
#include <string.h>

#define PARSE_OK      1
#define PARSE_SKIP    0
#define PARSE_ERROR  -1

static int parse_file(const char* path, int depth, ParseResult* res);

int proto_from_name(const char* s)
{
    int v = 0;
    if (s == NULL) {
        return -1;
    }
    if (str_ieq(s, "any") || str_ieq(s, "ip")) {
        return FW_PROTO_ANY;
    }
    if (str_ieq(s, "tcp")) {
        return FW_PROTO_TCP;
    }
    if (str_ieq(s, "udp")) {
        return FW_PROTO_UDP;
    }
    if (str_ieq(s, "icmp")) {
        return FW_PROTO_ICMP;
    }
    if (str_to_int(s, &v) && v >= 0 && v <= 255) {
        return v;
    }
    return -1;
}

const char* proto_name(int proto)
{
    switch (proto) {
    case FW_PROTO_ANY:  return "any";
    case FW_PROTO_TCP:  return "tcp";
    case FW_PROTO_UDP:  return "udp";
    case FW_PROTO_ICMP: return "icmp";
    default:            return "other";
    }
}

static void resolve_include(const char* parent, const char* name, char* out, size_t cap)
{
    const char* slash1;
    const char* slash2;
    const char* last;
    size_t dirLen;

    if (name[0] == '/' || name[0] == '\\' || (name[0] != '\0' && name[1] == ':')) {
        str_copy(out, name, cap);
        return;
    }
    slash1 = strrchr(parent, '/');
    slash2 = strrchr(parent, '\\');
    last = slash1 > slash2 ? slash1 : slash2;
    if (last == NULL) {
        str_copy(out, name, cap);
        return;
    }
    dirLen = (size_t)(last - parent) + 1;
    if (dirLen >= cap) {
        str_copy(out, name, cap);
        return;
    }
    memcpy(out, parent, dirLen);
    out[dirLen] = '\0';
    str_copy(out + dirLen, name, cap - dirLen);
}

static int parse_prio_attr(const char* tok, int* prio)
{
    int v = 0;
    if (!str_starts(tok, "prio=")) {
        return 0;
    }
    if (!str_to_int(tok + 5, &v) || v < 0 || v > 65535) {
        return -1;
    }
    *prio = v;
    return 1;
}

static int handle_include(const char* file, int lineNo, int depth, ParseResult* res)
{
    char path[FW_MAX_PATH];
    char* tok;
    int before;
    int prio = -1;
    int i;

    tok = str_next_tok(NULL);
    if (tok == NULL) {
        set_last_error("%s:%d: include without a file name", file, lineNo);
        return PARSE_ERROR;
    }
    if (depth + 1 >= FW_MAX_INCLUDE) {
        set_last_error("%s:%d: includes nested too deep", file, lineNo);
        return PARSE_ERROR;
    }
    resolve_include(file, tok, path, sizeof(path));
    before = res->rules;
    if (parse_file(path, depth + 1, res) < 0) {
        return PARSE_ERROR;
    }
    res->includes++;

    while ((tok = str_next_tok(NULL)) != NULL) {
        int r = parse_prio_attr(tok, &prio);
        if (r < 0) {
            set_last_error("%s:%d: bad include priority '%s'", file, lineNo, tok);
            return PARSE_ERROR;
        }
        if (r == 0) {
            res->warnings++;
        }
    }
    if (prio >= 0) {
        for (i = 0; i < g_ruleCount; i++) {
            if ((g_rules[i].flags & RF_FROM_INCLUDE) && g_rules[i].prio == 100) {
                g_rules[i].prio = prio;
            }
        }
    }
    if (res->rules != before) {
        rule_table_sort();
    }
    return PARSE_OK;
}

static int handle_default(const char* file, int lineNo)
{
    char* tok = str_next_tok(NULL);
    int a = action_from_name(tok);
    if (a < 0) {
        set_last_error("%s:%d: unknown default action '%s'", file, lineNo, tok ? tok : "");
        return PARSE_ERROR;
    }
    g_config.default_action = a;
    return PARSE_SKIP;
}

/*
 * Parses one statement. The line buffer is modified.
 * Returns PARSE_OK when a rule was added, PARSE_SKIP for
 * directives and PARSE_ERROR on a syntax error.
 */
int policy_parse_line(char* line, const char* file, int lineNo, int depth, ParseResult* res)
{
    Rule r;
    char* tok;
    int state = 0;        /* 0 head, 1 after from, 2 after to */
    int haveFrom = 0;
    int haveTo = 0;
    int expectPort = 0;
    int a;
    int pr;

    tok = str_next_tok(line);
    if (tok == NULL) {
        return PARSE_SKIP;
    }
    if (str_ieq(tok, "default")) {
        return handle_default(file, lineNo);
    }
    if (str_ieq(tok, "include")) {
        return handle_include(file, lineNo, depth, res);
    }

    rule_init_defaults(&r);
    r.line = lineNo;
    str_copy(r.file, file, sizeof(r.file));
    if (depth > 0) {
        r.flags |= RF_FROM_INCLUDE;
    }

    pr = parse_prio_attr(tok, &r.prio);
    if (pr < 0) {
        set_last_error("%s:%d: bad priority '%s'", file, lineNo, tok);
        return PARSE_ERROR;
    }
    if (pr > 0) {
        tok = str_next_tok(NULL);
        if (tok == NULL) {
            set_last_error("%s:%d: priority without a rule", file, lineNo);
            return PARSE_ERROR;
        }
    }

    a = action_from_name(tok);
    if (a < 0) {
        set_last_error("%s:%d: unknown action '%s'", file, lineNo, tok);
        return PARSE_ERROR;
    }
    r.action = a;

    while ((tok = str_next_tok(NULL)) != NULL) {
        if (expectPort) {
            PortSpec* ps = (state == 1) ? &r.sport : &r.dport;
            if (!port_spec_parse(tok, ps)) {
                set_last_error("%s:%d: bad port specification '%s'", file, lineNo, tok);
                return PARSE_ERROR;
            }
            expectPort = 0;
            continue;
        }
        if (str_ieq(tok, "from")) {
            if (haveFrom) {
                set_last_error("%s:%d: 'from' given twice", file, lineNo);
                return PARSE_ERROR;
            }
            tok = str_next_tok(NULL);
            if (tok == NULL || !addr_spec_parse(tok, &r.src)) {
                set_last_error("%s:%d: bad source address", file, lineNo);
                return PARSE_ERROR;
            }
            haveFrom = 1;
            state = 1;
            continue;
        }
        if (str_ieq(tok, "to")) {
            if (haveTo) {
                set_last_error("%s:%d: 'to' given twice", file, lineNo);
                return PARSE_ERROR;
            }
            tok = str_next_tok(NULL);
            if (tok == NULL || !addr_spec_parse(tok, &r.dst)) {
                set_last_error("%s:%d: bad destination address", file, lineNo);
                return PARSE_ERROR;
            }
            haveTo = 1;
            state = 2;
            continue;
        }
        if (str_ieq(tok, "port")) {
            if (state == 0) {
                set_last_error("%s:%d: 'port' before 'from' or 'to'", file, lineNo);
                return PARSE_ERROR;
            }
            expectPort = 1;
            continue;
        }
        if (str_ieq(tok, "log")) {
            r.flags |= RF_LOG;
            continue;
        }
        if (str_ieq(tok, "disabled")) {
            r.flags |= RF_DISABLED;
            continue;
        }
        if (str_starts(tok, "name=")) {
            str_copy(r.name, tok + 5, sizeof(r.name));
            continue;
        }
        if (str_starts(tok, "prio=")) {
            if (parse_prio_attr(tok, &r.prio) < 0) {
                set_last_error("%s:%d: bad priority '%s'", file, lineNo, tok);
                return PARSE_ERROR;
            }
            continue;
        }
        if (state == 0) {
            int p = proto_from_name(tok);
            if (p < 0) {
                set_last_error("%s:%d: unknown protocol '%s'", file, lineNo, tok);
                return PARSE_ERROR;
            }
            r.proto = p;
            continue;
        }
        set_last_error("%s:%d: unexpected token '%s'", file, lineNo, tok);
        return PARSE_ERROR;
    }

    if (expectPort) {
        set_last_error("%s:%d: 'port' without a value", file, lineNo);
        return PARSE_ERROR;
    }
    if (!haveFrom || !haveTo) {
        set_last_error("%s:%d: a rule needs both 'from' and 'to'", file, lineNo);
        return PARSE_ERROR;
    }
    if ((!r.sport.any || !r.dport.any) &&
        r.proto != FW_PROTO_TCP && r.proto != FW_PROTO_UDP && r.proto != FW_PROTO_ANY) {
        res->warnings++;
    }
    if (rule_table_add(&r) < 0) {
        return PARSE_ERROR;
    }
    res->rules++;
    return PARSE_OK;
}

static int parse_file(const char* path, int depth, ParseResult* res)
{
    FILE* f;
    char line[FW_MAX_LINE];
    int lineNo = 0;

    f = fopen(path, "r");
    if (f == NULL) {
        set_last_error("cannot open policy file '%s'", path);
        return -1;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        int rc;
        lineNo++;
        if (strchr(line, '\n') == NULL && !feof(f)) {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
            set_last_error("%s:%d: line too long", path, lineNo);
            res->errors++;
            if (res->firstErrorLine == 0) {
                res->firstErrorLine = lineNo;
            }
            continue;
        }
        str_strip_comment(line);
        if (str_empty_or_comment(line)) {
            continue;
        }
        rc = policy_parse_line(line, path, lineNo, depth, res);
        if (rc == PARSE_ERROR) {
            res->errors++;
            if (res->firstErrorLine == 0) {
                res->firstErrorLine = lineNo;
            }
            if (g_config.strict_parse) {
                fclose(f);
                return -1;
            }
        }
    }
    fclose(f);
    return 0;
}

/*
 * Replaces the active rule set with the rules from 'path'.
 * Returns the number of rules loaded or -1.
 */
int policy_load(const char* path, ParseResult* res)
{
    ParseResult local;
    int rc;

    if (res == NULL) {
        res = &local;
    }
    memset(res, 0, sizeof(*res));
    if (path == NULL || *path == '\0') {
        set_last_error("no policy file given");
        return -1;
    }
    rule_table_clear();
    rc = parse_file(path, 0, res);
    if (rc < 0) {
        return -1;
    }
    rt_fixup();
    str_copy(g_config.policy_file, path, sizeof(g_config.policy_file));
    return g_ruleCount;
}
