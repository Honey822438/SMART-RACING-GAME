// racing_gui: raylib entry point. Owns the App state and dispatches to the current screen.
#include "core/TrackLoader.h"
#include "gui/App.h"
#include "gui/Draw.h"
#include "raylib.h"
#include <string>

namespace gui {

bool App::loadCircuit(int c) {
    racing::Graph g;
    std::string err;
    if (!racing::loadTrack(racing::dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err)) {
        error = err;
        return false;
    }
    circuit = c;
    track = g;
    error.clear();
    return true;
}

void App::startRace() {
    loadCircuit(circuit);                     // fresh copy: undo any blocks made in the Explorer
    racing::RaceConfig cfg;
    cfg.raceId = championshipMode ? static_cast<int>(raceResults.size()) + 1 : 0;
    cfg.eventSeed = 1000u + static_cast<unsigned>(circuit);   // same seeds as the CLI championship
    cfg.autoHuman = false;                    // the player decides nitro / refuel / preset
    cfg.humanPreset = playerPreset;
    race = std::make_unique<racing::RaceEngine>(track, racers, cfg);
    screen = Screen::Race;
}

void App::startChampionship() {
    championship = racing::Championship(static_cast<int>(racers.size()));
    raceResults.clear();
    championshipMode = true;
    circuit = 1;
    startRace();
}

void menuScreen(App& app) {
    drawText("SMART RACING CHAMPIONSHIP", 80, 50, 44, DARKBLUE);
    for (int i = 0; i < 24; ++i) DrawRectangle(80 + i * 24, 104, 24, 6, (i & 1) ? WHITE : RED);   // kerb underline
    drawText("Design and Analysis of Algorithms - graph routing, DP, greedy, heaps, MST, sorting", 80, 122, 20, GRAY);
    float x = 80, y = 180, w = 360, h = 54;
    if (button({x, y, w, h}, "Championship (3 races)")) app.startChampionship();
    if (button({x, y + 70, w, h}, "Quick Race")) { app.championshipMode = false; app.startRace(); }
    if (button({x, y + 140, w, h}, "Track Explorer / Route Planner")) { app.loadCircuit(app.circuit); app.screen = Screen::Explorer; }
    if (button({x, y + 210, w, h}, "Algorithm Lab")) app.screen = Screen::Lab;
    if (button({x, y + 280, w, h}, "Championship Dashboard")) app.screen = Screen::Dashboard;
    if (button({x, y + 350, w, h}, "Instructions")) app.screen = Screen::Instructions;

    drawText("Circuit (Quick Race / Explorer / Lab):", 500, 180, 20, DARKGRAY);
    for (int c = 1; c <= 3; ++c)
        if (button({500.f + (c - 1) * 130, 215, 120, 44}, TextFormat("Circuit %d", c), app.circuit == c)) app.loadCircuit(c);
    drawText(TextFormat("Loaded: %s  (V=%d, E=%d, %d checkpoints)", app.track.name.c_str(), app.track.vertexCount(),
                        app.track.edgeCount(), app.track.checkpointCount()), 500, 270, 18, DARKGRAY);

    drawText("Your route preset (keys 1-4 also work in the race):", 500, 320, 20, DARKGRAY);
    const racing::Preset ps[] = {racing::Preset::Balanced, racing::Preset::Speed, racing::Preset::Economy, racing::Preset::Safety};
    for (int i = 0; i < 4; ++i)
        if (button({500.f + i * 130, 355, 120, 44}, racing::presetName(ps[i]), app.playerPreset == ps[i])) app.playerPreset = ps[i];

    View v = fitView(app.track, {500, 420, 720, 330});
    drawTrack(app.track, v);
    if (!app.error.empty()) drawText(app.error.c_str(), 80, 740, 18, RED);
    drawText("ESC = quit", 80, 770, 16, GRAY);
}

void instructionsScreen(App& app) {
    const char* lines[] = {
        "Goal: complete 2 laps, passing every checkpoint IN ORDER, then cross the finish. 4 cars, same start and tank.",
        "",
        "Race keys:  N = nitro (1.5x speed for 4 s, 2x fuel)   R = refuel (only when stopped at a fuel station)",
        "            1-4 = route preset (Balanced / Speed / Economy / Safety) -> route is re-planned with Dijkstra",
        "            P = pause   +/- = simulation speed   ESC/Backspace = back to menu",
        "",
        "Cost = wd*D/Dref + wt*T/Tref + wf*F/Fref + wr*(difficulty-1)/4 + wo*obstacle  (refs = max on the circuit).",
        "The route cost shown in the Explorer is exactly the cost Dijkstra / A* minimise.",
        "",
        "Events (heap event queue): road blocks, shortcut toggles, oil spills, speed limits, fuel station closures,",
        "nitro boosters. Routes are recalculated when an event affects them. If no route exists the car WAITS",
        "(time keeps running); out of fuel with no reachable station = DNF.",
        "",
        "Explorer: left click = start, right click = destination, Shift+click on a road = block / unblock it.",
        "Lab: pick an algorithm, Space = next step, A = auto play, R = restart. Same functions as the game.",
        "Dashboard: standings sorted with merge / quick / heap sort (one comparator) and top-k via a size-k heap.",
        "Points 25,18,15,12,10,8,6,4,2,1. Ties: wins, lower sum of positions, lower best lap, lower racer id.",
    };
    drawText("Instructions", 80, 50, 36, DARKBLUE);
    int y = 110;
    for (const char* l : lines) { drawText(l, 80, y, 19, DARKGRAY); y += 30; }
    if (button({80, 700, 200, 50}, "Back")) app.screen = Screen::Menu;
}

} // namespace gui

