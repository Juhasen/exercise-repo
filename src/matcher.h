/*
 * matcher.h - packet evaluation
 */
#ifndef FWPE_MATCHER_H
#define FWPE_MATCHER_H

#include "fwtypes.h"

int  evaluate_packet(const Packet* p, Decision* out);
int  rule_matches(const Rule* r, const Packet* p);
int  evaluate_batch(const Packet* pkts, Decision* out, int count);
int  matcher_trace(const Packet* p, int* ruleIdx, int maxRules);
void matcher_set_trace(int on);
void matcher_prepare(void);
void matcher_forget(void);

#endif /* FWPE_MATCHER_H */
