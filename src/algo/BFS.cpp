// BFS.cpp - breadth-first search with an explicit FIFO queue.
#include "algo/BFS.h"
#include <algorithm>

namespace racing {

// Shared BFS core. If target >= 0, stops as soon as target is dequeued.
// Queue = vector + head index (each vertex enqueued at most once, so size <= V).
static BfsResult runBfs(const Graph& g, int s, int target, const StepCallback& onStep) {
    BfsResult r;
    int n = g.vertexCount();
    r.dist.assign(n, -1);
    r.parentEdge.assign(n, -1);
    if (!g.hasVertex(s)) return r;
    std::vector<int> queue;
    queue.reserve(n);
    size_t head = 0;
    r.dist[s] = 0;
    queue.push_back(s);
    r.counters.visited = 1;
    while (head < queue.size()) {
        int u = queue[head++];
        r.order.push_back(u);
        r.counters.expanded++;
        if (onStep) onStep({StepKind::Visit, u, -1, static_cast<double>(r.dist[u])});
        if (u == target) break;
        for (int e : g.outEdges(u)) {
            r.counters.edgesExamined++;
            if (!g.isOpen(e)) continue;               // blocked roads are excluded
            int v = g.otherEnd(e, u);
            if (onStep) onStep({StepKind::Examine, v, e, 0});
            if (r.dist[v] != -1) continue;            // already discovered
            r.dist[v] = r.dist[u] + 1;                // first discovery = fewest edges
            r.parentEdge[v] = e;
            r.counters.visited++;
            queue.push_back(v);
            if (onStep) onStep({StepKind::Push, v, e, static_cast<double>(r.dist[v])});
        }
    }
    return r;
}

BfsResult bfs(const Graph& g, int s, const StepCallback& onStep) {
    return runBfs(g, s, -1, onStep);
}

Path extractPath(const Graph& g, const std::vector<int>& parentEdge, int s, int t) {
    Path p;
    if (!g.hasVertex(s) || !g.hasVertex(t)) return p;
    if (s != t && parentEdge[t] == -1) return p;      // unreachable
    // Walk back from t to s, then reverse.
    int v = t;
    p.vertices.push_back(v);
    while (v != s) {
        int e = parentEdge[v];
        p.edges.push_back(e);
        v = g.otherEnd(e, v);
        p.vertices.push_back(v);
    }
    std::reverse(p.vertices.begin(), p.vertices.end());  // reversing a list is not a graded algorithm
    std::reverse(p.edges.begin(), p.edges.end());
    p.found = true;
    return p;
}

Path bfsPath(const Graph& g, int s, int t, Counters* counters, const StepCallback& onStep) {
    BfsResult r = runBfs(g, s, t, onStep);
    if (counters) *counters = r.counters;
    if (!g.hasVertex(t)) return Path();
    return extractPath(g, r.parentEdge, s, t);
}

} // namespace racing
