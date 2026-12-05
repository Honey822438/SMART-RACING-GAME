// M5 tests: union-find, Kruskal MST (vs brute force) and the backtracking track generator.
#include "TestFramework.h"
#include "algo/DFS.h"
#include "algo/Kruskal.h"
#include "algo/TrackGenerator.h"
#include "algo/TrackValidator.h"
#include "algo/UnionFind.h"
#include <cmath>
#include <random>
using namespace racing;

TEST(unionfind_basics) {
    UnionFind uf(5);
    CHECK(uf.setCount() == 5);
    CHECK(uf.unite(0, 1) && uf.unite(2, 3) && uf.unite(1, 3));
    CHECK(!uf.unite(0, 2));                                  // already connected
    CHECK(uf.find(0) == uf.find(3) && uf.find(4) != uf.find(0));
    CHECK(uf.setCount() == 2);
}

TEST(kruskal_small_known_tree) {
    // Square 0-1-2-3 with diagonal; weights chosen so MST = {0-1, 1-2, 2-3} = 1+2+3.
    std::vector<CandidateEdge> c = {{0, 0, 1, 1}, {1, 1, 2, 2}, {2, 2, 3, 3}, {3, 3, 0, 4}, {4, 0, 2, 5}};
    MstResult r = kruskalMST(4, c);
    CHECK(r.spanning && r.components == 1 && r.chosen.size() == 3 && r.totalWeight == 6);
}

TEST(kruskal_disconnected_gives_forest) {
    std::vector<CandidateEdge> c = {{0, 0, 1, 1}, {1, 2, 3, 1}};
    MstResult r = kruskalMST(5, c);                          // {0,1} {2,3} {4}
    CHECK(!r.spanning && r.components == 3 && r.chosen.size() == 2);
}

TEST(kruskal_edge_cases_and_ties) {
    CHECK(kruskalMST(1, {}).spanning);                       // single vertex: empty tree
    CHECK(kruskalMST(0, {}).chosen.empty());
    std::vector<CandidateEdge> loops = {{0, 0, 0, 1}, {1, 0, 7, 1}, {2, 0, 1, 3}};
    MstResult r = kruskalMST(2, loops);                      // self-loop and bad endpoint ignored
    CHECK(r.spanning && r.chosen.size() == 1 && r.chosen[0] == 2);
    std::vector<CandidateEdge> tie = {{5, 0, 1, 2}, {3, 0, 1, 2}};
    CHECK(kruskalMST(2, tie).chosen[0] == 1);                // equal weight: lower id (3) first
}

// Oracle: minimum weight over all (n-1)-edge subsets that connect every vertex.
static double bruteMst(int n, const std::vector<CandidateEdge>& c) {
    double best = -1;
    int m = static_cast<int>(c.size());
    for (long mask = 0; mask < (1L << m); ++mask) {
        int count = 0;
        for (int i = 0; i < m; ++i) count += (mask >> i) & 1;
        if (count != n - 1) continue;
        UnionFind uf(n);
        double w = 0;
        for (int i = 0; i < m; ++i) if ((mask >> i) & 1) { uf.unite(c[i].u, c[i].v); w += c[i].weight; }
        if (uf.setCount() == 1 && (best < 0 || w < best)) best = w;
    }
    return best;
}

TEST(kruskal_matches_bruteforce_random) {
    std::mt19937 rng(11);
    for (int trial = 0; trial < 150; ++trial) {
        int n = 2 + static_cast<int>(rng() % 5), m = static_cast<int>(rng() % 11);
        std::vector<CandidateEdge> c;
        for (int i = 0; i < m; ++i) {
            int u = static_cast<int>(rng() % n), v = static_cast<int>(rng() % n);
            if (u == v) continue;
            c.push_back({static_cast<int>(c.size()), u, v, static_cast<double>(rng() % 6)});   // many ties
        }
        MstResult r = kruskalMST(n, c);
        double expected = bruteMst(n, c);
        CHECK(r.spanning == (expected >= 0));
        if (r.spanning) CHECK(std::fabs(r.totalWeight - expected) < 1e-9);
        CHECK(static_cast<int>(r.chosen.size()) == n - r.components);
    }
}

