/*
 * ip_util.h - IPv4 helpers
 */
#ifndef FWPE_IP_UTIL_H
#define FWPE_IP_UTIL_H

#include "fwtypes.h"

#include <string>

int         ip_aton_legacy(const char* s, uint32_t* out);
std::string ip_to_string(uint32_t ip);
/* "a.b.c.d/len" for an address specification of a rule or group,
   with "!" for negation; "any" gives "0.0.0.0/0". */
std::string addr_spec_to_cidr(const AddrSpec* spec);
uint32_t    net_to_host(uint32_t v);
uint32_t    host_to_net(uint32_t v);
uint32_t    mask_from_prefix(int prefix);
int         prefix_from_mask(uint32_t mask);
int         mask_is_contiguous(uint32_t mask);
int         addr_match(const AddrSpec* spec, uint32_t ip);
int         addr_spec_is_any(const AddrSpec* spec);
int         addr_spec_overlaps(const AddrSpec* a, const AddrSpec* b);
int         ip_is_private(uint32_t ip);
int         ip_is_loopback(uint32_t ip);
int         ip_is_multicast(uint32_t ip);

#endif /* FWPE_IP_UTIL_H */
