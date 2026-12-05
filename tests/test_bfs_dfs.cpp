// M2 tests: BFS, DFS, cycles, components, dead ends, route enumeration, track validator.
#include "TestFramework.h"
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/TrackValidator.h"
#include "core/TrackLoader.h"
#include <random>
using namespace racing;

// Helper: graph with n intersections in a row (x = 10*i), no edges.
static Graph points(int n) {
    Graph g;
    for (int i = 0; i < n; ++i) g.addVertex(10.0 * i, 0, VertexType::Intersection);
    return g;
}

// ---------------- BFS ----------------
TEST(bfs_single_vertex_source_equals_target) {
    Graph g = points(1);
    Path p = bfsPath(g, 0, 0);
    CHECK(p.found && p.vertices.size() == 1 && p.edges.empty());
}

TEST(bfs_pdf_example_min_edges_not_min_distance) {
    // PDF §5.1: direct S-T length 10; S-A-B-T three edges of length 2.
    Graph g;
    int S = g.addVertex(0, 0, VertexType::Start), A = g.addVertex(1, 1, VertexType::Intersection);
    int B = g.addVertex(2, 1, VertexType::Intersection), T = g.addVertex(3, 0, VertexType::Finish);
    int direct = g.addEdge(S, T, 10, 1, 1, 1);
    g.addEdge(S, A, 2, 1, 1, 1); g.addEdge(A, B, 2, 1, 1, 1); g.addEdge(B, T, 2, 1, 1, 1);
    Path p = bfsPath(g, S, T);
    CHECK(p.found && p.edges.size() == 1 && p.edges[0] == direct);   // 1 edge, distance 10
    double other = g.edge(1).distance + g.edge(2).distance + g.edge(3).distance;
    CHECK(other == 6 && g.edge(direct).distance > other);             // BFS ignored distance
}

TEST(bfs_unreachable_disconnected) {
    Graph g = points(4);
    g.addEdge(0, 1, 10, 1, 1, 1);
    g.addEdge(2, 3, 10, 1, 1, 1);
    Path p = bfsPath(g, 0, 3);
    CHECK(!p.found && p.vertices.empty());
    BfsResult r = bfs(g, 0);
    CHECK(r.dist[1] == 1 && r.dist[2] == -1 && r.dist[3] == -1);
}

TEST(bfs_invalid_source_or_target) {
    Graph g = points(2);
    CHECK(!bfsPath(g, -1, 1).found);
    CHECK(!bfsPath(g, 0, 9).found);
    CHECK(bfs(g, 7).order.empty());
}

TEST(bfs_respects_direction) {
    Graph g = points(2);
    g.addEdge(0, 1, 10, 1, 1, 1, false, true);   // one-way 0 -> 1
    CHECK(bfsPath(g, 0, 1).found);
    CHECK(!bfsPath(g, 1, 0).found);
}

TEST(bfs_blocked_edge_reroutes) {
    Graph g = points(3);
    int direct = g.addEdge(0, 2, 20, 1, 1, 1);
    g.addEdge(0, 1, 10, 1, 1, 1); g.addEdge(1, 2, 10, 1, 1, 1);
    CHECK(bfsPath(g, 0, 2).edges.size() == 1);
    g.blockEdge(direct);
    Path p = bfsPath(g, 0, 2);
    CHECK(p.found && p.edges.size() == 2);
    g.unblockEdge(direct);
    CHECK(bfsPath(g, 0, 2).edges.size() == 1);
}

TEST(bfs_cyclic_graph_terminates) {
    Graph g = points(4);
    for (int i = 0; i < 4; ++i) g.addEdge(i, (i + 1) % 4, 10, 1, 1, 1);   // ring
    BfsResult r = bfs(g, 0);
    CHECK(r.order.size() == 4);
    CHECK(r.dist[2] == 2);
    CHECK(r.counters.visited == 4 && r.counters.edgesExamined == 8);   // each undirected edge seen twice
}

TEST(bfs_trace_callback_reports_steps) {
    Graph g = points(3);
    g.addEdge(0, 1, 10, 1, 1, 1); g.addEdge(1, 2, 10, 1, 1, 1);
    int visits = 0;
    bfs(g, 0, [&](const Step& s) { if (s.kind == StepKind::Visit) ++visits; });
    CHECK(visits == 3);
}

