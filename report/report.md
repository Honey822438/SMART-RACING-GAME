---
title: "Smart Racing Championship"
subtitle: "Design and Analysis of Algorithms — Semester Project Report"
---

<div class="titlepage" markdown="1">

# Smart Racing Championship

## Design and Analysis of Algorithms — Fall 2026

**Project:** Smart Racing Championship — a graph-based racing game built around twelve hand-implemented algorithms

**Group members:** Rehan Ahmad (24I-3012) · Malaika (24I-3098)

**Section:** SE-A

**Language / tools:** C++17, CMake, raylib 5.5 (GUI), Python 3 + matplotlib (charts only)

**Submission date:** 05 December 2026

</div>

<div class="pagebreak"></div>

## Contents

1. Title page
2. Introduction and problem statement
3. System architecture and game flow
4. Graph/data models, assumptions, cost normalisation and game rules
5. Algorithm design: pseudocode, data structures, correctness and complexity
6. Integration: where each algorithm is invoked in gameplay
7. Testing strategy, test cases and results
8. Five experiments
9. Limitations, advanced challenges completed and future improvements
10. Conclusion, references and acknowledgements

---

## 2. Introduction and problem statement

Smart Racing Championship is a top-down racing game played on a road network. Four cars — one human player and
three computer opponents — race two laps on each of three circuits, passing ten numbered checkpoints **in order**
on every lap. Roads have length, travel time, fuel cost and difficulty; fuel is limited, nitro is a scarce boost,
and timed events (road blocks, oil spills, speed limits, closed fuel stations, shortcut toggles, nitro respawns)
change the network during the race. After three races a championship table ranks the racers.

The game is the vehicle; the subject is the algorithms. Every decision a car makes is the output of a classical
algorithm, implemented by hand:

| # | Algorithm / technique | Question it answers in the game |
|---|---|---|
| 1 | BFS | Is a checkpoint reachable? Fewest-roads path. |
| 2 | DFS | Cycles, connected components, dead ends, alternative routes. |
| 3 | Dijkstra | Cheapest route under a weighted cost. |
| 4 | A\* | The same cheapest route, exploring fewer junctions. |
| 5 | Dynamic programming | Which nitro pickups to collect (0/1 knapsack); where and how much to refuel. |
| 6 | Greedy | Fast benefit-to-cost pickup choice (compared against the DP). |
| 7 | Backtracking | Placing checkpoints, stations and hazards on a generated track. |
| 8 | Kruskal (+ union–find) | Minimum-spanning-tree backbone for a generated track. |
| 9 | Binary heap / priority queue | Event scheduling, Dijkstra/A\* frontier, top-k leaders. |
| 10 | Merge sort | Primary championship ranking (and race result order). |
| 11 | Quick sort | Alternative ranking. |
| 12 | Heap sort | Third ranking. |

**Hard rules followed throughout.** No library algorithm is used for any graded part (`std::sort`,
`std::priority_queue`, `std::make_heap` appear only inside test oracles). There is **one** implementation of every
algorithm: the race engine, the GUI Algorithm Lab, the CLI, the tests and the experiments all call the same
functions. Everything is deterministic: fixed seeds, explicit tie-breaks, no randomness at run time.

---

## 3. System architecture and game flow

### 3.1 Modules

```
+---------------------------- racing_core (static library) ----------------------------+
| core/  Graph (adjacency lists), Types, Cost, Config, TrackLoader                      |
| algo/  BFS, DFS, ShortestPath (Dijkstra/A*), RoutePlanner, Knapsack, RefuelDP,        |
|        ResourcePlanner, MinHeap, MergeSort, QuickSort, HeapSort, TopK,                |
|        UnionFind, Kruskal, TrackGenerator, TrackValidator, Counters                   |
| game/  RaceEngine, Opponents, EventQueue, EventSystem, RaceEvents, Scoring,           |
|        Championship                                                                   |
+---------------------------------------------------------------------------------------+
      ^                     ^                     ^                       ^
 racing_gui            racing_cli            racing_tests            racing_bench
 (raylib, 5 screens)   (headless champ.)     (139 tests)             (5 experiments -> CSV)
```

The dependency direction is strictly one way: `algo/` depends only on `core/`; `game/` uses both; the four
executables only *call* the library. This is what makes "one implementation, used everywhere" true by construction.
The library is about 5 300 lines of C++ and the tests about 2 200 lines.

### 3.2 Game flow

1. **Menu** → Championship (3 races on circuits 1–3), Quick Race, Track Explorer, Algorithm Lab, Dashboard, Instructions.
2. **Race start.** All cars start at the Start vertex with a full tank (100) and one nitro charge. Each car asks the
   planner for a full-race route (Dijkstra, chained through the checkpoints) and a resource plan (knapsack DP for nitro
   pickups, refuelling DP for stops).
3. **Simulation loop** (fixed step dt = 0.05 s): (a) pop every due event from the event heap, apply them, and if the
   graph changed recompute routes **once**; (b) move every car along its current road in racer-id order, burning fuel;
   (c) at a vertex: count checkpoints/laps, collect nitro, refuel if planned, pick the next road.
4. **Recovery.** No route → wait (clock runs) and replan on every change; out of fuel with no reachable station → DNF;
   time limit 600 s.
5. **Race end.** Results sorted with merge sort (`raceRankLess`), points 25-18-15-12-10-8-6-4-2-1 awarded.
6. **Championship.** Totals accumulated; the Dashboard ranks with merge, quick or heap sort (one comparator) and shows
   the top-k from a size-k heap.

### 3.3 User interface (raylib)

All graphics are drawn procedurally from simple shapes (no image assets): asphalt roads with kerbs and lane markings,
dirt shortcuts, barriers on blocked roads, flags, checkpoint gates, fuel stations, and top-down cars rotated to their
direction of travel.

