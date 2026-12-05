// RaceEvents.h - the deterministic event script of a race (same seed -> same events).
#pragma once
#include "core/Graph.h"
#include "game/EventSystem.h"

namespace racing {

// Schedules a fixed mix of events at seeded random times/targets:
// 2 road blocks (30 s), 1 shortcut close (40 s) + re-open (90 s), 2 oil spills, 1 speed
// restriction, 1 fuel-station closure, 1 nitro booster. Targets are chosen from the circuit
// (closures avoid shortcuts so the shortcut toggle stays meaningful). O(V+E).
void scheduleRaceEvents(EventSystem& es, const Graph& g, unsigned seed);

} // namespace racing
