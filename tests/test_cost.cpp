// M1 tests: normalised scalar cost and presets (PDF §3.3).
#include "TestFramework.h"
#include "core/Cost.h"
#include <cmath>
using namespace racing;

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

// Two-edge graph: e0 = long easy road, e1 = short hard road.
static Graph twoEdges() {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(10, 0, VertexType::Finish);
    g.addEdge(0, 1, 200, 10, 10, 1);
    g.addEdge(0, 1, 100, 20, 5, 5);
    g.computeReferenceValues();
    return g;
}

TEST(cost_reference_values_are_maxima) {
    Graph g = twoEdges();
    CHECK(near(g.refDistance(), 200));
    CHECK(near(g.refTime(), 20));
    CHECK(near(g.refFuel(), 10 * 1.0 > 5 * 1.4 ? 10 : 7));
}

TEST(cost_formula_balanced) {
    Graph g = twoEdges();
    CostWeights w = presetWeights(Preset::Balanced);
    // e0: D=1, T=0.5, F=1, R=0, O=0
    CHECK(near(edgeCost(g, 0, w), 1 + 0.5 + 1 + 0 + 0));
    // e1: D=0.5, T=1, F=7/10, R=1, O=0
    CHECK(near(edgeCost(g, 1, w), 0.5 + 1 + 0.7 + 1));
}

TEST(cost_nonnegative_all_presets) {
    Graph g = twoEdges();
    Preset all[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety, Preset::DistanceOnly};
    for (Preset p : all) {
        CostWeights w = presetWeights(p);
        CHECK(w.wd >= 0 && w.wt >= 0 && w.wf >= 0 && w.wr >= 0 && w.wo >= 0);
        for (int e = 0; e < g.edgeCount(); ++e) CHECK(edgeCost(g, e, w) >= 0);
    }
}

TEST(cost_zero_weights_give_zero_cost) {
    Graph g = twoEdges();
    CostWeights zero{0, 0, 0, 0, 0};
    CHECK(near(edgeCost(g, 0, zero), 0));
}

TEST(cost_zero_attribute_edge) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(0, 0, VertexType::Finish);
    g.addEdge(0, 1, 0, 0, 0, 1);            // zero-length connector
    g.computeReferenceValues();              // all maxima 0 -> replaced by 1 (no division by 0)
    CHECK(near(edgeCost(g, 0, presetWeights(Preset::Balanced)), 0));
}

TEST(cost_obstacle_raises_cost) {
    Graph g = twoEdges();
    CostWeights w = presetWeights(Preset::Safety);
    double before = edgeCost(g, 0, w);
    g.addEffect(0, EdgeEffect{9, EffectKind::OilSpill, 2, 0.7});
    CHECK(edgeCost(g, 0, w) > before);
    g.removeEffect(0, 9);
    CHECK(near(edgeCost(g, 0, w), before));  // fully restored after expiry
}

TEST(cost_presets_prefer_different_edges) {
    Graph g = twoEdges();
    // Speed (time-heavy) prefers fast e0; distance-only prefers short e1.
    CHECK(edgeCost(g, 0, presetWeights(Preset::Speed)) < edgeCost(g, 1, presetWeights(Preset::Speed)));
    CHECK(edgeCost(g, 1, presetWeights(Preset::DistanceOnly)) < edgeCost(g, 0, presetWeights(Preset::DistanceOnly)));
}

TEST(cost_route_totals_sum_edges) {
    Graph g = twoEdges();
    CostWeights w = presetWeights(Preset::Balanced);
    RouteTotals t = routeTotals(g, {0, 1}, w);
    CHECK(near(t.distance, 300));
    CHECK(near(t.time, 30));
    CHECK(near(t.fuel, 10 + 7));
    CHECK(near(t.cost, edgeCost(g, 0, w) + edgeCost(g, 1, w)));
    CHECK(near(routeTotals(g, {}, w).cost, 0));
}
