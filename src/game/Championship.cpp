// Championship.cpp - comparator, sort dispatch and championship accumulation.
#include "game/Championship.h"
#include "algo/HeapSort.h"
#include "algo/MergeSort.h"
#include "algo/QuickSort.h"
#include "algo/TopK.h"

namespace racing {

bool championshipLess(const ChampionshipEntry& a, const ChampionshipEntry& b) {
    if (a.totalPoints != b.totalPoints) return a.totalPoints > b.totalPoints;
    if (a.wins != b.wins) return a.wins > b.wins;
    if (a.sumOfFinishPositions != b.sumOfFinishPositions) return a.sumOfFinishPositions < b.sumOfFinishPositions;
    bool aLap = a.bestFastestLap > 0, bLap = b.bestFastestLap > 0;
    if (aLap != bLap) return aLap;                                   // having a lap beats none
    if (aLap && a.bestFastestLap != b.bestFastestLap) return a.bestFastestLap < b.bestFastestLap;
    return a.racerId < b.racerId;
}

const char* sortMethodName(SortMethod m) {
    switch (m) {
        case SortMethod::Merge: return "Merge sort";
        case SortMethod::Quick: return "Quick sort";
        case SortMethod::Heap:  return "Heap sort";
    }
    return "?";
}

void sortStandings(std::vector<ChampionshipEntry>& entries, SortMethod m, Counters* c, const StepCallback& onStep) {
    auto less = [](const ChampionshipEntry& a, const ChampionshipEntry& b) { return championshipLess(a, b); };
    switch (m) {
        case SortMethod::Merge: mergeSort(entries, less, c, onStep); break;
        case SortMethod::Quick: quickSort(entries, less, c, onStep); break;
        case SortMethod::Heap:  heapSort(entries, less, c, onStep); break;
    }
}

std::vector<ChampionshipEntry> topKStandings(const std::vector<ChampionshipEntry>& entries, size_t k, Counters* c) {
    auto less = [](const ChampionshipEntry& a, const ChampionshipEntry& b) { return championshipLess(a, b); };
    return topK(entries, k, less, c);
}

Championship::Championship(int racerCount) : entries_(racerCount) {
    for (int i = 0; i < racerCount; ++i) entries_[i].racerId = i;
}

void Championship::addRace(const std::vector<RaceResult>& results) {
    for (const RaceResult& r : results) {
        if (r.racerId < 0 || r.racerId >= static_cast<int>(entries_.size())) continue;   // ignore bad ids
        ChampionshipEntry& e = entries_[r.racerId];
        e.totalPoints += r.pointsAwarded;
        e.wins += r.finishPosition == 1;
        e.sumOfFinishPositions += r.finishPosition;
        if (r.fastestLap > 0 && (e.bestFastestLap == 0 || r.fastestLap < e.bestFastestLap))
            e.bestFastestLap = r.fastestLap;
    }
    ++races_;
}

std::vector<ChampionshipEntry> Championship::standings(SortMethod m, Counters* c) const {
    std::vector<ChampionshipEntry> ranked = entries_;
    sortStandings(ranked, m, c);
    return ranked;
}

} // namespace racing
