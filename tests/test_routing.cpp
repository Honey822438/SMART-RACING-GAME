// M3 tests: MinHeap, Dijkstra, A*, checkpoint routing, comparison, recalculation (PDF §5.2).
#include "TestFramework.h"
#include "algo/MinHeap.h"
#include "algo/RoutePlanner.h"
#include "algo/ShortestPath.h"
#include "core/TrackLoader.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
using namespace racing;

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9 * (1 + std::fabs(a)); }
struct IntLess { bool operator()(int a, int b) const { return a < b; } };

// ---------------- MinHeap ----------------
TEST(heap_pops_in_sorted_order_vs_std_sort) {
    std::mt19937 rng(42);
    for (int n : {0, 1, 2, 7, 100, 1000}) {
        std::vector<int> v(n);
        for (int& x : v) x = static_cast<int>(rng() % 50);           // many duplicates
        Counters c;
        MinHeap<int, IntLess> h(IntLess(), &c);
        for (int x : v) h.push(x);
        CHECK(h.size() == v.size());
        std::vector<int> out;
        while (!h.empty()) out.push_back(h.pop());
        std::sort(v.begin(), v.end());                                 // oracle (tests only)
        CHECK(out == v);
        CHECK(c.heapPushes == n && c.heapPops == n);
    }
}

TEST(heap_top_is_minimum) {
    MinHeap<int, IntLess> h;
    h.push(5); h.push(3); h.push(9);
    CHECK(h.top() == 3);
    h.pop();
    CHECK(h.top() == 5);
}

// ---------------- helpers ----------------
static Graph line(int n) {
    Graph g;
    for (int i = 0; i < n; ++i) g.addVertex(10.0 * i, 0, VertexType::Intersection);
    return g;
}
static const CostWeights kBal = presetWeights(Preset::Balanced);

// Oracle: cheapest simple path by exhaustive search (tests only, small graphs).
static void brute(const Graph& g, int u, int t, const CostWeights& w, std::vector<bool>& seen,
                  double cost, double& best) {
    if (u == t) { best = std::min(best, cost); return; }
    for (int e : g.outEdges(u)) {
        if (!g.isOpen(e)) continue;
        int v = g.otherEnd(e, u);
        if (seen[v]) continue;
        seen[v] = true;
        brute(g, v, t, w, seen, cost + edgeCost(g, e, w), best);
        seen[v] = false;
    }
}
static double bruteCost(const Graph& g, int s, int t, const CostWeights& w) {
    std::vector<bool> seen(g.vertexCount(), false);
    seen[s] = true;
    double best = std::numeric_limits<double>::infinity();
    brute(g, s, t, w, seen, 0, best);
    return best;
}

// ---------------- Dijkstra / A* edge cases ----------------
TEST(route_source_equals_target) {
    Graph g = line(2);
    g.addEdge(0, 1, 10, 1, 1, 1);
    g.computeReferenceValues();
    ShortestPathResult d = dijkstra(g, 0, 0, kBal), a = astar(g, 0, 0, kBal);
    CHECK(d.path.found && d.cost == 0 && d.path.edges.empty());
    CHECK(a.path.found && a.cost == 0 && a.path.edges.empty());
}

TEST(route_unreachable_and_invalid) {
    Graph g = line(3);
    g.addEdge(0, 1, 10, 1, 1, 1);
    g.computeReferenceValues();
    CHECK(!dijkstra(g, 0, 2, kBal).path.found);
    CHECK(!astar(g, 0, 2, kBal).path.found);
    CHECK(!dijkstra(g, 0, 9, kBal).path.found);
    CHECK(!astar(g, -1, 1, kBal).path.found);
}

