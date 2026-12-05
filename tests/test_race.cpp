// M6 tests: race engine, opponents, recovery policy, DNF, ranking (PDF §4.2-§4.4, §9.1 integration).
#include "TestFramework.h"
#include "core/Config.h"
#include "core/TrackLoader.h"
#include "game/RaceEngine.h"
#include "game/Scoring.h"
using namespace racing;

static Graph circuit(int c) {
    Graph g; std::string err;
    if (!loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err)) testfw::reportFailure(err.c_str(), __FILE__, __LINE__);
    return g;
}

// Tiny track: Start - CP1 - Finish, plus an alternative CP1 - X - Finish.
static Graph tiny(double fuelPerRoad = 5) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);              // 0
    g.addVertex(100, 0, VertexType::Checkpoint, 1);    // 1
    g.addVertex(200, 0, VertexType::Finish);           // 2
    g.addVertex(150, 80, VertexType::Intersection);    // 3
    g.addEdge(0, 1, 100, 5, fuelPerRoad, 1);           // e0
    g.addEdge(1, 2, 100, 5, fuelPerRoad, 1);           // e1 (main)
    g.addEdge(1, 3, 95, 5, fuelPerRoad, 1);            // e2 (alternative)
    g.addEdge(3, 2, 95, 5, fuelPerRoad, 1);            // e3
    g.addEdge(2, 1, 100, 5, fuelPerRoad, 1, false, true);  // e4 one-way back for lap 2 (unused when laps=1)
    g.computeReferenceValues();
    return g;
}

static RaceConfig cfg(unsigned seed, int laps = config::kLaps) {
    RaceConfig c; c.eventSeed = seed; c.laps = laps; return c;
}

// Runs the race step by step checking invariants after every step.
struct Invariants { bool fuelOk = true, nitroOk = true, openOk = true, buyOk = true; };
static Invariants runChecked(RaceEngine& eng) {
    Invariants inv;
    std::vector<size_t> seenEdges(eng.cars().size(), 0);
    std::vector<double> lastFuel;
    for (const CarState& c : eng.cars()) lastFuel.push_back(c.racer.fuel);
    while (!eng.finished()) {
        eng.step();
        for (size_t i = 0; i < eng.cars().size(); ++i) {
            const CarState& c = eng.cars()[i];
            if (c.racer.fuel < -1e-9 || c.racer.fuel > config::kMaxFuel + 1e-9) inv.fuelOk = false;
            if (c.racer.nitroCharges < 0 || c.racer.nitroCharges > config::kMaxNitro) inv.nitroOk = false;
            if (c.racer.fuel - lastFuel[i] > config::kMaxFuelPurchase + 1e-9) inv.buyOk = false;   // <= 40 per stop
            lastFuel[i] = c.racer.fuel;
            while (seenEdges[i] < c.edgeLog.size()) {                 // edge entered this step: was it open?
                if (!eng.graph().isOpen(c.edgeLog[seenEdges[i]].second)) inv.openOk = false;
                ++seenEdges[i];
            }
        }
    }
    return inv;
}

TEST(race_full_races_all_circuits_complete) {
    for (int c = 1; c <= 3; ++c)
        for (unsigned seed : {0u, 7u, 21u}) {
            RaceEngine eng(circuit(c), defaultRacers(), cfg(seed));
            Invariants inv = runChecked(eng);
            CHECK(inv.fuelOk && inv.nitroOk && inv.openOk && inv.buyOk);
            std::vector<RaceResult> res = eng.results();
            CHECK(res.size() == 4);
            for (size_t i = 0; i < res.size(); ++i) {
                CHECK(res[i].finished);
                CHECK(res[i].finishPosition == static_cast<int>(i) + 1);
                CHECK(res[i].lapsCompleted == config::kLaps);
                CHECK(res[i].pointsAwarded == pointsForPosition(res[i].finishPosition));
                if (i > 0) CHECK(res[i - 1].finishTime <= res[i].finishTime);
            }
            for (const CarState& car : eng.cars()) CHECK(car.refuelStops >= 1);   // 2 laps > 1 tank
        }
}

TEST(race_is_deterministic) {
    RaceEngine a(circuit(2), defaultRacers(), cfg(7)), b(circuit(2), defaultRacers(), cfg(7));
    a.runToEnd(); b.runToEnd();
    CHECK(a.log() == b.log());
    CHECK(a.time() == b.time());
    std::vector<RaceResult> ra = a.results(), rb = b.results();
    for (size_t i = 0; i < ra.size(); ++i) CHECK(ra[i].racerId == rb[i].racerId && ra[i].finishTime == rb[i].finishTime);
    for (size_t i = 0; i < a.cars().size(); ++i) CHECK(a.cars()[i].edgeLog == b.cars()[i].edgeLog);
}

