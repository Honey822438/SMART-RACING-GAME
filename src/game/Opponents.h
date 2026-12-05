// Opponents.h - deterministic route rules for the computer opponents (PDF §4.4).
// Opponent 1 (FixedRoute):     fixed main route (Balanced, computed once on the unmodified
//                              circuit); on a closure, a fixed detour (shortest Balanced path
//                              around the blocked road, rejoining the main route); else wait.
// Opponent 2 (ShortcutLover):  main route + every designated shortcut that is open, legal
//                              (direction) and skips no checkpoint; falls back automatically
//                              when a shortcut closes.
// Opponent 3 (ShortestDistance): minimum total distance (DistanceOnly preset), recomputed.
#pragma once
#include "algo/RoutePlanner.h"
#include "core/Graph.h"
#include <vector>

namespace racing {

// Replaces route segments by open shortcut edges where legal: the segment must run from one
// shortcut endpoint to the other, contain no checkpoint/Finish strictly inside, and a one-way
// shortcut must be used forwards. Repeats until no change. O(S * L^2) for S shortcuts.
void spliceShortcuts(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges);

// Opponent 1 detour: for every blocked edge in edges[from..], replace it by the shortest
// Balanced path between its two route vertices. Returns false if some blocked edge has no
// detour (caller then waits). O(B * (V+E) log V).
bool detourAroundBlocked(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges, size_t from);

} // namespace racing
