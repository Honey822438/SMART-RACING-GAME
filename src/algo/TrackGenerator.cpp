// TrackGenerator.cpp - MST backbone + backtracking placement + validation with retries.
//
// Backtracking pruning rules (each removes only placements that could never be valid):
//  P1 remaining-capacity: if fewer free vertices remain than roles still to place -> stop.
//  P2 checkpoint degree >= 2: a degree-1 checkpoint forces the car to reverse (dead end).
//  P3 checkpoint angular order: CP i must lie at a larger angle (around the centre, measured
//     from the Finish) than CP i-1, so the lap goes round once instead of zig-zagging.
//  P4 fuel-station spacing: stations at least minFuelSpacing hops apart (spread refuelling).
//  P5 Start must be adjacent to Finish (start line next to the lap boundary).
//  P6 obstacle roads: never a bridge, i.e. a road whose removal stops one endpoint reaching the
//     other in either direction (blocking/slowing it could cut the track), never a
//     shortcut, and no two obstacles share an endpoint (spacing).
// Worst case is still exponential in the number of roles, so a node budget bounds each attempt.
#include "algo/TrackGenerator.h"
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/MergeSort.h"
#include "algo/RoutePlanner.h"
#include "algo/TrackValidator.h"
#include <cmath>
#include <random>

namespace racing {

namespace {
const double kPi = 3.14159265358979323846;

enum class Role { None, Finish, Start, Checkpoint, Fuel, Nitro };
struct RawEdge { int u, v; bool shortcut, directed, highway; };

struct Layout {                              // geometry + roads of one attempt
    std::vector<double> x, y;
    std::vector<RawEdge> edges;
    int spur = -1;                           // dead-end vertex
};

double dist(const Layout& L, int a, int b) { return std::hypot(L.x[a] - L.x[b], L.y[a] - L.y[b]); }

// Builds the playable Graph from layout + roles. fuelScale multiplies all fuel costs.
Graph buildGraph(const Layout& L, const std::vector<Role>& role, const std::vector<int>& cpOrder,
                 const std::vector<int>& obstacles, double fuelScale) {
    Graph g;
    g.name = "Generated";
    for (size_t i = 0; i < L.x.size(); ++i) {
        VertexType t = VertexType::Intersection;
        int cp = -1;
        if (static_cast<int>(i) == L.spur) t = VertexType::DeadEnd;
        switch (role[i]) {
            case Role::Finish: t = VertexType::Finish; break;
            case Role::Start: t = VertexType::Start; break;
            case Role::Checkpoint: t = VertexType::Checkpoint; cp = cpOrder[i]; break;
            case Role::Fuel: t = VertexType::FuelStation; break;
            case Role::Nitro: t = VertexType::NitroPickup; break;
            case Role::None: break;
        }
        g.addVertex(std::round(L.x[i]), std::round(L.y[i]), t, cp);
    }
    for (size_t k = 0; k < L.edges.size(); ++k) {
        const RawEdge& e = L.edges[k];
        double d = std::ceil(std::hypot(g.vertex(e.u).x - g.vertex(e.v).x, g.vertex(e.u).y - g.vertex(e.v).y));
        bool obstacle = false;
        for (int o : obstacles) obstacle = obstacle || o == static_cast<int>(k);
        // Road classes as in tools/make_tracks.py: road / highway / dirt shortcut; obstacles = difficulty 4.
        double speed = e.shortcut ? 16 : (e.highway ? 32 : 20);
        double econ = e.shortcut ? 26 : (e.highway ? 20 : 30);
        int diff = e.shortcut ? 5 : (e.highway ? 1 : 2);
        if (obstacle) diff = 4;
        double fuel = std::round(d / econ * fuelScale * 10) / 10;
        g.addEdge(e.u, e.v, d, std::round(d / speed * 10) / 10, fuel < 0.1 ? 0.1 : fuel, diff, e.shortcut, e.directed);
    }
    g.computeReferenceValues();
    return g;
}

// ---- Backtracking over vertex roles -------------------------------------------------
struct Placer {
    const Graph& g;                          // roads only (no roles yet)
    const GeneratorParams& p;
    std::vector<std::vector<int>> hops;      // all-pairs BFS hop distance
    std::vector<double> angle;               // angle around the centre
    std::vector<int> candidates;             // vertex order to try (seeded shuffle)
    int spur;
    std::vector<Role> role;
    std::vector<int> cpOrder;
    std::vector<int> fuelPlaced;
    int finish = -1, lastCp = -1;
    long nodes = 0;
    bool budgetHit = false;