TEST(race_checkpoints_in_order_and_multi_lap) {
    Graph g = circuit(1);
    RaceEngine eng(g, defaultRacers(), cfg(7));
    eng.runToEnd();
    int k = g.checkpointCount();
    for (const CarState& c : eng.cars()) {
        CHECK(static_cast<int>(c.checkpointHistory.size()) == k * config::kLaps);
        for (size_t i = 0; i < c.checkpointHistory.size(); ++i)
            CHECK(c.checkpointHistory[i] == static_cast<int>(i % k) + 1);   // 1..K, 1..K
        CHECK(c.lapTimes.size() == static_cast<size_t>(config::kLaps));
        double fastest = c.lapTimes[0];
        for (double t : c.lapTimes) if (t < fastest) fastest = t;
        CHECK(c.fastestLap == fastest);
    }
}

TEST(race_cars_stay_on_connected_edges) {
    Graph g = circuit(3);
    RaceEngine eng(g, defaultRacers(), cfg(21));
    eng.runToEnd();
    for (const CarState& c : eng.cars()) {
        int at = g.findVertexOfType(VertexType::Start);
        for (const auto& entry : c.edgeLog) {
            const Edge& e = g.edge(entry.second);
            bool legal = (e.from == at) || (!e.directed && e.to == at);
            CHECK(legal);                                    // entered from the current vertex, legal direction
            at = (e.from == at) ? e.to : e.from;
        }
    }
}

TEST(race_shortcut_only_used_when_open) {
    Graph g = circuit(1);
    // Opponent 2 uses a designated shortcut when open.
    RaceEngine open(g, defaultRacers(), cfg(0));
    open.runToEnd();
    bool usedShortcut = false;
    for (const auto& entry : open.cars()[2].edgeLog) usedShortcut = usedShortcut || g.edge(entry.second).isShortcut;
    CHECK(usedShortcut);
    // All shortcuts closed for the whole race: nobody may use one.
    RaceEngine closed(g, defaultRacers(), cfg(0));
    for (const Edge& e : g.edges()) if (e.isShortcut) closed.events().scheduleShortcutToggle(0.01, e.id);
    Invariants inv = runChecked(closed);
    CHECK(inv.openOk);
    for (const CarState& c : closed.cars()) {
        CHECK(c.racer.status == RacerStatus::Finished);
        for (const auto& entry : c.edgeLog) CHECK(!g.edge(entry.second).isShortcut);
    }
}

TEST(race_opponent1_follows_fixed_main_route) {
    // Without road events, opponent 1 visits the vertices of its stored main route in order.
    // Between two consecutive main vertices it either drives the main edge or a refuelling
    // detour (a path that visits a fuel station) - the only documented deviation.
    Graph g = circuit(2);
    RaceEngine eng(g, defaultRacers(), cfg(0));
    std::vector<int> mainV = eng.cars()[1].mainV, mainE = eng.cars()[1].mainE;
    CHECK(mainV.size() == mainE.size() + 1);
    eng.runToEnd();
    const CarState& c = eng.cars()[1];
    CHECK(c.racer.status == RacerStatus::Finished);
    std::vector<int> drivenV{g.findVertexOfType(VertexType::Start)}, drivenE;
    for (const auto& entry : c.edgeLog) { drivenE.push_back(entry.second); drivenV.push_back(g.otherEnd(entry.second, drivenV.back())); }
    size_t pos = 0;                                       // position in drivenV
    bool ok = drivenV[0] == mainV[0];
    for (size_t k = 0; k + 1 < mainV.size() && ok; ++k) {
        size_t start = pos;
        bool sawStation = false;
        while (pos + 1 < drivenV.size() && drivenV[pos + 1] != mainV[k + 1]) {
            ++pos;
            sawStation = sawStation || g.vertex(drivenV[pos]).type == VertexType::FuelStation;
        }
        if (pos + 1 >= drivenV.size()) { ok = false; break; }   // next main vertex never reached
        ++pos;
        bool direct = (pos == start + 1 && drivenE[start] == mainE[k]);
        ok = direct || sawStation;
    }
    CHECK(ok);
    CHECK(pos + 1 == drivenV.size());                     // nothing driven after the main route ends
}

TEST(race_road_closure_mid_race_reroutes_without_restart) {
    Graph g = circuit(1);
    RaceEngine probe(g, defaultRacers(), cfg(0));
    int target = probe.cars()[0].routeE[8];             // a road the player plans to use after t=30
    RaceEngine eng(g, defaultRacers(), cfg(0));
    eng.events().scheduleRoadBlock(30, target, 0);       // closed for the rest of the race
    Invariants inv = runChecked(eng);
    CHECK(inv.openOk);
    for (const CarState& c : eng.cars()) {
        CHECK(c.racer.status == RacerStatus::Finished);
        for (const auto& entry : c.edgeLog) if (entry.first > 30.0) CHECK(entry.second != target);
    }
    CHECK(eng.time() < config::kRaceTimeLimit);
}

