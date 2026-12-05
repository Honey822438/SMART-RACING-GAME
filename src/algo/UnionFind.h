// UnionFind.h - disjoint-set union (supporting data structure for Kruskal).
// Path compression + union by rank: any sequence of m operations on n elements costs
// O(m * alpha(n)) - effectively constant per operation.
#pragma once
#include "algo/Counters.h"
#include <vector>

namespace racing {

class UnionFind {
public:
    explicit UnionFind(int n);
    // Representative of x's set; compresses the path so later finds are faster.
    int find(int x);
    // Merges the sets of a and b; returns false if they were already in the same set.
    bool unite(int a, int b);
    int setCount() const { return sets_; }
    Counters counters;            // comparisons = parent-pointer steps followed
private:
    std::vector<int> parent_, rank_;
    int sets_;
};

} // namespace racing
