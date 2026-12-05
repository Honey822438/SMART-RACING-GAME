// M4 tests: 0/1 knapsack DP vs greedy vs brute force, refuelling DP, resource planner (PDF §5.3).
#include "TestFramework.h"
#include "algo/Knapsack.h"
#include "algo/RefuelDP.h"
#include "algo/ResourcePlanner.h"
#include "core/Config.h"
#include "core/TrackLoader.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
using namespace racing;

static std::vector<KnapsackItem> items(std::initializer_list<std::pair<int, int>> costBenefit) {
    std::vector<KnapsackItem> v;
    int id = 0;
    for (auto cb : costBenefit) { KnapsackItem it; it.id = id; it.name = std::string(1, char('A' + id)); it.cost = cb.first; it.benefit = cb.second; v.push_back(it); ++id; }
    return v;
}
static int sumCost(const std::vector<KnapsackItem>& it, const KnapsackResult& r) { int s = 0; for (int i : r.selected) s += it[i].cost; return s; }
static int sumBenefit(const std::vector<KnapsackItem>& it, const KnapsackResult& r) { int s = 0; for (int i : r.selected) s += it[i].benefit; return s; }

// ---------------- Knapsack ----------------
TEST(knapsack_pdf_example_greedy_30_dp_48) {
    auto it = items({{6, 30}, {5, 24}, {5, 24}});            // A, B, C
    KnapsackResult g = greedyKnapsack(it, 10), d = knapsack01(it, 10), b = bruteForceKnapsack(it, 10);
    CHECK(g.bestValue == 30 && (g.selected == std::vector<int>{0}));
    CHECK(d.bestValue == 48 && (d.selected == std::vector<int>{1, 2}));
    CHECK(b.bestValue == 48);
}

TEST(knapsack_team_case1_greedy_strictly_worse) {
    // High-ratio small item blocks the big one: A c1 v2 (2.0), B c10 v15 (1.5), budget 10.
    auto it = items({{1, 2}, {10, 15}});
    KnapsackResult g = greedyKnapsack(it, 10), d = knapsack01(it, 10);
    CHECK(g.bestValue == 2 && d.bestValue == 15);
    CHECK(d.bestValue == bruteForceKnapsack(it, 10).bestValue);
}

TEST(knapsack_team_case2_greedy_strictly_worse) {
    // P c5 v10 (2.0), Q c4 v7, R c4 v7 (1.75), S c2 v3 (1.5), budget 8: greedy P+S = 13, DP Q+R = 14.
    auto it = items({{5, 10}, {4, 7}, {4, 7}, {2, 3}});
    KnapsackResult g = greedyKnapsack(it, 8), d = knapsack01(it, 8);
    CHECK(g.bestValue == 13 && (g.selected == std::vector<int>{0, 3}));
    CHECK(d.bestValue == 14 && (d.selected == std::vector<int>{1, 2}));
    CHECK(d.bestValue == bruteForceKnapsack(it, 8).bestValue);
}

TEST(knapsack_dp_table_shape_and_base_case) {
    auto it = items({{2, 3}, {3, 4}});
    KnapsackResult d = knapsack01(it, 5);
    CHECK(d.table.size() == 3 && d.table[0].size() == 6);
    for (int b = 0; b <= 5; ++b) CHECK(d.table[0][b] == 0);   // dp[0][b] = 0
    CHECK(d.table[1][0] == 0 && d.table[2][0] == 0);         // positive costs -> dp[i][0] = 0
    CHECK(d.table[2][5] == 7 && d.counters.states == 2 * 6);
}

