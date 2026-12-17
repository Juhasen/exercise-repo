/*
 * packet_io.cpp - packet capture files in text form
 *
 * The capture exporter writes one packet per line:
 *
 *   tcp 10.0.0.5:51515 -> 192.168.1.10:443 bytes=1500 ts=1700000000 if=1
 *   icmp 10.0.0.5 -> 192.168.1.10 bytes=84
 *
 * Addresses are converted to the capture driver layout on load so
 * that replayed captures and live traffic look the same to the
 * matcher.
 */
#include "packet_io.h"
#include "ip_util.h"
#include "strutil.h"
#include "rule_parser.h"
#include "globals.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void packet_list_init(PacketList* l)
{
    if (l == NULL) {
        return;
    }
    l->items = NULL;
    l->count = 0;
    l->capacity = 0;
    l->badLines = 0;
}

void packet_list_free(PacketList* l)
{
    if (l == NULL) {
        return;
    }
    free(l->items);
    packet_list_init(l);
}

int packet_list_push(PacketList* l, const Packet* p)
{
    if (l == NULL || p == NULL) {
        return 0;
    }
    if (l->count == l->capacity) {
        int cap = l->capacity == 0 ? 256 : l->capacity * 2;
        Packet* n = (Packet*)realloc(l->items, (size_t)cap * sizeof(Packet));
        if (n == NULL) {
            set_last_error("out of memory while reading packets");
            return 0;
        }
        l->items = n;
        l->capacity = cap;
    }
    l->items[l->count++] = *p;
    return 1;
}

static int parse_endpoint(char* s, uint32_t* addr, ushort_t* port, int needPort)
{
    char* colon = strchr(s, ':');
    uint32_t a = 0;
    int pv = 0;

    if (colon != NULL) {
        *colon = '\0';
        if (!str_to_int(colon + 1, &pv) || pv < 0 || pv > 65535) {
            return 0;
        }
    } else if (needPort) {
        return 0;
    }
    if (!ip_aton_legacy(s, &a)) {
        return 0;
    }
    *addr = host_to_net(a);
    *port = (ushort_t)pv;
    return 1;
}

int packet_parse_line(const char* line, Packet* out)
{
    char buf[FW_MAX_LINE];
    char* parts[12];
    int n;
    int i;
    int proto;
    int needPort;
    Packet p;

    if (line == NULL || out == NULL) {
        return 0;
    }
    str_copy(buf, line, sizeof(buf));
    str_strip_comment(buf);
    if (str_empty_or_comment(buf)) {
        return 0;
    }
    str_replace_char(buf, '\t', ' ');
    n = 0;
    {
        char* tok = str_trim(buf);
        while (tok != NULL && *tok != '\0' && n < 12) {
            char* sp = strchr(tok, ' ');
            parts[n++] = tok;
            if (sp == NULL) {
                break;
            }
            *sp = '\0';
            tok = str_ltrim(sp + 1);
        }
    }
    if (n < 4 || strcmp(parts[2], "->") != 0) {
        return -1;
    }
    memset(&p, 0, sizeof(p));
    proto = proto_from_name(parts[0]);
    if (proto < 0 || proto == FW_PROTO_ANY) {
        return -1;
    }
    p.proto = proto;
    needPort = (proto == FW_PROTO_TCP || proto == FW_PROTO_UDP);
    if (!parse_endpoint(parts[1], &p.src, &p.sport, needPort)) {
        return -1;
    }
    if (!parse_endpoint(parts[3], &p.dst, &p.dport, needPort)) {
        return -1;
    }
    p.bytes = 64;
    for (i = 4; i < n; i++) {
        char* val = NULL;
        char* key = str_find_kv(parts[i], &val);
        long lv = 0;
        if (val == NULL || !str_to_long(val, &lv) || lv < 0) {
            return -1;
        }
        if (strcmp(key, "bytes") == 0) {
            p.bytes = (ulong_t)lv;
        } else if (strcmp(key, "ts") == 0) {
            p.ts = lv;
        } else if (strcmp(key, "if") == 0) {
            p.iface = (int)lv;
        } else {
            return -1;
        }
    }
    *out = p;
    return 1;
}

int packets_load(const char* path, PacketList* out)
{
    FILE* f;
    char line[FW_MAX_LINE];
    int lineNo = 0;

    if (path == NULL || out == NULL) {
        return -1;
    }
    f = fopen(path, "r");
    if (f == NULL) {
        set_last_error("cannot open packet file '%s'", path);
        return -1;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        Packet p;
        int rc;
        lineNo++;
        rc = packet_parse_line(line, &p);
        if (rc == 0) {
            continue;
        }
        if (rc < 0) {
            out->badLines++;
            if (g_verbose) {
                fprintf(stderr, "fwpe: %s:%d: bad packet line\n", path, lineNo);
            }
            continue;
        }
        if (!packet_list_push(out, &p)) {
            fclose(f);
            return -1;
        }
    }
    fclose(f);
    return out->count;
}

std::string format_packet(const Packet* p)
{
    char buf[128];
    std::string src;
    std::string dst;

    if (p == NULL) {
        return std::string("?");
    }
    src = ip_to_string(net_to_host(p->src));
    dst = ip_to_string(net_to_host(p->dst));
    if (p->proto == FW_PROTO_TCP || p->proto == FW_PROTO_UDP) {
        snprintf(buf, sizeof(buf), "%s %s:%u -> %s:%u bytes=%lu",
                 proto_name(p->proto), src.c_str(), (unsigned)p->sport,
                 dst.c_str(), (unsigned)p->dport, (unsigned long)p->bytes);
    } else {
        snprintf(buf, sizeof(buf), "%s %s -> %s bytes=%lu",
                 proto_name(p->proto), src.c_str(), dst.c_str(),
                 (unsigned long)p->bytes);
    }
    return std::string(buf);
}

int packet_make(Packet* out, int proto, const char* src, int sport,
                const char* dst, int dport, ulong_t bytes)
{
    uint32_t a = 0;
    uint32_t b = 0;
    if (out == NULL || !ip_aton_legacy(src, &a) || !ip_aton_legacy(dst, &b)) {
        return 0;
    }
    memset(out, 0, sizeof(*out));
    out->proto = proto;
    out->src = host_to_net(a);
    out->dst = host_to_net(b);
    out->sport = (ushort_t)sport;
    out->dport = (ushort_t)dport;
    out->bytes = bytes;
    return 1;
}