TEST(route_blocked_edge_excluded) {
    Graph g = line(3);
    int direct = g.addEdge(0, 2, 20, 1, 1, 1);
    g.addEdge(0, 1, 15, 1, 1, 1); g.addEdge(1, 2, 15, 1, 1, 1);
    g.computeReferenceValues();
    CostWeights dist = presetWeights(Preset::DistanceOnly);
    CHECK(dijkstra(g, 0, 2, dist).path.edges.size() == 1);
    g.blockEdge(direct);
    ShortestPathResult d = dijkstra(g, 0, 2, dist), a = astar(g, 0, 2, dist);
    CHECK(d.path.edges.size() == 2 && !routeUsesEdge(d.path.edges, 0, direct));
    CHECK(near(d.cost, a.cost));
}

TEST(route_zero_weight_edges) {
    Graph g = line(4);
    g.addEdge(0, 1, 0, 0, 0, 1); g.addEdge(1, 2, 0, 0, 0, 1);       // zero-cost connectors
    g.addEdge(2, 0, 0, 0, 0, 1);                                     // zero-cost cycle
    g.addEdge(2, 3, 30, 3, 3, 2);
    g.computeReferenceValues();
    ShortestPathResult d = dijkstra(g, 0, 3, kBal), a = astar(g, 0, 3, kBal);
    CHECK(d.path.found && a.path.found);
    CHECK(near(d.cost, bruteCost(g, 0, 3, kBal)) && near(a.cost, d.cost));
    CHECK(heuristicRatio(g, kBal) == 0);                             // zero-cost edge -> h = 0
}

TEST(route_equal_cost_paths_deterministic) {
    // Diamond with two identical branches.
    Graph g;
    g.addVertex(0, 0, VertexType::Start); g.addVertex(10, 10, VertexType::Intersection);
    g.addVertex(10, -10, VertexType::Intersection); g.addVertex(20, 0, VertexType::Finish);
    g.addEdge(0, 1, 15, 1, 1, 1); g.addEdge(1, 3, 15, 1, 1, 1);
    g.addEdge(0, 2, 15, 1, 1, 1); g.addEdge(2, 3, 15, 1, 1, 1);
    g.computeReferenceValues();
    ShortestPathResult first = dijkstra(g, 0, 3, kBal);
    for (int i = 0; i < 5; ++i) {
        CHECK(dijkstra(g, 0, 3, kBal).path.edges == first.path.edges);
        CHECK(astar(g, 0, 3, kBal).path.edges == astar(g, 0, 3, kBal).path.edges);
    }
    CHECK(near(astar(g, 0, 3, kBal).cost, first.cost));
}

TEST(route_cost_equals_sum_of_edge_costs) {
    Graph g; std::string err;
    CHECK(loadTrack(dataPath("tracks/circuit1.txt"), g, err));
    ShortestPathResult d = dijkstra(g, 0, 10, kBal);
    CHECK(d.path.found);
    CHECK(near(d.cost, routeTotals(g, d.path.edges, kBal).cost));    // displayed == optimised
}

// Random small graph with random coordinates/attributes, zero edges, one-way and blocked roads.
static Graph randomWeighted(std::mt19937& rng, int n, int m) {
    Graph g;
    std::uniform_real_distribution<double> coord(0, 100), val(0, 50);
    std::uniform_int_distribution<int> pick(0, n - 1), diff(1, 5), coin(0, 9);
    for (int i = 0; i < n; ++i) g.addVertex(coord(rng), coord(rng), VertexType::Intersection);
    for (int i = 0; i < m; ++i) {
        int a = pick(rng), b = pick(rng);
        if (a == b) continue;
        bool zero = coin(rng) == 0;
        g.addEdge(a, b, zero ? 0 : val(rng), zero ? 0 : val(rng), zero ? 0 : val(rng), diff(rng), false, coin(rng) < 2);
    }
    for (int e = 0; e < g.edgeCount(); ++e) if (coin(rng) == 0) g.blockEdge(e);
    g.computeReferenceValues();
    return g;
}

