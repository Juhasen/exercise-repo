/*
 * ports.cpp - port specifications
 *
 * Supported syntax in policy files:
 *   any | <port> | <service> | <port>-<port>
 */
#include "ports.h"
#include "strutil.h"

#include <string.h>

struct ServiceEntry {
    const char* name;
    int         port;
};

static const ServiceEntry s_services[] = {
    { "ftp",      21 },
    { "ssh",      22 },
    { "telnet",   23 },
    { "smtp",     25 },
    { "dns",      53 },
    { "http",     80 },
    { "pop3",    110 },
    { "ntp",     123 },
    { "imap",    143 },
    { "snmp",    161 },
    { "ldap",    389 },
    { "https",   443 },
    { "smtps",   465 },
    { "syslog",  514 },
    { "ldaps",   636 },
    { "imaps",   993 },
    { "pop3s",   995 },
    { "mssql",  1433 },
    { "mysql",  3306 },
    { "rdp",    3389 },
    { "pgsql",  5432 },
    { "proxy",  8080 },
    { NULL,        0 }
};

int port_service_lookup(const char* name)
{
    int i;
    if (name == NULL) {
        return -1;
    }
    for (i = 0; s_services[i].name != NULL; i++) {
        if (str_ieq(name, s_services[i].name)) {
            return s_services[i].port;
        }
    }
    return -1;
}

void port_spec_any(PortSpec* out)
{
    if (out == NULL) {
        return;
    }
    out->lo = 0;
    out->hi = 0;
    out->any = 1;
}

static int parse_single_port(const char* s, int* out)
{
    int v = 0;
    if (str_is_digits(s)) {
        if (!str_to_int(s, &v) || v < 0 || v > 65535) {
            return 0;
        }
        *out = v;
        return 1;
    }
    v = port_service_lookup(s);
    if (v < 0) {
        return 0;
    }
    *out = v;
    return 1;
}

int port_spec_parse(const char* s, PortSpec* out)
{
    char buf[32];
    char* p;
    char* dash;
    int lo = 0;
    int hi = 0;

    if (s == NULL || out == NULL) {
        return 0;
    }
    str_copy(buf, s, sizeof(buf));
    p = str_trim(buf);
    if (*p == '\0') {
        return 0;
    }
    if (str_ieq(p, "any") || strcmp(p, "*") == 0) {
        port_spec_any(out);
        return 1;
    }
    dash = strchr(p, '-');
    if (dash == NULL) {
        if (!parse_single_port(p, &lo)) {
            return 0;
        }
        hi = lo;
    } else {
        *dash = '\0';
        if (!parse_single_port(str_trim(p), &lo)) {
            return 0;
        }
        if (!parse_single_port(str_trim(dash + 1), &hi)) {
            return 0;
        }
        if (hi < lo) {
            return 0;
        }
    }
    out->any = 0;
    out->lo = (ushort_t)lo;
    out->hi = (ushort_t)hi;
    return 1;
}

int port_spec_width(const PortSpec* spec)
{
    if (spec == NULL) {
        return 0;
    }
    if (spec->any) {
        return 65536;
    }
    return (int)spec->hi - (int)spec->lo + 1;
}

int port_spec_overlaps(const PortSpec* a, const PortSpec* b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    if (a->any || b->any) {
        return 1;
    }
    return a->lo <= b->hi && b->lo <= a->hi;
}
