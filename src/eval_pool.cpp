/*
 * eval_pool.cpp - parallel evaluation of packet captures
 *
 * Big captures are split into batches; every worker takes the next
 * free batch until none is left. Decisions are written to the slot
 * of the packet, so the output order matches the input order.
 */
#include "eval_pool.h"
#include "globals.h"
#include "matcher.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

struct PoolJob {
    const PacketList* pkts;
    Decision*         out;
    int               batch;
    std::atomic<int>  next;
    std::atomic<int>  decided;
};

static void worker_main(PoolJob* job)
{
    for (;;) {
        int start = job->next.fetch_add(job->batch);
        int end;
        int i;
        int decided = 0;
        if (start >= job->pkts->count) {
            break;
        }
        end = start + job->batch;
        if (end > job->pkts->count) {
            end = job->pkts->count;
        }
        for (i = start; i < end; i++) {
            decided += evaluate_packet(&job->pkts->items[i],
                                       job->out != NULL ? &job->out[i] : NULL);
        }
        job->decided.fetch_add(decided);
    }
}

int eval_pool_run(const PacketList* pkts, Decision* out, int workers, EvalSummary* sum)
{
    PoolJob job;
    std::vector<std::thread> threads;
    std::chrono::steady_clock::time_point t0;
    int w;

    if (pkts == NULL) {
        return -1;
    }
    if (workers < 1) {
        workers = 1;
    }
    if (workers > FW_MAX_WORKERS) {
        workers = FW_MAX_WORKERS;
    }
    job.pkts = pkts;
    job.out = out;
    job.batch = g_config.batch_size > 0 ? g_config.batch_size : 64;
    job.next.store(0);
    job.decided.store(0);

    matcher_prepare();
    t0 = std::chrono::steady_clock::now();
    if (workers == 1) {
        worker_main(&job);
    } else {
        for (w = 0; w < workers; w++) {
            threads.push_back(std::thread(worker_main, &job));
        }
        for (w = 0; w < (int)threads.size(); w++) {
            threads[w].join();
        }
    }
    if (sum != NULL) {
        sum->packets = pkts->count;
        sum->decided = job.decided.load();
        sum->workers = workers;
        sum->seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
    return job.decided.load();
}
