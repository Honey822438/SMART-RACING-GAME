// RefuelDP.h - refuelling plan by dynamic programming (PDF §5.3 Problem B, checklist #5).
// Fuel is discretised in TENTHS of a unit (kFuelUnitsPerFuel = 10): tank 100 -> C = 1000
// states per stop, max purchase 40 -> 400. Finer units = more accurate but C (and the
// O(m C^2) work) grows 10x per decimal digit.
#pragma once
#include "algo/Counters.h"
#include <vector>

namespace racing {

constexpr int kFuelUnitsPerFuel = 10;

// Fuel -> DP units, rounded UP (conservative: the plan never under-estimates consumption). O(1).
int fuelToUnits(double fuel);
// Fuel -> DP units, rounded DOWN (conservative for fuel we currently have). O(1).
int fuelToUnitsFloor(double fuel);

struct RefuelStop {
    int vertex = -1;          // game vertex (for display)
    bool canBuy = false;      // active fuel station here
    int fuelToNext = 0;       // d_j in units: fuel needed from this stop to the next (0 at destination)
};

struct RefuelPlan {
    bool feasible = false;
    double totalStopTime = 0;     // minimum added stop time (s)
    int stopsMade = 0;
    std::vector<int> purchase;    // units bought at each stop (0 = no stop)
    int arrivalFuel = 0;          // units left at the destination
    Counters counters;            // states = reachable DP states processed
};

// dp[j][f] = minimum stop time on arrival at stop j holding f units.
// Base: dp[0][startFuel] = 0. Transition at stop j from state f: buy a in
// [0, min(C-f, maxBuy)] if canBuy (else a = 0); if f+a >= d_j go to dp[j+1][f+a-d_j] with
// time + (a > 0 ? stopTime : 0). Unreachable states stay infinite.
// Answer: min over f of dp[m][f]; ties -> MORE fuel left. Deterministic (a, f ascending).
// Time O(m * C * maxBuy) <= O(m C^2), space O(m C) (needed for reconstruction).
RefuelPlan refuelDP(const std::vector<RefuelStop>& stops, int capacity, int startFuel,
                    int maxBuy, double stopTime, const StepCallback& onStep = nullptr);

} // namespace racing
