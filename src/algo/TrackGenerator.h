// TrackGenerator.h - automatic circuit generation (PDF §5.4, checklist #7 backtracking,
// #8 Kruskal; Advanced Challenge 1).
// Pipeline per attempt:
//   1. place vertices (seeded RNG, minimum separation)
//   2. candidate UNDIRECTED roads = k nearest neighbours of each vertex
//   3. Kruskal MST backbone (a disconnected candidate graph gives a FOREST -> rejected)
//   4. extra roads (shortest non-tree candidates within max degree) -> cycles/alternatives
//   5. two shortcuts: short chords between vertices >= 3 hops apart; the first is ONE-WAY
//      (added after the MST, so directed reachability is validated later)
//   6. a dead-end spur vertex
//   7. BACKTRACKING placement of Finish, Start, ordered checkpoints, fuel stations, nitro
//      pickups and obstacle roads, with pruning (see TrackGenerator.cpp)
//   8. fuel scaled so one lap needs ~targetLapFuel, then validateTrackPlayable
//      (ordered checkpoint reachability in the DIRECTED graph, lap return, cycle, dead end,
//      >= 2 routes, feasible fuel plan). Failure -> log reason, retry (up to maxAttempts).
#pragma once
#include "algo/Counters.h"
#include "algo/Kruskal.h"
#include "core/Graph.h"
#include <string>
#include <vector>

namespace racing {

struct GeneratorParams {
    unsigned seed = 2026;
    int vertices = 24;            // placed vertices (the dead-end spur is extra)
    double width = 1000, height = 700, margin = 60, minSeparation = 95;
    int kNearest = 4;             // candidate roads per vertex
    int extraEdges = 6;           // non-tree roads added for cycles/alternatives
    int maxDegree = 4;            // pruning: no vertex gets more than this many roads
    int checkpoints = 10;
    int fuelStations = 2;
    int nitroPickups = 2;
    int obstacles = 2;            // hazard roads (difficulty 4), never on a bridge
    int minFuelSpacing = 3;       // pruning: fuel stations at least this many hops apart
    int maxAttempts = 20;         // retry limit
    long backtrackBudget = 200000;// max backtracking nodes per attempt
    double targetLapFuel = 70;
};

struct GeneratorResult {
    bool ok = false;
    Graph graph;
    int attempts = 0;
    std::vector<std::string> log;   // one line per attempt (accepted / rejected + reason)
    std::vector<int> obstacleEdges;
    MstResult mst;                  // backbone of the accepted (or last) attempt
    Counters counters;              // states = backtracking nodes, plus MST counters
};

// Deterministic for a given params.seed. Time per attempt dominated by validation
// (O(E(V+E)) dead-end analysis) and backtracking (exponential worst case, pruned).
GeneratorResult generateTrack(const GeneratorParams& params);

} // namespace racing