    int rolesTotal() const { return 2 + p.checkpoints + p.fuelStations + p.nitroPickups; }

    // Angle of v measured from the Finish, in [0, 2pi).
    double relAngle(int v) const {
        double a = angle[v] - angle[finish];
        while (a < 0) a += 2 * kPi;
        while (a >= 2 * kPi) a -= 2 * kPi;
        return a;
    }

    bool canPlace(int index, int v) const {
        if (role[v] != Role::None || v == spur) return false;
        int deg = static_cast<int>(g.outEdges(v).size());
        if (index == 0) return deg >= 2;                                   // Finish
        if (index == 1) return hops[finish][v] == 1;                       // P5 Start next to Finish
        int cpIndex = index - 2;
        if (cpIndex < p.checkpoints) {
            if (deg < 2) return false;                                     // P2
            double prev = (lastCp < 0) ? 0.0 : relAngle(lastCp);
            return relAngle(v) > prev + 1e-9;                              // P3
        }
        int fuelIndex = cpIndex - p.checkpoints;
        if (fuelIndex < p.fuelStations) {
            for (int f : fuelPlaced) if (hops[f][v] < p.minFuelSpacing) return false;  // P4
            return true;
        }
        return true;                                                       // nitro: any free vertex
    }

    Role roleFor(int index) const {
        if (index == 0) return Role::Finish;
        if (index == 1) return Role::Start;
        if (index - 2 < p.checkpoints) return Role::Checkpoint;
        if (index - 2 - p.checkpoints < p.fuelStations) return Role::Fuel;
        return Role::Nitro;
    }

    int freeCount() const {
        int n = 0;
        for (size_t v = 0; v < role.size(); ++v) n += (role[v] == Role::None && static_cast<int>(v) != spur);
        return n;
    }

    bool place(int index) {
        if (index == rolesTotal()) return true;
        if (++nodes > p.backtrackBudget) { budgetHit = true; return false; }
        if (freeCount() < rolesTotal() - index) return false;              // P1
        for (int v : candidates) {
            if (!canPlace(index, v)) continue;
            Role r = roleFor(index);
            int savedLast = lastCp;
            role[v] = r;                                                   // choose
            if (r == Role::Finish) finish = v;
            if (r == Role::Checkpoint) { cpOrder[v] = index - 1; lastCp = v; }
            if (r == Role::Fuel) fuelPlaced.push_back(v);
            if (place(index + 1)) return true;                             // explore
            role[v] = Role::None;                                          // un-choose (backtrack)
            if (r == Role::Finish) finish = -1;
            if (r == Role::Checkpoint) { cpOrder[v] = -1; lastCp = savedLast; }
            if (r == Role::Fuel) fuelPlaced.pop_back();
            if (budgetHit) return false;
        }
        return false;
    }
};

// ---- Backtracking over obstacle edges (P6) ---------------------------------------------
struct ObstaclePlacer {
    const Graph& g;
    int wanted;
    std::vector<bool> isBridge;
    std::vector<int> chosen;
    long nodes = 0;

