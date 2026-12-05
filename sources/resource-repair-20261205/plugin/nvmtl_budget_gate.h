// Pure budget arithmetic, shared with the offline replay. No Vulkan calls.
#ifndef NVMTL_BUDGET_GATE_H
#define NVMTL_BUDGET_GATE_H
#include <stdint.h>

typedef struct {
    uint64_t available;
    int blocked;
} nvmtl_budget_gate;

static inline nvmtl_budget_gate nvmtl_budget_gate_snapshot(
    uint64_t card, uint64_t budget, uint64_t used, uint64_t charged,
    uint64_t headroom, uint64_t wanted, int measured)
{
    uint64_t available;
    if (!measured || !budget) {
        // An estimate still describes a finite remaining budget. Reporting the
        // whole card here used to tell reclaim that no space needed freeing,
        // while the allocation gate simultaneously rejected the same request.
        available = budget > used ? budget - used : 0;
    } else {
        const uint64_t cap = card && card < budget ? card : budget;
        available = cap > used ? cap - used : 0;
    }
    available = available > charged ? available - charged : 0;
    // Subtraction also prevents a very large request from wrapping the sum.
    const int blocked = headroom > available || wanted > available - headroom;
    return (nvmtl_budget_gate){available, blocked};
}
#endif