TEST(knapsack_edge_cases) {
    std::vector<KnapsackItem> none;
    CHECK(knapsack01(none, 10).bestValue == 0 && greedyKnapsack(none, 10).selected.empty());
    auto zero = items({{0, 5}, {0, 0}, {3, 4}});               // zero-cost positive, zero-cost zero, normal
    KnapsackResult d = knapsack01(zero, 0), g = greedyKnapsack(zero, 0);
    CHECK(d.bestValue == 5 && (d.selected == std::vector<int>{0}));   // budget 0 still takes free item
    CHECK(g.bestValue == 5 && (g.selected == std::vector<int>{0}));   // zero-benefit item skipped
    auto bad = items({{-2, 50}, {1, 1}});                      // negative cost is invalid
    CHECK(knapsack01(bad, 5).bestValue == 1);
    CHECK(greedyKnapsack(bad, 5).bestValue == 1);
    CHECK(bruteForceKnapsack(bad, 5).bestValue == 1);
    CHECK(knapsack01(bad, -1).selected.empty());
}

TEST(knapsack_greedy_tie_break_lower_id) {
    auto it = items({{4, 8}, {4, 8}, {2, 4}});                // all ratio 2.0
    KnapsackResult g = greedyKnapsack(it, 4);
    CHECK((g.selected == std::vector<int>{0}));               // id 0 before id 1 and id 2
}

TEST(knapsack_dp_matches_bruteforce_random) {
    std::mt19937 rng(31337);
    int greedyWorse = 0;
    for (int trial = 0; trial < 500; ++trial) {
        int m = 1 + static_cast<int>(rng() % 12), B = static_cast<int>(rng() % 41);
        std::vector<KnapsackItem> it(m);
        for (int i = 0; i < m; ++i) { it[i].id = i; it[i].cost = static_cast<int>(rng() % 16); it[i].benefit = static_cast<int>(rng() % 31); }
        KnapsackResult d = knapsack01(it, B), b = bruteForceKnapsack(it, B), g = greedyKnapsack(it, B);
        CHECK(d.bestValue == b.bestValue);
        CHECK(sumBenefit(it, d) == d.bestValue && sumCost(it, d) <= B);   // reconstruction is consistent
        CHECK(sumCost(it, g) <= B && g.bestValue <= d.bestValue);         // greedy feasible, never better
        greedyWorse += g.bestValue < d.bestValue;
    }
    CHECK(greedyWorse > 0);
}

// ---------------- Refuelling DP ----------------
static std::vector<RefuelStop> stops(std::initializer_list<std::pair<bool, int>> canBuyNeed) {
    std::vector<RefuelStop> v;
    for (auto p : canBuyNeed) { RefuelStop s; s.vertex = static_cast<int>(v.size()); s.canBuy = p.first; s.fuelToNext = p.second; v.push_back(s); }
    return v;
}

// Replays a plan; returns true if fuel never drops below 0, never exceeds capacity,
// purchases only at stations and within maxBuy.
static bool replayOk(const std::vector<RefuelStop>& st, const RefuelPlan& p, int cap, int start, int maxBuy) {
    int f = start;
    for (size_t j = 0; j < st.size(); ++j) {
        int a = p.purchase[j];
        if (a < 0 || a > maxBuy || (a > 0 && !st[j].canBuy)) return false;
        f += a;
        if (f > cap) return false;
        f -= st[j].fuelToNext;
        if (f < 0) return false;
    }
    return f == p.arrivalFuel;
}

TEST(refuel_full_tank_enough_no_stop) {
    auto st = stops({{true, 30}, {false, 30}, {false, 0}});
    RefuelPlan p = refuelDP(st, 100, 100, 40, 3.0);
    CHECK(p.feasible && p.stopsMade == 0 && p.totalStopTime == 0 && p.arrivalFuel == 40);
    CHECK(replayOk(st, p, 100, 100, 40));
}

TEST(refuel_insufficient_fuel_no_station_infeasible) {
    auto st = stops({{false, 60}, {false, 60}, {false, 0}});
    CHECK(!refuelDP(st, 100, 100, 40, 3.0).feasible);
}