| Screen | What it shows |
|---|---|
| Track Explorer | Click start/destination; run BFS, DFS, Dijkstra, A\* or a route comparison; unreachable checkpoints; Shift+click blocks a road (O(1) update) and routes are recalculated. |
| Race | Cars, HUD (fuel bar, nitro, lap, next checkpoint, time), all-cars table, event log. Keys: N nitro, R refuel, 1–4 preset, P pause, +/- speed. |
| Algorithm Lab | Step-by-step playback (Space / auto) of BFS, DFS, Dijkstra, A\*, knapsack DP table and the three sorts on the current data, with live counters. |
| Dashboard | Race results, standings with selectable sort, agreement check, top-k with adjustable k, statistics. |

**How the Lab avoids duplicate code.** Every algorithm takes an optional `StepCallback`. The game passes nothing (one
branch per step); the Lab passes a lambda that records each `Step {kind, vertex/index, edge/index, value}` and then
replays the recorded steps. The Lab therefore shows exactly what the game's function does.

---

## 4. Graph/data models, assumptions, cost normalisation and game rules

### 4.1 Graph model

* **Vertex** `{id, x, y, type, checkpointOrder, active}`; types: Start, Finish, Checkpoint, Intersection,
  FuelStation, NitroPickup, DeadEnd.
* **Edge** `{id, from, to, distance, baseTime, fuelCost, difficulty 1..5, status, isShortcut, directed, effects[]}`.
* **Graph** = `vector<Vertex>`, `vector<Edge>`, `vector<vector<int>> adj` (edge ids). An undirected edge is stored
  once and listed in both endpoints' lists; a one-way edge only in `adj[from]`.
* **Dynamic changes without rebuilding.** `blockEdge`/`unblockEdge` change a closure counter and a status flag in
  O(1); traversals skip blocked edges. Temporary effects are a small per-edge list:
  effective difficulty = min(5, base + max penalty), effective speed = strictest cap,
  effective time = baseTime / speed, effective fuel = fuelCost × (1 + 0.1·(difficulty − 1)).
  Removing one effect never erases another.

### 4.2 The three circuits

| Circuit | Topology | V | E | Checkpoints | Shortcuts | Stations | Nitro | Dead ends | Lap route choices |
|---|---|---|---|---|---|---|---|---|---|
| 1 Coastal Speedway | oval with infield | 24 | 33 | 10 | 2 | 2 | 2 | 1 | 864 |
| 2 Twin Lakes | figure-8 | 22 | 30 | 10 | 2 | 2 | 2 | 1 | ≥ 100 000 (capped) |
| 3 Downtown Grid | city grid | 26 | 42 | 10 | 3 | 2 | 2 | 1 | ≥ 100 000 (capped) |

All three pass the validator (ordered checkpoint reachability in the directed graph, lap return, a cycle, one
component, a dead end, ≥ 2 route choices, a feasible fuel plan). Road distance is never shorter than the straight line
between its endpoints, which the A\* heuristic relies on.

### 4.3 Cost normalisation (§3.3)

For an edge with distance D, time T, fuel F, difficulty r and obstacle flag O:

<p class="formula">cost(e) = w<sub>d</sub>·D/D<sub>ref</sub> + w<sub>t</sub>·T/T<sub>ref</sub> + w<sub>f</sub>·F/F<sub>ref</sub> + w<sub>r</sub>·(r − 1)/4 + w<sub>o</sub>·O</p>

* D_ref, T_ref, F_ref = the **maximum** base distance, time and fuel over all edges of the circuit, computed once at
  load (so costs stay stable during a race). Each normalised term is therefore in [0, 1].
* T, F and r are the *effective* values (oil spills and speed limits raise them); O = 1 if any temporary effect is active.
* All weights are ≥ 0, so every edge cost is ≥ 0 — the precondition for Dijkstra and A\*.
* **The cost shown to the player is exactly the cost the algorithm minimises** (`edgeCost` is the only cost function).

| Preset | w_d | w_t | w_f | w_r | w_o | Rationale |
|---|---|---|---|---|---|---|
| Balanced | 1 | 1 | 1 | 1 | 1 | every criterion equal |
| Speed | 0.5 | **4** | 0.5 | 0.5 | 1 | emphasised criterion gets 4, others 0.5 |
| Economy | 0.5 | 0.5 | **4** | 0.5 | 1 | |
| Safety | 0.5 | 0.5 | 0.5 | **4** | **4** | avoid difficult and hazardous roads |
| Distance | 1 | 0 | 0 | 0 | 0 | opponent 3 (minimum total distance) |

On circuit 1 between checkpoints 3 and 4, Speed takes the dirt shortcut, Safety the infield highway and Economy the
eco lane — three presets, three different routes (verified by a brute-force oracle test).

### 4.4 Game rules (frozen in `core/Config.h` before testing)

| Rule | Value |
|---|---|
| Tank / max purchase per stop / stop time | 100 / 40 / 3 s for any positive purchase |
| Fuel per road | fuelCost × (1 + 0.1·(difficulty − 1)) |
| Nitro | max 3 charges, start with 1; 1.5× speed for 4 s; fuel ×2 while active |
| Laps / time limit / step | 2 / 600 s / dt = 0.05 s |
| Lap | counts only after checkpoints 1..10 in order and then reaching Finish |
| Opponent refuel threshold | below 25 % of the tank |
| Points | 25, 18, 15, 12, 10, 8, 6, 4, 2, 1; no bonus points |
| Race order | finishers by time then id; unfinished by laps, checkpoints, earlier last progress, id |
| Championship order | points ↓, wins ↓, sum of positions ↑, best lap ↑ (no lap = worst), racer id ↑ |

**Recovery policy (identical for every racer).** If no route to the next checkpoint exists, the car **waits** at its
vertex; the clock keeps running and it replans after every graph change; it is DNF if unfinished at 600 s. If it cannot
reach the next road's end with its fuel, it replans with fuel-station detours; if no plan exists it waits when some
station is only temporarily closed, otherwise it is **DNF** immediately. The game never silently freezes.