TEST(route_dijkstra_equals_astar_equals_bruteforce) {
    std::mt19937 rng(99);
    const Preset presets[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety, Preset::DistanceOnly};
    int compared = 0;
    for (int trial = 0; trial < 300; ++trial) {
        Graph g = randomWeighted(rng, 8, 14);
        CostWeights w = presetWeights(presets[trial % 5]);
        for (int t = 1; t < g.vertexCount(); ++t) {
            double expected = bruteCost(g, 0, t, w);
            ShortestPathResult d = dijkstra(g, 0, t, w), a = astar(g, 0, t, w);
            CHECK(d.path.found == std::isfinite(expected));
            CHECK(a.path.found == d.path.found);
            if (!d.path.found) continue;
            CHECK(near(d.cost, expected));
            CHECK(near(a.cost, expected));
            CHECK(near(routeTotals(g, a.path.edges, w).cost, a.cost));
            ++compared;
        }
    }
    CHECK(compared > 500);
}

TEST(route_heuristic_is_consistent_on_circuits) {
    for (int c = 1; c <= 3; ++c) {
        Graph g; std::string err;
        CHECK(loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err));
        for (Preset p : {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety, Preset::DistanceOnly}) {
            CostWeights w = presetWeights(p);
            double r = heuristicRatio(g, w);
            CHECK(r > 0);
            int t = g.findVertexOfType(VertexType::Finish);
            auto h = [&](int v) { return r * std::hypot(g.vertex(v).x - g.vertex(t).x, g.vertex(v).y - g.vertex(t).y); };
            for (const Edge& e : g.edges()) {
                CHECK(h(e.from) <= edgeCost(g, e.id, w) + h(e.to) + 1e-9);   // h(u) <= c(u,v) + h(v)
                if (!e.directed) CHECK(h(e.to) <= edgeCost(g, e.id, w) + h(e.from) + 1e-9);
            }
        }
    }
}

TEST(route_dijkstra_equals_astar_all_pairs_on_circuits) {
    for (int c = 1; c <= 3; ++c) {
        Graph g; std::string err;
        CHECK(loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err));
        for (Preset p : {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety}) {
            CostWeights w = presetWeights(p);
            for (int s = 0; s < g.vertexCount(); ++s)
                for (int t = 0; t < g.vertexCount(); ++t) {
                    ShortestPathResult d = dijkstra(g, s, t, w), a = astar(g, s, t, w);
                    CHECK(d.path.found == a.path.found);
                    if (d.path.found) CHECK(near(d.cost, a.cost));
                }
        }
    }
}

TEST(route_long_route_on_large_grid) {
    // 40x40 grid, long diagonal query: both agree; A* never expands more than V.
    Graph g;
    const int n = 40;
    for (int r = 0; r < n; ++r) for (int c = 0; c < n; ++c) g.addVertex(c * 10.0, r * 10.0, VertexType::Intersection);
    for (int r = 0; r < n; ++r) for (int c = 0; c < n; ++c) {
        int id = r * n + c;
        if (c + 1 < n) g.addEdge(id, id + 1, 10 + (id % 7), 1 + (id % 3), 1, 1 + (id % 5));
        if (r + 1 < n) g.addEdge(id, id + n, 10 + (id % 5), 1 + (id % 4), 1, 1 + (id % 3));
    }
    g.computeReferenceValues();
    ShortestPathResult d = dijkstra(g, 0, n * n - 1, kBal), a = astar(g, 0, n * n - 1, kBal);
    CHECK(d.path.found && near(d.cost, a.cost));
    CHECK(a.counters.expanded <= n * n && d.counters.expanded <= n * n);
    CHECK(d.counters.heapPops >= d.counters.expanded);               // stale pops are counted too
    CHECK(d.counters.heapPushes == d.counters.relaxed + 1);
}

// ---------------- checkpoint routing ----------------
static Graph circuit(int c) {
    Graph g; std::string err;
    if (!loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err)) testfw::reportFailure(err.c_str(), __FILE__, __LINE__);
    return g;
}

