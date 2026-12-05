// BFS.h - breadth-first search (PDF §5.1, checklist #1).
// Finds reachability and the path with the MINIMUM NUMBER OF EDGES (unweighted).
// It does NOT minimise distance, time or the weighted route cost (that is Dijkstra/A*).
#pragma once
#include "algo/Counters.h"
#include "core/Graph.h"
#include <vector>

namespace racing {

struct BfsResult {
    std::vector<int> dist;        // edges from source; -1 = unreachable
    std::vector<int> parentEdge;  // edge used to reach each vertex; -1 for source/unreached
    std::vector<int> order;       // vertices in visiting order
    Counters counters;
};

// A path as vertex and edge sequences; found=false means unreachable.
struct Path {
    bool found = false;
    std::vector<int> vertices;    // s ... t
    std::vector<int> edges;       // edge ids, size = vertices.size()-1
};

// BFS from s over open edges. Time O(V+E), extra space O(V). Invalid s -> all unreachable.
BfsResult bfs(const Graph& g, int s, const StepCallback& onStep = nullptr);

// Rebuilds the path s->t from parent edges. O(path length).
Path extractPath(const Graph& g, const std::vector<int>& parentEdge, int s, int t);

// Minimum-edge-count path from s to t (stops early when t is dequeued). O(V+E).
Path bfsPath(const Graph& g, int s, int t, Counters* counters = nullptr,
             const StepCallback& onStep = nullptr);

} // namespace racing
