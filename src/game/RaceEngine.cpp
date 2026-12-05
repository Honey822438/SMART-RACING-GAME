// RaceEngine.cpp - fixed-step simulation, planning per strategy, recovery policy.
#include "game/RaceEngine.h"
#include "algo/MergeSort.h"
#include "algo/ResourcePlanner.h"
#include "algo/RoutePlanner.h"
#include "core/Config.h"
#include "game/Opponents.h"
#include "game/RaceEvents.h"
#include <cstdio>

namespace racing {

std::vector<Racer> defaultRacers() {
    const char* names[] = {"Player", "Opp1-Fixed", "Opp2-Shortcut", "Opp3-Shortest"};
    const Strategy strategies[] = {Strategy::Human, Strategy::FixedRoute, Strategy::ShortcutLover, Strategy::ShortestDistance};
    std::vector<Racer> racers;
    for (int i = 0; i < 4; ++i) {
        Racer r;
        r.id = i; r.name = names[i]; r.isHuman = (i == 0); r.strategyType = strategies[i];
        racers.push_back(r);
    }
    return racers;
}

RaceEngine::RaceEngine(const Graph& track, const std::vector<Racer>& racers, const RaceConfig& cfg)
    : g_(track), cfg_(cfg) {
    finishVertex_ = g_.findVertexOfType(VertexType::Finish);
    startVertex_ = g_.findVertexOfType(VertexType::Start);
    checkpointCount_ = g_.checkpointCount();
    if (cfg_.eventSeed != 0) scheduleRaceEvents(events_, g_, cfg_.eventSeed);
    for (const Racer& r : racers) {
        CarState c;
        c.racer = r;
        c.racer.currentVertex = startVertex_;          // rule 1: same start, full tank, same nitro
        c.racer.fuel = config::kMaxFuel;
        c.racer.nitroCharges = config::kInitialNitro;
        c.racer.lap = 0;
        c.racer.nextCheckpoint = 1;
        c.racer.status = RacerStatus::Racing;
        c.preset = r.isHuman ? cfg_.humanPreset : Preset::Balanced;
        cars_.push_back(c);
    }
    for (CarState& c : cars_) replan(c);
}

void RaceEngine::say(const std::string& msg) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "[%6.2f] ", time_);
    log_.push_back(buf + msg);
}

// ---------------- planning ----------------

// Adds fuel-station detours (refuelling DP) and stores the route + purchases on the car.
void RaceEngine::finishPlan(CarState& c, std::vector<int> vs, std::vector<int> es) {
    std::vector<std::string> notes;
    RefuelPlan fuel = refuelWithStationDetours(g_, vs, es, c.racer.fuel, notes);
    c.routeV = vs; c.routeE = es; c.idx = 0;
    c.purchase = fuel.feasible ? fuel.purchase : std::vector<int>(vs.size(), 0);
}

void RaceEngine::planHuman(CarState& c) {
    RoutePlan race = planRaceRoute(g_, c.racer.currentVertex, c.racer.nextCheckpoint, extraLaps(c), presetWeights(c.preset));
    if (!race.feasible) { c.waitReason = "no route (road closed)"; return; }
    ResourcePlan rp = planResources(g_, race, c.racer.fuel, c.racer.nitroCharges, detourBudgetTenths(c.preset));
    c.routeV = rp.vertices; c.routeE = rp.edges; c.idx = 0;
    c.purchase = rp.feasible ? rp.refuel.purchase : std::vector<int>(rp.vertices.size(), 0);
}

void RaceEngine::planOpponent(CarState& c) {
    int cur = c.racer.currentVertex;
    switch (c.racer.strategyType) {
        case Strategy::FixedRoute: {
            if (c.mainV.empty()) {                                   // first plan: store the main route
                RoutePlan main = planRaceRoute(g_, cur, c.racer.nextCheckpoint, extraLaps(c), presetWeights(Preset::Balanced));
                if (!main.feasible) { c.waitReason = "no route (road closed)"; return; }
                c.mainV = main.vertices; c.mainE = main.edges;
                finishPlan(c, c.mainV, c.mainE);
                return;
            }
            // Later: keep the remaining part of the current route; detour around closures.
            std::vector<int> vs(c.routeV.begin() + static_cast<long>(c.idx), c.routeV.end());
            std::vector<int> es(c.routeE.begin() + static_cast<long>(c.idx), c.routeE.end());
            if (!detourAroundBlocked(g_, vs, es, 0)) { c.waitReason = "no detour (road closed)"; return; }
            finishPlan(c, vs, es);
            return;
        }
        case Strategy::ShortcutLover: {
            RoutePlan main = planRaceRoute(g_, cur, c.racer.nextCheckpoint, extraLaps(c), presetWeights(Preset::Balanced));
            if (!main.feasible) { c.waitReason = "no route (road closed)"; return; }
            std::vector<int> vs = main.vertices, es = main.edges;
            spliceShortcuts(g_, vs, es);
            finishPlan(c, vs, es);
            return;
        }
        case Strategy::ShortestDistance:
        case Strategy::Human: {
            RoutePlan main = planRaceRoute(g_, cur, c.racer.nextCheckpoint, extraLaps(c), presetWeights(Preset::DistanceOnly));
            if (!main.feasible) { c.waitReason = "no route (road closed)"; return; }
            finishPlan(c, main.vertices, main.edges);
            return;
        }
    }
}

