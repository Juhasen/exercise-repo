/*
 * cache.h - decision cache
 */
#ifndef FWPE_CACHE_H
#define FWPE_CACHE_H

#include "fwtypes.h"

int  cache_init(int entries);
void cache_free(void);
void cache_reset(void);
int  cache_lookup(const Packet* p, Decision* out);
void cache_store(const Packet* p, const Decision* d);
int  cache_size(void);
int  cache_used(void);
ulong_t cache_key(const Packet* p);

#endif /* FWPE_CACHE_H */
