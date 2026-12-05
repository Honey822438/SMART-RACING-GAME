# Assumptions and design decisions

Each entry: the ambiguity, the decision, and the reason.

1. **Deadline.** The PDF says 5 Dec 2026; the student's actual deadline is Fri 27 Nov 2026. We plan for 27 Nov.
2. **Group/ZIP name.** Group of two: Rehan Ahmad (24I-3012) and Malaika (24I-3098), section SE-A → `24I-3012_24I-3098_SE-A.zip`.
3. **Start vs Finish.** Each circuit has one START vertex (race start only) and one FINISH vertex, which is the
   lap boundary. A lap counts when all checkpoints 1..K have been visited in order and the racer then reaches FINISH.
   The next lap continues from FINISH to checkpoint 1.
4. **Undirected/directed edges.** An undirected edge is stored once in the edge list and appears in both endpoints'
   adjacency lists; a directed (one-way) edge appears only in `adj[from]`.
5. **Status is derived.** `Blocked` if at least one closure is active (closures are counted, so overlapping closures
   stack); otherwise `Restricted` if any temporary effect (oil spill, speed restriction) is active; otherwise `Open`.
6. **Overlapping effects (§4.5).** Each effect is stored separately with its event id. Effective difficulty =
   min(5, base + MAX active penalty); effective speed factor = MIN (strictest) active cap; effective time =
   baseTime / speedFactor; effective fuel = fuelCost × (1 + 0.1 × (effDifficulty − 1)). Removing one effect never
   erases another. Oil spill: +2 difficulty and 70% speed. Speed restriction: 50% speed.
7. **Inactive service vertices** stay drivable (the road still exists); only the service (refuel/nitro) is unavailable.
8. **Cost normalisation (§3.3).** Dref, Tref, Fref = maximum base distance, base time and base fuel (with the difficulty
   multiplier) over all edges of the circuit, computed once at load so costs stay stable during a race (0 is replaced
   by 1). R = (effDifficulty − 1)/4 ∈ [0,1]; O = 1 if any temporary effect is active, else 0. Preset weights
   (wd, wt, wf, wr, wo): Balanced (1,1,1,1,1), Speed (0.5,4,0.5,0.5,1), Economy (0.5,0.5,4,0.5,1),
   Safety (0.5,0.5,0.5,4,4), DistanceOnly (1,0,0,0,0) for opponent 3.
9. **Track numbers.** Track layouts are hand-designed in `tools/make_tracks.py`; edge distance = ceil(straight-line
   length), so distance ≥ Euclidean distance (needed for an admissible A* heuristic). Time and fuel come from five
   documented road classes (road, highway, dirt, alley, eco). The validator rejects any edge shorter than the straight line.
10. **Nitro at start.** Racers start with 1 nitro charge (max 3), the same for everyone.
11. **Time limit.** 600 s per race. Unfinished racers are ranked by laps, then checkpoints, then elapsed time, then id;
    points are awarded by that rank (decided now, applied in M6/M7).
12. **Dead end (§5.1).** A non-mandatory vertex v is a dead end if a car can drive into v along some open edge e and
    then cannot reach the finish without reversing, i.e. the finish is unreachable from v when e may not be reused.
    Vertices that cannot reach the finish at all (e.g. one-way traps) are also dead ends. Start, Finish and checkpoints
    are never classified. Computed with one DFS per arrival edge: O(E·(V+E)), fine for circuits of tens of vertices.
13. **Cycle in a mixed graph.** DFS with grey/black colours; an edge to a grey vertex closes a cycle, except going back
    along the same undirected edge we arrived by. Two different roads between the same pair of vertices form a cycle.
14. **Connected components** use the undirected view (a one-way road still links its endpoints). Directed playability
    is checked separately by BFS on every ordered lap leg.
15. **Route enumeration bounds.** Simple paths only, at most `maxEdges` edges and `maxRoutes` routes; `truncated` is set
    when a limit stopped the search. Track validation uses maxEdges = 12 per leg; full-lap route count = product of
    per-leg counts (capped). An alternative route = a simple path whose edge list differs from the main route.
16. **Playable track** = structural checks + every lap leg reachable (Start→CP1, CPi→CPi+1, CPK→Finish, Finish→CP1)
    + at least one cycle + one component + at least one DFS-detected dead end + at least 2 start–finish route choices.
    The fuel-plan feasibility check is added in M4 (refuelling DP).
