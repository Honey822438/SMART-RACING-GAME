// racing_cli: headless entry point.
//   racing_cli            -> full 3-race championship (scripted player + 3 opponents)
//   racing_cli --explore  -> Act 1-4 demos on the circuits (BFS/DFS, routing, resources, events, generator)
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/ResourcePlanner.h"
#include "algo/RoutePlanner.h"
#include "algo/TrackGenerator.h"
#include "game/Championship.h"
#include "game/EventSystem.h"
#include "game/RaceEngine.h"
#include <cstring>
#include "core/Config.h"
#include "algo/TrackValidator.h"
#include "core/TrackLoader.h"
#include <cmath>
#include <cstdio>
#include <iostream>
using namespace racing;

// Runs the 3 circuits in order as a championship and prints each race and the points.
static int runChampionship() {
    std::cout << "Smart Racing Championship - headless championship (" << config::kLaps << " laps per race)\n";
    std::vector<Racer> racers = defaultRacers();
    Championship championship(static_cast<int>(racers.size()));
    for (int race = 1; race <= 3; ++race) {
        Graph g; std::string err;
        if (!loadTrack(dataPath("tracks/circuit" + std::to_string(race) + ".txt"), g, err)) { std::cout << err << "\n"; return 1; }
        RaceConfig cfg;
        cfg.raceId = race;
        cfg.eventSeed = 1000u + static_cast<unsigned>(race);     // fixed seeds -> reproducible championship
        RaceEngine eng(g, racers, cfg);
        eng.runToEnd();
        std::printf("\nRace %d - %s (events seed %u), ended at %.2f s\n", race, g.name.c_str(), cfg.eventSeed, eng.time());
        int events = 0;
        for (const std::string& line : eng.log())
            if (line.find("blocked") != std::string::npos || line.find("closed") != std::string::npos ||
                line.find("oil") != std::string::npos || line.find("speed limit") != std::string::npos ||
                line.find("rejected") != std::string::npos || line.find("waits") != std::string::npos ||
                line.find("DNF") != std::string::npos) { std::cout << "   " << line << "\n"; ++events; }
        std::printf("   %-3s %-14s %-9s %9s %9s %5s %5s %6s %4s\n", "Pos", "Racer", "Status", "Time(s)", "BestLap", "Stops", "Nitro", "Dist", "Pts");
        for (const RaceResult& r : eng.results()) {
            const CarState& c = eng.cars()[r.racerId];
            std::printf("   %-3d %-14s %-9s %9.2f %9.2f %5d %5d %6.0f %4d\n", r.finishPosition, c.racer.name.c_str(),
                        r.finished ? "finished" : "DNF", r.finishTime, r.fastestLap, c.refuelStops, c.nitroUsed, c.distance,
                        r.pointsAwarded);
        }
        championship.addRace(eng.results());
    }
    // Act 5: rank with all three hand-written sorts (same comparator) and check they agree.
    std::printf("\nFinal standings after %d races:\n", championship.racesRun());
    std::vector<ChampionshipEntry> ranked = championship.standings(SortMethod::Merge);
    std::printf("   %-3s %-14s %4s %4s %6s %8s\n", "Pos", "Racer", "Pts", "Wins", "SumPos", "BestLap");
    for (size_t i = 0; i < ranked.size(); ++i) {
        const ChampionshipEntry& e = ranked[i];
        std::printf("   %-3zu %-14s %4d %4d %6d %8.2f\n", i + 1, racers[e.racerId].name.c_str(), e.totalPoints,
                    e.wins, e.sumOfFinishPositions, e.bestFastestLap);
    }
    bool agree = true;
    for (SortMethod m : {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap}) {
        Counters c;
        std::vector<ChampionshipEntry> v = championship.standings(m, &c);
        for (size_t i = 0; i < v.size(); ++i) agree = agree && v[i].racerId == ranked[i].racerId;
        std::printf("   %-10s comparisons %lld, moves/swaps %lld\n", sortMethodName(m), c.comparisons, c.swaps);
    }
    Counters tk;
    std::vector<ChampionshipEntry> top = topKStandings(championship.entries(), 3, &tk);
    std::printf("   Top-3 via size-k heap:");
    for (const ChampionshipEntry& e : top) std::printf(" %s", racers[e.racerId].name.c_str());
    std::printf("  (comparisons %lld)\n   All sorts + top-k agree: %s\n", tk.comparisons, agree ? "yes" : "NO");
    if (!agree) return 1;
    return 0;
}

