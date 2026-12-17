/*
 * ports.h - port specifications
 */
#ifndef FWPE_PORTS_H
#define FWPE_PORTS_H

#include "fwtypes.h"

int  port_spec_parse(const char* s, PortSpec* out);
int  port_service_lookup(const char* name);
void port_spec_any(PortSpec* out);
int  port_spec_width(const PortSpec* spec);
int  port_spec_overlaps(const PortSpec* a, const PortSpec* b);

#endif /* FWPE_PORTS_H */
