// M1 tests: graph data model, dynamic updates and overlapping effects (PDF §3.1, §4.5).
#include "TestFramework.h"
#include "core/Config.h"
#include "core/Graph.h"
#include <cmath>
using namespace racing;

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

TEST(graph_single_vertex) {
    Graph g;
    int v = g.addVertex(0, 0, VertexType::Start);
    CHECK(v == 0);
    CHECK(g.vertexCount() == 1 && g.edgeCount() == 0);
    CHECK(g.outEdges(0).empty());
    CHECK(g.neighbors(0).empty());
}

TEST(graph_rejects_bad_endpoints) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    CHECK(g.addEdge(0, 5, 1, 1, 1, 1) == -1);
    CHECK(g.addEdge(-1, 0, 1, 1, 1, 1) == -1);
    CHECK(g.edgeCount() == 0);
}

TEST(graph_undirected_listed_both_ways) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 1, 1, 1, 1);
    CHECK(g.outEdges(0).size() == 1 && g.outEdges(1).size() == 1);
    CHECK(g.otherEnd(e, 0) == 1 && g.otherEnd(e, 1) == 0);
}

TEST(graph_directed_listed_one_way) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    g.addEdge(0, 1, 1, 1, 1, 1, false, true);
    CHECK(g.neighbors(0).size() == 1);
    CHECK(g.neighbors(1).empty());
}

TEST(graph_block_unblock_without_rebuild) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 1, 1, 1, 1);
    CHECK(g.blockEdge(e));
    CHECK(g.edge(e).status == EdgeStatus::Blocked);
    CHECK(g.neighbors(0).empty());          // blocked edges skipped
    CHECK(g.outEdges(0).size() == 1);       // but still stored (no rebuild)
    CHECK(g.unblockEdge(e));
    CHECK(g.edge(e).status == EdgeStatus::Open);
    CHECK(g.neighbors(0).size() == 1);
}

TEST(graph_overlapping_closures_stack) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 1, 1, 1, 1);
    g.blockEdge(e);
    g.blockEdge(e);                          // two independent closures
    g.unblockEdge(e);
    CHECK(g.edge(e).status == EdgeStatus::Blocked);  // one still active
    g.unblockEdge(e);
    CHECK(g.edge(e).status == EdgeStatus::Open);
    CHECK(!g.unblockEdge(e));                // nothing left to clear
}

TEST(graph_invalid_targets_rejected) {
    Graph g;
    g.addVertex(0, 0, VertexType::FuelStation);
    CHECK(!g.blockEdge(0));
    CHECK(!g.blockEdge(-1));
    CHECK(!g.setVertexActive(3, false));
    CHECK(!g.addEffect(7, EdgeEffect{}));
    CHECK(!g.removeEffect(0, 1));
}

TEST(graph_service_vertex_toggle) {
    Graph g;
    int v = g.addVertex(0, 0, VertexType::FuelStation);
    CHECK(g.vertex(v).active);
    CHECK(g.setVertexActive(v, false));
    CHECK(!g.vertex(v).active);
    CHECK(g.setVertexActive(v, true));
    CHECK(g.vertex(v).active);
}

TEST(graph_overlapping_effects_recomputed) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 100, 10, 10, 2);
    EdgeEffect oil{1, EffectKind::OilSpill, config::kOilSpillDifficultyPenalty, config::kOilSpillSpeedFactor};
    EdgeEffect cap{2, EffectKind::SpeedRestriction, 0, config::kSpeedRestrictionFactor};
    g.addEffect(e, oil);
    g.addEffect(e, cap);
    CHECK(g.edge(e).status == EdgeStatus::Restricted);
    CHECK(g.effectiveDifficulty(e) == 4);                    // 2 + max penalty 2
    CHECK(near(g.effectiveTime(e), 10 / 0.5));               // strictest cap wins
    CHECK(near(g.effectiveFuel(e), 10 * 1.3));               // multiplier for difficulty 4
    CHECK(g.removeEffect(e, 2));                             // speed cap expires
    CHECK(near(g.effectiveTime(e), 10 / 0.7));               // oil still slows
    CHECK(g.effectiveDifficulty(e) == 4);                    // oil not erased
    CHECK(g.removeEffect(e, 1));
    CHECK(g.edge(e).status == EdgeStatus::Open);
    CHECK(g.effectiveDifficulty(e) == 2 && near(g.effectiveTime(e), 10));
}

TEST(graph_effect_difficulty_capped_at_5) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 1, 1, 1, 5);
    g.addEffect(e, EdgeEffect{1, EffectKind::OilSpill, 2, 1.0});
    CHECK(g.effectiveDifficulty(e) == 5);
}

TEST(graph_blocked_edge_with_effects_stays_blocked) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(1, 0, VertexType::Finish);
    int e = g.addEdge(0, 1, 1, 1, 1, 1);
    g.addEffect(e, EdgeEffect{1, EffectKind::OilSpill, 2, 0.7});
    g.blockEdge(e);
    CHECK(g.edge(e).status == EdgeStatus::Blocked);
    g.unblockEdge(e);
    CHECK(g.edge(e).status == EdgeStatus::Restricted);       // effect still active
}

TEST(config_fuel_multiplier) {
    CHECK(near(config::fuelMultiplier(1), 1.0));
    CHECK(near(config::fuelMultiplier(5), 1.4));
}