TEST(refuel_one_stop_minimal_and_valid) {
    auto st = stops({{false, 50}, {true, 70}, {false, 0}});   // arrive with 50, need 70
    RefuelPlan p = refuelDP(st, 100, 100, 40, 3.0);
    CHECK(p.feasible && p.stopsMade == 1 && p.totalStopTime == 3.0);
    CHECK(p.purchase[1] >= 20 && replayOk(st, p, 100, 100, 40));
}

TEST(refuel_unavailable_station_infeasible) {
    auto st = stops({{false, 50}, {false, 70}, {false, 0}});  // same as above but station closed
    CHECK(!refuelDP(st, 100, 100, 40, 3.0).feasible);
}

TEST(refuel_capacity_limit_infeasible) {
    auto st = stops({{true, 120}, {false, 0}});               // edge needs more than a full tank
    CHECK(!refuelDP(st, 100, 50, 40, 3.0).feasible);
}

TEST(refuel_max_purchase_forces_two_stops) {
    // Need 80 extra in total, max 40 per stop -> two stops even though the tank could take more.
    auto st = stops({{true, 20}, {true, 100}, {false, 0}});
    RefuelPlan p = refuelDP(st, 100, 40, 40, 3.0);
    CHECK(p.feasible && p.stopsMade == 2 && p.totalStopTime == 6.0);
    CHECK(replayOk(st, p, 100, 40, 40));
}

TEST(refuel_invalid_inputs) {
    auto st = stops({{false, 0}});
    CHECK(refuelDP(st, 100, 100, 40, 3.0).feasible);           // already at destination
    CHECK(!refuelDP(st, 100, 120, 40, 3.0).feasible);          // start above capacity
    CHECK(!refuelDP({}, 100, 50, 40, 3.0).feasible);
    CHECK(fuelToUnits(1.21) == 13 && fuelToUnitsFloor(1.29) == 12 && fuelToUnits(2.0) == 20);
}

// Brute force: try every purchase amount at every stop (tests only, tiny instances).
static void bruteRefuel(const std::vector<RefuelStop>& st, size_t j, int f, int cap, int maxBuy, double t, double& best) {
    if (j + 1 >= st.size()) { best = std::min(best, t); return; }
    int limit = st.at(j).canBuy ? maxBuy : 0;
    for (int a = 0; a <= limit && f + a <= cap; ++a)
        if (f + a >= st.at(j).fuelToNext) bruteRefuel(st, j + 1, f + a - st.at(j).fuelToNext, cap, maxBuy, t + (a > 0 ? 3.0 : 0.0), best);
}

TEST(refuel_dp_matches_bruteforce_random) {
    std::mt19937 rng(4242);
    int feasibleCount = 0;
    for (int trial = 0; trial < 300; ++trial) {
        int m = 2 + static_cast<int>(rng() % 4), cap = 20, maxBuy = 8, start = static_cast<int>(rng() % 21);
        std::vector<RefuelStop> st(m);
        for (int j = 0; j < m; ++j) { st[j].canBuy = rng() % 2; st[j].fuelToNext = (j + 1 < m) ? static_cast<int>(rng() % 15) : 0; }
        double best = std::numeric_limits<double>::infinity();
        bruteRefuel(st, 0, start, cap, maxBuy, 0, best);
        RefuelPlan p = refuelDP(st, cap, start, maxBuy, 3.0);
        CHECK(p.feasible == std::isfinite(best));
        if (p.feasible) { CHECK(p.totalStopTime == best); CHECK(replayOk(st, p, cap, start, maxBuy)); ++feasibleCount; }
    }
    CHECK(feasibleCount > 50);
}

// ---------------- Resource planner on real circuits ----------------
static Graph circuit(int c) {
    Graph g; std::string err;
    if (!loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err)) testfw::reportFailure(err.c_str(), __FILE__, __LINE__);
    return g;
}

