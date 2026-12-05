// Cost.cpp - preset weights and the scalar edge cost (see Cost.h).
#include "core/Cost.h"

namespace racing {

const char* presetName(Preset p) {
    switch (p) {
        case Preset::Balanced:     return "Balanced";
        case Preset::Speed:        return "Speed";
        case Preset::Economy:      return "Economy";
        case Preset::Safety:       return "Safety";
        case Preset::DistanceOnly: return "Distance";
    }
    return "?";
}

// Weights (wd, wt, wf, wr, wo). Rationale: the emphasised criterion gets weight 4,
// the rest 0.5, so it dominates without making other criteria irrelevant.
// DistanceOnly is used by opponent 3 (minimum total distance).
CostWeights presetWeights(Preset p) {
    switch (p) {
        case Preset::Balanced:     return {1.0, 1.0, 1.0, 1.0, 1.0};
        case Preset::Speed:        return {0.5, 4.0, 0.5, 0.5, 1.0};
        case Preset::Economy:      return {0.5, 0.5, 4.0, 0.5, 1.0};
        case Preset::Safety:       return {0.5, 0.5, 0.5, 4.0, 4.0};
        case Preset::DistanceOnly: return {1.0, 0.0, 0.0, 0.0, 0.0};
    }
    return {};
}

double edgeCost(const Graph& g, int e, const CostWeights& w) {
    const Edge& ed = g.edge(e);
    double D = ed.distance / g.refDistance();
    double T = g.effectiveTime(e) / g.refTime();
    double F = g.effectiveFuel(e) / g.refFuel();
    double R = (g.effectiveDifficulty(e) - 1) / 4.0;
    double O = g.obstaclePenalty(e);
    return w.wd * D + w.wt * T + w.wf * F + w.wr * R + w.wo * O;
}

RouteTotals routeTotals(const Graph& g, const std::vector<int>& edgePath, const CostWeights& w) {
    RouteTotals t;
    for (int e : edgePath) {
        t.distance += g.edge(e).distance;
        t.time     += g.effectiveTime(e);
        t.fuel     += g.effectiveFuel(e);
        t.cost     += edgeCost(g, e, w);
    }
    return t;
}

} // namespace racing
