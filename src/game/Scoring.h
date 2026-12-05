// Scoring.h - race points (PDF §4.6) and the race finishing order (PDF §4.2 rules 7-8).
#pragma once

namespace racing {

// Points for a 1-based finishing position: 25,18,15,12,10,8,6,4,2,1; 0 beyond 10th. O(1).
int pointsForPosition(int position);

// Data needed to rank one racer within a single race.
struct RaceStanding {
    int racerId = 0;
    bool finished = false;
    double finishTime = 0;        // finished racers
    int laps = 0;                 // unfinished racers: laps completed
    int checkpoints = 0;          // unfinished racers: checkpoints completed (whole race)
    double lastProgressTime = 0;  // time of the latest checkpoint/lap (earlier = better)
};

// Race order: finished before unfinished; finished by time then lower id; unfinished by
// more laps, more checkpoints, earlier last progress, then lower id. A strict total order.
bool raceRankLess(const RaceStanding& a, const RaceStanding& b);

} // namespace racing
