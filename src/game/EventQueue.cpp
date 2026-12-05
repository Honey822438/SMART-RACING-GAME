// EventQueue.cpp - min-heap of events with lazy cancellation.
#include "game/EventQueue.h"

namespace racing {

int eventPriority(EventType t) {
    switch (t) {
        case EventType::RoadBlock:         return 1;
        case EventType::ShortcutToggle:    return 2;
        case EventType::OilSpill:          return 3;
        case EventType::SpeedRestriction:  return 4;
        case EventType::FuelStationToggle: return 5;
        case EventType::NitroBooster:      return 6;
        case EventType::ExpireEffect:      return 0;
    }
    return 9;
}

EventQueue::EventQueue() : heap_(EventLess(), &counters) {}

int EventQueue::schedule(EventType type, double triggerTime, int target, double duration,
                         int sourceEventId, EventType sourceType) {
    Event e;
    e.eventId = nextId_++;
    e.type = type;
    e.triggerTime = triggerTime;
    e.priority = eventPriority(type);
    e.insertionSequence = nextSeq_++;
    e.targetEdgeOrVertex = target;
    e.duration = duration;
    e.sourceEventId = sourceEventId;
    e.sourceType = sourceType;
    cancelled_.push_back(false);
    heap_.push(e);
    return e.eventId;
}

bool EventQueue::cancel(int eventId) {
    if (eventId < 0 || eventId >= static_cast<int>(cancelled_.size()) || cancelled_[eventId]) return false;
    cancelled_[eventId] = true;      // stays in the heap; skipped when it reaches the top
    return true;
}

bool EventQueue::isCancelled(int eventId) const {
    return eventId >= 0 && eventId < static_cast<int>(cancelled_.size()) && cancelled_[eventId];
}

void EventQueue::dropCancelledTop() {
    while (!heap_.empty() && cancelled_[heap_.top().eventId]) heap_.pop();
}

bool EventQueue::hasPending() { dropCancelledTop(); return !heap_.empty(); }
double EventQueue::nextTime() { dropCancelledTop(); return heap_.top().triggerTime; }
bool EventQueue::hasDue(double now) { return hasPending() && heap_.top().triggerTime <= now; }

Event EventQueue::popNext() {
    dropCancelledTop();
    return heap_.pop();
}

} // namespace racing