// Oracle: minimum edge count by exhaustive simple-path search (tests only).
static int bruteMinEdges(const Graph& g, int u, int t, std::vector<bool>& seen, int depth) {
    if (u == t) return depth;
    int best = -1;
    for (int e : g.outEdges(u)) {
        if (!g.isOpen(e)) continue;
        int v = g.otherEnd(e, u);
        if (seen[v]) continue;
        seen[v] = true;
        int r = bruteMinEdges(g, v, t, seen, depth + 1);
        seen[v] = false;
        if (r != -1 && (best == -1 || r < best)) best = r;
    }
    return best;
}

// Random small mixed graph with a fixed seed.
static Graph randomGraph(std::mt19937& rng, int n, int m) {
    Graph g = points(n);
    std::uniform_int_distribution<int> pick(0, n - 1), coin(0, 3);
    for (int i = 0; i < m; ++i) {
        int a = pick(rng), b = pick(rng);
        if (a == b) continue;
        g.addEdge(a, b, 10, 1, 1, 1, false, coin(rng) == 0);
    }
    return g;
}

TEST(bfs_matches_bruteforce_on_random_graphs) {
    std::mt19937 rng(12345);
    for (int trial = 0; trial < 200; ++trial) {
        Graph g = randomGraph(rng, 7, 9);
        if (trial % 5 == 0 && g.edgeCount() > 0) g.blockEdge(0);
        BfsResult r = bfs(g, 0);
        for (int t = 0; t < g.vertexCount(); ++t) {
            std::vector<bool> seen(g.vertexCount(), false);
            seen[0] = true;
            CHECK(r.dist[t] == bruteMinEdges(g, 0, t, seen, 0));
            Path p = bfsPath(g, 0, t);
            CHECK(p.found == (r.dist[t] != -1));
            if (p.found) CHECK(static_cast<int>(p.edges.size()) == r.dist[t]);
        }
    }
}

// ---------------- DFS ----------------
TEST(dfs_reaches_same_set_as_bfs) {
    std::mt19937 rng(777);
    for (int trial = 0; trial < 100; ++trial) {
        Graph g = randomGraph(rng, 8, 10);
        DfsResult d = dfs(g, 0);
        BfsResult b = bfs(g, 0);
        for (int v = 0; v < g.vertexCount(); ++v) CHECK(d.reached[v] == (b.dist[v] != -1));
        CHECK(d.order.size() == b.order.size());
        CHECK(d.order.empty() || d.order[0] == 0);
    }
}

TEST(dfs_discovery_order_is_depth_first) {
    // 0 - 1 - 2 and 0 - 3 : DFS goes 0,1,2 before 3 (adjacency order).
    Graph g = points(4);
    g.addEdge(0, 1, 10, 1, 1, 1); g.addEdge(1, 2, 10, 1, 1, 1); g.addEdge(0, 3, 10, 1, 1, 1);
    DfsResult d = dfs(g, 0);
    CHECK((d.order == std::vector<int>{0, 1, 2, 3}));
}

TEST(dfs_cycle_cases) {
    Graph single = points(1);
    CHECK(!detectCycle(single).hasCycle);
    Graph edge = points(2);
    edge.addEdge(0, 1, 10, 1, 1, 1);
    CHECK(!detectCycle(edge).hasCycle);                    // walking back is not a cycle
    Graph tree = points(4);
    tree.addEdge(0, 1, 10, 1, 1, 1); tree.addEdge(0, 2, 10, 1, 1, 1); tree.addEdge(2, 3, 10, 1, 1, 1);
    CHECK(!detectCycle(tree).hasCycle);                    // branching, no cycle
    Graph tri = points(3);
    tri.addEdge(0, 1, 10, 1, 1, 1); tri.addEdge(1, 2, 10, 1, 1, 1); tri.addEdge(2, 0, 10, 1, 1, 1);
    CycleResult c = detectCycle(tri);
    CHECK(c.hasCycle && c.viaEdge >= 0);
    tri.blockEdge(2);
    CHECK(!detectCycle(tri).hasCycle);                     // blocked edge breaks it
    Graph parallel = points(2);
    parallel.addEdge(0, 1, 10, 1, 1, 1); parallel.addEdge(0, 1, 12, 1, 1, 1);
    CHECK(detectCycle(parallel).hasCycle);                 // two different roads = loop
    Graph dag = points(3);
    dag.addEdge(0, 1, 10, 1, 1, 1, false, true); dag.addEdge(1, 2, 10, 1, 1, 1, false, true);
    dag.addEdge(0, 2, 10, 1, 1, 1, false, true);
    CHECK(!detectCycle(dag).hasCycle);                     // directed acyclic
    Graph dcycle = points(2);
    dcycle.addEdge(0, 1, 10, 1, 1, 1, false, true); dcycle.addEdge(1, 0, 10, 1, 1, 1, false, true);
    CHECK(detectCycle(dcycle).hasCycle);                   // directed 2-cycle
}