17. **Lazy decrease-key.** Dijkstra/A* push a new heap entry on every improvement and skip stale entries when popped
    (entry g > best known, or vertex already closed). Heap size is O(E), time O((V+E) log V). Heap ties: lower key, then
    lower vertex id, so equal-cost routes are chosen deterministically.
18. **A* heuristic.** h(v) = r · straightLine(v, target), where r = min over open edges with positive straight-line length
    of edgeCost(e) / straightLine(e) under the current weights and effects (recomputed per query, O(E)). For any path,
    cost ≥ r · Σ straightLine(e) ≥ r · straightLine(v,t) (triangle inequality) ⇒ admissible; also
    h(u) − h(v) ≤ r·|uv| ≤ cost(u,v) ⇒ **consistent**, so the implementation supports the consistent case only and never
    reopens closed vertices. If a zero-cost edge exists, r = 0 and A* degenerates to Dijkstra (still correct).
19. **Checkpoint routing.** The planner chains shortest legs current → next checkpoint → … → CP K → Finish for the current
    lap; the race engine replans at the start of each lap and after any relevant change. If a leg is unreachable the plan
    is marked infeasible with the cut leg target (the recovery policy in M6 then applies).
20. **Route comparison costs.** Each Dijkstra candidate shows its cost under its own preset (the cost it minimised). BFS and
    DFS candidates do not optimise a cost, so they are shown costed under Balanced and labelled as such.
21. **Fuel scaling of circuits.** Found in M3: unscaled fuel made a Downtown Grid lap cost ~150 (> tank), making a 2-lap race
    infeasible with the available stations. Each circuit now has a documented fuel scale (0.85 / 0.72 / 0.5) so a lap costs
    ~62–89 fuel and a race needs 1–2 stops. Fuel costs have one decimal; the refuelling DP uses tenths of a unit.
22. **Knapsack model in gameplay (§5.3 A).** Item = an active nitro pickup; cost cᵢ = extra driving time (tenths of a
    second, rounded up) to visit it from the planned route, 0 if the route already passes it; benefit vᵢ = time one
    charge saves = 4 s × (1 − 1/1.5) ≈ 1.3 s = 13 tenths (0 if the nitro tank is full); budget B = detour-time budget per
    preset (Speed 40, Balanced 30, Safety 20, Economy 10, Distance 0 tenths). Cost and benefit are both TIME, so a single
    scalar is defensible. Fuel and nitro capacity are separate constraints and are NOT folded into B: (1) if more
    pickups are chosen than free nitro slots, the most expensive detours are dropped (feasible, but optimality is then
    no longer guaranteed for the 2-constraint problem); (2) the refuelling DP is run on the actual detoured route and
    pickups are dropped (costliest first) until the full plan is feasible.
23. **Greedy details.** Zero-cost positive-benefit items first (id order); zero-cost zero-benefit items are skipped (they
    change nothing); positive-cost items sorted by vᵢ/cᵢ descending with the hand-written merge sort, compared as
    vₐ·c_b vs v_b·cₐ (exact integer arithmetic), ties by lower id; items that do not fit are skipped and the scan continues.
    Items with negative cost or benefit are invalid and never selected by DP, greedy or brute force.
    Greedy-worse examples: PDF (A6/30, B5/24, C5/24, B=10: 30 vs 48); team case 1 (A c1 v2, B c10 v15, B=10: 2 vs 15);
    team case 2 (P c5 v10, Q c4 v7, R c4 v7, S c2 v3, B=8: 13 vs 14). In the game all nitro items have equal benefit,
    so greedy (cheapest first) happens to be optimal there; the difference shows in Experiment 3.
24. **Refuelling DP units (§5.3 B).** Fuel in tenths of a unit: C = 1000, max purchase 400, so each stop has 1001 states
    and ≤ 401 transitions (O(m·C·40) ≤ O(mC²)); one more decimal would multiply both by 10. Consumption is rounded UP and
    current fuel DOWN, so the DP never under-estimates; in the game a purchase is executed as min(planned, tank space)
    (`executePurchase`), which keeps real fuel ≥ the DP's estimate at every stop. Unreachable states stay at +∞ and are
    skipped. Final state: least stop time, ties → most fuel left. The refuelling plan assumes no nitro use (nitro doubles
    consumption); the engine replans after a nitro activation.