    bool ok(int e) const {
        if (isBridge[e] || g.edge(e).isShortcut) return false;
        for (int c : chosen) {
            const Edge& a = g.edge(c); const Edge& b = g.edge(e);
            if (a.from == b.from || a.from == b.to || a.to == b.from || a.to == b.to) return false;
        }
        return true;
    }
    bool place(int start) {
        if (static_cast<int>(chosen.size()) == wanted) return true;
        for (int e = start; e < g.edgeCount(); ++e) {
            ++nodes;
            if (!ok(e)) continue;
            chosen.push_back(e);
            if (place(e + 1)) return true;
            chosen.pop_back();
        }
        return false;
    }
};

// One generation attempt; returns false with a reason on rejection.
bool attempt(const GeneratorParams& p, std::mt19937& rng, GeneratorResult& out, std::string& reason) {
    Layout L;
    std::uniform_real_distribution<double> rx(p.margin, p.width - p.margin), ry(p.margin, p.height - p.margin);
    // 1. place vertices with minimum separation (bounded number of samples)
    for (int tries = 0; tries < 5000 && static_cast<int>(L.x.size()) < p.vertices; ++tries) {
        double x = rx(rng), y = ry(rng);
        bool farEnough = true;
        for (size_t i = 0; i < L.x.size() && farEnough; ++i) farEnough = std::hypot(L.x[i] - x, L.y[i] - y) >= p.minSeparation;
        if (farEnough) { L.x.push_back(x); L.y.push_back(y); }
    }
    int n = static_cast<int>(L.x.size());
    if (n < p.vertices) { reason = "could not place " + std::to_string(p.vertices) + " separated vertices"; return false; }

    // 2. candidate roads: k nearest neighbours (undirected, no duplicates)
    std::vector<std::vector<bool>> isCandidate(n, std::vector<bool>(n, false));
    std::vector<CandidateEdge> cands;
    for (int i = 0; i < n; ++i) {
        std::vector<bool> used(n, false);
        used[i] = true;
        for (int k = 0; k < p.kNearest; ++k) {
            int best = -1;
            for (int j = 0; j < n; ++j) if (!used[j] && (best < 0 || dist(L, i, j) < dist(L, i, best))) best = j;
            if (best < 0) break;
            used[best] = true;
            int a = i < best ? i : best, b = i < best ? best : i;
            if (!isCandidate[a][b]) { isCandidate[a][b] = true; cands.push_back({static_cast<int>(cands.size()), a, b, dist(L, a, b)}); }
        }
    }

    // 3. Kruskal backbone
    out.mst = kruskalMST(n, cands);
    out.counters.comparisons += out.mst.counters.comparisons;
    if (!out.mst.spanning) {
        reason = "candidate graph disconnected: Kruskal gave a spanning forest of " + std::to_string(out.mst.components) + " trees";
        return false;
    }
    std::vector<int> degree(n, 0);
    std::vector<bool> inTree(cands.size(), false);
    for (int idx : out.mst.chosen) {
        inTree[idx] = true;
        L.edges.push_back({cands[idx].u, cands[idx].v, false, false, false});
        degree[cands[idx].u]++; degree[cands[idx].v]++;
    }

    // 4. extra roads: shortest non-tree candidates within the degree limit (highway class)
    std::vector<int> byLength(cands.size());
    for (size_t i = 0; i < byLength.size(); ++i) byLength[i] = static_cast<int>(i);
    mergeSort(byLength, [&](int a, int b) { return cands[a].weight != cands[b].weight ? cands[a].weight < cands[b].weight : a < b; });
    int added = 0;
    for (int idx : byLength) {
        if (added == p.extraEdges) break;
        const CandidateEdge& c = cands[idx];
        if (inTree[idx] || degree[c.u] >= p.maxDegree || degree[c.v] >= p.maxDegree) continue;
        L.edges.push_back({c.u, c.v, false, false, true});
        degree[c.u]++; degree[c.v]++; ++added;
    }

    // 5. shortcuts: shortest chords between vertices >= 3 hops apart (first one is one-way)
    Graph roads;
    for (int i = 0; i < n; ++i) roads.addVertex(L.x[i], L.y[i], VertexType::Intersection);
    for (const RawEdge& e : L.edges) roads.addEdge(e.u, e.v, 1, 1, 1, 1);
    std::vector<std::vector<int>> hops(n);
    for (int i = 0; i < n; ++i) hops[i] = bfs(roads, i).dist;
    int shortcuts = 0;
    for (int pass = 0; pass < 2 && shortcuts < 2; ++pass) {
        double bestD = 0; int bu = -1, bv = -1;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v) {
                if (hops[u][v] < 3 || degree[u] >= p.maxDegree || degree[v] >= p.maxDegree) continue;
                bool exists = false;
                for (const RawEdge& e : L.edges) exists = exists || (e.u == u && e.v == v) || (e.u == v && e.v == u);
                if (exists) continue;
                if (bu < 0 || dist(L, u, v) < bestD) { bestD = dist(L, u, v); bu = u; bv = v; }
            }
        if (bu < 0) break;
        L.edges.push_back({bu, bv, true, shortcuts == 0, false});
        degree[bu]++; degree[bv]++; ++shortcuts;
        hops[bu][bv] = hops[bv][bu] = 1;            // do not pick the same pair twice
    }
    if (shortcuts < 2) { reason = "could not add 2 shortcuts within the degree limit"; return false; }

