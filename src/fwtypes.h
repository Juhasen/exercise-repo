/*
 * fwtypes.h - core types for the Firewall Policy Evaluator (fwpe)
 *
 * Originally written for the edge appliance build (2009).
 * Keep this header free of STL includes: it is shared with the
 * C probe tools that were never migrated.
 */
#ifndef FWPE_FWTYPES_H
#define FWPE_FWTYPES_H

#include <stddef.h>
#include <stdint.h>

/* legacy integer aliases, used all over the code base */
typedef unsigned long ulong_t;
typedef unsigned short ushort_t;
typedef unsigned char uchar_t;

#define FW_MAX_RULES        4096
#define FW_MAX_NAME         32
#define FW_MAX_PATH         260
#define FW_MAX_LINE         512
#define FW_MAX_INCLUDE      8
#define FW_MAX_WORKERS      16

/* protocol numbers as in the IANA table, 0 = any */
#define FW_PROTO_ANY        0
#define FW_PROTO_ICMP       1
#define FW_PROTO_TCP        6
#define FW_PROTO_UDP        17

enum FwAction {
    ACT_ALLOW = 0,
    ACT_DENY,
    ACT_REJECT,
    ACT_LOG_ONLY,
    ACT__COUNT
};

/* rule flags */
#define RF_NONE         0x0000
#define RF_LOG          0x0001  /* write a log line when the rule fires */
#define RF_DISABLED     0x0002  /* parsed but skipped by the matcher */
#define RF_FROM_INCLUDE 0x0004  /* came from an include file */
#define RF_STATEFUL     0x0008  /* reserved, never implemented */

struct AddrSpec {
    uint32_t addr;      /* address bits, already masked */
    uint32_t mask;
    int      negate;    /* "!" prefix in the policy file */
};

struct PortSpec {
    ushort_t lo;
    ushort_t hi;
    int      any;
};

struct Rule {
    int       prio;               /* lower value is evaluated first */
    int       seq;                /* order of appearance while loading */
    int       line;               /* line in the source file */
    int       action;             /* FwAction */
    int       proto;              /* FW_PROTO_* */
    AddrSpec  src;
    AddrSpec  dst;
    PortSpec  sport;
    PortSpec  dport;
    unsigned  flags;              /* RF_* */
    char      name[FW_MAX_NAME];  /* optional "name=" attribute */
    char      file[FW_MAX_PATH];  /* source file of the rule */
};

struct Packet {
    uint32_t  src;
    uint32_t  dst;
    ushort_t  sport;
    ushort_t  dport;
    int       proto;
    ulong_t   bytes;
    long      ts;                 /* seconds, from the capture file */
    int       iface;
};

struct Decision {
    int       action;             /* FwAction */
    int       rule;               /* matched rule, -1 when the default action applied */
    int       cached;             /* 1 when served from the decision cache */
    int       rule_id;            /* line of the rule in its file, -1 for the default action */
    char      file[FW_MAX_PATH];  /* file of the rule, top-level policy for the default action */
};

#endif /* FWPE_FWTYPES_H */
