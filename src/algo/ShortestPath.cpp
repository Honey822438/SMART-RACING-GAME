// ShortestPath.cpp - Dijkstra and A* with a binary min-heap and lazy decrease-key.
#include "algo/ShortestPath.h"
#include "algo/MinHeap.h"
#include <cmath>
#include <limits>

namespace racing {

namespace {
const double kInf = std::numeric_limits<double>::infinity();

// Heap entry: priority key (g for Dijkstra, f = g + h for A*), the g value, and the vertex.
struct QueueItem { double key; double g; int vertex; };
// Lower key first; equal keys -> lower vertex id (deterministic tie-break).
struct QueueLess {
    bool operator()(const QueueItem& a, const QueueItem& b) const {
        if (a.key != b.key) return a.key < b.key;
        return a.vertex < b.vertex;
    }
};

double straightLine(const Graph& g, int a, int b) {
    double dx = g.vertex(a).x - g.vertex(b).x, dy = g.vertex(a).y - g.vertex(b).y;
    return std::sqrt(dx * dx + dy * dy);
}

// Shared search loop. ratio = 0 gives plain Dijkstra (h = 0); ratio > 0 gives A*.
// `closed` marks expanded vertices; with a consistent h they are never reopened.
ShortestPathResult search(const Graph& g, int s, int t, const CostWeights& w, double ratio,
                          const StepCallback& onStep) {
    ShortestPathResult r;
    int n = g.vertexCount();
    r.dist.assign(n, kInf);
    r.parentEdge.assign(n, -1);
    if (!g.hasVertex(s) || (t >= 0 && !g.hasVertex(t))) return r;
    auto h = [&](int v) { return (t >= 0 && ratio > 0) ? ratio * straightLine(g, v, t) : 0.0; };

    std::vector<bool> closed(n, false);
    MinHeap<QueueItem, QueueLess> heap(QueueLess(), &r.counters);
    r.dist[s] = 0;
    heap.push({h(s), 0, s});
    r.counters.visited = 1;
    while (!heap.empty()) {
        QueueItem item = heap.pop();
        int u = item.vertex;
        if (closed[u] || item.g > r.dist[u]) {            // stale entry (lazy deletion)
            if (onStep) onStep({StepKind::Skip, u, -1, item.g});
            continue;
        }
        closed[u] = true;
        r.counters.expanded++;
        if (onStep) onStep({StepKind::Pop, u, -1, item.g});
        if (u == t) break;                                 // target settled: optimal
        for (int e : g.outEdges(u)) {
            r.counters.edgesExamined++;
            if (!g.isOpen(e)) continue;                    // blocked roads excluded
            int v = g.otherEnd(e, u);
            if (closed[v]) continue;
            double candidate = r.dist[u] + edgeCost(g, e, w);
            if (candidate < r.dist[v]) {                   // relaxation
                if (r.dist[v] == kInf) r.counters.visited++;
                r.dist[v] = candidate;
                r.parentEdge[v] = e;
                r.counters.relaxed++;
                heap.push({candidate + h(v), candidate, v});
                if (onStep) onStep({StepKind::Relax, v, e, candidate});
            }
        }
    }
    if (t >= 0) {
        r.path = extractPath(g, r.parentEdge, s, t);
        if (r.path.found) r.cost = r.dist[t];
    }
    return r;
}
} // namespace

ShortestPathResult dijkstra(const Graph& g, int s, int t, const CostWeights& w, const StepCallback& onStep) {
    return search(g, s, t, w, 0.0, onStep);
}

double heuristicRatio(const Graph& g, const CostWeights& w) {
    double best = kInf;
    for (const Edge& e : g.edges()) {
        if (!g.isOpen(e.id)) continue;
        double len = straightLine(g, e.from, e.to);
        if (len <= 0) continue;                            // contributes 0 to any straight-line sum
        double ratio = edgeCost(g, e.id, w) / len;
        if (ratio < best) best = ratio;
    }
    return best == kInf ? 0.0 : best;
}

ShortestPathResult astar(const Graph& g, int s, int t, const CostWeights& w, double ratio,
                         const StepCallback& onStep) {
    if (ratio < 0) ratio = heuristicRatio(g, w);
    return search(g, s, t, w, ratio, onStep);
}

} // namespace racing
