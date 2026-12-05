// Cost.h - scalar route cost with normalised attributes (PDF §3.3).
//   cost(e) = wd*D/Dref + wt*T/Tref + wf*F/Fref + wr*(diff-1)/4 + wo*O
// D = distance, T = effective time, F = effective fuel, diff = effective difficulty,
// O = obstacle penalty (0/1). Dref/Tref/Fref = max base value on the circuit, so each
// term is roughly in [0,1]. All weights >= 0, hence cost >= 0 and Dijkstra applies.
// The SAME function is used for routing and for the cost shown to the player.
#pragma once
#include "core/Graph.h"
#include <vector>

namespace racing {

enum class Preset { Balanced, Speed, Economy, Safety, DistanceOnly };

struct CostWeights {
    double wd = 1, wt = 1, wf = 1, wr = 1, wo = 1;
};

const char* presetName(Preset p);
CostWeights presetWeights(Preset p);   // table documented in Cost.cpp

// Cost of one edge under the given weights, using the graph's current effective state. O(#effects).
double edgeCost(const Graph& g, int e, const CostWeights& w);

// Totals of a route given as a list of edge ids. O(path length).
struct RouteTotals { double distance = 0, time = 0, fuel = 0, cost = 0; };
RouteTotals routeTotals(const Graph& g, const std::vector<int>& edgePath, const CostWeights& w);

} // namespace racing
