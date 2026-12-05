// App.h - state shared by all GUI screens (current circuit, championship, live race).
// The GUI only DISPLAYS and DRIVES the core library: every algorithm call goes to the
// same functions used by the race engine, the CLI, the tests and the experiments.
#pragma once
#include "core/Cost.h"
#include "core/Graph.h"
#include "game/Championship.h"
#include "game/RaceEngine.h"
#include <memory>
#include <string>
#include <vector>

namespace gui {

enum class Screen { Menu, Explorer, Race, Lab, Dashboard, Instructions };

struct App {
    Screen screen = Screen::Menu;
    int circuit = 1;                                   // selected circuit 1..3
    racing::Graph track;                               // loaded circuit (Explorer/Lab may block edges)
    std::string error;                                 // last load error (shown on the menu)
    racing::Preset playerPreset = racing::Preset::Balanced;

    std::vector<racing::Racer> racers = racing::defaultRacers();
    racing::Championship championship{4};
    std::vector<std::vector<racing::RaceResult>> raceResults;   // one entry per completed championship race
    bool championshipMode = false;                     // false = quick race
    std::unique_ptr<racing::RaceEngine> race;          // live race (Race screen)

    bool loadCircuit(int c);                           // (re)loads data/tracks/circuit<c>.txt
    void startRace();                                  // fresh RaceEngine on the selected circuit
    void startChampionship();                          // reset table, race 1 on circuit 1
};

// Screens: each handles its own input and draws itself (called between BeginDrawing/EndDrawing).
void menuScreen(App& app);
void instructionsScreen(App& app);
void explorerScreen(App& app);
void raceScreen(App& app);
void labScreen(App& app);
void dashboardScreen(App& app);

} // namespace gui
