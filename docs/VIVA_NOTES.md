# Viva notes — Smart Racing Championship

For each algorithm: what it does (3 lines), complexity, where it runs, and 5 likely questions with short answers.
Notation: V vertices, E edges, m items, B budget, C tank states, n records, k top-k size.

**30-second project pitch.** A racing game on a road graph. Four cars race 2 laps through 10 ordered checkpoints
on 3 circuits. Every decision is an algorithm: routes come from Dijkstra/A*, nitro pickups from a knapsack DP,
refuelling from a DP, events from a heap, rankings from three hand-written sorts. One implementation of each
algorithm is shared by the game, the GUI Algorithm Lab, 139 tests and 5 experiments. Everything is deterministic.

---

## Supporting data structure: binary min-heap (`algo/MinHeap.h`)
- Array-based complete binary tree; children of i are 2i+1 and 2i+2; parent ≤ children, so the root is the minimum.
- push = append + sift-up; pop = move last to root + sift-down. `siftDown` is shared with heap sort.
- Template with a comparator; counts comparisons, swaps, pushes, pops.

**Complexity:** push/pop O(log n), top O(1), space O(n).
**Used in:** Dijkstra and A* frontier, the EventQueue, top-k, heap sort.

1. *Why is a heap not an "algorithm" in the checklist sense?* — It's a data structure that supports algorithms; the report lists it separately.
2. *Why O(log n)?* — A complete binary tree with n nodes has height ⌊log₂ n⌋; sift-up/down move one level per step.
3. *How do you do decrease-key?* — I don't: lazy decrease-key pushes a new entry and skips stale ones when popped.
4. *Why is heapify O(n) and not O(n log n)?* — Most nodes are near the bottom; the sum of their heights is O(n).
5. *Is your heap stable?* — No, so ties are broken in the key itself (e.g. vertex id, insertion sequence).

## Supporting data structure: union–find (`algo/UnionFind.cpp`)
- Each set is a tree; `find` follows parent pointers to the root.
- **Path compression** points every visited node straight to the root; **union by rank** hangs the shorter tree under the taller.
- Used to test "are u and v already connected?" in Kruskal.

**Complexity:** amortised O(α(n)) per operation (α ≤ 4 in practice).
1. *What does α mean?* — The inverse Ackermann function; it grows so slowly it is effectively constant.
2. *What if you dropped both optimisations?* — Trees can become chains: O(n) per find.
3. *Why rank, not size?* — Either works; rank is an upper bound on height and is easy to maintain.
4. *How does it detect a cycle?* — If find(u) == find(v), adding edge (u,v) would close a cycle.
5. *Other use in the project?* — Experiment 1 uses it as an independent check of the DFS component count.

---

## 1. BFS (`algo/BFS.cpp`)
- Explores the graph layer by layer from the source using a FIFO queue.
- The first time a vertex is discovered gives its minimum number of edges from the source; parents give the path.
- Skips blocked edges, so it works directly on the dynamic graph.

**Complexity:** O(V + E) time, O(V) space.
**Used in:** TrackValidator (every lap leg reachable), compareRoutes (fewest-roads candidate), TrackGenerator (hop distances), Explorer, Lab.
1. *Does BFS find the shortest route?* — Only the one with the fewest roads. It ignores distance, time and cost; the PDF §5.1 example is a test.
2. *Why is the first discovery the shortest?* — The queue processes vertices in non-decreasing distance order.
3. *What happens if the target is unreachable?* — dist stays −1; we return "not found" and never loop.
4. *Why O(V + E)?* — Each vertex is enqueued once, and each adjacency entry is examined once (undirected: twice per edge).
5. *How do you show the experiment confirms it?* — Time per (V+E) stays roughly flat from 3 000 to 1.7 M; edges examined = exactly 2E.

## 2. DFS (`algo/DFS.cpp`)
- Goes as deep as possible before backtracking; iterative with an explicit stack (no recursion-depth limit).
- Uses: traversal order, cycle detection (white/grey/black), connected components, dead-end analysis, bounded route enumeration.
- Dead end = a non-mandatory vertex from which, after entering by some road, Finish can't be reached without reversing.

**Complexity:** traversal/cycles/components O(V + E); dead ends O(E·(V+E)); enumeration bounded by maxStates = 200 000.
**Used in:** TrackValidator, alternativeRoutes in compareRoutes, Explorer, Lab.
1. *How do you detect a cycle in an undirected graph?* — An edge to a grey (in-progress) vertex, except the edge we arrived by.
2. *Why iterative?* — Recursion on 200 000 vertices could overflow the call stack.
3. *Why is route enumeration bounded?* — The number of simple paths can be exponential; we cap routes, path length and total work.
4. *Components in a graph with one-way roads?* — We use the undirected view; directed reachability is checked separately by BFS.
5. *BFS vs DFS — when would you pick DFS?* — When you need structure (cycles, components, backtracking), not shortest hops.

