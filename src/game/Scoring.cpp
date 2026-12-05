// Scoring.cpp - points table and per-race ranking comparator.
#include "game/Scoring.h"

namespace racing {

int pointsForPosition(int position) {
    static const int table[10] = {25, 18, 15, 12, 10, 8, 6, 4, 2, 1};
    if (position < 1 || position > 10) return 0;
    return table[position - 1];
}

bool raceRankLess(const RaceStanding& a, const RaceStanding& b) {
    if (a.finished != b.finished) return a.finished;                 // finishers first
    if (a.finished) {
        if (a.finishTime != b.finishTime) return a.finishTime < b.finishTime;
        return a.racerId < b.racerId;
    }
    if (a.laps != b.laps) return a.laps > b.laps;
    if (a.checkpoints != b.checkpoints) return a.checkpoints > b.checkpoints;
    if (a.lastProgressTime != b.lastProgressTime) return a.lastProgressTime < b.lastProgressTime;
    return a.racerId < b.racerId;
}

} // namespace racing
