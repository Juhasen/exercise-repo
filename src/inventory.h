/*
 * inventory.h - exports for the network inventory team
 */
#ifndef FWPE_INVENTORY_H
#define FWPE_INVENTORY_H

#include "fwtypes.h"

#include <string>

/* See epics/DEMO-7-address-inventory.md. Not implemented yet. */
std::string rule_addresses(const Rule& r);

#endif /* FWPE_INVENTORY_H */
