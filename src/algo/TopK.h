// TopK.h - top-k retrieval with a size-k heap (checklist #9, PDF §5.5).
// Keep the k best seen so far in a heap whose ROOT is the WORST of them (comparator reversed).
// A new element enters only if it beats that root. Finally pop everything (worst first)
// and reverse. Time O(n log k), extra space O(k). Uses the hand-written MinHeap.
#pragma once
#include "algo/MinHeap.h"
#include <vector>

namespace racing {

// Adapter: "a has higher heap priority than b" == "a ranks WORSE than b".
template <typename T, typename Less>
struct WorseFirst {
    const Less* less;
    bool operator()(const T& a, const T& b) const { return (*less)(b, a); }
};

// Returns the k best elements of `a` in ranking order (same as the first k of a full sort).
template <typename T, typename Less>
std::vector<T> topK(const std::vector<T>& a, size_t k, const Less& less, Counters* c = nullptr) {
    if (k > a.size()) k = a.size();
    std::vector<T> out;
    if (k == 0) return out;
    MinHeap<T, WorseFirst<T, Less>> heap(WorseFirst<T, Less>{&less}, c);
    heap.reserve(k);
    for (const T& x : a) {
        if (heap.size() < k) { heap.push(x); continue; }
        if (c) c->comparisons++;
        if (less(x, heap.top())) { heap.pop(); heap.push(x); }   // x beats the worst kept
    }
    out.reserve(k);
    while (!heap.empty()) out.push_back(heap.pop());              // worst ... best
    for (size_t i = 0, j = out.size() - 1; i < j; ++i, --j) std::swap(out[i], out[j]);
    return out;
}

} // namespace racing
