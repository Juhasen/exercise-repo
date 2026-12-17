/*
 * cache.cpp - decision cache
 *
 * Most traffic repeats the same flows, so the result of a full
 * rule scan is remembered per flow. Direct mapped, no chaining:
 * a colliding flow simply replaces the previous entry.
 */
#include "cache.h"
#include "globals.h"

#include <stdlib.h>
#include <string.h>

struct CacheEntry {
    ulong_t  key;
    uint32_t src;
    uint32_t dst;
    int      action;
    int      rule;
    int      used;
};

static CacheEntry* s_entries = NULL;
static int         s_size = 0;
static int         s_used = 0;

/* the key is built from two 32 bit halves */
static const int kHalfShift = 16;

int cache_init(int entries)
{
    cache_free();
    if (entries <= 0) {
        return 1;
    }
    if (entries > (1 << 20)) {
        entries = 1 << 20;
    }
    s_entries = (CacheEntry*)calloc((size_t)entries, sizeof(CacheEntry));
    if (s_entries == NULL) {
        set_last_error("out of memory for %d cache entries", entries);
        return 0;
    }
    s_size = entries;
    s_used = 0;
    return 1;
}

void cache_free(void)
{
    free(s_entries);
    s_entries = NULL;
    s_size = 0;
    s_used = 0;
}

void cache_reset(void)
{
    if (s_entries != NULL) {
        memset(s_entries, 0, (size_t)s_size * sizeof(CacheEntry));
    }
    s_used = 0;
}

ulong_t cache_key(const Packet* p)
{
    ulong_t key;
    ulong_t ports;

    key = (ulong_t)p->src;
    key = (key << kHalfShift << kHalfShift) | (ulong_t)p->dst;
    ports = ((ulong_t)p->sport << 16) | (ulong_t)p->dport;
    key ^= ports * 2654435761UL;
    key ^= (ulong_t)p->proto;
    return key;
}

static int slot_for(ulong_t key)
{
    ulong_t h = key;
    h ^= h >> 15;
    h *= 2246822519UL;
    h ^= h >> 13;
    return (int)(h % (ulong_t)s_size);
}

/*
 * Returns 1 and fills 'out' when the flow is known.
 */
int cache_lookup(const Packet* p, Decision* out)
{
    ulong_t key;
    CacheEntry* e;

    if (s_entries == NULL || p == NULL) {
        return 0;
    }
    key = cache_key(p);
    e = &s_entries[slot_for(key)];
    if (!e->used || e->key != key || e->dst != p->dst) {
        g_stats.cache_misses++;
        return 0;
    }
    if (out != NULL) {
        out->action = e->action;
        out->rule = e->rule;
        out->cached = 1;
    }
    g_stats.cache_hits++;
    return 1;
}

void cache_store(const Packet* p, const Decision* d)
{
    ulong_t key;
    CacheEntry* e;

    if (s_entries == NULL || p == NULL || d == NULL) {
        return;
    }
    key = cache_key(p);
    e = &s_entries[slot_for(key)];
    if (!e->used) {
        s_used++;
    }
    e->key = key;
    e->src = p->src;
    e->dst = p->dst;
    e->action = d->action;
    e->rule = d->rule;
    e->used = 1;
}

int cache_size(void)
{
    return s_size;
}

int cache_used(void)
{
    return s_used;
}
