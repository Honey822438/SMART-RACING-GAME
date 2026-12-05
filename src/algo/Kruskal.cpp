// Kruskal.cpp - MST via merge-sorted edges and union-find.
#include "algo/Kruskal.h"
#include "algo/MergeSort.h"
#include "algo/UnionFind.h"

namespace racing {

namespace {
struct ByWeightThenId {
    const std::vector<CandidateEdge>* edges;
    bool operator()(int a, int b) const {
        const CandidateEdge& x = (*edges)[a];
        const CandidateEdge& y = (*edges)[b];
        if (x.weight != y.weight) return x.weight < y.weight;
        return x.id < y.id;
    }
};
}

MstResult kruskalMST(int vertexCount, const std::vector<CandidateEdge>& candidates, const StepCallback& onStep) {
    MstResult r;
    if (vertexCount <= 0) return r;
    std::vector<int> order(candidates.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    mergeSort(order, ByWeightThenId{&candidates}, &r.counters);

    UnionFind uf(vertexCount);
    for (int idx : order) {
        const CandidateEdge& e = candidates[idx];
        r.counters.edgesExamined++;
        bool valid = e.u >= 0 && e.v >= 0 && e.u < vertexCount && e.v < vertexCount && e.u != e.v;
        if (valid && uf.unite(e.u, e.v)) {            // joins two trees -> keep it
            r.chosen.push_back(idx);
            r.totalWeight += e.weight;
            if (onStep) onStep({StepKind::Found, e.u, idx, e.weight});
            if (static_cast<int>(r.chosen.size()) == vertexCount - 1) break;  // tree complete
        } else if (onStep) {
            onStep({StepKind::Skip, e.u, idx, e.weight});                     // would make a cycle
        }
    }
    r.components = uf.setCount();
    r.spanning = (r.components == 1);
    r.counters.comparisons += uf.counters.comparisons;
    return r;
}

} // namespace racing
