// DashboardScreen.cpp - championship results, standings (merge / quick / heap sort with the
// single championship comparator), top-k leaders via a size-k heap, and statistics.
#include "game/Championship.h"
#include "gui/App.h"
#include "gui/Draw.h"

namespace gui {
using namespace racing;

namespace {
SortMethod method = SortMethod::Merge;
int k = 3;
} // namespace

void dashboardScreen(App& app) {
    drawText("Championship Dashboard", 20, 15, 28, DARKBLUE);
    if (button({1150, 10, 110, 36}, "Menu")) app.screen = Screen::Menu;
    const auto& names = app.racers;

    // ---- race results ----
    panel({20, 60, 600, 380});
    drawText(TextFormat("Race results (%zu/3 races run)", app.raceResults.size()), 35, 70, 20, BLACK);
    int y = 100;
    if (app.raceResults.empty()) drawText("No championship race run yet - start one from the menu.", 35, y, 18, GRAY);
    for (size_t race = 0; race < app.raceResults.size(); ++race) {
        drawText(TextFormat("Race %zu (circuit %zu)", race + 1, race + 1), 35, y, 18, DARKBLUE);
        y += 22;
        for (const RaceResult& r : app.raceResults[race]) {
            drawMono(TextFormat("%d. %-15s %-4s %8.2f s  lap %6.2f  +%d", r.finishPosition, names[r.racerId].name.c_str(),
                                r.finished ? "" : "DNF", r.finishTime, r.fastestLap, r.pointsAwarded), 50, y, 16, BLACK);
            y += 19;
        }
        y += 6;
    }

    // ---- standings, sorted by the chosen hand-written sort ----
    panel({640, 60, 620, 380});
    drawText("Standings - sort method:", 655, 70, 20, BLACK);
    const SortMethod ms[] = {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap};
    for (int i = 0; i < 3; ++i)
        if (button({655.f + i * 150, 100, 140, 36}, sortMethodName(ms[i]), method == ms[i])) method = ms[i];
    Counters sc;
    std::vector<ChampionshipEntry> ranked = app.championship.standings(method, &sc);
    drawMono(TextFormat("%-3s %-15s %4s  %4s  %6s  %7s", "#", "Racer", "Pts", "Wins", "SumPos", "BestLap"), 672, 150, 16, GRAY);
    for (size_t i = 0; i < ranked.size(); ++i) {
        const ChampionshipEntry& e = ranked[i];
        DrawRectangle(655, 177 + (int)i * 26, 10, 10, racerColor(e.racerId));
        drawMono(TextFormat("%-3s %-15s %4d  %4d  %6d  %7.2f", TextFormat("%zu.", i + 1), names[e.racerId].name.c_str(), e.totalPoints, e.wins,
                            e.sumOfFinishPositions, e.bestFastestLap), 672, 173 + (int)i * 26, 17, BLACK);
    }
    // Agreement check of all three sorts (same comparator -> identical order).
    bool agree = true;
    for (SortMethod m : ms) {
        std::vector<ChampionshipEntry> v = app.championship.standings(m);
        for (size_t i = 0; i < v.size(); ++i) agree = agree && v[i].racerId == ranked[i].racerId;
    }
    drawText(TextFormat("%s: %lld comparisons, %lld moves", sortMethodName(method), sc.comparisons, sc.swaps), 655, 300, 17, DARKGRAY);
    drawText(agree ? "Merge, quick and heap sort agree: YES" : "Sorts DISAGREE", 655, 324, 17, agree ? DARKGREEN : RED);
    drawText("Ties: wins > lower sum of positions > lower best lap > lower id", 655, 350, 15, GRAY);

    // ---- top-k ----
    panel({20, 460, 600, 300});
    drawText("Top-k leaders (size-k min-heap, O(n log k))", 35, 470, 20, BLACK);
    if (button({35, 505, 40, 36}, "-") && k > 1) --k;
    drawText(TextFormat("k = %d", k), 90, 513, 20, BLACK);
    if (button({170, 505, 40, 36}, "+") && k < static_cast<int>(names.size())) ++k;
    Counters kc;
    std::vector<ChampionshipEntry> top = topKStandings(app.championship.entries(), static_cast<size_t>(k), &kc);
    bool prefix = true;
    for (size_t i = 0; i < top.size(); ++i) {
        prefix = prefix && top[i].racerId == ranked[i].racerId;
        drawMono(TextFormat("%zu. %-15s %d pts", i + 1, names[top[i].racerId].name.c_str(), top[i].totalPoints), 35, 555 + (int)i * 24, 18, BLACK);
    }
    drawText(TextFormat("heap push %lld  pop %lld  comparisons %lld", kc.heapPushes, kc.heapPops, kc.comparisons), 35, 670, 16, DARKGRAY);
    drawText(prefix ? "Top-k == first k of the full sort: YES" : "Top-k MISMATCH", 35, 694, 16, prefix ? DARKGREEN : RED);

    // ---- stats + flow ----
    panel({640, 460, 620, 300});
    drawText("Statistics", 655, 470, 20, BLACK);
    int yy = 500;
    for (const ChampionshipEntry& e : app.championship.entries()) {
        double avg = app.championship.racesRun() ? double(e.sumOfFinishPositions) / app.championship.racesRun() : 0;
        drawMono(TextFormat("%-15s wins %d  avg position %.2f  best lap %.2f", names[e.racerId].name.c_str(), e.wins, avg, e.bestFastestLap),
                 655, yy, 17, BLACK);
        yy += 24;
    }
    int done = static_cast<int>(app.raceResults.size());
    if (app.championshipMode && done < 3) {
        if (button({655, 680, 330, 50}, TextFormat("Next race: circuit %d", done + 1))) {
            app.circuit = done + 1;
            app.startRace();
        }
    } else if (done == 3) {
        drawText(TextFormat("Champion: %s", names[ranked[0].racerId].name.c_str()), 655, 690, 26, GOLD);
    }
}

} // namespace gui
