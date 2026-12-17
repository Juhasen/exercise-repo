/*
 * groups.h - named address groups
 */
#ifndef FWPE_GROUPS_H
#define FWPE_GROUPS_H

#include "fwtypes.h"

#include <stdio.h>

int  groups_load(const char* path);
void groups_clear(void);
int  groups_count(void);
int  groups_find(const char* name);
int  groups_match(const char* name, uint32_t ip);
int  groups_entry_count(int idx);
void groups_dump(FILE* out);

#endif /* FWPE_GROUPS_H */