25. **Fuel-station detours.** The refuelling DP needs stations ON the route. If the route alone is infeasible, the planner
    inserts the cheapest detour (extra time) to an active station not yet visited in that lap, re-runs the DP and
    repeats; each station may be used once per lap. Station choice is a greedy insertion heuristic; purchase amounts and
    stops are optimal for the resulting route. If no insertion makes it feasible, the plan is reported infeasible.
26. **Race-wide planning.** Fuel planning covers the whole remaining race (current lap + remaining laps), not just one
    lap, so lap 1 never ends in a state from which lap 2 is impossible.
27. **Track fuel check.** A track passes if, for some preset, the full-race route plus station detours has a feasible
    refuelling plan from a full tank.
28. **Event priorities and expiry (§4.5).** Priorities 1–6 as in the PDF table. Automatic expiry/restore events
    (`ExpireEffect`) are scheduled at triggerTime + duration with priority 0, so a clear at time t happens before new
    events at the same t. Durations: oil 20 s, speed restriction 15 s, fuel-station closure 30 s, nitro booster 25 s;
    road blockage uses the duration given (0 = until cleared); shortcut toggle has no expiry (until reversed).
29. **Overlapping events.** Road closures and fuel-station closures are COUNTED (each expiry removes one); a shortcut
    toggle keeps its own closed/open flag so re-opening a shortcut never clears a separate road blockage. Oil spills and
    speed restrictions are separate EdgeEffects keyed by event id; expiry removes only its own effect. A nitro booster
    spawn records its event id; collection or a newer booster makes the old expiry a no-op.
30. **Event validation.** Applied at trigger time against the current state: target must exist; ShortcutToggle needs a
    shortcut edge; FuelStationToggle a fuel-station vertex; NitroBooster an INACTIVE nitro-pickup vertex. Invalid events
    are logged as rejected, change nothing and schedule no expiry.
31. **Lazy cancellation trade-off.** cancel() is O(1) (flag by event id); the entry stays in the heap until it reaches the
    top, so the heap may temporarily hold dead entries (extra memory, and pops counted in Experiment 4). Simpler than an
    indexed heap with decrease/delete-key and keeps ordering deterministic.
32. **Batch then replan.** `EventSystem::processDue(now)` applies every live event with time ≤ now in heap order and
    returns one `graphChanged` flag; the race engine recalculates routes once per batch.
33. **Route-enumeration work bound.** Found in M5: maxRoutes and maxEdges alone do not bound the work when few routes
    exist. `enumerateRoutes` also stops after maxStates = 200 000 partial paths (sets `truncated`).
