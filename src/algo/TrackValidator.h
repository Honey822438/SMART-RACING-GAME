// TrackValidator.h - "is this circuit playable?" (PDF §4.1, §5.4). Uses the real BFS/DFS
// implementations (same code as gameplay). Used for the hand-made circuits and, in M5,
// for every track candidate produced by the backtracking generator.
#pragma once
#include "core/Graph.h"
#include <string>
#include <vector>

namespace racing {

// Ordered legs of one lap: Start->CP1 (first lap), CP1->CP2 ... CPK->Finish, Finish->CP1 (next lap).
struct Leg { int from; int to; };
std::vector<Leg> lapLegs(const Graph& g);

// Number of complete start->finish route choices = product over legs of the number of
// simple routes per leg (each leg counted up to `cap`, product capped at `cap`).
int countRouteChoices(const Graph& g, int cap);

// True if, for some preset route over all laps, the refuelling DP finds a plan from a full tank.
bool hasFeasibleFuelPlan(const Graph& g);

// Structural checks (TrackLoader) + playability:
//  * every leg reachable in the DIRECTED graph (ordered checkpoints + lap return),
//  * at least one cycle (DFS), one connected component (DFS),
//  * at least one dead end (DFS dead-end analysis),
//  * at least 2 alternative start->finish routes,
//  * at least one feasible fuel plan for the whole race (refuelling DP, full tank at start).
// Returns problems; empty = playable. Cost dominated by dead-end analysis O(E(V+E)).
std::vector<std::string> validateTrackPlayable(const Graph& g);

} // namespace racing
