// TrackValidator.cpp - playability checks built on BFS and DFS.
#include "algo/TrackValidator.h"
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/ResourcePlanner.h"
#include "core/Config.h"
#include "core/TrackLoader.h"

namespace racing {

std::vector<Leg> lapLegs(const Graph& g) {
    std::vector<Leg> legs;
    int start = g.findVertexOfType(VertexType::Start);
    int finish = g.findVertexOfType(VertexType::Finish);
    int k = g.checkpointCount();
    if (start < 0 || finish < 0 || k == 0) return legs;
    legs.push_back({start, g.checkpointVertex(1)});
    for (int i = 1; i < k; ++i) legs.push_back({g.checkpointVertex(i), g.checkpointVertex(i + 1)});
    legs.push_back({g.checkpointVertex(k), finish});
    legs.push_back({finish, g.checkpointVertex(1)});       // lap return
    return legs;
}

int countRouteChoices(const Graph& g, int cap) {
    const int kMaxLegEdges = 12;                           // documented path-length bound
    long long total = 1;
    std::vector<Leg> legs = lapLegs(g);
    for (size_t i = 0; i + 1 < legs.size(); ++i) {        // start -> ... -> finish (skip lap return)
        int n = static_cast<int>(enumerateRoutes(g, legs[i].from, legs[i].to, cap, kMaxLegEdges).routes.size());
        total *= n;
        if (total == 0) return 0;
        if (total >= cap) return cap;
    }
    return static_cast<int>(total);
}

bool hasFeasibleFuelPlan(const Graph& g) {
    int start = g.findVertexOfType(VertexType::Start);
    for (Preset p : {Preset::Economy, Preset::Balanced, Preset::Speed, Preset::Safety, Preset::DistanceOnly}) {
        RoutePlan race = planRaceRoute(g, start, 1, config::kLaps - 1, presetWeights(p));
        if (race.feasible && planResources(g, race, config::kMaxFuel, config::kInitialNitro, 0).feasible) return true;
    }
    return false;
}

std::vector<std::string> validateTrackPlayable(const Graph& g) {
    std::vector<std::string> problems = validateTrackStructure(g);
    if (!problems.empty()) return problems;                // later checks need a sane structure
    for (const Leg& leg : lapLegs(g)) {
        if (leg.from < 0 || leg.to < 0) { problems.push_back("missing checkpoint in lap order"); continue; }
        if (!bfsPath(g, leg.from, leg.to).found)
            problems.push_back("vertex " + std::to_string(leg.to) + " unreachable from " + std::to_string(leg.from));
    }
    if (!detectCycle(g).hasCycle) problems.push_back("no cycle");
    if (connectedComponents(g).count != 1) problems.push_back("track is disconnected");
    if (findDeadEnds(g, g.findVertexOfType(VertexType::Finish)).empty()) problems.push_back("no dead end found by DFS analysis");
    if (countRouteChoices(g, 2) < 2) problems.push_back("fewer than 2 alternative start-finish routes");
    if (!hasFeasibleFuelPlan(g)) problems.push_back("no feasible fuel plan for a full race");
    return problems;
}

} // namespace racing
