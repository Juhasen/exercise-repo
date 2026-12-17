/*
 * eval_pool.h - parallel evaluation of packet captures
 */
#ifndef FWPE_EVAL_POOL_H
#define FWPE_EVAL_POOL_H

#include "fwtypes.h"
#include "packet_io.h"

struct EvalSummary {
    int    packets;
    int    decided;
    int    workers;
    double seconds;
};

int eval_pool_run(const PacketList* pkts, Decision* out, int workers, EvalSummary* sum);

#endif /* FWPE_EVAL_POOL_H */
