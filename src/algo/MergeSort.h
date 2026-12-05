// MergeSort.h - hand-written top-down merge sort (checklist #10).
// Stable: on equal keys the element from the LEFT half is taken first.
// Time O(n log n) in all cases, extra space O(n) (one shared buffer).
// Used by greedy knapsack (ratio order), Kruskal (edge order) and championship ranking.
#pragma once
#include "algo/Counters.h"
#include <vector>

namespace racing {

// Merges sorted a[lo..mid) and a[mid..hi) via buffer. O(hi-lo).
template <typename T, typename Less>
void mergeRanges(std::vector<T>& a, std::vector<T>& buffer, size_t lo, size_t mid, size_t hi,
                 const Less& less, Counters* c, const StepCallback& onStep) {
    size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (c) c->comparisons++;
        if (onStep) onStep({StepKind::Examine, static_cast<int>(i), static_cast<int>(j), 0});
        // Take from the right only if strictly less -> equal elements keep their order (stable).
        if (less(a[j], a[i])) buffer[k++] = a[j++];
        else                  buffer[k++] = a[i++];
        if (c) c->swaps++;
    }
    while (i < mid) { buffer[k++] = a[i++]; if (c) c->swaps++; }
    while (j < hi)  { buffer[k++] = a[j++]; if (c) c->swaps++; }
    for (size_t x = lo; x < hi; ++x) {
        a[x] = buffer[x];
        if (onStep) onStep({StepKind::Swap, static_cast<int>(x), static_cast<int>(x), 0});   // write back
    }
}

// Recursively sorts a[lo..hi). Recursion depth O(log n).
template <typename T, typename Less>
void mergeSortRange(std::vector<T>& a, std::vector<T>& buffer, size_t lo, size_t hi,
                    const Less& less, Counters* c, const StepCallback& onStep) {
    if (hi - lo < 2) return;
    size_t mid = lo + (hi - lo) / 2;
    mergeSortRange(a, buffer, lo, mid, less, c, onStep);
    mergeSortRange(a, buffer, mid, hi, less, c, onStep);
    mergeRanges(a, buffer, lo, mid, hi, less, c, onStep);
}

// Sorts the whole vector with comparator less. Counts comparisons and element moves.
template <typename T, typename Less>
void mergeSort(std::vector<T>& a, const Less& less, Counters* c = nullptr,
               const StepCallback& onStep = nullptr) {   // onStep: optional Lab trace
    if (a.size() < 2) return;
    std::vector<T> buffer(a.size(), a[0]);
    mergeSortRange(a, buffer, 0, a.size(), less, c, onStep);
}

} // namespace racing