void RaceEngine::replan(CarState& c) {
    c.needsReplan = false;
    c.waitReason.clear();
    if (c.racer.isHuman) planHuman(c); else planOpponent(c);
    c.racer.status = c.waitReason.empty() ? RacerStatus::Racing : RacerStatus::Waiting;
    if (!c.waitReason.empty()) { say(c.racer.name + " waits: " + c.waitReason); return; }
    // The new plan may buy fuel right here (index 0) - arrival already ran with the old plan.
    const Vertex& here = g_.vertex(c.racer.currentVertex);
    if (here.type == VertexType::FuelStation && here.active && !c.purchase.empty()) buyFuel(c, c.purchase[0]);
}

// ---------------- driving ----------------

double RaceEngine::fuelNeededToNextStation(const CarState& c) const {
    double need = 0;
    for (size_t i = c.idx; i < c.routeE.size(); ++i) {
        need += g_.effectiveFuel(c.routeE[i]);
        const Vertex& v = g_.vertex(c.routeV[i + 1]);
        if (v.type == VertexType::FuelStation && v.active) break;
    }
    return need;
}

bool RaceEngine::tryAutoNitro(CarState& c, int e) {
    // Shared rule: a charge is available, the road takes >= the boost duration, and the doubled
    // consumption still leaves a 25% reserve.
    if (c.racer.nitroCharges <= 0 || c.nitroTimer > 0) return false;
    if (g_.effectiveTime(e) < config::kNitroDuration) return false;
    double reserve = config::kRefuelThreshold * config::kMaxFuel;
    if (c.racer.fuel < reserve + config::kNitroFuelFactor * g_.effectiveFuel(e)) return false;
    c.racer.nitroCharges--;
    c.nitroTimer = config::kNitroDuration;
    c.nitroUsed++;
    c.needsReplan = true;                // fuel plan assumed no nitro: refresh it at the next vertex (all racers)
    return true;
}

bool RaceEngine::activateNitro(int racerId) {
    if (racerId < 0 || racerId >= static_cast<int>(cars_.size())) return false;
    CarState& c = cars_[racerId];
    if (c.racer.status == RacerStatus::Finished || c.racer.status == RacerStatus::DNF) return false;
    if (c.racer.nitroCharges <= 0 || c.nitroTimer > 0) return false;
    c.racer.nitroCharges--;
    c.nitroTimer = config::kNitroDuration;
    c.nitroUsed++;
    c.needsReplan = true;
    say(c.racer.name + " uses nitro");
    return true;
}

bool RaceEngine::requestRefuel(int racerId) {
    if (racerId < 0 || racerId >= static_cast<int>(cars_.size())) return false;
    CarState& c = cars_[racerId];
    if (c.onEdge || c.racer.status == RacerStatus::Finished || c.racer.status == RacerStatus::DNF) return false;
    const Vertex& v = g_.vertex(c.racer.currentVertex);
    if (v.type != VertexType::FuelStation || !v.active || c.racer.fuel >= config::kMaxFuel) return false;
    double before = c.racer.fuel;
    c.racer.fuel = executePurchase(c.racer.fuel, config::kMaxFuelPurchase * kFuelUnitsPerFuel);
    c.fuelBought += c.racer.fuel - before;
    c.refuelStops++;
    c.stopTimer = config::kRefuelStopTime;
    say(c.racer.name + " refuels manually");
    return true;
}

void RaceEngine::setPreset(int racerId, Preset p) {
    if (racerId < 0 || racerId >= static_cast<int>(cars_.size())) return;
    cars_[racerId].preset = p;
    cars_[racerId].needsReplan = true;
}

