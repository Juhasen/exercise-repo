/*
 * stats.h - evaluation counters
 */
#ifndef FWPE_STATS_H
#define FWPE_STATS_H

#include "fwtypes.h"

#include <stdio.h>

void stats_print(FILE* out);
int  stats_top_rules(int* idx, int maxCount);
double stats_rule_share(int idx);
void stats_format_bytes(ulong_t bytes, char* buf, int cap);
int  stats_save(const char* path);
int  stats_unused_rules(int* idx, int maxCount);

#endif /* FWPE_STATS_H */
