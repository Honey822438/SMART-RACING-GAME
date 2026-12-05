// EventQueue.h - race-event priority queue (PDF §4.5): the hand-written MinHeap keyed by
// (triggerTime, priority, insertionSequence). Lower priority number fires first at equal
// time; the insertion sequence makes every remaining tie deterministic.
// Cancellation is LAZY: cancel() only sets a flag; the event is discarded when it reaches
// the top. Trade-off: O(1) cancel and no heap search, but cancelled entries keep using
// memory until popped (heap may hold more than the live events).
#pragma once
#include "algo/Counters.h"
#include "algo/MinHeap.h"
#include "core/Types.h"
#include <vector>

namespace racing {

// Strict ordering on (triggerTime, priority, insertionSequence). O(1).
struct EventLess {
    bool operator()(const Event& a, const Event& b) const {
        if (a.triggerTime != b.triggerTime) return a.triggerTime < b.triggerTime;
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.insertionSequence < b.insertionSequence;
    }
};

// Fixed priority per event type (Table §4.5). Expiry events use priority 0 so a clear
// at time t is applied before new events at the same t (documented choice).
int eventPriority(EventType t);

class EventQueue {
public:
    EventQueue();
    // Creates and inserts an event; returns its id. O(log n).
    int schedule(EventType type, double triggerTime, int target, double duration,
                 int sourceEventId = -1, EventType sourceType = EventType::RoadBlock);
    // Lazy cancellation; false if the id is unknown or already cancelled. O(1).
    bool cancel(int eventId);
    bool isCancelled(int eventId) const;
    // Removes cancelled events from the top, then reports if a live event is due at <= now.
    bool hasDue(double now);
    // Pops the next live event (precondition: hasDue / hasPending). O(log n) amortised.
    Event popNext();
    bool hasPending();             // any live event left
    double nextTime();             // trigger time of the next live event (precondition hasPending)
    size_t heapSize() const { return heap_.size(); }   // includes not-yet-discarded cancelled ones
    Counters counters;             // heap pushes/pops/comparisons/swaps
private:
    void dropCancelledTop();
    MinHeap<Event, EventLess> heap_;
    std::vector<bool> cancelled_;  // indexed by event id
    int nextId_ = 0;
    long nextSeq_ = 0;
};

} // namespace racing