## 3. Dijkstra (`algo/ShortestPath.cpp`)
- Repeatedly expands the unexpanded vertex with the smallest known cost, then relaxes its outgoing roads.
- Uses the hand-written MinHeap with lazy decrease-key; stale entries are skipped when popped.
- Costs come from the single `edgeCost` function, so the cost displayed is the cost minimised.

**Complexity:** O((V + E) log V) time; heap holds O(E) entries.
**Used in:** every car's route (RaceEngine → planRaceRoute → shortestLeg), opponent 1 detours, resource planner detour costs.
1. *Why must costs be non-negative?* — A popped vertex is final only if no later edge can reduce its cost; a negative edge breaks that.
2. *How do you guarantee non-negative costs?* — All weights ≥ 0 and every normalised term is in [0, 1].
3. *What is a stale entry?* — An older heap entry for a vertex whose cost has since improved; skipped if key > best or the vertex is closed.
4. *Equal-cost paths?* — Ties pop by lower vertex id, so the route is deterministic (tested).
5. *What happens when a road is blocked mid-race?* — The event marks cars for replanning; at the next vertex Dijkstra reruns on the updated graph.

## 4. A* (`algo/ShortestPath.cpp`, same loop)
- Like Dijkstra but orders the heap by f = g + h, where h estimates the remaining cost.
- h(v) = r × straight-line distance to the target; r = smallest cost per unit of straight-line length over open roads.
- Consistent heuristic, so closed vertices are never reopened and the result equals Dijkstra's.

**Complexity:** worst case same as Dijkstra; Experiment 2 shows 16–84 % of Dijkstra's expansions.
**Used in:** shortestLeg with SearchAlgo::AStar, Explorer, Lab, Experiment 2 (cost equal to Dijkstra on all 5 172 query–preset pairs).
1. *Admissible vs consistent?* — Admissible: never overestimates. Consistent: h(u) ≤ cost(u,v) + h(v). Consistent implies admissible.
2. *Why is your h consistent?* — h(u) − h(v) ≤ r·|uv| ≤ cost(u,v), by the triangle inequality and the definition of r.
3. *Why can road distance not be shorter than the straight line?* — Otherwise r·straightLine could overestimate; the validator rejects such edges.
4. *When does A* give no benefit?* — If h ≈ 0 (e.g. Safety preset, where cost is mostly difficulty) or the target is right next to the source.
5. *Can A* expand more than Dijkstra?* — Not with a consistent h (apart from ties); measured: 0 cases out of 5 172.

## 5a. 0/1 knapsack DP (`algo/Knapsack.cpp`)
- dp[i][b] = best benefit using the first i items within budget b; each item is either skipped or taken once.
- Fills an (m+1) × (B+1) table, then walks back to find which items were taken.
- In the game: items = nitro pickups, cost = detour time (tenths of a second), benefit = time a nitro saves, B = preset's detour budget.

**Complexity:** O(m·B) time and space (pseudo-polynomial).
**Used in:** RaceEngine → planResources → knapsack01; Lab (table animation); Experiment 3.
1. *Recurrence?* — dp[i][b] = max(dp[i−1][b], dp[i−1][b−cᵢ] + vᵢ if cᵢ ≤ b).
2. *Why "pseudo-polynomial"?* — Polynomial in the value of B, not in the number of bits needed to write B.
3. *How do you verify it?* — Brute force over all 2^m subsets for m ≤ 20: equal on every instance.
4. *What about nitro capacity and fuel?* — Checked afterwards; pickups are dropped until the whole plan is feasible (a documented limitation).
5. *Why keep the whole table?* — For reconstruction and for the Lab visualisation; a 1-D array would suffice for the value only.

## 5b. Refuelling DP (`algo/RefuelDP.cpp`)
- dp[j][f] = minimum total stop time arriving at stop j with f fuel (in tenths).
- At a station, try every purchase 0..min(C−f, 40 units); pay 3 s if buying anything; move on if fuel ≥ the next road's need.
- Consumption is rounded up and current fuel rounded down, so the plan never under-estimates.

**Complexity:** O(m · C · 400) ≤ O(m·C²) time, O(m·C) space (C = 1000).
**Used in:** planResources for every car; track validator fuel feasibility.
1. *What is the state, and why is it enough?* — (stop, fuel): the future depends only on where you are and how much fuel you hold.
2. *Why tenths of a unit?* — Fuel costs have one decimal; one more decimal would make the DP 10× bigger.
3. *What if no station is on the route?* — The planner inserts the cheapest detour to a station (greedy) and reruns the DP.
4. *Tie-break?* — Least stop time, then the most fuel left.
5. *Infeasible plan?* — Reported as infeasible; the recovery policy (wait or DNF) applies, the game never freezes.

