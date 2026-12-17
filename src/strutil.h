/*
 * strutil.h - small string helpers shared by the parsers
 */
#ifndef FWPE_STRUTIL_H
#define FWPE_STRUTIL_H

#include <stddef.h>

char* str_trim(char* s);
char* str_ltrim(char* s);
void  str_rtrim(char* s);
void  str_lower(char* s);
int   str_ieq(const char* a, const char* b);
int   str_starts(const char* s, const char* prefix);
int   str_ends(const char* s, const char* suffix);
int   str_empty_or_comment(const char* s);
void  str_strip_comment(char* s);
int   str_to_int(const char* s, int* out);
int   str_to_long(const char* s, long* out);
int   str_is_digits(const char* s);
size_t str_copy(char* dst, const char* src, size_t cap);
int   str_split(char* s, char sep, char** parts, int maxParts);
int   str_count(const char* s, char c);
char* str_find_kv(char* token, char** value);
void  str_replace_char(char* s, char from, char to);
char* str_next_tok(char* s);
char* str_rest_of_line(void);
char* str_scratch(void);
size_t str_scratch_size(void);

#endif /* FWPE_STRUTIL_H */