**Opponents (deterministic).** (1) *Fixed route*: the Balanced route on the unmodified circuit; each blocked road is
replaced by a fixed shortest detour; otherwise wait. (2) *Shortcut lover*: Balanced route with every open, legal
shortcut spliced in; falls back when a shortcut closes. (3) *Shortest distance*: Distance preset, recomputed on every
change. All use the same refuelling and nitro rules.

Every ambiguity and the decision taken is documented in `docs/ASSUMPTIONS.md`.

---

## 5. Algorithm design

Notation: V vertices, E edges, L route length, m items, B budget, C tank capacity in DP units, n records.
**Supporting data structures** (binary min-heap, union–find) are described first, separately from the algorithms.

### 5.0 Supporting data structures

**Binary min-heap** (`algo/MinHeap.h`, template `MinHeap<T, Less>`). Array storage; children of i are 2i+1, 2i+2.
`push` = append + sift-up, `pop` = move last to root + sift-down, both O(log n); `top` O(1). One `siftDown` function
is shared by the heap and by heap sort. Counts comparisons, swaps, pushes and pops. *Invariant:* every parent is not
greater than its children, so the root is the minimum.
Used by Dijkstra, A\*, the event queue, top-k and heap sort.

**Union–find** (`algo/UnionFind.cpp`). Path compression + union by rank; `find`/`unite` in amortised O(α(n)).
Used by Kruskal (and by Experiment 1 as an independent component counter).

### 5.1 BFS — reachability and minimum-edge path (`algo/BFS.cpp`)

```
BFS(G, s):
    dist[v] = -1 for all v;  dist[s] = 0;  queue = [s]
    while queue not empty:
        u = dequeue()
        for each open edge e = (u, v) in adj[u]:
            if dist[v] == -1:
                dist[v] = dist[u] + 1;  parent[v] = e;  enqueue(v)
    return dist, parent           # path to t by following parent from t back to s
```

*Correctness.* Vertices leave the queue in non-decreasing distance (layer by layer), so the first time v is discovered
it is via a shortest (fewest-edge) path. *Complexity:* O(V + E) time, O(V) extra space.
BFS minimises the **number of roads**, not distance or cost — the §5.1 example is a test case
(`bfs_pdf_example_min_edges_not_min_distance`).

### 5.2 DFS — traversal, cycles, components, dead ends, alternatives (`algo/DFS.cpp`)

Iterative with an explicit stack (no recursion depth limit).

```
DFS(G, s):   stack = [(s, next-edge index 0)]; mark s
    while stack not empty:
        (u, i) = top
        if i < |adj[u]|:  advance i;  e = adj[u][i]
             if e open and v = other end of e not marked: mark v; record; push (v, 0)
        else: pop
```

* **Cycle detection:** white/grey/black colouring; an edge to a grey vertex (other than the undirected edge we arrived
  by) closes a cycle.
* **Connected components:** repeat DFS from every unmarked vertex on the undirected view.
* **Dead end** (a non-mandatory vertex v): some car can enter v along edge e and then cannot reach Finish without
  reusing e — one DFS per arrival edge, O(E·(V+E)), fine for circuits.
* **Alternative routes:** bounded DFS enumerating simple paths with at most `maxEdges` edges, `maxRoutes` results and a
  hard limit of 200 000 partial paths (without the bound, the number of simple paths is exponential).

*Complexity:* traversal, cycles and components O(V + E); bounded enumeration O(maxStates · degree).

### 5.3 Dijkstra (`algo/ShortestPath.cpp`)

```
Dijkstra(G, s, t, w):
    g[v] = ∞ for all v;  g[s] = 0;  heap.push((0, s))
    while heap not empty:
        (key, u) = heap.pop()
        if u closed or key > g[u]:  continue          # stale entry (lazy decrease-key)
        close u;  if u == t: stop
        for each open edge e = (u, v):
            if g[u] + cost(e) < g[v]:
                g[v] = g[u] + cost(e);  parent[v] = e;  heap.push((g[v], v))
```

*Correctness.* With non-negative costs, when u is popped with key g[u] no other route can reach u more cheaply
(every alternative would leave the closed set through a vertex with key ≥ g[u]). *Ties:* equal keys pop by lower vertex
id, so equal-cost routes are chosen deterministically. *Complexity:* O((V + E) log V) time; the heap holds at most O(E)
entries because of lazy decrease-key.

### 5.4 A\* (`algo/ShortestPath.cpp`, same loop with key = g + h)

Heuristic: h(v) = r · straightLine(v, t), where r = min over open edges of cost(e) / straightLine(e) under the current
weights and effects (O(E) per query).

* *Admissible:* any path from v to t costs ≥ r · Σ straightLine(edges) ≥ r · straightLine(v, t) by the triangle inequality.
* *Consistent:* h(u) − h(v) ≤ r · |uv| ≤ cost(u, v), so f never decreases along a path and **closed vertices are never
  reopened** — we implement the consistent case only.
* If a zero-cost edge exists, r = 0 and A\* becomes Dijkstra (still correct).

