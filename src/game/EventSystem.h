// EventSystem.h - applies race events to the graph (PDF §4.5).
// * All events due at the current time are applied in heap order, THEN the caller
//   recomputes routes once (processDue returns whether the graph changed).
// * Every temporary event automatically schedules its own expiry (clear/restore) event.
// * Overlapping effects: each oil spill / speed restriction is a separate EdgeEffect keyed
//   by its event id; expiry removes only that one (Graph recomputes from the rest).
//   Closures and station shut-downs are counted, so overlapping ones stack.
// * Targets are validated; invalid events are reported and ignored, never crash.
#pragma once
#include "core/Graph.h"
#include "game/EventQueue.h"
#include <string>
#include <vector>

namespace racing {

struct AppliedEvent {
    Event event;
    bool applied = false;     // false = rejected (invalid target/state)
    std::string message;
};

class EventSystem {
public:
    EventQueue queue;

    // Convenience wrappers (all validate at application time, not at scheduling time).
    int scheduleRoadBlock(double t, int edge, double duration);       // duration 0 = until cleared
    int scheduleShortcutToggle(double t, int edge);
    int scheduleOilSpill(double t, int edge, double duration = 20.0);
    int scheduleSpeedRestriction(double t, int edge, double duration = 15.0);
    int scheduleFuelStationToggle(double t, int vertex, double duration = 30.0);
    int scheduleNitroBooster(double t, int vertex, double duration = 25.0);

    // Applies every live event with triggerTime <= now, in (time, priority, sequence) order.
    // Sets graphChanged if any applied event changed routing-relevant state.
    std::vector<AppliedEvent> processDue(Graph& g, double now, bool& graphChanged);

    // Called by the race engine when a racer collects nitro at v (ends a booster spawn).
    void pickupCollected(Graph& g, int v);

private:
    AppliedEvent apply(Graph& g, const Event& e, bool& graphChanged);
    std::vector<bool> shortcutClosed_;   // per edge: closed by a ShortcutToggle
    std::vector<int> stationOffCount_;   // per vertex: active FuelStationToggle shut-downs
    std::vector<int> boosterSpawn_;      // per vertex: id of the booster event that spawned it, -1 none
    void ensureSize(const Graph& g);
};

const char* eventTypeName(EventType t);

} // namespace racing
