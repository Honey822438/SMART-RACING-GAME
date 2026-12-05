// ShortestPath.h - Dijkstra and A* on the scalar route cost (PDF §5.2, checklist #3, #4).
// Both use the hand-written MinHeap with LAZY decrease-key: a better distance pushes a
// new entry; stale entries (key > current best) are skipped when popped.
#pragma once
#include "algo/BFS.h"       // Path
#include "algo/Counters.h"
#include "core/Cost.h"
#include "core/Graph.h"
#include <vector>

namespace racing {

struct ShortestPathResult {
    Path path;                    // found=false if unreachable
    double cost = 0;              // exact optimised cost = sum of edgeCost on the path
    std::vector<double> dist;     // best known cost per vertex (infinity if not reached)
    std::vector<int> parentEdge;
    Counters counters;            // expanded, relaxed, heapPushes, heapPops, edgesExamined
};

// Dijkstra from s. If t >= 0 stops when t is popped (settled); t < 0 settles everything.
// Requires non-negative costs (guaranteed by Cost.h). O((V+E) log V) time, O(V+E) heap space
// with lazy deletion. Ties: lower cost first, then lower vertex id (deterministic).
ShortestPathResult dijkstra(const Graph& g, int s, int t, const CostWeights& w,
                            const StepCallback& onStep = nullptr);

// Largest r such that cost(e) >= r * straightLine(e) for every open edge with
// straightLine > 0 (= min over those edges of cost/length). O(E).
// Then h(v) = r * straightLine(v, t) is admissible AND consistent:
//   h(u) - h(v) <= r*|uv| <= cost(u,v)   (triangle inequality).
// Returns 0 if some such edge costs 0 (then h = 0, A* behaves like Dijkstra).
double heuristicRatio(const Graph& g, const CostWeights& w);

// A* from s to t with h(v) = ratio * straightLine(v, t). ratio < 0 -> computed by
// heuristicRatio. Consistent heuristic => each vertex is expanded at most once (closed
// set, no reopening). Same optimal cost as Dijkstra. Worst case O((V+E) log V).
ShortestPathResult astar(const Graph& g, int s, int t, const CostWeights& w, double ratio = -1,
                         const StepCallback& onStep = nullptr);

} // namespace racing