*Complexity:* worst case equal to Dijkstra; in practice fewer expansions (Experiment 2: 16–84 % of Dijkstra's).

### 5.5 Checkpoint-aware routing (`algo/RoutePlanner.cpp`)

`planCheckpointRoute` chains shortest legs current → next checkpoint → … → checkpoint 10 → Finish; `planRaceRoute`
adds the remaining laps. A checkpoint can never be skipped because every leg ends at it. If a leg is unreachable the
plan is infeasible and names the cut leg (recovery policy applies). Cost: K + 1 shortest-path queries per lap.

### 5.6 0/1 knapsack by DP (`algo/Knapsack.cpp`)

```
dp[0][b] = 0
for i in 1..m:  for b in 0..B:
    dp[i][b] = dp[i-1][b]
    if cost_i <= b:  dp[i][b] = max(dp[i][b], dp[i-1][b - cost_i] + benefit_i)
reconstruct: for i = m..1, item i is taken iff dp[i][b] != dp[i-1][b]; then b -= cost_i
```

*Correctness:* optimal substructure — the best set from items 1..i with budget b either excludes item i
(dp[i−1][b]) or includes it (dp[i−1][b − c_i] + v_i). *Complexity:* O(m·B) time and space (the full table is kept for
reconstruction and for the Lab).
**In the game** an item is an active nitro pickup; its cost is the extra driving time (tenths of a second) to visit it
from the planned route, its benefit the time one charge saves (13 tenths), and B is the preset's detour budget. Nitro
capacity and fuel are checked afterwards (the plan is repaired until feasible).

### 5.7 Greedy pickup selection (`algo/Knapsack.cpp`)

Zero-cost positive items first; the rest sorted by v/c descending with the hand-written merge sort (exact integer
comparison v_a·c_b vs v_b·c_a, ties → lower id); take each item that still fits. O(m log m).
**Not optimal:** PDF example A 6/30, B 5/24, C 5/24, B = 10 → greedy takes A (30), DP takes B + C (48). Two further
cases where greedy is strictly worse: (A c1 v2, B c10 v15, B = 10) → 2 vs 15; (P c5 v10, Q c4 v7, R c4 v7, S c2 v3,
B = 8) → 13 vs 14. A brute-force solver (m ≤ 20) verifies the DP.

### 5.8 Refuelling plan by DP (`algo/RefuelDP.cpp`)

Fuel in tenths (C = 1000 states). Stops j = 0..m−1 along the route, d_j = fuel to the next stop (rounded **up**).

```
dp[0][startFuel] = 0, all other states ∞
for each stop j, each fuel f with dp[j][f] < ∞:
    for a in 0 .. (canBuy_j ? min(C - f, 400) : 0):
        if f + a >= d_j:
            dp[j+1][f + a - d_j] = min(dp[j+1][f + a - d_j], dp[j][f] + (a > 0 ? 3 s : 0))
answer: min_f dp[m][f]  (ties: more fuel left); reconstruct purchases
```

*Correctness:* the state (stop, fuel) captures everything that matters for the future; each transition is one legal
purchase. Rounding consumption up and current fuel down means the plan never under-estimates. *Complexity:*
O(m · C · 400) ≤ O(m·C²) time, O(m·C) space. If the route has no usable station the planner inserts the cheapest
detour to a station (greedy insertion, bounded) and re-runs the DP.

### 5.9 Event queue (`game/EventQueue.cpp`, `game/EventSystem.cpp`)

Heap key **(triggerTime, priority, insertionSeq)** — a strict total order, so equal-time events are processed in a
fixed order. Priorities: RoadBlock 1, ShortcutToggle 2, OilSpill 3 (20 s), SpeedRestriction 4 (15 s),
FuelStationToggle 5 (30 s), NitroBooster 6 (25 s); automatic expiry events have priority 0 (a clear at t happens before
new events at t). **Lazy cancellation:** `cancel(id)` sets a flag in O(1); cancelled entries are discarded when they
reach the top. Targets are validated at trigger time; invalid events are logged and ignored. All events due at the
same time are applied, then routes are recomputed **once**. push/pop O(log n).

### 5.10 Kruskal MST (`algo/Kruskal.cpp`)

```
sort candidate edges by weight (merge sort; ties by id)
for each edge (u, v):  if find(u) != find(v): unite(u, v); add edge to tree
```

*Correctness:* cut property — the lightest edge crossing any cut belongs to some MST. A disconnected candidate graph
yields a **spanning forest**, which the generator reports and rejects. *Complexity:* O(E log E + E·α(V)).

### 5.11 Backtracking track generator (`algo/TrackGenerator.cpp`)

Pipeline: seeded vertex placement → k-nearest candidate roads → Kruskal backbone → extra roads for cycles → two
shortcuts (one one-way) and a dead-end spur → **backtracking placement** of Finish, Start, ten ordered checkpoints,
fuel stations, nitro pickups and hazard roads → validator → retry (up to 20 attempts).

```
place(slot):
    if all slots filled: return validatePartial()
    for candidate in deterministic order:
        if violates pruning rule: continue          # P1..P6
        assign; if place(slot + 1): return true; unassign
    return false
```

Pruning: minimum hop spacing between fuel stations, consecutive checkpoints a minimum distance apart, maximum degree,
hazards never on critical (bridge-like) roads, each placement reachable from the previous one, a budget of 200 000
nodes. Exponential in the worst case; pruning keeps real runs small (e.g. 348 nodes for seed 5). Rejected candidates
are logged with a reason, e.g. *seed 5, attempt 1: "validator: no feasible fuel plan for a full race"*.

### 5.12 Merge sort, quick sort, heap sort, top-k (`algo/*.h`, `game/Championship.cpp`)

All four use the single comparator `championshipLess` (§4.4), a strict total order because racer ids are unique.

* **Merge sort** (primary): top-down, one shared buffer; on equal keys the left element is taken first → **stable**.
  O(n log n) always, O(n) extra space.
* **Quick sort:** three-way (Dutch-flag) partition (< pivot | = pivot | > pivot) so duplicates finish in one pass;
  pivot = median of three for small ranges, **ninther** (median of three medians of three) for ranges > 40; recurse
  on the smaller part, loop on the larger → O(log n) stack. O(n log n) average, O(n²) worst; not stable.
* **Heap sort:** bottom-up heapify O(n), then n − 1 times swap root to the end and sift down, reusing the heap's
  `siftDown` with the comparator reversed (max-heap). O(n log n), in place, not stable.
* **Top-k:** a heap of at most k entries whose root is the *worst* kept; a new record enters only if it beats the root.
  O(n log k) time, O(k) space. Output = first k of a full sort (asserted).

Because the comparator is a total order, stability does not matter: all three sorts produce **identical** rankings.

---

## 6. Integration: where each algorithm is invoked in gameplay

| Algorithm | Where it runs in the game (file : function) | Also used by |
|---|---|---|
| BFS | `algo/TrackValidator.cpp : validateTrackPlayable` (every lap leg reachable); `algo/RoutePlanner.cpp : compareRoutes` (fewest-roads candidate); `algo/TrackGenerator.cpp` (hop distances for pruning) | Explorer, Lab, Exp 1 |
| DFS | `algo/TrackValidator.cpp` (`detectCycle`, `connectedComponents`, `findDeadEnds`, `enumerateRoutes`); `algo/RoutePlanner.cpp : compareRoutes` (`alternativeRoutes`) | Explorer, Lab, Exp 1 |
| Dijkstra | `game/RaceEngine.cpp : replan → planRaceRoute → shortestLeg` (every car, every replan); `game/Opponents.cpp` (opponent 1 fixed detours); `algo/ResourcePlanner.cpp` (detour costs to pickups / stations) | Explorer, Lab, Exp 2 |
| A\* | `algo/RoutePlanner.cpp : shortestLeg` with `SearchAlgo::AStar` (route planning option); compared with Dijkstra in `racing_cli --explore` | Explorer, Lab, Exp 2 |
| Knapsack DP | `game/RaceEngine.cpp : replan → planResources → knapsack01` (which nitro pickups each car collects) | Lab, Exp 3 |
| Greedy | `algo/ResourcePlanner.cpp : planResources(useGreedy=true)` (comparison mode) | Lab, Exp 3 |
| Refuelling DP | `algo/ResourcePlanner.cpp : planResources → refuelDP` (where/how much every car refuels); `TrackValidator` fuel feasibility | Exp-style tests |
| Event heap | `game/RaceEngine.cpp : step → EventSystem::processDue` (every simulation step) | Exp 4 |
| Kruskal + union–find | `algo/TrackGenerator.cpp : generateTrack → kruskalMST` | `racing_cli --explore` |
| Backtracking | `algo/TrackGenerator.cpp : generateTrack` (placement) | tests |
| Merge sort | `game/RaceEngine.cpp : results` (race order with `raceRankLess`); `game/Championship.cpp : standings` (primary ranking); greedy ratio order; Kruskal edge order | Dashboard, CLI, Exp 5 |
| Quick sort / Heap sort | `game/Championship.cpp : sortStandings` (Dashboard choice; CLI agreement check) | Lab, Exp 5 |
| Top-k | `game/Championship.cpp : topKStandings` (Dashboard leaders) | Exp 5 |

**Re-planning triggers.** A car replans when: the race starts; it completes a lap; any applied event changed the graph
(one recompute per batch of simultaneous events); its preset changes (keys 1–4); it activates nitro (fuel plan
refresh); it cannot afford the next road.

---

## 7. Testing strategy, test cases and results

**Framework.** A small assert-style runner (`tests/TestFramework.h`, no external library); every case prints PASS/FAIL;
`racing_tests <substring>` runs a subset.

**Strategy.**
1. *Hand-made edge cases* for every bullet of §9.1 (single vertex, unreachable target, zero-weight edge, equal-cost
   paths, empty input, …).
2. *Oracles on random inputs:* Dijkstra = A\* = brute force on 300 random graphs; Dijkstra = A\* on all vertex pairs of
   all circuits; knapsack and refuelling DP = brute force; sorts = `std::stable_sort` (oracle only); event order = sorted
   oracle; Kruskal = brute-force MST.
3. *Integration:* full races and a full championship, determinism (same run twice ⇒ same result), mid-race closures,
   DNF and waiting cases.
4. *Quality gates:* `-Wall -Wextra -Wpedantic` with zero warnings, and the whole suite under AddressSanitizer +
   UndefinedBehaviorSanitizer.

**Results: 139 / 139 tests pass** in Release and in the sanitizer build.

| §9.1 area | Representative tests |
|---|---|
| Graph | `graph_single_vertex`, `bfs_unreachable_disconnected`, `dfs_cycle_cases`, `graph_branching_three_way_junction`, `dfs_dead_end_analysis`, `graph_directed_listed_one_way` |
| Routing | `route_source_equals_target`, `route_unreachable_and_invalid`, `route_blocked_edge_excluded`, `route_equal_cost_paths_deterministic`, `route_zero_weight_edges`, `plan_recalculates_after_closure_mid_race` |
| Resources | `refuel_insufficient_fuel_no_station_infeasible`, `refuel_full_tank_enough_no_stop`, `refuel_unavailable_station_infeasible`, `refuel_capacity_limit_infeasible`, `planner_zero_cost_pickup_on_route_selected`, `planner_low_fuel_unreachable_station_infeasible` |
| Events | `events_simultaneous_applied_together`, `events_order_time_priority_sequence`, `events_lazy_cancellation`, `events_expiry_restores_state`, `events_missing_or_invalid_targets_rejected`, `events_overlapping_effects_same_edge` |
| Sorting | `sort_empty_and_single`, `sort_random_sorted_reverse`, `sort_duplicate_heavy`, `sort_needs_id_tiebreak`, `quicksort_large_sorted_reverse_and_all_equal`, `mergesort_is_stable` |
| Integration | `race_full_races_all_circuits_complete`, `race_checkpoints_in_order_and_multi_lap`, `race_out_of_fuel_is_dnf`, `race_road_closure_mid_race_reroutes_without_restart`, `integration_full_championship_standings` |

The complete mapping (every requirement → every test) is in `docs/TEST_COVERAGE.md`.

**Bugs the tests found (and fixed).** Dead-end definition and a truncation flag (DFS); a rounding error that let a
refuel exceed tank capacity; route enumeration doing unbounded work when few routes exist; a `||`/`&&` slip in the
generator's bridge test; several station-detour placement errors in the race engine; and, most instructively,
**quick sort with a plain median-of-three pivot took ~480·n comparisons on 200 000 sorted records** (≈ n^1.5): the
three-way partition rearranges the "greater" part into a pattern that defeats median-of-three. Switching to Tukey's
ninther for large ranges brought it to ~27·n, i.e. back to n log n (Experiment 5 confirms it on sorted and reverse input).

---

## 8. Five experiments

**Environment (all experiments).** Intel Core i7-7600U @ 2.80 GHz (single-threaded runs), 15.7 GB RAM, Ubuntu 24.04,
g++ 15.2.0, C++17, CMake Release **-O2 -DNDEBUG**. Timing with `std::chrono::steady_clock`: 1 warm-up + 5 timed runs,
mean ± sample standard deviation (median also in the CSVs). **Timed region = the algorithm call only**, including the
algorithm's own allocations (distance arrays, heap, DP table) but **excluding** input generation, input copies, file
I/O and correctness checks, which run separately after timing (any failure aborts the run). Fixed seeds: inputs are
identical on every run and for competing algorithms. Raw data: `results/*.csv`; charts: `results/*.png`;
reproduce with `./build/racing_bench && python3 experiments/plot.py` (about 80 s).

**Random graph generator (Exp 1, 2).** Jittered grid (cell 100 units, jitter ±30). *Sparse:* each vertex joined to its
right and lower neighbour (E ≈ 2V). *Dense:* plus 6 roads per vertex to random vertices within ±3 cells (E ≈ 8V).
Distance = straight line × U(1, 1.5); time = distance / U(20, 40); fuel = distance × U(0.04, 0.06); difficulty U{1..5}.

Theory and measurement are kept apart: each section states the theoretical complexity first, then what the data shows.
Growth is judged from the **trend over many sizes** (normalised plots), never from a single timing.

### 8.1 Experiment 1 — BFS and DFS

*Objective:* check the O(V + E) behaviour of BFS and DFS on sparse and denser graphs. *Inputs:* V = 1 000 … 200 000,
sparse and dense (E up to 1.57 M). *Metrics:* runtime, visited vertices, examined edges.
*Correctness:* BFS distances checked with a certificate (dist[s] = 0, every edge changes dist by ≤ 1, every other
vertex has a neighbour one closer); DFS reaches the same set; component count = union–find; cycle found ⇔ E > V − components.

| Graph | V | E | BFS ms | DFS ms | visited | edges examined | BFS ns/(V+E) |
|---|---|---|---|---|---|---|---|
| sparse | 1 000 | 1 936 | 0.041 | 0.073 | 1 000 | 3 872 | 14.0 |
| sparse | 20 000 | 39 717 | 1.99 | 2.05 | 20 000 | 79 434 | 33.3 |
| sparse | 200 000 | 399 105 | 19.6 | 15.9 | 200 000 | 798 210 | 32.8 |
| dense | 1 000 | 7 166 | 0.095 | 0.185 | 1 000 | 14 332 | 11.7 |
| dense | 20 000 | 154 354 | 3.99 | 5.18 | 20 000 | 308 708 | 22.9 |
| dense | 200 000 | 1 565 291 | 48.0 | 54.7 | 200 000 | 3 130 582 | 27.2 |

![Exp 1 runtime](../results/exp1_runtime.png){width=48%} ![Exp 1 normalised](../results/exp1_normalised.png){width=48%}

*Interpretation.* Edges examined = exactly 2E (each undirected edge is seen from both ends) and visited = V: the
operation counts match the theory exactly. Time per (V + E) stays within roughly 12–38 ns over a 600× range of sizes —
a flat line, i.e. linear growth. The rise from the smallest sizes is a cache effect (small graphs fit in cache), not
algorithmic. DFS is slightly slower than BFS on dense graphs because its explicit stack re-visits each frame to advance
its edge index. *Limitations:* grid-like random graphs only; one machine. *Conclusion:* consistent with O(V + E).

### 8.2 Experiment 2 — Dijkstra and A\*

*Objective:* compare work and time of Dijkstra and A\* for identical queries. *Inputs:* all 1 664 ordered vertex pairs
on the three circuits, and 10 fixed random (s, t) pairs on sparse/dense random graphs with V = 1 000, 10 000, 100 000;
presets Distance, Balanced and Safety. *Metrics:* runtime, expanded vertices, relaxed edges, heap pushes/pops, path
cost. *Correctness:* the A\* cost equals the Dijkstra cost on **every** query (checked to 1e-9 relative).

| Graph | Preset | Dijkstra ms (total) | A\* ms (total) | Dijkstra expanded | A\* expanded | A\* fewer / equal / more |
|---|---|---|---|---|---|---|
| circuit 1 (552 pairs) | Distance | 0.63 | 0.50 | 7 176 | 3 848 | 527 / 25 / 0 |
| circuit 1 | Safety | 0.78 | 0.72 | 7 176 | 5 746 | 501 / 51 / 0 |
| sparse 100 000 (10 queries) | Distance | 210 | 113 | 561 625 | 242 401 | 10 / 0 / 0 |
| sparse 100 000 | Safety | 213 | 191 | 552 546 | 465 606 | 10 / 0 / 0 |
| dense 100 000 | Distance | 589 | 147 | 545 791 | 107 382 | 10 / 0 / 0 |
| dense 100 000 | Safety | 649 | 352 | 543 615 | 272 080 | 10 / 0 / 0 |

![Exp 2 expanded ratio](../results/exp2_expanded_ratio.png){width=60%} ![Exp 2 runtime](../results/exp2_runtime.png){width=38%}

*Interpretation.* With a consistent heuristic A\* never expanded **more** vertices than Dijkstra (0 cases out of 5 172
query–preset pairs). It expands **equally many** when the target lies close to the source or behind it (on the
circuits, 24–89 queries per preset, typically adjacent checkpoints), because h is then too small to prune anything.
It saves most with the **Distance** preset (A\* expands 16–54 % of Dijkstra's vertices) because the heuristic
(r × straight line) is then nearly the true cost; with **Safety** the cost is dominated by difficulty, which straight-line
distance says little about, so r is small and A\* expands up to 84 %. Savings are larger on dense graphs (more
alternative roads to prune). Time savings are smaller than expansion savings because each A\* step also computes h and
heap keys. *Limitations:* the heuristic ratio r is a global minimum, so one cheap road weakens it everywhere.
*Conclusion:* both optimal (equal costs); A\* is worth using when the cost correlates with distance.

### 8.3 Experiment 3 — DP vs Greedy (0/1 knapsack)

*Objective:* compare optimal DP with the greedy ratio heuristic. *Inputs:* the PDF example, two new cases, and random
instances m ∈ {5 … 500}, B ∈ {10 … 1 000} (costs U{1..B/4}, benefits U{1..100}). *Metrics:* benefit, selected items,
runtime, DP states; brute force for m ≤ 20.

| Case | m | B | DP value (items) | Greedy value (items) | Brute force |
|---|---|---|---|---|---|
| PDF example | 3 | 10 | **48** (B, C) | 30 (A) | 48 |
| Greedy-worse case 1 | 2 | 10 | **15** (B) | 2 (A) | 15 |
| Greedy-worse case 2 | 4 | 8 | **14** (Q, R) | 13 (P, S) | 14 |

![Exp 3 runtime](../results/exp3_runtime.png){width=48%} ![Exp 3 greedy gap](../results/exp3_greedy_gap.png){width=48%}

*Interpretation.* DP equals brute force on every instance with m ≤ 20. DP runtime and state count grow with m·B
(state count is exactly (m + 1)(B + 1)), while greedy grows only with m log m and is orders of magnitude faster for large
B. Greedy's loss is large when a high-ratio item blocks a better combination (37.5 %, 86.7 % and 7.1 % in the three
hand cases), but on the 40 random instances it is within 0.3 % of the optimum on average and exactly optimal in most:
with many small items the leftover budget greedy wastes is tiny. Greedy fails on *adversarial* inputs, not typical ones. In the game all nitro
pickups have the same benefit, so greedy (cheapest first) happens to be optimal there; the difference appears only with
unequal benefits. *Limitations:* pseudo-polynomial DP — impractical for very large B. *Conclusion:* DP for correctness,
greedy only when speed matters more than optimality.

### 8.4 Experiment 4 — Event priority queue

*Objective:* measure insertion/extraction cost and verify ordering. *Inputs:* n = 1 000 … 1 000 000 events with many
equal timestamps (times in [0, n/10)), random types (priority ties), 20 % with an automatic expiry event, 10 % cancelled.
*Metrics:* insertion and extraction time, heap operations. *Correctness:* popped sequence non-decreasing in
(time, priority, sequence); no cancelled event popped; popped count = n + expiries − cancelled.

| n | insert ms | extract ms | heap pushes | heap pops | ns per push | ns per pop |
|---|---|---|---|---|---|---|
| 1 000 | 0.081 | 0.191 | 1 174 | 1 174 | 69 | 163 |
| 10 000 | 0.648 | 2.02 | 12 088 | 12 088 | 54 | 167 |
| 100 000 | 6.87 | 53.5 | 119 979 | 119 979 | 57 | 446 |
| 1 000 000 | 183 | 921 | 1 200 593 | 1 200 593 | 153 | 767 |

Heap pops include the discarded cancelled entries (lazy cancellation), so pops = pushes.
Comparisons per pop ÷ log₂ n: 1.78, 1.84, 1.87, 1.89.

![Exp 4 per op](../results/exp4_per_op.png){width=60%}

*Interpretation.* Ordering was correct for every n, including all equal-time and equal-priority ties and all
cancellations and expiries. Comparisons per pop divided by log₂ n stay almost constant (1.78 → 1.89), matching
O(log n) per operation. Insertion is cheaper than extraction because random-order sift-up usually stops after one or two levels,
whereas sift-down always travels to a leaf. The jump in ns per operation at 10⁵–10⁶ is caused by the heap no longer
fitting in cache. Lazy cancellation costs one extra pop per cancelled event (they are still in the heap) but makes
`cancel` O(1). *Conclusion:* consistent with O(log n) per operation; deterministic tie order verified.

### 8.5 Experiment 5 — Sorting and top-k

*Objective:* compare the three sorts and top-k on four input distributions. *Inputs:* n = 10³ … 10⁶ championship
records; random, sorted, reverse-sorted and duplicate-heavy (points in 0..4, wins 0..1, sum 0..2, equal lap times; ids
unique). *Metrics:* runtime, comparisons, moves. *Correctness:* every ranking equals the comparator order (checked
against an oracle); top-k equals the first k of the full sort.

| Distribution (n = 10⁶) | Merge ms | Quick ms | Heap ms | Merge cmp | Quick cmp | Heap cmp |
|---|---|---|---|---|---|---|
| random | 304.9 | 291.0 | 601.2 | 18.7 M | 32.3 M | 36.8 M |
| sorted | 147.8 | 171.7 | 264.4 | 9.9 M | 30.7 M | 37.7 M |

(All 48 configurations in `results/exp5_sorting.csv`.)

![Exp 5 runtime](../results/exp5_runtime.png){width=60%}
![Exp 5 comparisons](../results/exp5_comparisons.png){width=95%}

*Interpretation.* Comparisons divided by n log₂ n are flat for all three sorts on all four distributions —
measured n log n growth, no quadratic case (quick sort included, after the ninther fix). Merge sort needs the fewest
comparisons (≈ 0.9 n log n; ≈ 0.5 n log n on sorted/reverse input, where every merge ends as soon as one half runs out).
Quick sort's three-way partition uses two comparisons for "greater" elements (≈ 1.6 n log n) but moves less data.
Heap sort does the most comparisons (≈ 1.85 n log n) and is the slowest at large n because sift-down jumps across the
array (poor cache locality) — same complexity class, different constants.

![Exp 5 top-k](../results/exp5_topk.png){width=60%}

*Top-k vs full sort (random records).* For n = 10⁶: k = 1 … 1 000 takes 3.2–5.3 ms versus 290.0 ms for a full merge sort
(≈ 55–90× faster); k = 10⁵ takes 103.9 ms (still ≈ 2.8× faster); k = n/2 and k = n are **slower** than sorting (484.3 and
668.1 ms), since O(n log k) approaches O(n log n) with a larger constant. **Top-k pays off for k ≪ n**; for k close to n a
full sort is better. *Conclusion:* all four methods agree exactly on every input; merge sort is the right primary
ranking (stable, best constants), top-k the right tool for a live leaderboard.

---

## 9. Limitations, advanced challenges completed and future improvements

### 9.1 Advanced challenges completed

| Challenge | Status | Evidence |
|---|---|---|
| 1 — Automatic track generation | **Done** | Kruskal backbone + extra edges + backtracking placement + validator (`TrackGenerator`); rejected candidates logged with reasons (e.g. seed 4/k = 2: "Kruskal gave a spanning forest of 3 trees"; seed 5: "no feasible fuel plan"); `racing_cli --explore`. |
| 2 — Multi-objective route planning | **Done** | Four presets; Explorer "Compare routes" shows each preset's route side by side; on circuit 1 C3→C4, Speed, Safety and Economy pick three different roads. Limitation discussed below. |
| 3 — Live championship analytics | **Done** | Size-k heap top-k on the Dashboard (adjustable k, verified equal to the prefix of the full sort); compared with full sorting in Experiment 5. |

**Limitation of a single weighted scalar cost (Challenge 2).** A weighted sum can only find routes on the *convex hull*
of the Pareto front: a route that is a good compromise but lies in a "dent" of the front is never optimal for any weight
vector. The weights also mix incomparable units (normalisation by the circuit maximum makes them comparable but is
itself a choice: one very long road changes D_ref and therefore every cost). Small weight changes can flip the route
abruptly, and the user cannot express a hard constraint ("at most 60 fuel"). Alternatives: Pareto-set label-setting
search, or a constrained shortest path (e.g. minimise time subject to fuel ≤ budget).

### 9.2 Limitations

* **Heuristic strength.** The A\* ratio r is a single global minimum; one cheap road weakens the heuristic everywhere.
* **Two-constraint resource plan.** Nitro pickups are chosen by knapsack on detour time; nitro capacity and fuel are
  enforced afterwards by repair, so optimality is guaranteed only for the time budget, not for the combined problem.
* **Station insertion is greedy.** Purchases at the stations on the route are optimal (DP), but *which* station detour
  to add is a greedy choice.
* **Determinism vs variety.** Races are reproducible by design; with the same player decisions a race repeats exactly.
* **Experiments** use grid-like random graphs on one laptop; absolute times would differ elsewhere.
* **Graphics** are procedural shapes; the window has a fixed size (1280 × 800).

### 9.3 Future improvements

Per-region heuristics (landmarks/ALT) for stronger A\*; Pareto route planning; a 2-D knapsack (time × nitro slots);
selectable event seeds and generated tracks in the GUI for replay variety; a camera that follows the player's car.

---

## 10. Conclusion, references and acknowledgements

All twelve required algorithms were implemented by hand and are **used by the game itself**, not only demonstrated:
every route a car drives comes from Dijkstra (or A\*) through checkpoint chaining, every pickup and refuelling decision
from dynamic programming, every event from a heap, every ranking from the hand-written sorts with one comparator. The
same functions power the GUI Algorithm Lab, the 139 tests and the five experiments, and the measurements agree with the
theory: linear BFS/DFS, logarithmic heap operations, optimal and equal Dijkstra/A\* costs with A\* doing less work when
its heuristic is informative, pseudo-polynomial DP that beats greedy on quality, and n log n sorting with top-k winning
for small k. The testing process paid for itself — it found fifteen real defects (some in the tests themselves), including a hidden quick-sort slowdown
that ordinary correctness tests could never have shown.

### References

1. T. H. Cormen, C. E. Leiserson, R. L. Rivest, C. Stein. *Introduction to Algorithms*, 4th ed., MIT Press, 2022
   (BFS, DFS, Dijkstra, MST/Kruskal, union–find, heaps, sorting, dynamic programming).
2. P. E. Hart, N. J. Nilsson, B. Raphael. "A Formal Basis for the Heuristic Determination of Minimum Cost Paths."
   *IEEE Trans. Systems Science and Cybernetics*, 4(2), 1968 (A\*, admissible/consistent heuristics).
3. J. L. Bentley, M. D. McIlroy. "Engineering a Sort Function." *Software: Practice and Experience*, 23(11), 1993
   (median-of-three and Tukey's ninther pivot selection).
4. E. W. Dijkstra. *A Discipline of Programming*, Prentice-Hall, 1976 (Dutch national flag three-way partition).
5. Course project specification: *Smart Racing Championship*, Design and Analysis of Algorithms, Fall 2026.

### Acknowledgements — external libraries

* **raylib 5.5** (© Ramon Santamaria and contributors), used only for the window, input and 2-D drawing; licensed under
  the **zlib/libpng license**. Fetched automatically by CMake; no raylib code is part of any graded algorithm.
* **matplotlib** and **pandas** (Python) are used only to draw charts from the raw CSV results.
* No external art, sound or font assets are used; all graphics are drawn from basic shapes.
* The C++ standard library is used for containers (`std::vector`, `std::string`) and timing. Library algorithms
  such as `std::sort` appear only inside test and experiment correctness oracles.
