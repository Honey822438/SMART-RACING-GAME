// RoutePlanner.cpp - leg-by-leg checkpoint routing and route comparison.
#include "algo/RoutePlanner.h"
#include "algo/DFS.h"

namespace racing {

ShortestPathResult shortestLeg(const Graph& g, int s, int t, const CostWeights& w, SearchAlgo algo) {
    return algo == SearchAlgo::AStar ? astar(g, s, t, w) : dijkstra(g, s, t, w);
}

// Adds b's counters into a.
static void addCounters(Counters& a, const Counters& b) {
    a.visited += b.visited; a.edgesExamined += b.edgesExamined; a.expanded += b.expanded;
    a.relaxed += b.relaxed; a.heapPushes += b.heapPushes; a.heapPops += b.heapPops;
    a.comparisons += b.comparisons; a.swaps += b.swaps; a.states += b.states;
}

RoutePlan planCheckpointRoute(const Graph& g, int current, int nextCheckpoint,
                              const CostWeights& w, SearchAlgo algo) {
    RoutePlan plan;
    int finish = g.findVertexOfType(VertexType::Finish);
    int k = g.checkpointCount();
    if (!g.hasVertex(current) || finish < 0 || nextCheckpoint < 1) return plan;
    for (int order = nextCheckpoint; order <= k; ++order) plan.legTargets.push_back(g.checkpointVertex(order));
    plan.legTargets.push_back(finish);

    plan.vertices.push_back(current);
    int at = current;
    for (int target : plan.legTargets) {
        ShortestPathResult leg = shortestLeg(g, at, target, w, algo);
        addCounters(plan.counters, leg.counters);
        if (!leg.path.found) {                       // closure cut this leg: report, do not guess
            plan.blockedLegTarget = target;
            plan.vertices.clear(); plan.edges.clear();
            plan.totals = RouteTotals();
            return plan;
        }
        for (size_t i = 1; i < leg.path.vertices.size(); ++i) plan.vertices.push_back(leg.path.vertices[i]);
        for (int e : leg.path.edges) plan.edges.push_back(e);
        at = target;
    }
    plan.feasible = true;
    plan.totals = routeTotals(g, plan.edges, w);     // same edgeCost the search minimised
    return plan;
}

RoutePlan planRaceRoute(const Graph& g, int current, int nextCheckpoint, int extraLaps,
                        const CostWeights& w, SearchAlgo algo) {
    RoutePlan plan = planCheckpointRoute(g, current, nextCheckpoint, w, algo);
    int finish = g.findVertexOfType(VertexType::Finish);
    for (int lap = 0; lap < extraLaps && plan.feasible; ++lap) {
        RoutePlan next = planCheckpointRoute(g, finish, 1, w, algo);
        addCounters(plan.counters, next.counters);
        if (!next.feasible) { plan.feasible = false; plan.blockedLegTarget = next.blockedLegTarget; break; }
        for (size_t i = 1; i < next.vertices.size(); ++i) plan.vertices.push_back(next.vertices[i]);
        for (int e : next.edges) plan.edges.push_back(e);
        for (int t : next.legTargets) plan.legTargets.push_back(t);
    }
    if (!plan.feasible) { plan.vertices.clear(); plan.edges.clear(); plan.totals = RouteTotals(); return plan; }
    plan.totals = routeTotals(g, plan.edges, w);
    return plan;
}

std::vector<RouteOption> compareRoutes(const Graph& g, int s, int t, int alternatives) {
    std::vector<RouteOption> options;
    const Preset presets[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety};
    for (Preset p : presets) {
        ShortestPathResult r = dijkstra(g, s, t, presetWeights(p));
        if (!r.path.found) continue;
        options.push_back({std::string("Dijkstra ") + presetName(p), r.path, p,
                           routeTotals(g, r.path.edges, presetWeights(p))});
    }
    if (options.empty()) return options;             // unreachable: nothing to compare
    const CostWeights balanced = presetWeights(Preset::Balanced);
    Path fewest = bfsPath(g, s, t);
    options.push_back({"BFS fewest edges", fewest, Preset::Balanced, routeTotals(g, fewest.edges, balanced)});
    std::vector<Path> alts = alternativeRoutes(g, s, t, options[0].path.edges, alternatives, 12);
    for (size_t i = 0; i < alts.size(); ++i)
        options.push_back({"DFS alternative " + std::to_string(i + 1), alts[i], Preset::Balanced,
                           routeTotals(g, alts[i].edges, balanced)});
    return options;
}

bool routeUsesEdge(const std::vector<int>& edges, size_t fromIndex, int e) {
    for (size_t i = fromIndex; i < edges.size(); ++i) if (edges[i] == e) return true;
    return false;
}

bool routeStillOpen(const Graph& g, const std::vector<int>& edges, size_t fromIndex) {
    for (size_t i = fromIndex; i < edges.size(); ++i) if (!g.isOpen(edges[i])) return false;
    return true;
}

} // namespace racing