bool RaceEngine::buyFuel(CarState& c, int units) {
    if (units <= 0 || c.racer.fuel >= config::kMaxFuel - 1e-9) return false;
    double before = c.racer.fuel;
    c.racer.fuel = executePurchase(c.racer.fuel, units);   // capped by tank space
    c.fuelBought += c.racer.fuel - before;
    c.refuelStops++;
    c.stopTimer = config::kRefuelStopTime;                 // fixed stop time for any purchase
    char buf[96];
    std::snprintf(buf, sizeof buf, " refuels %.1f (fuel %.1f)", c.racer.fuel - before, c.racer.fuel);
    say(c.racer.name + buf);
    return true;
}

void RaceEngine::arrive(CarState& c, int v) {
    c.racer.currentVertex = v;
    const Vertex& x = g_.vertex(v);
    // Checkpoints count only in the required order (rule 2/3).
    if (x.checkpointOrder > 0 && x.checkpointOrder == c.racer.nextCheckpoint) {
        c.racer.nextCheckpoint++;
        c.racer.checkpointsCompleted++;
        c.checkpointHistory.push_back(x.checkpointOrder);
        c.lastProgressTime = time_;
    }
    // Lap boundary: Finish after all checkpoints.
    if (v == finishVertex_ && c.racer.nextCheckpoint > checkpointCount_) {
        double lapTime = time_ - c.lapStart;
        c.lapTimes.push_back(lapTime);
        if (c.fastestLap == 0 || lapTime < c.fastestLap) c.fastestLap = lapTime;
        c.lapStart = time_;
        c.racer.lap++;
        c.racer.nextCheckpoint = 1;
        c.lastProgressTime = time_;
        say(c.racer.name + " completes lap " + std::to_string(c.racer.lap));
        if (c.racer.lap >= cfg_.laps) {
            c.racer.status = RacerStatus::Finished;
            c.finishTime = time_;
            say(c.racer.name + " FINISHES");
            return;
        }
    }
    // Nitro pickup (capacity cannot be exceeded).
    if (x.type == VertexType::NitroPickup && x.active && c.racer.nitroCharges < config::kMaxNitro) {
        c.racer.nitroCharges++;
        c.pickupsCollected++;
        events_.pickupCollected(g_, v);
        say(c.racer.name + " collects nitro");
    }
    // Refuelling (same rule for every racer): buy the amount the refuelling DP planned here;
    // in addition, if fuel is below 25% (the opponents' threshold rule) or below what is needed
    // to reach the next station on the route, buy the maximum. The second part is a safety
    // floor for when the DP plan is temporarily infeasible (e.g. a station is closed).
    if (x.type == VertexType::FuelStation && x.active) {
        int units = (c.idx < c.purchase.size()) ? c.purchase[c.idx] : 0;
        bool low = c.racer.fuel < config::kRefuelThreshold * config::kMaxFuel;
        bool short_ = c.racer.fuel < fuelNeededToNextStation(c);
        if (low || short_) units = config::kMaxFuelPurchase * kFuelUnitsPerFuel;
        buyFuel(c, units);
    }
}

void RaceEngine::handleNoFuel(CarState& c) {
    std::vector<int> vs(c.routeV.begin() + static_cast<long>(c.idx), c.routeV.end());
    std::vector<int> es(c.routeE.begin() + static_cast<long>(c.idx), c.routeE.end());
    std::vector<std::string> notes;
    RefuelPlan fuel = refuelWithStationDetours(g_, vs, es, c.racer.fuel, notes);
    if (fuel.feasible && !es.empty() && c.racer.fuel + 1e-9 >= g_.effectiveFuel(es[0])) {
        c.routeV = vs; c.routeE = es; c.idx = 0; c.purchase = fuel.purchase;
        say(c.racer.name + " low on fuel: reroutes via a station");
        return;
    }
    bool stationClosed = false;
    for (const Vertex& v : g_.vertices()) stationClosed = stationClosed || (v.type == VertexType::FuelStation && !v.active);
    if (stationClosed) {
        c.racer.status = RacerStatus::Waiting;
        c.waitReason = "out of fuel, waiting for a station to reopen";
        c.needsReplan = false;
        say(c.racer.name + " waits: " + c.waitReason);
    } else {
        c.racer.status = RacerStatus::DNF;
        say(c.racer.name + " DNF: out of fuel, no refuelling route");
    }
}

