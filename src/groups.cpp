/*
 * groups.cpp - named address groups
 *
 * Group files list one address specification per line under a
 * [group-name] header. A line "@other" pulls in another group.
 *
 *   [admins]
 *   10.10.0.0/16
 *   @jump-hosts
 *
 * Planned for policy 3.0: "from @admins" in rules. The loader and
 * the lookup are done; the policy reader does not call them yet.
 */
#include "groups.h"
#include "globals.h"
#include "addr_spec.h"
#include "ip_util.h"
#include "strutil.h"

#include <string.h>

#define GRP_MAX_GROUPS   128
#define GRP_MAX_ENTRIES  64
#define GRP_MAX_DEPTH    6

struct GroupEntry {
    AddrSpec spec;
    int      isRef;
    char     ref[FW_MAX_NAME];
};

struct Group {
    char       name[FW_MAX_NAME];
    GroupEntry entries[GRP_MAX_ENTRIES];
    int        count;
};

static Group s_groups[GRP_MAX_GROUPS];
static int   s_groupCount = 0;

void groups_clear(void)
{
    memset(s_groups, 0, sizeof(s_groups));
    s_groupCount = 0;
}

int groups_count(void)
{
    return s_groupCount;
}

int groups_find(const char* name)
{
    int i;
    if (name == NULL) {
        return -1;
    }
    if (*name == '@') {
        name++;
    }
    for (i = 0; i < s_groupCount; i++) {
        if (str_ieq(s_groups[i].name, name)) {
            return i;
        }
    }
    return -1;
}

int groups_entry_count(int idx)
{
    if (idx < 0 || idx >= s_groupCount) {
        return 0;
    }
    return s_groups[idx].count;
}

static int add_entry(Group* g, const char* text, const char* path, int lineNo)
{
    GroupEntry* e;
    int isRef = 0;

    if (g->count >= GRP_MAX_ENTRIES) {
        set_last_error("%s:%d: group '%s' has too many entries", path, lineNo, g->name);
        return 0;
    }
    e = &g->entries[g->count];
    memset(e, 0, sizeof(*e));
    if (!addr_spec_parse_list_entry(text, &e->spec, &isRef)) {
        set_last_error("%s:%d: bad address '%s'", path, lineNo, text);
        return 0;
    }
    if (isRef) {
        const char* p = strchr(text, '@');
        e->isRef = 1;
        str_copy(e->ref, p + 1, sizeof(e->ref));
    }
    g->count++;
    return 1;
}

int groups_load(const char* path)
{
    FILE* f;
    char line[FW_MAX_LINE];
    int lineNo = 0;
    int errors = 0;
    Group* cur = NULL;

    groups_clear();
    if (path == NULL) {
        return 0;
    }
    f = fopen(path, "r");
    if (f == NULL) {
        set_last_error("cannot open group file '%s'", path);
        return -1;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        char* p;
        lineNo++;
        str_strip_comment(line);
        p = str_trim(line);
        if (*p == '\0') {
            continue;
        }
        if (*p == '[') {
            char* end = strchr(p, ']');
            if (end == NULL || s_groupCount >= GRP_MAX_GROUPS) {
                set_last_error("%s:%d: bad group header", path, lineNo);
                errors++;
                cur = NULL;
                continue;
            }
            *end = '\0';
            if (groups_find(p + 1) >= 0) {
                set_last_error("%s:%d: group '%s' defined twice", path, lineNo, p + 1);
                errors++;
                cur = NULL;
                continue;
            }
            cur = &s_groups[s_groupCount++];
            str_copy(cur->name, str_trim(p + 1), sizeof(cur->name));
            continue;
        }
        if (cur == NULL) {
            set_last_error("%s:%d: address outside of a group", path, lineNo);
            errors++;
            continue;
        }
        if (!add_entry(cur, p, path, lineNo)) {
            errors++;
        }
    }
    fclose(f);
    return errors == 0 ? s_groupCount : -1;
}

static int match_group(int idx, uint32_t ip, int depth)
{
    int i;
    const Group* g;
    if (idx < 0 || depth > GRP_MAX_DEPTH) {
        return 0;
    }
    g = &s_groups[idx];
    for (i = 0; i < g->count; i++) {
        const GroupEntry* e = &g->entries[i];
        if (e->isRef) {
            if (match_group(groups_find(e->ref), ip, depth + 1)) {
                return 1;
            }
        } else if (addr_match(&e->spec, ip)) {
            return 1;
        }
    }
    return 0;
}

int groups_match(const char* name, uint32_t ip)
{
    return match_group(groups_find(name), ip, 0);
}

void groups_dump(FILE* out)
{
    int i;
    int j;
    if (out == NULL) {
        out = stdout;
    }
    for (i = 0; i < s_groupCount; i++) {
        fprintf(out, "[%s] %d entr%s\n", s_groups[i].name, s_groups[i].count,
                s_groups[i].count == 1 ? "y" : "ies");
        for (j = 0; j < s_groups[i].count; j++) {
            const GroupEntry* e = &s_groups[i].entries[j];
            if (e->isRef) {
                fprintf(out, "  @%s\n", e->ref);
            } else {
                fprintf(out, "  %s\n", addr_spec_to_cidr(&e->spec).c_str());
            }
        }
    }
}
