// DFS.h - depth-first search and its applications (PDF §5.1, checklist #2):
// traversal order, cycle detection, connected components, dead-end analysis and
// bounded enumeration of alternative simple routes.
#pragma once
#include "algo/BFS.h"   // Path
#include "algo/Counters.h"
#include "core/Graph.h"
#include <vector>

namespace racing {

struct DfsResult {
    std::vector<int> order;       // discovery order from s
    std::vector<bool> reached;    // reached[v] = v reachable from s over open edges
    Counters counters;
};

// Iterative DFS (explicit stack, no recursion) from s. Time O(V+E), extra space O(V).
DfsResult dfs(const Graph& g, int s, const StepCallback& onStep = nullptr);

struct CycleResult {
    bool hasCycle = false;
    int fromVertex = -1, toVertex = -1, viaEdge = -1;  // the back edge that closes a cycle
    Counters counters;
};
// Detects a cycle over open edges, from every start vertex. Grey/black colouring: an
// edge to a GREY (on-stack) vertex closes a cycle. Going back along the SAME undirected
// edge we arrived by is not a cycle; two different edges between u and v are. O(V+E).
CycleResult detectCycle(const Graph& g, const StepCallback& onStep = nullptr);

struct ComponentsResult {
    int count = 0;
    std::vector<int> label;       // component index per vertex (0..count-1)
    Counters counters;
};
// Connected components of the UNDIRECTED view (one-way roads count as links), over open
// edges. Builds a temporary undirected adjacency list. O(V+E) time and space.
ComponentsResult connectedComponents(const Graph& g);

// True if t is reachable from s over open edges, never using edge `forbiddenEdge`
// (-1 = none). DFS, O(V+E).
bool reachableAvoiding(const Graph& g, int s, int t, int forbiddenEdge, Counters* counters = nullptr);

// Dead-end analysis. A non-mandatory vertex v (not Start/Finish/Checkpoint) is a dead end if
// a car can drive into v along some open edge e and then cannot reach the finish without
// reversing, i.e. the finish is unreachable from v when e may not be used again.
// Vertices that cannot reach the finish at all are dead ends too.
// Time O(E * (V+E)) (one DFS per arrival edge) - fine for circuits of ~20-100 vertices.
std::vector<int> findDeadEnds(const Graph& g, int finish, Counters* counters = nullptr);

struct RouteEnumeration {
    std::vector<Path> routes;     // simple s->t paths in deterministic (adjacency) order
    bool truncated = false;       // true if a limit was hit (more routes may exist)
    Counters counters;            // states = partial paths explored
};
// Enumerates simple s->t paths with at most maxEdges edges, stopping after maxRoutes routes
// or after maxStates partial paths have been explored. The number of simple paths can be
// EXPONENTIAL, so all three limits are mandatory: maxRoutes/maxEdges alone do not bound the
// work when few routes exist (the search would still try every short path).
// Time O(maxStates * deg) at most.
constexpr long kDefaultMaxRouteStates = 200000;
RouteEnumeration enumerateRoutes(const Graph& g, int s, int t, int maxRoutes, int maxEdges,
                                 long maxStates = kDefaultMaxRouteStates);

// Alternative routes: enumerated s->t paths whose edge list differs from mainEdges
// (differs by at least one edge, PDF §5.1).
std::vector<Path> alternativeRoutes(const Graph& g, int s, int t, const std::vector<int>& mainEdges,
                                    int maxRoutes, int maxEdges);

} // namespace racing
