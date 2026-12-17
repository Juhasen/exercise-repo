/*
 * rule_parser.h - policy file reader
 */
#ifndef FWPE_RULE_PARSER_H
#define FWPE_RULE_PARSER_H

#include "fwtypes.h"

struct ParseResult {
    int rules;       /* rules added */
    int errors;      /* lines rejected */
    int warnings;    /* lines accepted with a warning */
    int includes;    /* include files read */
    int firstErrorLine;
};

int policy_load(const char* path, ParseResult* res);
int policy_parse_line(char* line, const char* file, int lineNo, int depth, ParseResult* res);
int proto_from_name(const char* s);
const char* proto_name(int proto);

#endif /* FWPE_RULE_PARSER_H */