void RaceEngine::step() {
    if (finished()) return;
    time_ += config::kSimDt;
    bool changed = false;
    for (const AppliedEvent& a : events_.processDue(g_, time_, changed)) say(a.message);
    if (changed)                                         // one recalculation per event batch
        for (CarState& c : cars_)
            if (c.racer.status == RacerStatus::Racing || c.racer.status == RacerStatus::Waiting) c.needsReplan = true;

    for (CarState& c : cars_) {
        if (c.racer.status == RacerStatus::Finished || c.racer.status == RacerStatus::DNF) continue;
        c.racer.totalTime = time_;
        if (c.stopTimer > 0) { c.stopTimer -= config::kSimDt; continue; }
        if (c.nitroTimer > 0) c.nitroTimer -= config::kSimDt;
        if (!c.onEdge) {
            if (c.needsReplan) replan(c);
            if (c.racer.status == RacerStatus::Waiting) continue;          // recovery: wait
            if (c.idx >= c.routeE.size()) { c.needsReplan = true; continue; }
            int e = c.routeE[c.idx];
            if (!g_.isOpen(e)) { c.needsReplan = true; continue; }        // closed ahead: replan next step
            if (!c.racer.isHuman || cfg_.autoHuman) tryAutoNitro(c, e);
            double factor = c.nitroTimer > 0 ? config::kNitroFuelFactor : 1.0;
            if (c.racer.fuel + 1e-9 < g_.effectiveFuel(e) * factor) {
                if (c.nitroTimer > 0 && c.racer.fuel + 1e-9 >= g_.effectiveFuel(e)) {
                    c.nitroTimer = 0;                                       // nitro disengages: too little fuel
                } else {
                    handleNoFuel(c);
                    continue;
                }
            }
            c.onEdge = true; c.edge = e; c.progress = 0;
            c.edgeLog.push_back({time_, e});
        }
        // Move along the edge; effects/nitro apply immediately.
        double speed = c.nitroTimer > 0 ? config::kNitroSpeedFactor : 1.0;
        double duration = g_.effectiveTime(c.edge);
        double frac = duration > 0 ? config::kSimDt * speed / duration : 1.0;
        if (frac > 1 - c.progress) frac = 1 - c.progress;
        double burn = g_.effectiveFuel(c.edge) * frac * (c.nitroTimer > 0 ? config::kNitroFuelFactor : 1.0);
        c.racer.fuel -= burn;
        if (c.racer.fuel < 0) c.racer.fuel = 0;
        c.distance += g_.edge(c.edge).distance * frac;
        c.progress += frac;
        if (c.progress >= 1 - 1e-12) {
            c.onEdge = false;
            c.idx++;
            arrive(c, c.routeV[c.idx]);
        }
    }
}

bool RaceEngine::finished() const {
    if (time_ >= cfg_.timeLimit - 1e-9) return true;
    for (const CarState& c : cars_)
        if (c.racer.status != RacerStatus::Finished && c.racer.status != RacerStatus::DNF) return false;
    return true;
}

void RaceEngine::runToEnd() { while (!finished()) step(); }

std::vector<RaceResult> RaceEngine::results() const {
    std::vector<RaceStanding> st;
    for (const CarState& c : cars_) {
        RaceStanding s;
        s.racerId = c.racer.id;
        s.finished = (c.racer.status == RacerStatus::Finished);
        s.finishTime = c.finishTime;
        s.laps = c.racer.lap;
        s.checkpoints = c.racer.checkpointsCompleted;
        s.lastProgressTime = c.lastProgressTime;
        st.push_back(s);
    }
    mergeSort(st, raceRankLess);
    std::vector<RaceResult> out;
    for (size_t i = 0; i < st.size(); ++i) {
        size_t k = 0;
        while (cars_[k].racer.id != st[i].racerId) ++k;          // look up by id, not by index
        const CarState& c = cars_[k];
        RaceResult r;
        r.raceId = cfg_.raceId;
        r.racerId = c.racer.id;
        r.finishPosition = static_cast<int>(i) + 1;
        r.finished = st[i].finished;
        r.finishTime = st[i].finished ? c.finishTime : time_;
        r.fastestLap = c.fastestLap;
        r.lapsCompleted = c.racer.lap;
        r.bonusPoints = 0;                                    // no bonus points (decided before testing)
        r.pointsAwarded = pointsForPosition(r.finishPosition) + r.bonusPoints;
        out.push_back(r);
    }
    return out;
}

} // namespace racing
