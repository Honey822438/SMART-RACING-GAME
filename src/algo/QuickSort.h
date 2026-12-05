// QuickSort.h - hand-written quick sort (checklist #11).
// Pivot: median of three (first, middle, last); for ranges > 40 the "ninther" (median of three
// medians of three) - a plain median of three degraded to ~n^1.5 on sorted input (found by M9 tests).
// Partition: three-way (Dijkstra "Dutch national flag"): < pivot | == pivot | > pivot,
// so duplicate-heavy inputs stay fast (all equal keys are finished in one pass).
// Time O(n log n) average, O(n^2) worst; extra space O(log n) (recurse on the smaller part).
// Not stable - fine, because the championship comparator is a strict TOTAL order (ids differ).
#pragma once
#include "algo/Counters.h"
#include <utility>
#include <vector>

namespace racing {

// Returns the index (lo, mid or hi) holding the median of the three values. 2-3 comparisons.
template <typename T, typename Less>
size_t medianOfThree(const std::vector<T>& a, size_t lo, size_t mid, size_t hi,
                     const Less& less, Counters* c) {
    auto lt = [&](size_t x, size_t y) { if (c) c->comparisons++; return less(a[x], a[y]); };
    if (lt(lo, mid)) {                       // a[lo] < a[mid]
        if (lt(mid, hi)) return mid;         // lo < mid < hi
        return lt(lo, hi) ? hi : lo;         // mid is largest
    }
    if (lt(lo, hi)) return lo;               // mid <= lo < hi
    return lt(mid, hi) ? hi : mid;           // lo is largest
}

// Pivot index for a[lo..hi]: median of three for small ranges; for ranges > 40 the "ninther"
// (Tukey): median of the medians of three spread-out triples. The wider sample keeps the
// split balanced on sorted/reverse/patterned inputs, which the 3-way partition can scramble.
template <typename T, typename Less>
size_t choosePivot(const std::vector<T>& a, size_t lo, size_t hi, const Less& less, Counters* c) {
    size_t mid = lo + (hi - lo) / 2;
    if (hi - lo <= 40) return medianOfThree(a, lo, mid, hi, less, c);
    size_t d = (hi - lo) / 8;
    size_t m1 = medianOfThree(a, lo, lo + d, lo + 2 * d, less, c);
    size_t m2 = medianOfThree(a, mid - d, mid, mid + d, less, c);
    size_t m3 = medianOfThree(a, hi - 2 * d, hi - d, hi, less, c);
    return medianOfThree(a, m1, m2, m3, less, c);
}

// Sorts a[lo..hi] (inclusive). Loops on the larger part, recurses on the smaller one.
template <typename T, typename Less>
void quickSortRange(std::vector<T>& a, long lo, long hi, const Less& less, Counters* c,
                    const StepCallback& onStep) {
    while (lo < hi) {
        size_t p = choosePivot(a, lo, hi, less, c);
        T pivot = a[p];
        // Invariant: a[lo..lt) < pivot, a[lt..i) == pivot, a(gt..hi] > pivot.
        long lt = lo, i = lo, gt = hi;
        while (i <= gt) {
            if (c) c->comparisons++;
            if (onStep) onStep({StepKind::Examine, static_cast<int>(i), static_cast<int>(p), 0});
            if (less(a[i], pivot)) {
                if (onStep) onStep({StepKind::Swap, static_cast<int>(lt), static_cast<int>(i), 0});
                std::swap(a[lt++], a[i++]); if (c) c->swaps++; continue;
            }
            if (c) c->comparisons++;
            if (less(pivot, a[i])) {
                if (onStep) onStep({StepKind::Swap, static_cast<int>(i), static_cast<int>(gt), 0});
                std::swap(a[i], a[gt--]); if (c) c->swaps++; continue;
            }
            ++i;                              // equal to pivot
        }
        // Now a[lo..lt-1] < pivot, a[lt..gt] == pivot, a[gt+1..hi] > pivot.
        if (lt - lo < hi - gt) { quickSortRange(a, lo, lt - 1, less, c, onStep); lo = gt + 1; }
        else                   { quickSortRange(a, gt + 1, hi, less, c, onStep); hi = lt - 1; }
    }
}

// Sorts the whole vector with comparator less. Counts comparisons and swaps.
template <typename T, typename Less>
void quickSort(std::vector<T>& a, const Less& less, Counters* c = nullptr,
               const StepCallback& onStep = nullptr) {   // onStep: optional Lab trace
    if (a.size() < 2) return;
    quickSortRange(a, 0, static_cast<long>(a.size()) - 1, less, c, onStep);
}

} // namespace racing