34. **Fuel-station detour bound.** At most (#active stations × #laps in the original route) detours are inserted, so the
    planner always terminates; beyond that the plan is reported infeasible.
35. **Track generator.** Kruskal (not Prim) for the MST backbone. Candidate roads = 4 nearest neighbours. Pruning
    rules P1–P6 are documented at the top of `TrackGenerator.cpp`. Backtracking budget 200 000 nodes per attempt,
    up to 20 attempts. Obstacles = hazard roads with difficulty 4 placed off critical roads (a road is critical if
    removing it stops either endpoint reaching the other in the directed graph). Every log line records an attempt
    and the reason it was rejected, e.g. seed 4 / k=2: "Kruskal gave a spanning forest of 3 trees"; seed 5 / k=2:
    "validator: no feasible fuel plan for a full race".
36. **Simulation.** Fixed step dt = 0.05 s; events first (one route recalculation per batch), then cars in racer-id
    order. A car's progress along an edge per step = dt × speedFactor / effectiveTime(e), recomputed every step, so oil,
    speed limits and nitro act immediately. Fuel is burned in proportion to progress (× 2 while nitro is active). Leftover
    time in the step in which a car reaches a vertex is not carried over (same for every car; deterministic).
37. **Replanning happens at vertices.** A car already on a road when it closes finishes that road; replanning happens
    when it reaches the next vertex. Any applied event marks every racing/waiting car for replanning.
38. **Recovery policy (identical for all racers).** No route to the next checkpoint → WAIT at the current vertex; the
    clock keeps running; replan on every graph change; DNF if still unfinished at the time limit (600 s). Not enough
    fuel for the next road → replan with fuel-station detours from here; if impossible, WAIT when some station is
    temporarily closed (it may reopen), otherwise DNF immediately (§4.2 rule 6).
39. **Refuelling rule (identical for all racers).** At an active station: buy what the refuelling DP planned there; in
    addition, if fuel < 25 % (the opponents' threshold rule) or fuel < what is needed to reach the next station on the
    route, buy the maximum (40, capped by tank space). Any purchase costs the fixed 3 s stop. If a replan happens while
    the car stands at a station and the new plan buys there, it buys immediately.
40. **Nitro rule.** Opponents and the scripted CLI player activate nitro when a charge is available, the next road takes
    ≥ 4 s and fuel ≥ 25 % reserve + 2 × the road's fuel. Nitro disengages automatically if fuel is too low for the
    doubled consumption. After any nitro activation the racer's fuel plan is refreshed at the next vertex. In the GUI the
    human uses N. Nitro pickups are collected when a car passes an active pickup and has a free slot; collected pickups
    stay inactive until a NitroBooster event respawns them.
41. **Opponents (§4.4).** Opp 1: main route = Balanced race route computed once on the unmodified circuit; on a closure,
    each blocked road is replaced by the shortest Balanced path between its two route vertices (documented fixed detour);
    if none exists it waits. Opp 2: Balanced route with every open, legal designated shortcut spliced in (a splice may
    not skip a checkpoint or the Finish; one-way shortcuts only forwards); recomputed on every change, so it falls back
    automatically when a shortcut closes. Opp 3: DistanceOnly route, recomputed on every change. All: refuelling and
    nitro rules above; station detours added by the shared fuel planner.
42. **Fuel-station detour placement (refined in M6).** The planner finds the first road that cannot be driven even when
    filling up at every station before it, and inserts the cheapest detour to a station at or before that point,
    accepted only if the car can actually reach that station. Detours next to an existing visit of the same station
    (route positions i−1..i+2) are not allowed (they would only game the 40-unit limit). Plans use the CURRENT state, so
    a temporarily closed station is treated as unavailable; when it reopens, the event triggers a fresh plan.
43. **Results.** Finished racers ranked by finish time, exact ties by lower id; unfinished racers by laps, checkpoints,
    earlier time of last progress, then id. Points are awarded by final rank to all racers (including unfinished, as
    decided in #11). No bonus points. Championship event seeds: 1001, 1002, 1003 for races 1–3.
44. **CLI.** `racing_cli` runs the headless 3-race championship (scripted player = Balanced preset + shared nitro rule).
    `racing_cli --explore` prints the Act 1–4 demos. The playable game is the raylib GUI (M8); both use the same RaceEngine.

## M7/M8 (championship ranking, GUI)
- Best-fastest-lap tie-break: a racer with no completed lap (bestFastestLap = 0) ranks below any racer with a lap time.
- GUI: racer 0 ("Player") is the human; opponents are the same deterministic strategies as the CLI. Race events use the
  same seeds as the CLI championship (1000 + circuit), so a GUI championship differs from the CLI one only through the
  player's own decisions (preset / nitro / refuel).
- GUI simulation runs 4 engine steps (dt = 0.05 s) per 60 Hz frame by default (12x real time); +/- changes this. Speed
  only affects how fast we watch the race, never the results (fixed time step).
- Algorithm Lab knapsack uses the PDF §5.3 example (A 6/30, B 5/24, C 5/24, B = 10); sorts use the current championship
  table, or a deterministic 14-racer sample with ties (D toggles) because 4 racers is too small to watch.

## M10 (experiments)
- Build for experiments: Release with `-O2 -DNDEBUG` (CMake's default Release is -O3; overridden in CMakeLists.txt).
- Timed region = the algorithm call only, including the algorithm's own allocations (dist arrays, heap, DP table).
  Input generation, input copies, file I/O and correctness checks are excluded. 1 warm-up + 5 timed runs.
- Random graphs: jittered grid (cell 100 units, jitter +-30); sparse = grid neighbours (E ~ 2V), dense = + 6 local
  random roads per vertex (E ~ 8V). distance = straight line x U(1,1.5), so the A* heuristic stays admissible.
- "Duplicate-heavy" championship records repeat points/wins/positions/lap heavily; racer ids stay unique (the total
  order requires it), so duplicates exist on every key except the final tie-break.
