/*
 * policy_diff.h - compare two policy files
 */
#ifndef FWPE_POLICY_DIFF_H
#define FWPE_POLICY_DIFF_H

#include <stdio.h>

struct DiffSummary {
    int added;
    int removed;
    int changed;
    int moved;
    int unchanged;
};

int policy_diff(const char* oldPath, const char* newPath, FILE* out, DiffSummary* sum);

#endif /* FWPE_POLICY_DIFF_H */