// Positions of checkpoints in route order must be strictly increasing (no skipping).
static bool visitsCheckpointsInOrder(const Graph& g, const RoutePlan& plan, int fromOrder) {
    size_t pos = 0;
    for (int order = fromOrder; order <= g.checkpointCount(); ++order) {
        int v = g.checkpointVertex(order);
        while (pos < plan.vertices.size() && plan.vertices[pos] != v) ++pos;
        if (pos == plan.vertices.size()) return false;
    }
    return plan.vertices.back() == g.findVertexOfType(VertexType::Finish);
}

TEST(plan_visits_all_checkpoints_in_order) {
    for (int c = 1; c <= 3; ++c) {
        Graph g = circuit(c);
        int start = g.findVertexOfType(VertexType::Start);
        for (SearchAlgo algo : {SearchAlgo::Dijkstra, SearchAlgo::AStar}) {
            RoutePlan p = planCheckpointRoute(g, start, 1, kBal, algo);
            CHECK(p.feasible);
            CHECK(visitsCheckpointsInOrder(g, p, 1));
            CHECK(p.vertices.size() == p.edges.size() + 1);
            CHECK(p.legTargets.size() == static_cast<size_t>(g.checkpointCount() + 1));
            // consecutive edges connect consecutive vertices
            for (size_t i = 0; i < p.edges.size(); ++i) {
                const Edge& e = g.edge(p.edges[i]);
                CHECK(g.otherEnd(p.edges[i], p.vertices[i]) == p.vertices[i + 1]);
                CHECK(!e.directed || e.from == p.vertices[i]);           // one-way respected
            }
        }
        CHECK(near(planCheckpointRoute(g, start, 1, kBal, SearchAlgo::Dijkstra).totals.cost,
                   planCheckpointRoute(g, start, 1, kBal, SearchAlgo::AStar).totals.cost));
    }
}

TEST(plan_from_mid_race_and_finish_only) {
    Graph g = circuit(1);
    RoutePlan mid = planCheckpointRoute(g, g.checkpointVertex(4), 5, kBal);
    CHECK(mid.feasible && visitsCheckpointsInOrder(g, mid, 5));
    CHECK(mid.vertices.front() == g.checkpointVertex(4));
    RoutePlan last = planCheckpointRoute(g, g.checkpointVertex(10), 11, kBal);   // only finish left
    CHECK(last.feasible && last.legTargets.size() == 1);
    CHECK(!planCheckpointRoute(g, -3, 1, kBal).feasible);
}

TEST(plan_never_skips_checkpoint_even_if_shorter) {
    // Start - Finish are adjacent, but CP1 lies on a long detour: route must go via CP1.
    Graph g;
    int s = g.addVertex(0, 0, VertexType::Start), f = g.addVertex(10, 0, VertexType::Finish);
    int cp = g.addVertex(5, 50, VertexType::Checkpoint, 1);
    g.addEdge(s, f, 10, 1, 1, 1); g.addEdge(s, cp, 60, 6, 6, 1); g.addEdge(cp, f, 60, 6, 6, 1);
    g.computeReferenceValues();
    RoutePlan p = planCheckpointRoute(g, s, 1, kBal);
    CHECK(p.feasible && (p.vertices == std::vector<int>{s, cp, f}));
}

TEST(plan_infeasible_when_leg_cut) {
    Graph g = circuit(1);
    int c5 = g.checkpointVertex(5);
    for (const Edge& e : g.edges()) if (e.from == c5 || e.to == c5) g.blockEdge(e.id);
    RoutePlan p = planCheckpointRoute(g, g.findVertexOfType(VertexType::Start), 1, kBal);
    CHECK(!p.feasible && p.blockedLegTarget == c5 && p.edges.empty());
}

