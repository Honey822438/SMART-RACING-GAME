// RaceEngine.h - deterministic fixed-time-step race simulation (PDF §4.2-§4.4).
// The SAME engine drives the GUI racing screen and the headless CLI/tests.
//
// Per step (dt = 0.05 s): (1) apply all events due, recalculating routes once if the graph
// changed; (2) advance every car in racer-id order (deterministic).
// Recovery policy (identical for all racers):
//  * no route to the next checkpoint (closure): WAIT at the current vertex; the clock keeps
//    running; the car replans whenever an event changes the graph; DNF at the time limit.
//  * not enough fuel for the next road: replan with fuel-station detours from here; if that
//    is impossible, WAIT if some station is temporarily closed (it may reopen), else DNF.
//  * a car already on a road when it closes finishes that road; replanning happens at the
//    next vertex.
#pragma once
#include "core/Cost.h"
#include "core/Graph.h"
#include "core/Types.h"
#include "game/EventSystem.h"
#include "game/Scoring.h"
#include <string>
#include <vector>

namespace racing {

struct RaceConfig {
    int raceId = 0;
    unsigned eventSeed = 1;        // 0 = no scripted events
    int laps = 2;
    double timeLimit = 600;
    Preset humanPreset = Preset::Balanced;
    bool autoHuman = true;         // CLI/tests: scripted player (same nitro rule as opponents)
};

// Simulation state of one car (the Racer record plus route/plan/telemetry).
struct CarState {
    Racer racer;
    Preset preset = Preset::Balanced;
    std::vector<int> routeV, routeE;   // planned route from the vertex where it was planned
    std::vector<int> purchase;         // planned fuel units to buy at each route vertex
    size_t idx = 0;                    // index of the current vertex in routeV
    bool onEdge = false;
    int edge = -1;
    double progress = 0;               // 0..1 along the current edge
    double stopTimer = 0;              // remaining refuelling stop time
    double nitroTimer = 0;             // remaining nitro boost time
    bool needsReplan = true;
    std::string waitReason;            // non-empty while waiting (recovery policy)
    // Opponent 1: its fixed main route (vertex/edge lists) and our position in it.
    std::vector<int> mainV, mainE;
    // Timing and telemetry (used by results, GUI and tests).
    double lapStart = 0, fastestLap = 0, finishTime = 0, lastProgressTime = 0;
    std::vector<double> lapTimes;
    std::vector<int> checkpointHistory;           // checkpoint orders in the order they counted
    std::vector<std::pair<double, int>> edgeLog;  // (time entered, edge id)
    double distance = 0, fuelBought = 0;
    int refuelStops = 0, nitroUsed = 0, pickupsCollected = 0;
};

class RaceEngine {
public:
    RaceEngine(const Graph& track, const std::vector<Racer>& racers, const RaceConfig& cfg);

    void step();                       // advance one dt
    void runToEnd();                   // step until finished()
    bool finished() const;
    std::vector<RaceResult> results() const;   // in finishing order, points awarded

    // Player controls (GUI). All validated; return false if not allowed now.
    void setPreset(int racerId, Preset p);
    bool activateNitro(int racerId);
    bool requestRefuel(int racerId);   // only when stopped at an active station

    const Graph& graph() const { return g_; }
    const std::vector<CarState>& cars() const { return cars_; }
    double time() const { return time_; }
    const std::vector<std::string>& log() const { return log_; }
    EventSystem& events() { return events_; }   // tests/GUI may add events
    const RaceConfig& config() const { return cfg_; }

private:
    void replan(CarState& c);
    void planHuman(CarState& c);
    void planOpponent(CarState& c);
    void finishPlan(CarState& c, std::vector<int> vs, std::vector<int> es);  // add station detours
    void arrive(CarState& c, int v);
    void handleNoFuel(CarState& c);
    bool buyFuel(CarState& c, int units);   // executes a purchase at the current station
    bool tryAutoNitro(CarState& c, int e);
    double fuelNeededToNextStation(const CarState& c) const;
    void say(const std::string& msg);
    int extraLaps(const CarState& c) const { return cfg_.laps - c.racer.lap - 1; }

    Graph g_;
    RaceConfig cfg_;
    EventSystem events_;
    std::vector<CarState> cars_;
    std::vector<std::string> log_;
    double time_ = 0;
    int finishVertex_ = -1, startVertex_ = -1, checkpointCount_ = 0;
};

// The four racers of a championship: player (id 0) + opponents 1..3.
std::vector<Racer> defaultRacers();

} // namespace racing
