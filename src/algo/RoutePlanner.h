// RoutePlanner.h - checkpoint-aware routing and route comparison (PDF §5.2).
// Rule: plan leg by leg - current vertex -> next required checkpoint -> ... -> CP K ->
// Finish - so no mandatory checkpoint can ever be skipped. Recompute from the racer's
// CURRENT state after a closure or cost change.
#pragma once
#include "algo/BFS.h"
#include "algo/ShortestPath.h"
#include "core/Cost.h"
#include "core/Graph.h"
#include <string>
#include <vector>

namespace racing {

enum class SearchAlgo { Dijkstra, AStar };

struct RoutePlan {
    bool feasible = false;
    std::vector<int> vertices;    // full route current ... Finish
    std::vector<int> edges;
    std::vector<int> legTargets;  // vertex each leg ends at (checkpoints in order, then Finish)
    int blockedLegTarget = -1;    // first unreachable leg target if infeasible
    RouteTotals totals;           // distance, time, fuel and the optimised cost
    Counters counters;            // summed over all legs
};

// Plans from `current` with `nextCheckpoint` (1..K, or K+1 = only Finish remains) to the
// Finish of the current lap. O(K * (V+E) log V).
RoutePlan planCheckpointRoute(const Graph& g, int current, int nextCheckpoint,
                              const CostWeights& w, SearchAlgo algo = SearchAlgo::Dijkstra);

// Plans the rest of the RACE: the current lap (as above) followed by `extraLaps` full laps
// Finish -> CP1 -> ... -> CPK -> Finish. Used by the fuel planner so refuelling is not myopic.
// O((laps*K) * (V+E) log V).
RoutePlan planRaceRoute(const Graph& g, int current, int nextCheckpoint, int extraLaps,
                        const CostWeights& w, SearchAlgo algo = SearchAlgo::Dijkstra);

// One shortest-path leg s->t with the chosen algorithm. O((V+E) log V).
ShortestPathResult shortestLeg(const Graph& g, int s, int t, const CostWeights& w, SearchAlgo algo);

// A candidate route for the comparison panel. `cost` is under the weights named in
// `costPreset` - the exact cost that route's algorithm optimised (BFS/DFS routes are
// costed under Balanced and say so).
struct RouteOption {
    std::string label;
    Path path;
    Preset costPreset = Preset::Balanced;
    RouteTotals totals;
};

// Candidates s->t: Dijkstra under each of the 4 presets, the BFS fewest-edges route, and up
// to `alternatives` DFS-enumerated alternatives that differ from the Balanced route.
std::vector<RouteOption> compareRoutes(const Graph& g, int s, int t, int alternatives = 1);

// True if edge e appears in route edges at index >= fromIndex (remaining part). O(L).
bool routeUsesEdge(const std::vector<int>& edges, size_t fromIndex, int e);
// True if every remaining edge is still open. O(L).
bool routeStillOpen(const Graph& g, const std::vector<int>& edges, size_t fromIndex);

} // namespace racing