## 6. Greedy (`algo/Knapsack.cpp`)
- Takes zero-cost items first, then sorts the rest by benefit/cost (merge sort) and takes each one that still fits.
- Ratios compared exactly as vₐ·c_b vs v_b·cₐ; ties by lower id.
- Fast, but not optimal for 0/1 knapsack.

**Complexity:** O(m log m).
**Used in:** planResources(useGreedy = true) for comparison; Lab; Experiment 3.
1. *Counter-example?* — PDF: A 6/30, B 5/24, C 5/24, B = 10 → greedy takes A (30), DP takes B + C (48).
2. *Your own two cases?* — (c1 v2, c10 v15, B = 10): 2 vs 15; (5/10, 4/7, 4/7, 2/3, B = 8): 13 vs 14.
3. *When is greedy optimal?* — Fractional knapsack; also in our game, because all nitro pickups have equal benefit.
4. *How bad is it in practice?* — Experiment 3: within 0.3 % of optimal on random instances; up to 87 % worse on adversarial ones.
5. *Why compare by cross-multiplication?* — It avoids floating-point rounding in ratio ties.

## 7. Backtracking (`algo/TrackGenerator.cpp`)
- Places Finish, Start, 10 ordered checkpoints, fuel stations, nitro pickups and hazard roads one slot at a time.
- At each slot, tries candidates in a fixed order and skips any that break a rule (pruning); undoes and tries the next on failure.
- The finished track goes through the same validator as the hand-made circuits; rejections are logged with a reason.

**Complexity:** exponential worst case; pruning plus a 200 000-node budget keep it small (348 nodes for seed 5).
**Used in:** generateTrack (Advanced Challenge 1), `racing_cli --explore`.
1. *What are your pruning rules?* — Station spacing, checkpoint spacing, max degree, hazards never on critical roads, reachability from the previous placement, node budget.
2. *Difference from brute force?* — Pruning cuts off whole subtrees as soon as a partial assignment breaks a rule.
3. *Show a rejected candidate.* — Seed 5, attempt 1: "validator: no feasible fuel plan for a full race"; seed 4 (k = 2): "spanning forest of 3 trees".
4. *Deterministic?* — Yes: seeded RNG and fixed candidate order (tested).
5. *Why are hazards not placed on bridges?* — Blocking a bridge would disconnect the track, so no route could exist.

## 8. Kruskal (`algo/Kruskal.cpp`)
- Sorts candidate roads by length (hand merge sort) and adds each road that joins two different trees (union–find).
- Produces a minimum spanning tree: the cheapest set of roads connecting all junctions.
- A disconnected candidate graph gives a spanning forest, which is reported and rejected.

**Complexity:** O(E log E) sort + O(E·α(V)) union–find.
**Used in:** generateTrack (the MST backbone).
1. *Why is it correct?* — Cut property: the lightest edge crossing any cut is in some MST.
2. *Why Kruskal, not Prim?* — The candidate graph is sparse and edge-list based; union–find also detects a forest directly.
3. *MST for a race track — isn't a tree bad (no laps)?* — Yes, so extra edges and shortcuts are added afterwards for cycles.
4. *Ties?* — Broken by edge id, so the tree is deterministic.
5. *How is it verified?* — Against a brute-force MST on small random graphs.

## 9. Event priority queue (`game/EventQueue.cpp`, `game/EventSystem.cpp`)
- A MinHeap of events keyed by (triggerTime, priority, insertionSeq): a strict total order, so ties are deterministic.
- Temporary events schedule their own expiry; cancellation is lazy (flag, skip when popped); targets are validated.
- All events due at the same time are applied, then routes are recomputed once.

**Complexity:** schedule/pop O(log n); cancel O(1).
**Used in:** RaceEngine::step → EventSystem::processDue (every simulation step); Experiment 4.
1. *Why insertion sequence in the key?* — Equal time and priority would otherwise pop in an arbitrary heap order.
2. *Trade-off of lazy cancellation?* — O(1) cancel, but dead entries stay in the heap until popped (extra memory and pops).
3. *Two oil spills on one road, one expires?* — Each effect is stored by event id; only that one is removed and the rest are recomputed.
4. *Event on a missing road?* — Validated at trigger time; logged as rejected and ignored.
5. *Why recompute routes once per batch?* — Same result, far less work, and no half-updated state.

## 10. Merge sort (`algo/MergeSort.h`)
- Splits in half, sorts each half recursively, merges with one shared buffer.
- Stable: on a tie the left element is taken first.
- Primary championship ranking and race result order.

