// HeapSort.h - hand-written in-place heap sort (checklist #12).
// Reuses the SAME siftDown as MinHeap (algo/MinHeap.h) with the comparator reversed, which
// turns it into a MAX-heap: the root is the element that must go LAST.
//   1) build heap bottom-up: O(n)   2) n-1 times: swap root to the end, sift down: O(n log n)
// Time O(n log n) all cases, extra space O(1). Not stable (total order makes that irrelevant).
#pragma once
#include "algo/MinHeap.h"
#include <utility>
#include <vector>

namespace racing {

template <typename T, typename Less>
void heapSort(std::vector<T>& a, const Less& less, Counters* c = nullptr,
              const StepCallback& onStep = nullptr) {   // onStep: optional Lab trace
    size_t n = a.size();
    if (n < 2) return;
    auto greater = [&less](const T& x, const T& y) { return less(y, x); };   // max-heap order
    for (size_t i = n / 2; i-- > 0;) siftDown(a, i, n, greater, c, &onStep);         // heapify O(n)
    for (size_t end = n - 1; end > 0; --end) {
        std::swap(a[0], a[end]);              // largest remaining goes to its final place
        if (c) c->swaps++;
        if (onStep) onStep({StepKind::Swap, 0, static_cast<int>(end), 0});
        siftDown(a, 0, end, greater, c, &onStep);      // restore heap on a[0..end)
    }
}

} // namespace racing
