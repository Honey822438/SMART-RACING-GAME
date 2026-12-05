// test_sorting.cpp - Act 5: merge/quick/heap sort, top-k and the championship comparator (PDF §5.5, §9.1).
#include "TestFramework.h"
#include "algo/HeapSort.h"
#include "algo/MergeSort.h"
#include "algo/QuickSort.h"
#include "algo/TopK.h"
#include "core/TrackLoader.h"
#include "game/Championship.h"
#include "game/RaceEngine.h"
#include <algorithm>
#include <random>
using namespace racing;

static ChampionshipEntry entry(int id, int pts, int wins, int sumPos, double lap) {
    ChampionshipEntry e; e.racerId = id; e.totalPoints = pts; e.wins = wins;
    e.sumOfFinishPositions = sumPos; e.bestFastestLap = lap; return e;
}
static bool sameOrder(const std::vector<ChampionshipEntry>& a, const std::vector<ChampionshipEntry>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (a[i].racerId != b[i].racerId) return false;
    return true;
}
// Checks all 3 sorts against std::stable_sort (test oracle only) and top-k against the prefix.
static void checkAllAgree(const std::vector<ChampionshipEntry>& input) {
    std::vector<ChampionshipEntry> oracle = input;
    std::stable_sort(oracle.begin(), oracle.end(), championshipLess);
    for (SortMethod m : {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap}) {
        std::vector<ChampionshipEntry> v = input;
        sortStandings(v, m);
        CHECK(sameOrder(v, oracle));
    }
    for (size_t k : {size_t(0), size_t(1), size_t(3), input.size() / 2, input.size(), input.size() + 5}) {
        std::vector<ChampionshipEntry> top = topKStandings(input, k);
        std::vector<ChampionshipEntry> prefix(oracle.begin(), oracle.begin() + std::min(k, oracle.size()));
        CHECK(sameOrder(top, prefix));
    }
}
static std::vector<ChampionshipEntry> randomEntries(int n, unsigned seed, int pointRange) {
    std::mt19937 rng(seed);
    std::vector<ChampionshipEntry> v;
    for (int i = 0; i < n; ++i)
        v.push_back(entry(i, static_cast<int>(rng() % pointRange), static_cast<int>(rng() % 3),
                          static_cast<int>(rng() % 10), (rng() % 4) * 10.0));
    std::shuffle(v.begin(), v.end(), rng);
    return v;
}

TEST(sort_empty_and_single) {
    checkAllAgree({});
    checkAllAgree({entry(7, 10, 0, 3, 50)});
}

TEST(sort_random_sorted_reverse) {
    for (unsigned seed = 1; seed <= 50; ++seed) {
        std::vector<ChampionshipEntry> v = randomEntries(1 + seed * 7, seed, 200);
        checkAllAgree(v);
        std::stable_sort(v.begin(), v.end(), championshipLess);
        checkAllAgree(v);                                    // already sorted
        std::reverse(v.begin(), v.end());
        checkAllAgree(v);                                    // reverse sorted
    }
}

TEST(sort_duplicate_heavy) {
    for (unsigned seed = 1; seed <= 20; ++seed) checkAllAgree(randomEntries(300, seed, 2));
}

TEST(championship_tiebreak_chain) {
    // Each pair differs only from the given rule onward.
    CHECK(championshipLess(entry(5, 30, 0, 9, 0), entry(0, 29, 9, 1, 1)));     // points
    CHECK(championshipLess(entry(5, 30, 2, 9, 0), entry(0, 30, 1, 1, 1)));     // wins
    CHECK(championshipLess(entry(5, 30, 1, 4, 0), entry(0, 30, 1, 5, 1)));     // sum of positions
    CHECK(championshipLess(entry(5, 30, 1, 4, 40), entry(0, 30, 1, 4, 41)));   // best lap
    CHECK(championshipLess(entry(5, 30, 1, 4, 99), entry(0, 30, 1, 4, 0)));    // a lap beats no lap
    CHECK(championshipLess(entry(2, 30, 1, 4, 40), entry(3, 30, 1, 4, 40)));   // racer id (final)
    CHECK(!championshipLess(entry(3, 30, 1, 4, 40), entry(3, 30, 1, 4, 40)));  // irreflexive
}