// ---------------- generator ----------------
static bool sameGraph(const Graph& a, const Graph& b) {
    if (a.vertexCount() != b.vertexCount() || a.edgeCount() != b.edgeCount()) return false;
    for (int v = 0; v < a.vertexCount(); ++v)
        if (a.vertex(v).x != b.vertex(v).x || a.vertex(v).y != b.vertex(v).y || a.vertex(v).type != b.vertex(v).type ||
            a.vertex(v).checkpointOrder != b.vertex(v).checkpointOrder) return false;
    for (int e = 0; e < a.edgeCount(); ++e)
        if (a.edge(e).from != b.edge(e).from || a.edge(e).to != b.edge(e).to || a.edge(e).fuelCost != b.edge(e).fuelCost ||
            a.edge(e).difficulty != b.edge(e).difficulty || a.edge(e).directed != b.edge(e).directed) return false;
    return true;
}

TEST(generator_produces_valid_tracks) {
    for (unsigned seed = 1; seed <= 6; ++seed) {
        GeneratorParams p; p.seed = seed;
        GeneratorResult r = generateTrack(p);
        CHECK(r.ok);
        if (!r.ok) continue;
        CHECK(validateTrackPlayable(r.graph).empty());      // independent re-validation
        CHECK(r.graph.checkpointCount() == 10);
        int shortcuts = 0, oneWay = 0;
        for (const Edge& e : r.graph.edges()) { shortcuts += e.isShortcut; oneWay += e.directed; }
        CHECK(shortcuts >= 2 && oneWay >= 1);
        CHECK(r.mst.spanning && static_cast<int>(r.mst.chosen.size()) == p.vertices - 1);
        // Obstacles: not bridges, not shortcuts, no shared endpoints (pruning rule P6).
        for (size_t i = 0; i < r.obstacleEdges.size(); ++i) {
            const Edge& e = r.graph.edge(r.obstacleEdges[i]);
            CHECK(!e.isShortcut && e.difficulty == 4);
            CHECK(reachableAvoiding(r.graph, e.from, e.to, e.id) && reachableAvoiding(r.graph, e.to, e.from, e.id));
            for (size_t j = 0; j < i; ++j) {
                const Edge& f = r.graph.edge(r.obstacleEdges[j]);
                CHECK(e.from != f.from && e.from != f.to && e.to != f.from && e.to != f.to);
            }
        }
    }
}

TEST(generator_is_deterministic) {
    GeneratorParams p; p.seed = 77;
    GeneratorResult a = generateTrack(p), b = generateTrack(p);
    CHECK(a.ok && b.ok && sameGraph(a.graph, b.graph) && a.log == b.log);
    p.seed = 78;
    CHECK(!sameGraph(a.graph, generateTrack(p).graph));
}

TEST(generator_logs_rejected_candidates) {
    GeneratorParams p; p.kNearest = 2; p.extraEdges = 2;
    p.seed = 4;                                              // attempt 1: disconnected candidates
    GeneratorResult forest = generateTrack(p);
    CHECK(forest.ok && forest.attempts >= 2);
    CHECK(forest.log[0].find("spanning forest") != std::string::npos);
    p.seed = 5;                                              // attempt 1: validator rejects fuel
    GeneratorResult fuel = generateTrack(p);
    CHECK(fuel.ok && fuel.attempts >= 2);
    CHECK(fuel.log[0].find("validator") != std::string::npos);
}

TEST(generator_impossible_constraints_terminate) {
    GeneratorParams p; p.seed = 3; p.vertices = 8; p.maxAttempts = 3;   // 8 vertices cannot hold 16 roles
    GeneratorResult r = generateTrack(p);
    CHECK(!r.ok && r.attempts == 3 && r.log.size() == 3);
    for (const std::string& line : r.log) CHECK(line.find("rejected") != std::string::npos);
}
