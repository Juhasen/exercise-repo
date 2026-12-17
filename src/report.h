/*
 * report.h - human readable views of the rule table
 */
#ifndef FWPE_REPORT_H
#define FWPE_REPORT_H

#include <stdio.h>

void report_dump_rules(FILE* out);
void report_summary(FILE* out);
int  report_lint(FILE* out);

#endif /* FWPE_REPORT_H */