TEST(sort_needs_id_tiebreak) {
    // All identical except id, given in scrambled order: every method must give ids 0..5.
    std::vector<ChampionshipEntry> v;
    for (int id : {4, 1, 5, 0, 3, 2}) v.push_back(entry(id, 20, 1, 6, 45.5));
    for (SortMethod m : {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap}) {
        std::vector<ChampionshipEntry> s = v;
        sortStandings(s, m);
        for (int i = 0; i < 6; ++i) CHECK(s[i].racerId == i);
    }
    std::vector<ChampionshipEntry> t = topKStandings(v, 2);
    CHECK(t.size() == 2 && t[0].racerId == 0 && t[1].racerId == 1);
}

TEST(sort_generic_ints_and_counters) {
    std::mt19937 rng(9);
    std::vector<int> a(1000);
    for (int& x : a) x = static_cast<int>(rng() % 50);
    std::vector<int> oracle = a; std::sort(oracle.begin(), oracle.end());
    auto less = [](int x, int y) { return x < y; };
    std::vector<int> m = a, q = a, h = a;
    Counters cm, cq, ch;
    mergeSort(m, less, &cm); quickSort(q, less, &cq); heapSort(h, less, &ch);
    CHECK(m == oracle && q == oracle && h == oracle);
    CHECK(cm.comparisons > 0 && cq.comparisons > 0 && ch.comparisons > 0);
    Counters ck;
    std::vector<int> top = topK(a, 10, less, &ck);
    CHECK(std::vector<int>(oracle.begin(), oracle.begin() + 10) == top);
    CHECK(ck.heapPushes > 0);
}

TEST(championship_accumulates_races) {
    Championship ch(3);
    auto res = [](int id, int pos, double lap) {
        RaceResult r; r.racerId = id; r.finishPosition = pos; r.fastestLap = lap;
        r.pointsAwarded = pos == 1 ? 25 : pos == 2 ? 18 : 15; return r; };
    ch.addRace({res(0, 1, 50), res(1, 2, 48), res(2, 3, 0)});
    ch.addRace({res(1, 1, 47), res(0, 2, 51), res(2, 3, 49)});
    // 0 and 1 tie on 43 pts, 1 win, sum 3 -> best lap decides: racer 1 (47 < 50).
    for (SortMethod m : {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap}) {
        std::vector<ChampionshipEntry> s = ch.standings(m);
        CHECK(s[0].racerId == 1 && s[1].racerId == 0 && s[2].racerId == 2);
        CHECK(s[0].totalPoints == 43 && s[0].bestFastestLap == 47);
    }
    CHECK(ch.entries()[2].bestFastestLap == 49);
    CHECK(ch.racesRun() == 2);
}

TEST(integration_full_championship_standings) {
    std::vector<Racer> racers = defaultRacers();
    Championship ch(static_cast<int>(racers.size()));
    for (int race = 1; race <= 3; ++race) {
        Graph g; std::string err;
        CHECK(loadTrack(dataPath("tracks/circuit" + std::to_string(race) + ".txt"), g, err));
        RaceConfig cfg; cfg.raceId = race; cfg.eventSeed = 1000u + race;
        RaceEngine eng(g, racers, cfg);
        eng.runToEnd();
        ch.addRace(eng.results());
    }
    std::vector<ChampionshipEntry> m = ch.standings(SortMethod::Merge);
    CHECK(sameOrder(m, ch.standings(SortMethod::Quick)));
    CHECK(sameOrder(m, ch.standings(SortMethod::Heap)));
    CHECK(sameOrder(topKStandings(ch.entries(), 2), std::vector<ChampionshipEntry>(m.begin(), m.begin() + 2)));
    int total = 0;
    for (const ChampionshipEntry& e : m) total += e.totalPoints;
    CHECK(total == 3 * (25 + 18 + 15 + 12));                 // 4 racers, no bonus points
}