TEST(plan_presets_choose_different_full_routes) {
    Graph g = circuit(1);
    int start = g.findVertexOfType(VertexType::Start);
    RoutePlan speed = planCheckpointRoute(g, start, 1, presetWeights(Preset::Speed));
    RoutePlan safety = planCheckpointRoute(g, start, 1, presetWeights(Preset::Safety));
    RoutePlan economy = planCheckpointRoute(g, start, 1, presetWeights(Preset::Economy));
    CHECK(speed.edges != safety.edges && speed.edges != economy.edges && safety.edges != economy.edges);
    CHECK(speed.totals.time <= safety.totals.time && speed.totals.time <= economy.totals.time);
    CHECK(economy.totals.fuel <= speed.totals.fuel && economy.totals.fuel <= safety.totals.fuel);
}

TEST(plan_recalculates_after_closure_mid_race) {
    Graph g = circuit(1);
    int start = g.findVertexOfType(VertexType::Start);
    CostWeights w = presetWeights(Preset::Speed);
    RoutePlan before = planCheckpointRoute(g, start, 1, w);
    // Racer has driven the first 3 edges; close an edge further along the active route.
    size_t progress = 3;
    int closed = before.edges[6];
    CHECK(routeUsesEdge(before.edges, progress, closed));
    g.blockEdge(closed);
    CHECK(!routeStillOpen(g, before.edges, progress));
    int here = before.vertices[progress];
    int nextCp = 1;                                       // first checkpoint not yet passed
    for (size_t i = 0; i <= progress; ++i) if (g.vertex(before.vertices[i]).checkpointOrder == nextCp) ++nextCp;
    RoutePlan after = planCheckpointRoute(g, here, nextCp, w);
    CHECK(after.feasible && !routeUsesEdge(after.edges, 0, closed));
    CHECK(visitsCheckpointsInOrder(g, after, nextCp));
    RouteTotals oldRemaining = routeTotals(g, std::vector<int>(before.edges.begin() + progress, before.edges.end()), w);
    CHECK(after.totals.cost >= oldRemaining.cost - 1e-9);  // closure cannot make it cheaper
}

TEST(plan_recalculates_after_cost_change) {
    Graph g = circuit(1);
    CostWeights w = presetWeights(Preset::Speed);
    int c3 = g.checkpointVertex(3), c4 = g.checkpointVertex(4);
    ShortestPathResult before = dijkstra(g, c3, c4, w);
    CHECK(before.path.edges.size() == 1 && g.edge(before.path.edges[0]).isShortcut);
    // Oil spill + speed restriction on the shortcut raise its cost: route should change.
    int sc = before.path.edges[0];
    g.addEffect(sc, EdgeEffect{1, EffectKind::OilSpill, 2, 0.7});
    g.addEffect(sc, EdgeEffect{2, EffectKind::SpeedRestriction, 0, 0.5});
    ShortestPathResult after = dijkstra(g, c3, c4, w), afterA = astar(g, c3, c4, w);
    CHECK(after.cost > before.cost);
    CHECK(near(after.cost, afterA.cost));
    CHECK(near(after.cost, bruteCost(g, c3, c4, w)));
    CHECK(after.path.edges != before.path.edges);
}

// ---------------- comparison panel ----------------
TEST(compare_routes_gives_multiple_candidates) {
    Graph g = circuit(1);
    int c3 = g.checkpointVertex(3), c4 = g.checkpointVertex(4);
    std::vector<RouteOption> opts = compareRoutes(g, c3, c4, 2);
    CHECK(opts.size() >= 2);
    int distinct = 0;
    for (size_t i = 0; i < opts.size(); ++i) {
        CHECK(opts[i].path.found);
        // Displayed cost is exactly the cost of that route under its stated preset.
        CHECK(near(opts[i].totals.cost, routeTotals(g, opts[i].path.edges, presetWeights(opts[i].costPreset)).cost));
        bool isNew = true;
        for (size_t j = 0; j < i; ++j) isNew = isNew && opts[j].path.edges != opts[i].path.edges;
        distinct += isNew;
    }
    CHECK(distinct >= 3);                                  // shortcut, highway, eco lane
    Graph cut = line(2);
    cut.computeReferenceValues();
    CHECK(compareRoutes(cut, 0, 1).empty());              // unreachable -> no candidates, no crash
}
