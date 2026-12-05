# Smart Racing Championship — DAA Fall 2026

A graph-based racing game in C++17 built around twelve hand-implemented algorithms:
BFS, DFS, Dijkstra, A*, 0/1 knapsack DP + refuelling DP, greedy, backtracking, Kruskal (+ union–find),
binary min-heap, merge sort, quick sort, heap sort (+ top-k). The game, the Algorithm Lab, the tests and the
experiments all call the **same** functions. Full write-up: `report/report.pdf`.

## Dependencies (Ubuntu 24.04)

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config \
    libasound2-dev libx11-dev libxrandr-dev libxi-dev libgl1-mesa-dev \
    libglu1-mesa-dev libxcursor-dev libxinerama-dev
# only for charts / report PDF:
pip3 install --break-system-packages matplotlib pandas tabulate markdown
```

raylib 5.5 is downloaded automatically by CMake (internet needed on the first configure).

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release     # Release = -O2
cmake --build build -j
```

Sanitizer build (tests under AddressSanitizer + UBSan):
`cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=ON -DBUILD_GUI=OFF && cmake --build build-asan -j`

## Run

| Command | What it does |
|---|---|
| `./build/racing_gui` | The game (menu, explorer, race, Algorithm Lab, dashboard) |
| `./build/racing_cli` | Headless 3-race championship with final standings |
| `./build/racing_cli --explore` | Act 1–4 demos: BFS/DFS, routing per preset, resource plans, events, track generator |
| `./build/racing_tests [filter]` | 139 unit + integration tests (PASS/FAIL per case) |
| `./build/racing_bench [1-5]` | The five experiments → raw CSVs in `results/` (~80 s for all) |
| `python3 experiments/plot.py` | Charts (`results/*.png`) and `results/tables.md` from the CSVs |
| `python3 report/build_pdf.py` | `report/report.md` → `report/report.pdf` (headless Chrome) |

A prebuilt Linux binary is in `bin/` in the submission ZIP. Run it from the project folder, so it can find `data/`.

## Headless checks and track generation

* `./build/racing_gui --smoke` opens the window, renders every screen once, saves `smoke_*.png` in the current
  folder and exits (use `xvfb-run -a ./build/racing_gui --smoke` on a machine without a display).
* `./build/racing_cli --explore` runs the automatic track generator (Kruskal MST backbone + backtracking placement +
  validator) and prints the generated track and every rejected candidate with its reason. The three playable
  circuits in `data/tracks/` are hand-designed and written by `tools/make_tracks.py`.

## Screenshots

Captured with `racing_gui --smoke` (Ubuntu 24.04, xvfb) and stored in [`results/screenshots/`](results/screenshots/):

| | |
|---|---|
| [01_menu.png](results/screenshots/01_menu.png) | Main menu |
| [02_instructions.png](results/screenshots/02_instructions.png) | Instructions |
| [03_explorer.png](results/screenshots/03_explorer.png) | Track Explorer / Route Planner |
| [05_race_mid.png](results/screenshots/05_race_mid.png) | Racing screen (mid-race, events log) |
| [06_race_end.png](results/screenshots/06_race_end.png) | Racing screen (finish) |
| [07_lab.png](results/screenshots/07_lab.png) | Algorithm Lab |
| [08_dashboard.png](results/screenshots/08_dashboard.png) | Championship Dashboard |

Console evidence from the same Ubuntu 24.04 run of the binaries in `bin/` is in `results/logs/`
(tests, CLI, `--explore`, benchmark check, glibc check).

## Controls

**Menu:** pick Championship, Quick Race, Track Explorer, Algorithm Lab, Dashboard or Instructions; the circuit
(1–3) and your route preset. **Esc** returns to the menu (quits from the menu).

**Race**

| Key | Action |
|---|---|
| N | Nitro (1.5× speed for 4 s, double fuel use) |
| R | Refuel (only when stopped at an open fuel station) |
| 1 / 2 / 3 / 4 | Preset Balanced / Speed / Economy / Safety (route re-planned with Dijkstra) |
| P | Pause |
| + / − | Simulation speed |
| Enter | After the finish: save the result (championship) or return to the menu |

**Track Explorer:** left-click = start, right-click = destination, **Shift + click a road** = block/unblock it;
buttons run BFS, DFS, Dijkstra, A* or "Compare routes"; preset buttons change the cost.

**Algorithm Lab:** choose an algorithm; **Space** = next step, **A** = auto play, **E** = jump to end,
**R** = restart, **D** = switch sort data (championship table / 14-racer sample); click vertices to change start/target.

**Dashboard:** choose merge / quick / heap sort for the standings, change k for the top-k leaders,
"Next race" during a championship.

## Folder map

```
CMakeLists.txt        targets: racing_core (lib), racing_gui, racing_cli, racing_tests, racing_bench
data/tracks/          circuit1.txt (Coastal Speedway), circuit2.txt (Twin Lakes), circuit3.txt (Downtown Grid)
src/core/             Graph (adjacency lists, O(1) block/unblock), Types, Cost (normalised cost + presets), Config, TrackLoader
src/algo/             BFS, DFS, ShortestPath (Dijkstra/A*), RoutePlanner, Knapsack (DP/greedy/brute force), RefuelDP,
                      ResourcePlanner, MinHeap, MergeSort, QuickSort, HeapSort, TopK, UnionFind, Kruskal,
                      TrackGenerator (backtracking), TrackValidator, Counters (operation counters + step trace)
src/game/             RaceEngine, Opponents, EventQueue, EventSystem, RaceEvents, Scoring, Championship
src/gui/              raylib screens: main_gui (menu, instructions), Explorer, Race, Lab, Dashboard, Draw helpers
src/main_cli.cpp      headless championship and demos
tests/                assert-style test runner + 139 tests (coverage map: docs/TEST_COVERAGE.md)
experiments/          bench.cpp (5 experiments), plot.py (charts)
results/              raw CSVs, env.txt (machine info), PNG charts, tables.md
report/               report.md, build_pdf.py, report.pdf
docs/                 Project.pdf (specification), ASSUMPTIONS.md (every design decision), TEST_COVERAGE.md
tools/make_tracks.py  generator for the three hand-designed circuit files
```

## Track file format

```
NAME <circuit name>
V <id> <x> <y> <START|FINISH|CHECKPOINT|INTERSECTION|FUEL|NITRO|DEADEND> <checkpointOrder or -1>
E <id> <from> <to> <distance> <time> <fuel> <difficulty 1-5> <shortcut 0/1> <directed 0/1>
```

## Acknowledgements

* **raylib 5.5** (© Ramon Santamaria and contributors), zlib/libpng license — window, input and 2-D drawing only.
* matplotlib / pandas — charts from the experiment CSVs only.
* No external art, sound or font assets; all graphics are drawn from basic shapes.
