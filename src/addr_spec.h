/*
 * addr_spec.h - address specifications in policy files
 */
#ifndef FWPE_ADDR_SPEC_H
#define FWPE_ADDR_SPEC_H

#include "fwtypes.h"

int addr_spec_parse(const char* s, AddrSpec* out);
int addr_spec_parse_list_entry(const char* s, AddrSpec* out, int* isGroup);
int addr_spec_equal(const AddrSpec* a, const AddrSpec* b);
int addr_spec_prefix(const AddrSpec* spec);

#endif /* FWPE_ADDR_SPEC_H */
