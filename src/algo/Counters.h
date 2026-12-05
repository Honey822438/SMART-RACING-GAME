// Counters.h - operation counters and the optional step-trace hook shared by all algorithms.
// The Algorithm Lab passes a StepCallback to the SAME functions the game uses; the game
// passes nothing (an empty std::function costs one branch per step).
#pragma once
#include <functional>

namespace racing {

struct Counters {
    long long visited = 0;        // vertices discovered / marked
    long long edgesExamined = 0;  // adjacency entries looked at
    long long expanded = 0;       // vertices removed from the frontier and processed
    long long relaxed = 0;        // successful distance improvements
    long long heapPushes = 0;
    long long heapPops = 0;
    long long comparisons = 0;    // key comparisons (heaps, sorts)
    long long swaps = 0;          // element moves/swaps (heaps, sorts)
    long long states = 0;         // DP states / backtracking nodes / enumerated paths
};

// One visualisation step: what happened, at which vertex/edge (or item index), with a value.
// Sorts: Examine = compare indices (vertex, edge); Swap = indices (vertex, edge) exchanged/written.
enum class StepKind { Visit, Examine, Push, Pop, Relax, Skip, Found, Info, Swap };
struct Step {
    StepKind kind = StepKind::Info;
    int vertex = -1;
    int edge = -1;
    double value = 0;
};
using StepCallback = std::function<void(const Step&)>;

} // namespace racing