// Oracle for directed-only graphs: a cycle exists iff some vertex reaches itself.
static bool bruteDirectedCycle(const Graph& g) {
    for (int v = 0; v < g.vertexCount(); ++v)
        for (int e : g.outEdges(v))
            if (g.isOpen(e) && reachableAvoiding(g, g.otherEnd(e, v), v, -1)) return true;
    return false;
}

TEST(dfs_cycle_matches_oracles_on_random_graphs) {
    std::mt19937 rng(2026);
    std::uniform_int_distribution<int> pick(0, 6);
    for (int trial = 0; trial < 200; ++trial) {
        // Undirected: cycle iff E > V - components.
        Graph u = points(7);
        int m = trial % 9;
        for (int i = 0; i < m; ++i) { int a = pick(rng), b = pick(rng); if (a != b) u.addEdge(a, b, 10, 1, 1, 1); }
        bool expected = u.edgeCount() > u.vertexCount() - connectedComponents(u).count;
        CHECK(detectCycle(u).hasCycle == expected);
        // Directed.
        Graph d = points(7);
        for (int i = 0; i < m; ++i) { int a = pick(rng), b = pick(rng); if (a != b) d.addEdge(a, b, 10, 1, 1, 1, false, true); }
        CHECK(detectCycle(d).hasCycle == bruteDirectedCycle(d));
    }
}

TEST(dfs_connected_components) {
    Graph g = points(6);
    g.addEdge(0, 1, 10, 1, 1, 1);
    g.addEdge(2, 3, 10, 1, 1, 1, false, true);             // one-way still links (undirected view)
    ComponentsResult c = connectedComponents(g);
    CHECK(c.count == 4);                                   // {0,1} {2,3} {4} {5}
    CHECK(c.label[0] == c.label[1] && c.label[2] == c.label[3] && c.label[0] != c.label[2]);
    CHECK(connectedComponents(points(1)).count == 1);
    CHECK(connectedComponents(Graph()).count == 0);
}

TEST(dfs_dead_end_analysis) {
    // Ring 0-1-2-3 with finish 0, plus spur 1-4 (dead end) and spur 2-5-6 (2-deep dead end).
    Graph g;
    g.addVertex(0, 0, VertexType::Finish);
    for (int i = 1; i < 7; ++i) g.addVertex(10.0 * i, 0, VertexType::Intersection);
    for (int i = 0; i < 4; ++i) g.addEdge(i, (i + 1) % 4, 10, 1, 1, 1);
    g.addEdge(1, 4, 10, 1, 1, 1);
    g.addEdge(2, 5, 10, 1, 1, 1); g.addEdge(5, 6, 10, 1, 1, 1);
    std::vector<int> dead = findDeadEnds(g, 0);
    CHECK((dead == std::vector<int>{4, 5, 6}));
    // Directed trap: one-way into 7, nothing out.
    int trap = g.addVertex(80, 0, VertexType::Intersection);
    g.addEdge(3, trap, 10, 1, 1, 1, false, true);
    dead = findDeadEnds(g, 0);
    CHECK((dead == std::vector<int>{4, 5, 6, 7}));
}

TEST(dfs_dead_end_ignores_mandatory_vertices) {
    Graph g;
    g.addVertex(0, 0, VertexType::Finish);
    g.addVertex(10, 0, VertexType::Checkpoint, 1);         // leaf but mandatory
    g.addEdge(0, 1, 10, 1, 1, 1);
    CHECK(findDeadEnds(g, 0).empty());
}

// ---------------- Route enumeration ----------------
TEST(enumerate_routes_diamond_and_limits) {
    // 0 -> {1,2} -> 3 : exactly two simple routes.
    Graph g = points(4);
    g.addEdge(0, 1, 10, 1, 1, 1); g.addEdge(1, 3, 10, 1, 1, 1);
    g.addEdge(0, 2, 10, 1, 1, 1); g.addEdge(2, 3, 10, 1, 1, 1);
    RouteEnumeration r = enumerateRoutes(g, 0, 3, 10, 10);
    CHECK(r.routes.size() == 2 && !r.truncated);
    CHECK(enumerateRoutes(g, 0, 3, 1, 10).routes.size() == 1);   // route-count limit
    CHECK(enumerateRoutes(g, 0, 3, 10, 1).routes.empty());       // length limit
    CHECK(enumerateRoutes(g, 0, 0, 10, 10).routes.size() == 1);  // s == t: the empty route
    std::vector<Path> alt = alternativeRoutes(g, 0, 3, r.routes[0].edges, 5, 10);
    CHECK(alt.size() == 1 && alt[0].edges != r.routes[0].edges);
}