TEST(race_wait_then_continue_when_road_reopens) {
    Graph g = tiny();
    std::vector<Racer> all = defaultRacers();
    std::vector<Racer> one(all.begin(), all.begin() + 1);   // just the player
    RaceEngine base(g, one, cfg(0, 1));
    base.runToEnd();
    double normal = base.cars()[0].finishTime;
    RaceEngine eng(g, one, cfg(0, 1));
    eng.events().scheduleRoadBlock(1, 1, 20);            // both routes to Finish closed t=1..21
    eng.events().scheduleRoadBlock(1, 3, 20);
    eng.runToEnd();
    const CarState& c = eng.cars()[0];
    CHECK(c.racer.status == RacerStatus::Finished);
    CHECK(c.finishTime > normal && c.finishTime >= 21.0);   // waited; clock kept running
    bool waited = false;
    for (const std::string& line : eng.log()) waited = waited || line.find("waits") != std::string::npos;
    CHECK(waited);
}

TEST(race_permanent_closure_gives_dnf_ranked_by_progress) {
    Graph g = tiny();
    RaceConfig c = cfg(0, 1);
    c.timeLimit = 60;
    RaceEngine eng(g, defaultRacers(), c);
    eng.events().scheduleRoadBlock(0.01, 1, 0);          // permanently closed
    eng.events().scheduleRoadBlock(0.01, 3, 0);
    eng.runToEnd();
    CHECK(eng.time() >= 60 - 1e-9);
    std::vector<RaceResult> res = eng.results();
    for (const RaceResult& r : res) CHECK(!r.finished);
    for (size_t i = 1; i < res.size(); ++i) CHECK(res[i - 1].racerId < res[i].racerId);   // equal progress -> id
    CHECK(res[0].pointsAwarded == 25);                  // documented: unfinished still ranked for points
}

TEST(race_out_of_fuel_is_dnf) {
    Graph g = tiny(150);                                 // every road needs 150 > tank, no station
    RaceEngine eng(g, defaultRacers(), cfg(0, 1));
    eng.runToEnd();
    for (const CarState& c : eng.cars()) CHECK(c.racer.status == RacerStatus::DNF);
    CHECK(eng.time() < 1.0);                             // decided immediately, no silent freeze
}

TEST(race_ranking_rules) {
    RaceStanding fin1{3, true, 100, 2, 20, 100}, fin2{1, true, 100, 2, 20, 100}, fin3{2, true, 90, 2, 20, 90};
    CHECK(raceRankLess(fin3, fin1));                     // faster first
    CHECK(raceRankLess(fin2, fin1) && !raceRankLess(fin1, fin2));   // exact tie -> lower id
    RaceStanding dnfLaps{4, false, 0, 1, 15, 200}, dnfCps{5, false, 0, 1, 12, 150}, dnfTime{6, false, 0, 1, 12, 170};
    CHECK(raceRankLess(fin1, dnfLaps));                  // finishers first
    CHECK(raceRankLess(dnfLaps, dnfCps));                // more checkpoints first
    CHECK(raceRankLess(dnfCps, dnfTime));                // earlier progress first
    RaceStanding moreLaps{7, false, 0, 2, 0, 300};
    CHECK(raceRankLess(moreLaps, dnfLaps));              // more laps first
    CHECK(pointsForPosition(1) == 25 && pointsForPosition(10) == 1 && pointsForPosition(11) == 0 && pointsForPosition(0) == 0);
}

TEST(race_player_controls_validated) {
    Graph g = circuit(1);
    RaceConfig c = cfg(0);
    c.autoHuman = false;
    RaceEngine eng(g, defaultRacers(), c);
    CHECK(!eng.activateNitro(99) && !eng.requestRefuel(-1));
    CHECK(!eng.requestRefuel(0));                        // not at a fuel station
    int before = eng.cars()[0].racer.nitroCharges;
    CHECK(eng.activateNitro(0));
    CHECK(eng.cars()[0].racer.nitroCharges == before - 1);
    CHECK(!eng.activateNitro(0));                        // already boosting
    eng.setPreset(0, Preset::Safety);
    eng.runToEnd();
    CHECK(eng.cars()[0].racer.status == RacerStatus::Finished);
}

TEST(race_nitro_and_pickups_respect_capacity) {
    for (int c = 1; c <= 3; ++c) {
        RaceEngine eng(circuit(c), defaultRacers(), cfg(7));
        Invariants inv = runChecked(eng);
        CHECK(inv.nitroOk);
        int used = 0;
        for (const CarState& car : eng.cars()) used += car.nitroUsed;
        CHECK(used >= 4);                                // everyone uses the starting charge
    }
}
