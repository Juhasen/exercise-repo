/*
 * logger.h - log output
 */
#ifndef FWPE_LOGGER_H
#define FWPE_LOGGER_H

#include "fwtypes.h"

#define LOG_ERROR   0
#define LOG_WARN    1
#define LOG_INFO    2
#define LOG_DEBUG   3

int  log_open(const char* path);
void log_close(void);
void log_set_level(int level);
int  log_get_level(void);
int  log_level_from_name(const char* s);
void log_msg(int level, const char* fmt, ...);
void log_decision(const Packet* p, const Decision* d);
const char* decision_str(const Decision* d);
const char* rule_label(int idx);
unsigned long log_lines_written(void);

#endif /* FWPE_LOGGER_H */