TEST(enumerate_routes_unreachable_and_cycles_terminate) {
    Graph g = points(5);
    for (int i = 0; i < 4; ++i) g.addEdge(i, (i + 1) % 4, 10, 1, 1, 1);   // ring 0..3, vertex 4 isolated
    CHECK(enumerateRoutes(g, 0, 4, 100, 100).routes.empty());
    RouteEnumeration r = enumerateRoutes(g, 0, 2, 100, 100);
    CHECK(r.routes.size() == 2);                                         // both ways round the ring
    for (const Path& p : r.routes) {                                     // all simple
        std::vector<bool> seen(5, false);
        for (int v : p.vertices) { CHECK(!seen[v]); seen[v] = true; }
    }
}

TEST(enumerate_routes_exponential_case_is_bounded) {
    // Ladder of 12 diamonds -> 2^12 = 4096 routes; the limit must stop at 50.
    Graph g = points(1);
    int prev = 0;
    for (int i = 0; i < 12; ++i) {
        int a = g.addVertex(0, 0, VertexType::Intersection), b = g.addVertex(0, 0, VertexType::Intersection);
        int next = g.addVertex(0, 0, VertexType::Intersection);
        g.addEdge(prev, a, 1, 1, 1, 1); g.addEdge(a, next, 1, 1, 1, 1);
        g.addEdge(prev, b, 1, 1, 1, 1); g.addEdge(b, next, 1, 1, 1, 1);
        prev = next;
    }
    RouteEnumeration r = enumerateRoutes(g, 0, prev, 50, 100);
    CHECK(r.routes.size() == 50 && r.truncated);
}

// ---------------- Track validator on the real circuits ----------------
TEST(tracks_circuits_are_playable) {
    for (int i = 1; i <= 3; ++i) {
        Graph g; std::string err;
        CHECK(loadTrack(dataPath("tracks/circuit" + std::to_string(i) + ".txt"), g, err));
        std::vector<std::string> problems = validateTrackPlayable(g);
        for (const std::string& p : problems) testfw::reportFailure(p.c_str(), "circuit", i);
        CHECK(problems.empty());
        // Every DEADEND-typed vertex is found by the DFS analysis.
        std::vector<int> dead = findDeadEnds(g, g.findVertexOfType(VertexType::Finish));
        for (const Vertex& v : g.vertices()) {
            if (v.type != VertexType::DeadEnd) continue;
            bool found = false;
            for (int d : dead) found = found || d == v.id;
            CHECK(found);
        }
        CHECK(countRouteChoices(g, 1000) >= 2);
    }
}

TEST(tracks_validator_detects_unreachable_checkpoint) {
    Graph g; std::string err;
    CHECK(loadTrack(dataPath("tracks/circuit1.txt"), g, err));
    // Block every road into checkpoint 5: it becomes unreachable -> rejected.
    int c5 = g.checkpointVertex(5);
    for (const Edge& e : g.edges())
        if (e.from == c5 || e.to == c5) g.blockEdge(e.id);
    std::vector<std::string> problems = validateTrackPlayable(g);
    bool mentions = false;
    for (const std::string& p : problems) mentions = mentions || p.find("unreachable") != std::string::npos;
    CHECK(mentions);
}

TEST(enumerate_routes_state_budget_bounds_work_when_no_route) {
    // Dense ladder whose target is unreachable: without a state budget the search would try
    // every simple path up to maxEdges (exponential). It must stop at the budget and say so.
    Graph g = points(1);
    int prev = 0;
    for (int i = 0; i < 14; ++i) {
        int a = g.addVertex(0, 0, VertexType::Intersection), b = g.addVertex(0, 0, VertexType::Intersection);
        int next = g.addVertex(0, 0, VertexType::Intersection);
        g.addEdge(prev, a, 1, 1, 1, 1); g.addEdge(a, next, 1, 1, 1, 1);
        g.addEdge(prev, b, 1, 1, 1, 1); g.addEdge(b, next, 1, 1, 1, 1);
        g.addEdge(a, b, 1, 1, 1, 1);
        prev = next;
    }
    int island = g.addVertex(0, 0, VertexType::Intersection);
    RouteEnumeration r = enumerateRoutes(g, 0, island, 5, 40, 5000);
    CHECK(r.routes.empty() && r.truncated);
    CHECK(r.counters.states <= 5000);
}
