/*
 * config.h - fwpe.ini reader
 */
#ifndef FWPE_CONFIG_H
#define FWPE_CONFIG_H

int  config_load(const char* path);
int  config_set(const char* key, const char* value);
int  config_apply(void);
void config_dump(void);

#endif /* FWPE_CONFIG_H */
