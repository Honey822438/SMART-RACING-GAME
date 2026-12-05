// Knapsack.h - 0/1 Knapsack: dynamic programming (checklist #5), greedy heuristic
// (checklist #6) and exhaustive search (verification oracle for small m). PDF §5.3 Problem A.
#pragma once
#include "algo/Counters.h"
#include <string>
#include <vector>

namespace racing {

struct KnapsackItem {
    int id = 0;            // tie-break key (lower id first)
    std::string name;
    int cost = 0;          // integer cost c_i >= 0 (meaning documented by the caller)
    int benefit = 0;       // benefit v_i >= 0
    int vertex = -1;       // game vertex of the pickup (-1 for abstract items)
};

struct KnapsackResult {
    int bestValue = 0;
    int totalCost = 0;
    std::vector<int> selected;                // indices into the input vector, ascending
    std::vector<std::vector<int>> table;      // DP only: dp[i][b], (m+1) x (B+1)
    Counters counters;                        // states = table cells / subsets / items scanned
};

// DP: dp[0][b] = 0; dp[i][b] = dp[i-1][b] if c_i > b, else max(dp[i-1][b], dp[i-1][b-c_i] + v_i).
// Reconstruction walks i = m..1: item i is taken iff dp[i][b] != dp[i-1][b].
// Time O(mB), space O(mB) (pseudo-polynomial in B). Items with negative cost/benefit are
// invalid and never selected. B < 0 -> empty result.
KnapsackResult knapsack01(const std::vector<KnapsackItem>& items, int budget,
                          const StepCallback& onStep = nullptr);

// Greedy: (1) zero-cost items with positive benefit, in id order; zero-cost zero-benefit
// items are skipped (they change nothing); (2) the rest sorted by v/c descending using the
// hand-written merge sort (ties: lower id), taken while they fit. Items with zero benefit
// are never taken. Feasible but NOT guaranteed optimal. O(m log m).
KnapsackResult greedyKnapsack(const std::vector<KnapsackItem>& items, int budget);

// Exhaustive search over all 2^m subsets (oracle; m <= 20). O(2^m * m).
KnapsackResult bruteForceKnapsack(const std::vector<KnapsackItem>& items, int budget);

} // namespace racing
