// UnionFind.cpp - iterative find with full path compression, union by rank.
#include "algo/UnionFind.h"

namespace racing {

UnionFind::UnionFind(int n) : parent_(n), rank_(n, 0), sets_(n) {
    for (int i = 0; i < n; ++i) parent_[i] = i;      // every element starts alone
}

int UnionFind::find(int x) {
    int root = x;
    while (parent_[root] != root) { root = parent_[root]; counters.comparisons++; }
    while (parent_[x] != root) {                      // second pass: point everything at root
        int next = parent_[x];
        parent_[x] = root;
        x = next;
    }
    return root;
}

bool UnionFind::unite(int a, int b) {
    int ra = find(a), rb = find(b);
    if (ra == rb) return false;                       // same set: edge would form a cycle
    if (rank_[ra] < rank_[rb]) { int t = ra; ra = rb; rb = t; }
    parent_[rb] = ra;                                 // attach shorter tree under taller
    if (rank_[ra] == rank_[rb]) rank_[ra]++;
    --sets_;
    return true;
}

} // namespace racing
