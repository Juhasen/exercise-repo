/*
 * addr_spec.cpp - address specifications in policy files
 *
 * Accepted forms:
 *   any | *
 *   10.0.0.1
 *   10.0.0.0/8
 *   10.0.0.0/255.0.0.0
 *   !10.0.0.0/8
 *
 * Addresses and masks are 32-bit values with the first octet in the
 * high byte, the same layout ip_aton_legacy() produces.
 */
#include "addr_spec.h"
#include "ip_util.h"
#include "strutil.h"

#include <string.h>

int addr_spec_parse(const char* s, AddrSpec* out)
{
    char buf[64];
    char* p;
    char* slash;
    uint32_t addr = 0;
    uint32_t mask = 0xFFFFFFFFu;
    int negate = 0;

    if (s == NULL || out == NULL) {
        return 0;
    }
    str_copy(buf, s, sizeof(buf));
    p = str_trim(buf);
    if (*p == '!') {
        negate = 1;
        p++;
    }
    if (str_ieq(p, "any") || strcmp(p, "*") == 0) {
        out->addr = 0;
        out->mask = 0;
        out->negate = negate;
        return 1;
    }
    slash = strchr(p, '/');
    if (slash != NULL) {
        *slash = '\0';
        slash++;
        if (strchr(slash, '.') != NULL) {
            if (!ip_aton_legacy(slash, &mask)) {
                return 0;
            }
            if (!mask_is_contiguous(mask)) {
                return 0;
            }
        } else {
            int prefix = 0;
            if (!str_to_int(slash, &prefix) || prefix < 0 || prefix > 32) {
                return 0;
            }
            mask = mask_from_prefix(prefix);
        }
    }
    if (!ip_aton_legacy(p, &addr)) {
        return 0;
    }
    out->addr = addr & mask;
    out->mask = mask;
    out->negate = negate;
    return 1;
}

/*
 * Entries of address lists in "group" files. A leading '@' marks
 * a reference to another group, which the caller resolves.
 */
int addr_spec_parse_list_entry(const char* s, AddrSpec* out, int* isGroup)
{
    if (isGroup != NULL) {
        *isGroup = 0;
    }
    if (s == NULL) {
        return 0;
    }
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    if (*s == '@') {
        if (isGroup != NULL) {
            *isGroup = 1;
        }
        return 1;
    }
    return addr_spec_parse(s, out);
}

int addr_spec_equal(const AddrSpec* a, const AddrSpec* b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    return a->addr == b->addr && a->mask == b->mask && a->negate == b->negate;
}

int addr_spec_prefix(const AddrSpec* spec)
{
    if (spec == NULL) {
        return 0;
    }
    return prefix_from_mask(spec->mask);
}