// Drives the plan with the game's real (double) fuel numbers: fuel never negative, never above max,
// purchases only at active stations and <= 40, route edges connected and open.
static bool replayInGame(const Graph& g, const ResourcePlan& p, double fuel) {
    if (p.vertices.size() != p.edges.size() + 1) return false;
    if (p.refuel.purchase.size() != p.vertices.size()) return false;   // no (or mismatched) fuel plan
    for (size_t i = 0; i < p.edges.size(); ++i) {
        const Vertex& v = g.vertex(p.vertices[i]);
        double buy = p.refuel.purchase[i] / static_cast<double>(kFuelUnitsPerFuel);
        if (buy > 0 && (v.type != VertexType::FuelStation || !v.active)) return false;
        if (buy > config::kMaxFuelPurchase) return false;
        fuel = executePurchase(fuel, p.refuel.purchase[i]);   // the engine's purchase rule (capped)
        if (fuel > config::kMaxFuel + 1e-9) return false;
        if (!g.isOpen(p.edges[i]) || g.otherEnd(p.edges[i], p.vertices[i]) != p.vertices[i + 1]) return false;
        fuel -= g.effectiveFuel(p.edges[i]);
        if (fuel < -1e-9) return false;
    }
    return true;
}

TEST(planner_full_race_feasible_all_circuits_and_presets) {
    for (int c = 1; c <= 3; ++c) {
        Graph g = circuit(c);
        int start = g.findVertexOfType(VertexType::Start);
        for (Preset pr : {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety}) {
            RoutePlan race = planRaceRoute(g, start, 1, config::kLaps - 1, presetWeights(pr));
            CHECK(race.feasible);
            for (bool greedy : {false, true}) {
                ResourcePlan p = planResources(g, race, config::kMaxFuel, config::kInitialNitro, detourBudgetTenths(pr), greedy);
                CHECK(p.feasible);
                CHECK(replayInGame(g, p, config::kMaxFuel));
                CHECK(p.refuel.stopsMade >= 1);                    // 2 laps > 1 tank on every circuit
            }
        }
    }
}

TEST(planner_adds_station_detour_when_route_has_none) {
    Graph g = circuit(1);
    RoutePlan race = planRaceRoute(g, g.findVertexOfType(VertexType::Start), 1, 1, presetWeights(Preset::Speed));
    CHECK(!planRefuelForRoute(g, race.vertices, race.edges, config::kMaxFuel).feasible);  // route alone: not enough
    ResourcePlan p = planResources(g, race, config::kMaxFuel, config::kInitialNitro, 0);
    CHECK(p.feasible);
    bool noted = false;
    for (const std::string& n : p.notes) noted = noted || n.find("fuel-station detour") != std::string::npos;
    CHECK(noted);
}

TEST(planner_all_stations_off_is_infeasible) {
    Graph g = circuit(1);
    for (const Vertex& v : g.vertices()) if (v.type == VertexType::FuelStation) g.setVertexActive(v.id, false);
    RoutePlan race = planRaceRoute(g, g.findVertexOfType(VertexType::Start), 1, 1, presetWeights(Preset::Balanced));
    ResourcePlan p = planResources(g, race, config::kMaxFuel, config::kInitialNitro, 30);
    CHECK(!p.feasible && !p.notes.empty());
}

TEST(planner_low_fuel_unreachable_station_infeasible) {
    Graph g = circuit(1);
    RoutePlan lap = planCheckpointRoute(g, g.findVertexOfType(VertexType::Start), 1, presetWeights(Preset::Balanced));
    CHECK(!planResources(g, lap, 0.5, 0, 30).feasible);       // cannot even reach the first station
}

