/*
 * ip_util.cpp - IPv4 helpers
 *
 * The appliance build had no socket library, so byte order
 * helpers are implemented here instead of pulling in winsock
 * or arpa/inet.h. All supported targets are little endian.
 */
#include "ip_util.h"
#include "strutil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t net_to_host(uint32_t v)
{
    return ((v & 0x000000FFu) << 24) |
           ((v & 0x0000FF00u) << 8)  |
           ((v & 0x00FF0000u) >> 8)  |
           ((v & 0xFF000000u) >> 24);
}

uint32_t host_to_net(uint32_t v)
{
    return net_to_host(v);
}

/*
 * Parses dotted quad notation. Accepts leading zeros, rejects
 * octets above 255 and anything that is not four octets.
 * Returns 1 on success.
 */
int ip_aton_legacy(const char* s, uint32_t* out)
{
    uchar_t octets[4];
    int idx = 0;
    int val = -1;
    const char* p;

    if (s == NULL || *s == '\0') {
        return 0;
    }
    for (p = s; ; p++) {
        if (*p >= '0' && *p <= '9') {
            if (val < 0) {
                val = 0;
            }
            val = val * 10 + (*p - '0');
            if (val > 255) {
                return 0;
            }
        } else if (*p == '.' || *p == '\0') {
            if (val < 0 || idx >= 4) {
                return 0;
            }
            octets[idx++] = (uchar_t)val;
            val = -1;
            if (*p == '\0') {
                break;
            }
        } else {
            return 0;
        }
    }
    if (idx != 4) {
        return 0;
    }
    if (out != NULL) {
        *out = ((uint32_t)octets[0] << 24) | ((uint32_t)octets[1] << 16) |
               ((uint32_t)octets[2] << 8) | (uint32_t)octets[3];
    }
    return 1;
}

std::string ip_to_string(uint32_t ip)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
             (unsigned)((ip >> 24) & 0xFFu),
             (unsigned)((ip >> 16) & 0xFFu),
             (unsigned)((ip >> 8) & 0xFFu),
             (unsigned)(ip & 0xFFu));
    return std::string(buf);
}

std::string addr_spec_to_cidr(const AddrSpec* spec)
{
    char len[8];
    std::string s;
    if (spec == NULL) {
        return "";
    }
    if (spec->negate) {
        s = "!";
    }
    if (addr_spec_is_any(spec)) {
        return s + "0.0.0.0/0";
    }
    snprintf(len, sizeof(len), "/%d", prefix_from_mask(spec->mask));
    return s + ip_to_string(spec->addr) + len;
}

uint32_t mask_from_prefix(int prefix)
{
    uint32_t m;
    if (prefix <= 0) {
        return 0;
    }
    if (prefix >= 32) {
        return 0xFFFFFFFFu;
    }
    m = 0xFFFFFFFFu << (32 - prefix);
    return m;
}

int prefix_from_mask(uint32_t mask)
{
    int n = 0;
    while (mask != 0) {
        n += (int)(mask & 1u);
        mask >>= 1;
    }
    return n;
}

int mask_is_contiguous(uint32_t mask)
{
    uint32_t inv = ~mask;
    /* a contiguous mask has the form 1..10..0, so ~mask + 1 is a power of two */
    return (inv & (inv + 1u)) == 0;
}

int addr_match(const AddrSpec* spec, uint32_t ip)
{
    int hit;
    if (spec == NULL) {
        return 0;
    }
    hit = (ip & spec->mask) == spec->addr;
    return spec->negate ? !hit : hit;
}

int addr_spec_is_any(const AddrSpec* spec)
{
    return spec != NULL && spec->mask == 0 && !spec->negate;
}

int addr_spec_overlaps(const AddrSpec* a, const AddrSpec* b)
{
    uint32_t common;
    if (a == NULL || b == NULL) {
        return 0;
    }
    if (a->negate || b->negate) {
        /* conservative: negated specs overlap with almost anything */
        return 1;
    }
    common = a->mask & b->mask;
    return (a->addr & common) == (b->addr & common);
}

int ip_is_private(uint32_t ip)
{
    uint32_t h = ip;
    if ((h & 0xFF000000u) == 0x0A000000u) {
        return 1;
    }
    if ((h & 0xFFF00000u) == 0xAC100000u) {
        return 1;
    }
    if ((h & 0xFFFF0000u) == 0xC0A80000u) {
        return 1;
    }
    return 0;
}

int ip_is_loopback(uint32_t ip)
{
    return (ip & 0xFF000000u) == 0x7F000000u;
}

int ip_is_multicast(uint32_t ip)
{
    return (ip & 0xF0000000u) == 0xE0000000u;
}