// Draws one frame of the current screen.
static void frame(gui::App& app) {
    BeginDrawing();
    gui::drawBackdrop();
    switch (app.screen) {
        case gui::Screen::Menu:         gui::menuScreen(app); break;
        case gui::Screen::Instructions: gui::instructionsScreen(app); break;
        case gui::Screen::Explorer:     gui::explorerScreen(app); break;
        case gui::Screen::Race:         gui::raceScreen(app); break;
        case gui::Screen::Lab:          gui::labScreen(app); break;
        case gui::Screen::Dashboard:    gui::dashboardScreen(app); break;
    }
    EndDrawing();
}

// --smoke: renders every screen headlessly-ish (a real window), saves PNGs and exits.
// Used to check that all screens draw without crashing (developer aid, not graded).
static int smoke(gui::App& app) {
    const gui::Screen order[] = {gui::Screen::Menu, gui::Screen::Instructions, gui::Screen::Explorer,
                                 gui::Screen::Lab, gui::Screen::Race, gui::Screen::Dashboard};
    const char* names[] = {"menu", "instructions", "explorer", "lab", "race", "dashboard"};
    for (int i = 0; i < 6; ++i) {
        if (order[i] == gui::Screen::Race) app.startChampionship();
        app.screen = order[i];
        for (int f = 0; f < (order[i] == gui::Screen::Race ? 400 : 5); ++f) frame(app);
        if (order[i] == gui::Screen::Race) {                 // mid-race shot, then finish race 1 and record it
            TakeScreenshot("smoke_race_mid.png");
            while (!app.race->finished()) app.race->step();
            frame(app);
            TakeScreenshot(TextFormat("smoke_race_end.png"));
            app.championship.addRace(app.race->results());
            app.raceResults.push_back(app.race->results());
        }
        TakeScreenshot(TextFormat("smoke_%s.png", names[i]));
    }
    gui::unloadFonts();
    CloseWindow();
    return 0;
}

int main(int argc, char** argv) {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(gui::kWidth, gui::kHeight, "Smart Racing Championship");
    SetExitKey(KEY_NULL);                     // ESC goes back to the menu instead of quitting
    SetTargetFPS(60);
    gui::loadFonts();                         // DejaVu TTF fonts (fallback: raylib default font)
    gui::App app;
    app.loadCircuit(1);
    if (argc > 1 && std::string(argv[1]) == "--smoke") return smoke(app);
    bool quit = false;
    while (!quit && !WindowShouldClose()) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (app.screen == gui::Screen::Menu) quit = true;
            else app.screen = gui::Screen::Menu;
        }
        frame(app);
    }
    gui::unloadFonts();
    CloseWindow();
    return 0;
}
