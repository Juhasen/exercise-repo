/*
 * rule_table.h - the active rule set
 */
#ifndef FWPE_RULE_TABLE_H
#define FWPE_RULE_TABLE_H

#include "fwtypes.h"

#include <stddef.h>

int  rule_table_add(const Rule* r);
void rule_table_sort(void);
void rt_fixup(void);
int  rule_table_merge(const Rule* rules, int count);
int  rule_table_find(const char* name);
void rule_table_clear(void);
int  rule_table_count_enabled(void);
int  rule_table_disable(int idx);
int  rule_table_lint(char* report, size_t cap);
void rule_init_defaults(Rule* r);

#endif /* FWPE_RULE_TABLE_H */
