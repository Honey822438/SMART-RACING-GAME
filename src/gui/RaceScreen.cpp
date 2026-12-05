// RaceScreen.cpp - live race: cars on the track, HUD, event log, player controls.
// The RaceEngine (game/RaceEngine) does all the work; this file only steps it and draws it.
// Keys: N nitro, R refuel, 1-4 preset, P pause, +/- simulation speed.
#include "core/Config.h"
#include "gui/App.h"
#include "gui/Draw.h"
#include <cmath>

namespace gui {
using namespace racing;

namespace {
int stepsPerFrame = 4;      // engine steps (dt = 0.05 s) per 60 Hz frame -> 12x real time by default
bool paused = false;
std::string playerMsg;
double playerMsgUntil = 0;

const char* statusName(RacerStatus s) {
    switch (s) {
        case RacerStatus::Racing: return "racing";   case RacerStatus::Waiting: return "WAITING";
        case RacerStatus::Finished: return "finished"; case RacerStatus::DNF: return "DNF";
    }
    return "?";
}

// Screen position of a car: interpolated along its current edge, else at its vertex.
Vector2 carPosition(const Graph& g, const View& view, const CarState& c) {
    int from = c.racer.currentVertex;
    Vector2 a = view.vertex(g, from);
    if (!c.onEdge || c.edge < 0) return a;
    Vector2 b = view.vertex(g, g.otherEnd(c.edge, from));
    float p = static_cast<float>(c.progress);
    return {a.x + (b.x - a.x) * p, a.y + (b.y - a.y) * p};
}

void say(const RaceEngine& eng, const char* msg) { playerMsg = msg; playerMsgUntil = eng.time() + 3; }
} // namespace

void raceScreen(App& app) {
    if (!app.race) { app.screen = Screen::Menu; return; }
    RaceEngine& eng = *app.race;
    const int me = 0;                                   // racer 0 is the human player

    // ---- input ----
    if (IsKeyPressed(KEY_P)) paused = !paused;
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) stepsPerFrame = stepsPerFrame < 40 ? stepsPerFrame * 2 : 40;
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) stepsPerFrame = stepsPerFrame > 1 ? stepsPerFrame / 2 : 1;
    if (!eng.finished()) {
        if (IsKeyPressed(KEY_N)) say(eng, eng.activateNitro(me) ? "Nitro ON" : "Nitro not available");
        if (IsKeyPressed(KEY_R)) say(eng, eng.requestRefuel(me) ? "Refuelling" : "Refuel only when stopped at an open station");
        const Preset ps[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety};
        const int keys[] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR};
        for (int i = 0; i < 4; ++i)
            if (IsKeyPressed(keys[i])) {
                eng.setPreset(me, ps[i]); app.playerPreset = ps[i];
                say(eng, TextFormat("Preset %s - route re-planned", presetName(ps[i])));
            }
        if (!paused) for (int i = 0; i < stepsPerFrame && !eng.finished(); ++i) eng.step();
    }

    const Graph& g = eng.graph();                       // engine's own copy (events change it)
    Rectangle map{20, 60, 860, 690};
    View view = fitView(g, map);

    // ---- track, planned player route, cars ----
    drawText(TextFormat("%s %s", app.championshipMode ? TextFormat("Championship race %d/3 -", (int)app.raceResults.size() + 1) : "Quick race -",
                        g.name.c_str()), 20, 15, 28, DARKBLUE);
    panel(map);
    drawTrack(g, view);
    const CarState& mine = eng.cars()[me];
    if (mine.idx < mine.routeE.size())
        drawPath(g, view, std::vector<int>(mine.routeE.begin() + static_cast<long>(mine.idx), mine.routeE.end()), Fade(RED, 0.35f), 7);
    static std::vector<float> heading;                  // last driving direction per car (degrees)
    heading.resize(eng.cars().size(), 0.f);
    for (const CarState& c : eng.cars()) {
        Vector2 p = carPosition(g, view, c);
        if (c.onEdge && c.edge >= 0) {                  // face along the road being driven
            Vector2 a = view.vertex(g, c.racer.currentVertex), b = view.vertex(g, g.otherEnd(c.edge, c.racer.currentVertex));
            heading[c.racer.id] = std::atan2(b.y - a.y, b.x - a.x) * RAD2DEG;
        }
        float side = (c.racer.id % 2 ? 4.f : -4.f), rad = heading[c.racer.id] * DEG2RAD;   // two lanes
        p.x += -std::sin(rad) * side; p.y += std::cos(rad) * side;
        drawCar(p, heading[c.racer.id], racerColor(c.racer.id), c.nitroTimer > 0, c.racer.id == me);
    }
    drawLegend(20, 765);

    // ---- HUD (player) ----
    float x = 895;
    const Racer& r = mine.racer;
    drawText(TextFormat("Time %.1f s   speed x%d%s", eng.time(), stepsPerFrame * 3, paused ? "  PAUSED" : ""), (int)x, 60, 20, BLACK);
    drawText("Fuel", (int)x, 92, 18, DARKGRAY);
    float frac = static_cast<float>(r.fuel / config::kMaxFuel);
    DrawRectangle((int)x + 50, 92, 250, 20, Color{50, 54, 64, 255});
    DrawRectangle((int)x + 50, 92, (int)(250 * (frac < 0 ? 0 : frac)), 20, frac < 0.25f ? RED : LIME);
    drawText(TextFormat("%.1f", r.fuel), (int)x + 310, 92, 18, BLACK);
    drawText(TextFormat("Nitro charges %d%s", r.nitroCharges, mine.nitroTimer > 0 ? TextFormat("  ACTIVE %.1f s", mine.nitroTimer) : ""),
             (int)x, 120, 18, PURPLE);
    int laps = eng.config().laps;
    drawText(TextFormat("Lap %d/%d   next checkpoint C%d   status %s", r.lap < laps ? r.lap + 1 : laps, laps,
                        r.nextCheckpoint, statusName(r.status)), (int)x, 146, 18, BLACK);
    drawText(TextFormat("Preset %s   stops %d   best lap %.1f", presetName(mine.preset), mine.refuelStops, mine.fastestLap),
             (int)x, 172, 18, BLACK);
    if (!mine.waitReason.empty()) drawText(mine.waitReason.c_str(), (int)x, 196, 16, RED);
    if (eng.time() < playerMsgUntil) drawText(playerMsg.c_str(), (int)x, 216, 18, BLUE);

    // ---- all cars ----
    drawMono(TextFormat("%-15s %3s %3s %6s  %s", "Car", "Lap", "CP", "Fuel", "Status"), (int)x + 16, 248, 14, GRAY);
    for (const CarState& c : eng.cars()) {
        int yy = 270 + c.racer.id * 22;
        DrawRectangle((int)x, yy + 3, 10, 10, racerColor(c.racer.id));
        drawMono(TextFormat("%-15s %3d %3d %6.1f  %s", c.racer.name.c_str(), c.racer.lap, c.racer.checkpointsCompleted,
                            c.racer.fuel, statusName(c.racer.status)), (int)x + 16, yy, 14, BLACK);
    }

    // ---- event log (latest lines) ----
    drawText("Event log", (int)x, 370, 18, DARKGRAY);
    const auto& log = eng.log();
    int shown = 0;
    for (size_t i = log.size(); i-- > 0 && shown < 15; ++shown) {
        std::string line = log[i].size() > 52 ? log[i].substr(0, 52) + "..." : log[i];
        drawText(line.c_str(), (int)x, 394 + shown * 20, 14, BLACK);
    }
    drawText("N nitro  R refuel  1-4 preset  P pause  +/- speed", (int)x, 712, 15, GRAY);

    // ---- end of race ----
    if (eng.finished()) {
        std::vector<RaceResult> res = eng.results();
        DrawRectangle(240, 180, 560, 300, Fade(Color{20, 22, 28, 255}, 0.95f));
        DrawRectangleLinesEx({240, 180, 560, 300}, 3, Color{255, 196, 40, 255});
        drawText("Race finished", 260, 195, 28, DARKBLUE);
        for (size_t i = 0; i < res.size(); ++i)
            drawMono(TextFormat("%d. %-15s %-8s %8.2f s  best lap %6.2f  +%d pts", res[i].finishPosition,
                                eng.cars()[res[i].racerId].racer.name.c_str(), res[i].finished ? "" : "DNF",
                                res[i].finishTime, res[i].fastestLap, res[i].pointsAwarded), 260, 240 + (int)i * 28, 18, BLACK);
        const char* next = app.championshipMode ? "Save result -> Dashboard" : "Back to menu";
        if (button({260, 420, 300, 44}, next) || IsKeyPressed(KEY_ENTER)) {
            if (app.championshipMode) {
                app.championship.addRace(res);           // standings ranked by the hand-written sorts
                app.raceResults.push_back(res);
                app.screen = Screen::Dashboard;
            } else {
                app.screen = Screen::Menu;
            }
            app.race.reset();
        }
    }
    if (button({1150, 10, 110, 36}, "Menu")) app.screen = Screen::Menu;
}

} // namespace gui
