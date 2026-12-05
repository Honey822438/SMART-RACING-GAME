// Knapsack.cpp - 0/1 knapsack DP, greedy heuristic and brute force.
#include "algo/Knapsack.h"
#include "algo/MergeSort.h"
#include <algorithm>

namespace racing {

// True if the item may be selected at all.
static bool validItem(const KnapsackItem& it) { return it.cost >= 0 && it.benefit >= 0; }

KnapsackResult knapsack01(const std::vector<KnapsackItem>& items, int budget, const StepCallback& onStep) {
    KnapsackResult r;
    if (budget < 0) return r;
    int m = static_cast<int>(items.size());
    r.table.assign(m + 1, std::vector<int>(budget + 1, 0));   // row 0 = base case dp[0][b] = 0
    std::vector<std::vector<int>>& dp = r.table;
    for (int i = 1; i <= m; ++i) {
        const KnapsackItem& it = items[i - 1];
        for (int b = 0; b <= budget; ++b) {
            r.counters.states++;
            dp[i][b] = dp[i - 1][b];                             // skip item i
            if (validItem(it) && it.cost <= b) {
                int take = dp[i - 1][b - it.cost] + it.benefit;  // take item i
                if (take > dp[i][b]) dp[i][b] = take;
            }
            if (onStep) onStep({StepKind::Info, i, b, static_cast<double>(dp[i][b])});
        }
    }
    r.bestValue = dp[m][budget];
    // Reconstruction: a change between rows i-1 and i at budget b means item i was taken.
    int b = budget;
    for (int i = m; i >= 1; --i) {
        if (dp[i][b] != dp[i - 1][b]) {
            r.selected.push_back(i - 1);
            r.totalCost += items[i - 1].cost;
            b -= items[i - 1].cost;
            if (onStep) onStep({StepKind::Found, i, b, static_cast<double>(items[i - 1].benefit)});
        }
    }
    std::reverse(r.selected.begin(), r.selected.end());     // collected from the back -> ascending
    return r;
}

namespace {
// Orders item indices by benefit/cost descending without floating point:
// v_a/c_a > v_b/c_b  <=>  v_a*c_b > v_b*c_a (costs > 0). Ties: lower id first.
struct RatioGreater {
    const std::vector<KnapsackItem>* items;
    bool operator()(int a, int b) const {
        const KnapsackItem& x = (*items)[a];
        const KnapsackItem& y = (*items)[b];
        long long lhs = static_cast<long long>(x.benefit) * y.cost;
        long long rhs = static_cast<long long>(y.benefit) * x.cost;
        if (lhs != rhs) return lhs > rhs;
        return x.id < y.id;
    }
};
struct IdLess {
    const std::vector<KnapsackItem>* items;
    bool operator()(int a, int b) const { return (*items)[a].id < (*items)[b].id; }
};
}

KnapsackResult greedyKnapsack(const std::vector<KnapsackItem>& items, int budget) {
    KnapsackResult r;
    if (budget < 0) return r;
    std::vector<int> zeroCost, positiveCost;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        r.counters.states++;
        const KnapsackItem& it = items[i];
        if (!validItem(it) || it.benefit == 0) continue;        // nothing to gain
        (it.cost == 0 ? zeroCost : positiveCost).push_back(i);
    }
    mergeSort(zeroCost, IdLess{&items}, &r.counters);
    mergeSort(positiveCost, RatioGreater{&items}, &r.counters);
    int remaining = budget;
    for (int i : zeroCost) { r.selected.push_back(i); r.bestValue += items[i].benefit; }
    for (int i : positiveCost) {
        if (items[i].cost > remaining) continue;                // does not fit; try the next one
        r.selected.push_back(i);
        r.bestValue += items[i].benefit;
        r.totalCost += items[i].cost;
        remaining -= items[i].cost;
    }
    mergeSort(r.selected, [](int a, int b) { return a < b; }, &r.counters);  // report ascending
    return r;
}

KnapsackResult bruteForceKnapsack(const std::vector<KnapsackItem>& items, int budget) {
    KnapsackResult r;
    int m = static_cast<int>(items.size());
    if (budget < 0 || m > 20) return r;
    for (long mask = 0; mask < (1L << m); ++mask) {
        r.counters.states++;
        int cost = 0, value = 0;
        bool ok = true;
        for (int i = 0; i < m && ok; ++i) {
            if (!(mask & (1L << i))) continue;
            ok = validItem(items[i]);
            cost += items[i].cost;
            value += items[i].benefit;
        }
        if (!ok || cost > budget || value <= r.bestValue) continue;
        r.bestValue = value;
        r.totalCost = cost;
        r.selected.clear();
        for (int i = 0; i < m; ++i) if (mask & (1L << i)) r.selected.push_back(i);
    }
    return r;
}

} // namespace racing
