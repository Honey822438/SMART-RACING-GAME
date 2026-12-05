// Kruskal.h - minimum spanning tree/forest of an UNDIRECTED candidate graph (checklist #8).
#pragma once
#include "algo/Counters.h"
#include <vector>

namespace racing {

struct CandidateEdge {
    int id = 0;          // tie-break: lower id first among equal weights
    int u = 0, v = 0;
    double weight = 0;   // e.g. road length
};

struct MstResult {
    std::vector<int> chosen;      // indices into the candidate vector, in the order accepted
    double totalWeight = 0;
    int components = 0;           // 1 = spanning tree; > 1 = spanning FOREST (graph disconnected)
    bool spanning = false;
    Counters counters;            // comparisons/swaps of the sort + union-find steps
};

// Kruskal: sort edges by (weight, id) with the hand-written merge sort, then add each edge
// whose endpoints are in different union-find sets. O(E log E) for the sort +
// O(E alpha(V)) for union-find. Self-loops and invalid endpoints are ignored.
MstResult kruskalMST(int vertexCount, const std::vector<CandidateEdge>& candidates,
                     const StepCallback& onStep = nullptr);

} // namespace racing
