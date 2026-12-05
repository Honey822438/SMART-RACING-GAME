// MinHeap.h - hand-written binary min-heap (supporting data structure, checklist #9).
// Stored in a vector: children of i are 2i+1 and 2i+2, parent is (i-1)/2.
// `Less(a,b)` = "a has higher priority than b". Used by Dijkstra, A*, the event queue,
// top-k and (via siftDown) heap sort. Counts comparisons and swaps.
//   push O(log n), pop O(log n), top O(1), size O(1).
#pragma once
#include "algo/Counters.h"
#include <cstddef>
#include <utility>
#include <vector>

namespace racing {

// Moves a[i] down until both children are not "less" than it, within a[0..n).
// Shared by MinHeap::pop and heap sort so there is ONE sift-down implementation. O(log n).
template <typename T, typename Less>
void siftDown(std::vector<T>& a, size_t i, size_t n, const Less& less, Counters* c,
              const StepCallback* onStep = nullptr) {   // onStep: optional Lab trace
    while (true) {
        size_t left = 2 * i + 1, right = left + 1, best = i;
        if (left < n) {
            if (c) c->comparisons++;
            if (onStep && *onStep) (*onStep)({StepKind::Examine, static_cast<int>(left), static_cast<int>(best), 0});
            if (less(a[left], a[best])) best = left;
        }
        if (right < n) {
            if (c) c->comparisons++;
            if (onStep && *onStep) (*onStep)({StepKind::Examine, static_cast<int>(right), static_cast<int>(best), 0});
            if (less(a[right], a[best])) best = right;
        }
        if (best == i) return;
        std::swap(a[i], a[best]);
        if (c) c->swaps++;
        if (onStep && *onStep) (*onStep)({StepKind::Swap, static_cast<int>(i), static_cast<int>(best), 0});
        i = best;
    }
}

// Moves a[i] up while it is "less" than its parent. O(log n).
template <typename T, typename Less>
void siftUp(std::vector<T>& a, size_t i, const Less& less, Counters* c) {
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (c) c->comparisons++;
        if (!less(a[i], a[parent])) return;
        std::swap(a[i], a[parent]);
        if (c) c->swaps++;
        i = parent;
    }
}

template <typename T, typename Less>
class MinHeap {
public:
    explicit MinHeap(Less less = Less(), Counters* counters = nullptr)
        : less_(less), counters_(counters) {}

    void push(const T& value) {                 // O(log n)
        data_.push_back(value);
        if (counters_) counters_->heapPushes++;
        siftUp(data_, data_.size() - 1, less_, counters_);
    }
    // Removes and returns the minimum. Precondition: !empty(). O(log n)
    T pop() {
        T result = data_[0];
        data_[0] = data_.back();
        data_.pop_back();
        if (counters_) counters_->heapPops++;
        if (!data_.empty()) siftDown(data_, 0, data_.size(), less_, counters_);
        return result;
    }
    const T& top() const { return data_[0]; }   // O(1), precondition: !empty()
    size_t size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }
    void clear() { data_.clear(); }
    void reserve(size_t n) { data_.reserve(n); }

private:
    std::vector<T> data_;
    Less less_;
    Counters* counters_;
};

} // namespace racing