    // 6. dead-end spur: from the vertex farthest from the centre, pointing outwards
    double cx = 0, cy = 0;
    for (int i = 0; i < n; ++i) { cx += L.x[i]; cy += L.y[i]; }
    cx /= n; cy /= n;
    int far = -1;
    for (int i = 0; i < n; ++i)
        if (degree[i] < p.maxDegree && (far < 0 || std::hypot(L.x[i] - cx, L.y[i] - cy) > std::hypot(L.x[far] - cx, L.y[far] - cy))) far = i;
    if (far < 0) { reason = "no vertex with free degree for the dead-end spur"; return false; }
    double dx = L.x[far] - cx, dy = L.y[far] - cy, len = std::hypot(dx, dy);
    if (len < 1e-9) { dx = 1; dy = 0; len = 1; }
    L.x.push_back(L.x[far] + dx / len * 60); L.y.push_back(L.y[far] + dy / len * 60);
    L.spur = n;
    L.edges.push_back({far, n, false, false, false});

    // 7a. backtracking: vertex roles
    Graph plain = buildGraph(L, std::vector<Role>(n + 1, Role::None), std::vector<int>(n + 1, -1), {}, 1.0);
    Placer placer{plain, p, {}, {}, {}, L.spur, std::vector<Role>(n + 1, Role::None), std::vector<int>(n + 1, -1), {}, -1, -1, 0, false};
    for (int i = 0; i <= n; ++i) placer.hops.push_back(bfs(plain, i).dist);
    for (int i = 0; i <= n; ++i) placer.angle.push_back(std::atan2(L.y[i] - cy, L.x[i] - cx));
    for (int i = 0; i < n; ++i) placer.candidates.push_back(i);
    for (int i = n - 1; i > 0; --i) {                // seeded Fisher-Yates shuffle (deterministic)
        int j = static_cast<int>(rng() % static_cast<unsigned>(i + 1));
        int t = placer.candidates[i]; placer.candidates[i] = placer.candidates[j]; placer.candidates[j] = t;
    }
    bool placed = placer.place(0);
    out.counters.states += placer.nodes;
    if (!placed) {
        reason = placer.budgetHit ? "backtracking budget exhausted (" + std::to_string(placer.nodes) + " nodes)"
                                  : "no placement satisfies the constraints (" + std::to_string(placer.nodes) + " nodes)";
        return false;
    }

    // 7b. backtracking: obstacle roads (P6)
    ObstaclePlacer obs{plain, p.obstacles, std::vector<bool>(plain.edgeCount(), false), {}, 0};
    // Critical ("bridge") road: without it, one endpoint can no longer reach the other in
    // EITHER direction (directed graph, one-way shortcuts included). Safe only if both remain.
    for (int e = 0; e < plain.edgeCount(); ++e)
        obs.isBridge[e] = !reachableAvoiding(plain, plain.edge(e).from, plain.edge(e).to, e) ||
                          !reachableAvoiding(plain, plain.edge(e).to, plain.edge(e).from, e);
    bool obstaclesOk = obs.place(0);
    out.counters.states += obs.nodes;
    if (!obstaclesOk) { reason = "cannot place obstacles off bridge roads"; return false; }

    // 8. scale fuel so a Balanced lap needs ~targetLapFuel, then full validation
    Graph g = buildGraph(L, placer.role, placer.cpOrder, obs.chosen, 1.0);
    RoutePlan lap = planCheckpointRoute(g, g.findVertexOfType(VertexType::Start), 1, presetWeights(Preset::Balanced));
    if (lap.feasible && lap.totals.fuel > 0)
        g = buildGraph(L, placer.role, placer.cpOrder, obs.chosen, p.targetLapFuel / lap.totals.fuel);
    std::vector<std::string> problems = validateTrackPlayable(g);
    if (!problems.empty()) { reason = "validator: " + problems[0]; return false; }
    out.graph = g;
    out.obstacleEdges = obs.chosen;
    return true;
}
} // namespace

GeneratorResult generateTrack(const GeneratorParams& params) {
    GeneratorResult out;
    std::mt19937 rng(params.seed);
    for (int a = 1; a <= params.maxAttempts; ++a) {
        out.attempts = a;
        std::string reason;
        if (attempt(params, rng, out, reason)) {
            out.ok = true;
            out.log.push_back("attempt " + std::to_string(a) + ": accepted");
            return out;
        }
        out.log.push_back("attempt " + std::to_string(a) + ": rejected - " + reason);
    }
    return out;
}

} // namespace racing
