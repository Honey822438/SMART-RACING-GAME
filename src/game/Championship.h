// Championship.h - championship table and ranking (PDF §4.6, §5.5).
// ONE comparator (championshipLess) is used by merge sort, quick sort, heap sort and top-k.
#pragma once
#include "algo/Counters.h"
#include "core/Types.h"
#include <vector>

namespace racing {

// Total order: higher points -> more wins -> lower sum of positions -> lower best lap
// (0 = no lap, treated as worst) -> lower racer id. O(1).
bool championshipLess(const ChampionshipEntry& a, const ChampionshipEntry& b);

enum class SortMethod { Merge, Quick, Heap };
const char* sortMethodName(SortMethod m);

// Sorts entries in place with the chosen hand-written sort. O(n log n) (quick: average).
void sortStandings(std::vector<ChampionshipEntry>& entries, SortMethod m, Counters* c = nullptr,
                   const StepCallback& onStep = nullptr);   // onStep: Algorithm Lab trace

// The k leaders via a size-k heap. O(n log k).
std::vector<ChampionshipEntry> topKStandings(const std::vector<ChampionshipEntry>& entries, size_t k,
                                             Counters* c = nullptr);

class Championship {
public:
    explicit Championship(int racerCount);
    // Adds one race's results (points, wins, positions, best lap). O(results).
    void addRace(const std::vector<RaceResult>& results);
    int racesRun() const { return races_; }
    const std::vector<ChampionshipEntry>& entries() const { return entries_; }   // by racer id
    // Ranked copy of the table. Merge sort is the primary method.
    std::vector<ChampionshipEntry> standings(SortMethod m = SortMethod::Merge, Counters* c = nullptr) const;

private:
    std::vector<ChampionshipEntry> entries_;
    int races_ = 0;
};

} // namespace racing
