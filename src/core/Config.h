// Config.h - frozen game constants (PDF §4.3). Values are fixed before testing;
// change them only here, then re-run all tests and experiments.
#pragma once

namespace racing {
namespace config {

constexpr double kMaxFuel            = 100.0; // tank capacity (units)
constexpr int    kMaxFuelPurchase    = 40;    // max units bought per stop
constexpr double kRefuelStopTime     = 3.0;   // seconds, for any positive purchase
constexpr int    kMaxNitro           = 3;     // max nitro charges carried
constexpr int    kInitialNitro       = 1;     // charges at race start
constexpr double kNitroSpeedFactor   = 1.5;   // speed multiplier while nitro active
constexpr double kNitroDuration      = 4.0;   // seconds per activation
constexpr double kNitroFuelFactor    = 2.0;   // fuel consumption multiplier while active
constexpr int    kLaps               = 2;     // laps per race
constexpr double kRefuelThreshold    = 0.25;  // opponents refuel below 25% of tank
constexpr double kSimDt              = 0.05;  // fixed simulation time-step (s)
constexpr double kRaceTimeLimit      = 600.0; // seconds; unfinished racers ranked by §4.2 rule 8

// Effects of temporary events on an edge (PDF §4.5).
constexpr int    kOilSpillDifficultyPenalty = 2;   // added to difficulty, result capped at 5
constexpr double kOilSpillSpeedFactor       = 0.7; // oil also slows cars to 70%
constexpr double kSpeedRestrictionFactor    = 0.5; // speed cap = 50% of normal speed

// Fuel multiplier for a road of given difficulty: 1.0 + 0.1*(difficulty-1)  (PDF §4.3).
// O(1).
inline double fuelMultiplier(int difficulty) { return 1.0 + 0.1 * (difficulty - 1); }

} // namespace config
} // namespace racing