static int runExplore() {
    std::cout << "Smart Racing Championship - CLI explore\n";
    int bad = 0;
    for (int i = 1; i <= 3; ++i) {
        Graph g; std::string err;
        std::string file = "tracks/circuit" + std::to_string(i) + ".txt";
        if (!loadTrack(dataPath(file), g, err)) { std::cout << file << ": " << err << "\n"; ++bad; continue; }
        int shortcuts = 0, fuel = 0, nitro = 0, dead = 0;
        for (const Edge& e : g.edges()) shortcuts += e.isShortcut;
        for (const Vertex& v : g.vertices()) {
            fuel  += v.type == VertexType::FuelStation;
            nitro += v.type == VertexType::NitroPickup;
            dead  += v.type == VertexType::DeadEnd;
        }
        std::vector<std::string> problems = validateTrackPlayable(g);
        std::cout << "circuit" << i << " \"" << g.name << "\": V=" << g.vertexCount() << " E=" << g.edgeCount()
                  << " checkpoints=" << g.checkpointCount() << " shortcuts=" << shortcuts << " fuel=" << fuel
                  << " nitro=" << nitro << " deadEnds=" << dead
                  << (problems.empty() ? "  [valid]\n" : "  [INVALID]\n");
        for (const std::string& p : problems) std::cout << "   - " << p << "\n";
        // Act 1 exploration: reachability (BFS), cycle/components/dead ends (DFS), route choices.
        int start = g.findVertexOfType(VertexType::Start);
        BfsResult reach = bfs(g, start);
        int reachableCps = 0;
        for (int k = 1; k <= g.checkpointCount(); ++k) reachableCps += reach.dist[g.checkpointVertex(k)] != -1;
        CycleResult cyc = detectCycle(g);
        std::cout << "   BFS from start: " << reach.order.size() << " vertices reachable, checkpoints "
                  << reachableCps << "/" << g.checkpointCount() << "\n";
        std::cout << "   DFS: cycle=" << (cyc.hasCycle ? "yes" : "no") << " (back edge " << cyc.viaEdge << ")"
                  << ", components=" << connectedComponents(g).count << ", dead ends:";
        for (int d : findDeadEnds(g, g.findVertexOfType(VertexType::Finish))) std::cout << " " << d;
        std::cout << "\n   lap route choices (bounded DFS): " << countRouteChoices(g, 100000) << "\n";
        // Act 2: checkpoint-aware lap plan per preset (Dijkstra) and Dijkstra vs A* counters.
        for (Preset p : {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety}) {
            RoutePlan d = planCheckpointRoute(g, start, 1, presetWeights(p), SearchAlgo::Dijkstra);
            RoutePlan a = planCheckpointRoute(g, start, 1, presetWeights(p), SearchAlgo::AStar);
            std::printf("   %-8s lap: %2zu edges  dist %6.0f  time %6.1f s  fuel %5.1f  cost %7.4f | "
                        "expanded D=%lld A*=%lld  relaxed D=%lld A*=%lld  costs equal: %s\n",
                        presetName(p), d.edges.size(), d.totals.distance, d.totals.time, d.totals.fuel,
                        d.totals.cost, d.counters.expanded, a.counters.expanded, d.counters.relaxed,
                        a.counters.relaxed, std::fabs(d.totals.cost - a.totals.cost) < 1e-9 ? "yes" : "NO");
        }
        // Act 3: resource plan for the whole race (knapsack DP vs greedy pickups + refuelling DP).
        for (Preset p : {Preset::Speed, Preset::Economy}) {
            RoutePlan race = planRaceRoute(g, start, 1, config::kLaps - 1, presetWeights(p));
            for (bool greedy : {false, true}) {
                ResourcePlan rp = planResources(g, race, config::kMaxFuel, config::kInitialNitro,
                                                detourBudgetTenths(p), greedy);
                std::printf("   %-8s %-6s pickups: value %d cost %d (B=%d) | fuel plan: %s, %d stop(s), %.0f s, buys:",
                            presetName(p), greedy ? "greedy" : "DP", rp.choice.bestValue, rp.choice.totalCost,
                            detourBudgetTenths(p), rp.feasible ? "feasible" : "INFEASIBLE", rp.refuel.stopsMade,
                            rp.refuel.totalStopTime);
                for (size_t i = 0; i < rp.refuel.purchase.size(); ++i)
                    if (rp.refuel.purchase[i] > 0)
                        std::printf(" %.1f@v%d", rp.refuel.purchase[i] / 10.0, rp.vertices[i]);
                std::printf("\n");
            }
        }
        bad += !problems.empty();
    }
    // Act 4 demo on circuit 1: events + route recalculation, then automatic track generation.
    Graph g; std::string err;
    if (loadTrack(dataPath("tracks/circuit1.txt"), g, err)) {
        std::cout << "\nAct 4 - events on " << g.name << " (Speed preset, C3 -> C4):\n";
        CostWeights w = presetWeights(Preset::Speed);
        int c3 = g.checkpointVertex(3), c4 = g.checkpointVertex(4);
        EventSystem es;
        int shortcut = -1;
        for (const Edge& e : g.edges()) if (e.isShortcut) { shortcut = e.id; break; }
        es.scheduleOilSpill(10, shortcut);
        es.scheduleRoadBlock(10, shortcut, 30);
        es.scheduleSpeedRestriction(10, shortcut);
        es.scheduleRoadBlock(12, 999, 5);                       // invalid target -> rejected
        int cancelled = es.scheduleShortcutToggle(15, shortcut);
        es.queue.cancel(cancelled);                              // lazy cancellation
        for (double t : {0.0, 10.0, 12.0, 25.0, 30.0, 40.0}) {
            bool changed = false;
            for (const AppliedEvent& a : es.processDue(g, t, changed)) std::cout << "   t=" << t << "  " << a.message << "\n";
            ShortestPathResult r = dijkstra(g, c3, c4, w);       // recompute once after the batch
            std::printf("   t=%-4.0f route C3->C4: %zu edge(s), cost %.4f%s\n", t, r.path.edges.size(), r.cost,
                        changed ? "  (recalculated)" : "");
        }
    }
    GeneratorParams gp; gp.seed = 5; gp.kNearest = 2; gp.extraEdges = 2;
    GeneratorResult gen = generateTrack(gp);
    std::cout << "\nTrack generator (seed " << gp.seed << ", k=2): " << (gen.ok ? "OK" : "FAILED") << ", MST weight "
              << gen.mst.totalWeight << ", backtracking nodes " << gen.counters.states << "\n";
    for (const std::string& line : gen.log) std::cout << "   " << line << "\n";
    return bad == 0 ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--explore") == 0) return runExplore();
    return runChampionship();
}