TEST(planner_nitro_capacity_and_availability) {
    Graph g = circuit(1);
    RoutePlan lap = planCheckpointRoute(g, g.findVertexOfType(VertexType::Start), 1, presetWeights(Preset::Balanced));
    // Tank full of nitro: every pickup is worth 0 -> nothing collected.
    ResourcePlan full = planResources(g, lap, config::kMaxFuel, config::kMaxNitro, 1000);
    CHECK(full.feasible && full.pickupVertices.empty());
    for (const KnapsackItem& it : full.candidates) CHECK(it.benefit == 0);
    // Room for 1 with a huge budget: at most 1 pickup kept.
    ResourcePlan one = planResources(g, lap, config::kMaxFuel, config::kMaxNitro - 1, 1000);
    CHECK(one.feasible && one.pickupVertices.size() <= 1);
    // Deactivated pickups are not candidates.
    for (const Vertex& v : g.vertices()) if (v.type == VertexType::NitroPickup) g.setVertexActive(v.id, false);
    CHECK(nitroCandidates(g, lap.vertices, lap.edges, 2).empty());
}

TEST(planner_zero_cost_pickup_on_route_selected) {
    Graph g = circuit(1);
    // Route forced through a nitro pickup: from it, its own detour is free.
    int nitro = -1;
    for (const Vertex& v : g.vertices()) if (v.type == VertexType::NitroPickup) { nitro = v.id; break; }
    RoutePlan lap = planCheckpointRoute(g, nitro, 1, presetWeights(Preset::Balanced));
    std::vector<KnapsackItem> cands = nitroCandidates(g, lap.vertices, lap.edges, 2);
    bool zeroFound = false;
    for (const KnapsackItem& it : cands) if (it.vertex == nitro) { zeroFound = it.cost == 0; }
    CHECK(zeroFound);
    ResourcePlan p = planResources(g, lap, config::kMaxFuel, 1, 0);   // budget 0
    CHECK(p.feasible && std::find(p.pickupVertices.begin(), p.pickupVertices.end(), nitro) != p.pickupVertices.end());
}

TEST(planner_detour_pickups_within_budget) {
    Graph g = circuit(1);
    RoutePlan lap = planCheckpointRoute(g, g.findVertexOfType(VertexType::Start), 1, presetWeights(Preset::Speed));
    ResourcePlan p = planResources(g, lap, config::kMaxFuel, 0, 1000);
    CHECK(p.feasible && replayInGame(g, p, config::kMaxFuel));
    int chosenCost = 0;
    for (int idx : p.choice.selected) chosenCost += p.candidates[idx].cost;
    CHECK(chosenCost <= 1000);
    for (int v : p.pickupVertices) CHECK(std::find(p.vertices.begin(), p.vertices.end(), v) != p.vertices.end());
}

TEST(planner_purchase_capped_by_tank_space) {
    CHECK(executePurchase(50.0, 400) == 90.0);              // 40 units fit
    CHECK(executePurchase(80.3, 200) == 100.0);             // 20 planned, only 19.7 space -> capped
    CHECK(executePurchase(100.0, 100) == 100.0);            // full tank: nothing bought
    CHECK(executePurchase(10.0, 0) == 10.0);
}

TEST(planner_station_detours_are_bounded) {
    // A route through Finish many times with an impossible fuel need must terminate quickly
    // with an infeasible plan and a bounded number of detours.
    // Fixture: the only way back a -> f is a one-way road needing 150 fuel (> tank), and the
    // station hangs off f on a spur, so no detour can avoid that road.
    Graph g;
    int f = g.addVertex(0, 0, VertexType::Finish);
    int a = g.addVertex(100, 0, VertexType::Intersection);
    int st = g.addVertex(50, 50, VertexType::FuelStation);
    int road = g.addEdge(f, a, 100, 5, 90, 1, false, true);     // one-way f -> a, 90 fuel
    g.addEdge(f, st, 71, 3, 1, 1);                              // spur to the station
    int back = g.addEdge(a, f, 400, 20, 150, 1, false, true);   // one-way a -> f, 150 > tank
    g.computeReferenceValues();
    std::vector<int> vs{f, a, f, a, f}, es{road, back, road, back};
    std::vector<std::string> notes;
    RefuelPlan p = refuelWithStationDetours(g, vs, es, 100, notes);
    CHECK(!p.feasible);
    CHECK(notes.size() <= 2u * 1u * 3u);                        // bound: 2 x stations x lap segments
}