**Complexity:** O(n log n) always, O(n) extra space.
**Used in:** Championship::standings, RaceEngine::results, greedy ratio order, Kruskal edge order, Dashboard.
1. *Why the primary method?* — Guaranteed n log n, stable, and fewest comparisons in Experiment 5 (≈ 0.9 n log n).
2. *Why only ≈ 0.5 n log n comparisons on sorted input?* — Each merge stops comparing once one half runs out.
3. *Downside?* — O(n) extra memory.
4. *Does stability matter here?* — Not for the ranking (the comparator is a total order), but it's used for ratio ties in greedy.
5. *Recursion depth?* — O(log n).

## 11. Quick sort (`algo/QuickSort.h`)
- Picks a pivot (median of three, or the ninther for ranges > 40), then partitions three ways: < | = | >.
- Recurses on the smaller part and loops on the larger, so the stack depth is O(log n).
- Not stable — irrelevant because the comparator is a total order.

**Complexity:** O(n log n) average, O(n²) worst, O(log n) stack.
**Used in:** Championship::sortStandings (Dashboard choice), Lab, Experiment 5.
1. *Why three-way partitioning?* — Duplicate keys finish in one pass instead of being re-sorted.
2. *What went wrong with median-of-three?* — On sorted input, the 3-way partition scrambled the right part, and median-of-three then chose bad pivots: ~480·n comparisons at n = 200 000. A test caught it.
3. *Why does the ninther fix it?* — It samples 9 spread-out elements, so the pivot is close to the true median far more reliably: ~27·n comparisons.
4. *Can it still hit O(n²)?* — Yes, for adversarially built inputs; for every distribution we tested it's measured n log n.
5. *Why more comparisons than merge sort but similar time?* — It moves less data and works in place (better cache use).

## 12. Heap sort (`algo/HeapSort.h`)
- Builds a max-heap in place (MinHeap's `siftDown` with the comparator reversed).
- Repeatedly swaps the root (largest) to the end of the array and sifts down the rest.
- In place, guaranteed n log n, not stable.

**Complexity:** O(n log n) time, O(1) extra space.
**Used in:** Championship::sortStandings (Dashboard choice), Lab, Experiment 5.
1. *Why reverse the comparator?* — A max-heap puts the element that belongs last at the root.
2. *Why is it slowest in practice?* — The most comparisons (≈ 1.85 n log n) and sift-down jumps around memory (poor cache use).
3. *Advantage over merge sort?* — O(1) extra space and a guaranteed worst case.
4. *Why one shared siftDown?* — One implementation, used by both the heap and heap sort.
5. *Is it stable?* — No — long-distance swaps reorder equal keys.

## Top-k (`algo/TopK.h`)
- Keeps the best k records seen so far in a heap whose root is the WORST of them.
- A new record enters only if it beats the root (pop + push); finally pop all and reverse.
- Same comparator as the sorts; asserted equal to the first k of a full sort.

**Complexity:** O(n log k) time, O(k) space.
**Used in:** Championship::topKStandings (Dashboard leaders, Advanced Challenge 3), Experiment 5.
1. *Why is the root the worst, not the best?* — We need to know, in O(1), which kept record to evict.
2. *When is top-k faster than sorting?* — k ≪ n: ~3 ms vs 244 ms at n = 10⁶ for k ≤ 1 000.
3. *When is it slower?* — k ≈ n: O(n log k) → O(n log n) with bigger constants (509 ms vs 244 ms).
4. *Alternative?* — Heapify all n in O(n) and pop k times: O(n + k log n).
5. *Tie-breaking?* — Same total-order comparator, ending in racer id, so the result is unique.

---

## The championship comparator (`game/Championship.cpp : championshipLess`)
Higher points → more wins → lower sum of positions → lower best lap (no lap = worst) → lower racer id.
*Why does it matter?* It is a **strict total order** (ids differ), so merge, quick and heap sort and top-k must all
give the identical ranking; the Dashboard and the tests check this.

## General questions
1. *How do you prove the GUI Lab uses the same code?* — The algorithms take an optional StepCallback; the Lab records steps from the real function and replays them. There is no demo copy.
2. *How is the game deterministic?* — Fixed seeds, fixed time step (0.05 s), cars updated in id order, explicit tie-breaks everywhere; a test runs a race twice and compares.
3. *What happens if no route exists?* — The car waits (the clock runs) and replans on every graph change; DNF at 600 s. With no fuel and no reachable station: DNF.
4. *How is the cost normalised?* — Each term is divided by that attribute's maximum on the circuit, so each is in [0, 1]; difficulty → (r − 1)/4; obstacle 0/1.
5. *Limitation of a single weighted cost?* — Only routes on the convex hull of the trade-off curve can ever be chosen; no hard limits; units are mixed through the normalisation choice.
6. *How were experiments made fair?* — Same inputs, same machine, -O2, 1 warm-up + 5 runs, only the algorithm call timed, correctness checked outside the timer.
7. *How many tests, and what did they find?* — 139, all passing (also under ASan/UBSan); about 15 real defects across the milestones, including the quick-sort slowdown.
