// M5 tests: event priority queue and event application (PDF §4.5, §9.1 events).
#include "TestFramework.h"
#include "core/TrackLoader.h"
#include "game/EventSystem.h"
#include <algorithm>
#include <random>
using namespace racing;

// Two-vertex graph: edge 0 normal, edge 1 shortcut; vertex 2 fuel, vertex 3 nitro (inactive).
static Graph small() {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(100, 0, VertexType::Finish);
    g.addVertex(50, 50, VertexType::FuelStation);
    g.addVertex(50, -50, VertexType::NitroPickup);
    g.addEdge(0, 1, 100, 10, 10, 2);
    g.addEdge(0, 1, 100, 8, 12, 5, true);
    g.setVertexActive(3, false);
    g.computeReferenceValues();
    return g;
}

TEST(events_order_time_priority_sequence) {
    EventQueue q;
    q.schedule(EventType::NitroBooster, 5, 0, 0);      // id0 prio 6
    q.schedule(EventType::RoadBlock, 5, 0, 0);         // id1 prio 1
    q.schedule(EventType::OilSpill, 2, 0, 0);          // id2 earlier time
    q.schedule(EventType::RoadBlock, 5, 0, 0);         // id3 prio 1, later sequence than id1
    q.schedule(EventType::ExpireEffect, 5, 0, 0);      // id4 prio 0 (expiry first at same time)
    std::vector<int> order;
    while (q.hasPending()) order.push_back(q.popNext().eventId);
    CHECK((order == std::vector<int>{2, 4, 1, 3, 0}));
}

TEST(events_random_order_matches_sorted_oracle) {
    std::mt19937 rng(5);
    EventQueue q;
    std::vector<Event> all;
    const EventType types[] = {EventType::RoadBlock, EventType::ShortcutToggle, EventType::OilSpill,
                               EventType::SpeedRestriction, EventType::FuelStationToggle, EventType::NitroBooster};
    for (int i = 0; i < 2000; ++i) {
        double t = static_cast<double>(rng() % 20);                      // many equal times
        EventType ty = types[rng() % 6];
        int id = q.schedule(ty, t, 0, 0);
        Event e; e.eventId = id; e.triggerTime = t; e.priority = eventPriority(ty); e.insertionSequence = id;
        all.push_back(e);
    }
    std::vector<bool> cancelled(all.size(), false);
    for (size_t i = 0; i < all.size(); i += 7) { CHECK(q.cancel(static_cast<int>(i))); cancelled[i] = true; }
    std::vector<Event> expected;
    for (size_t i = 0; i < all.size(); ++i) if (!cancelled[i]) expected.push_back(all[i]);
    std::sort(expected.begin(), expected.end(), EventLess());          // oracle (tests only)
    size_t k = 0;
    bool same = true;
    while (q.hasPending()) {
        Event e = q.popNext();
        same = same && k < expected.size() && e.eventId == expected[k].eventId;
        ++k;
    }
    CHECK(same && k == expected.size());
    CHECK(q.counters.heapPushes == 2000 && q.counters.heapPops == 2000);   // cancelled ones popped lazily too
}

TEST(events_lazy_cancellation) {
    EventQueue q;
    int a = q.schedule(EventType::RoadBlock, 1, 0, 0);
    int b = q.schedule(EventType::RoadBlock, 2, 0, 0);
    CHECK(q.cancel(a));
    CHECK(!q.cancel(a));                    // already cancelled
    CHECK(!q.cancel(99) && !q.cancel(-1));  // unknown ids
    CHECK(q.heapSize() == 2);               // still physically in the heap (lazy)
    CHECK(q.hasPending() && q.nextTime() == 2);
    CHECK(q.heapSize() == 1);               // discarded on reaching the top
    CHECK(q.popNext().eventId == b);
    CHECK(!q.hasPending());
}

TEST(events_simultaneous_applied_together) {
    Graph g = small();
    EventSystem es;
    es.scheduleOilSpill(10, 0);
    es.scheduleRoadBlock(10, 1, 5);
    es.scheduleSpeedRestriction(10, 0);
    bool changed = false;
    std::vector<AppliedEvent> log = es.processDue(g, 9.99, changed);
    CHECK(log.empty() && !changed);
    log = es.processDue(g, 10, changed);
    CHECK(log.size() == 3 && changed);
    CHECK(log[0].event.type == EventType::RoadBlock);       // priority 1 first
    CHECK(log[1].event.type == EventType::OilSpill);
    CHECK(log[2].event.type == EventType::SpeedRestriction);
    CHECK(g.edge(1).status == EdgeStatus::Blocked && g.edge(0).effects.size() == 2);
}

TEST(events_expiry_restores_state) {
    Graph g = small();
    EventSystem es;
    es.scheduleOilSpill(5, 0, 20);
    bool changed;
    es.processDue(g, 5, changed);
    CHECK(g.effectiveDifficulty(0) == 4);
    es.processDue(g, 24.9, changed);
    CHECK(g.effectiveDifficulty(0) == 4 && !changed);
    es.processDue(g, 25, changed);
    CHECK(g.effectiveDifficulty(0) == 2 && g.edge(0).status == EdgeStatus::Open && changed);
    es.scheduleRoadBlock(30, 0, 10);
    es.processDue(g, 30, changed);
    CHECK(!g.isOpen(0));
    es.processDue(g, 40, changed);
    CHECK(g.isOpen(0));
    CHECK(!es.queue.hasPending());
}

TEST(events_overlapping_effects_same_edge) {
    Graph g = small();
    EventSystem es;
    es.scheduleOilSpill(0, 0, 20);           // expires at 20
    es.scheduleSpeedRestriction(10, 0, 15);  // expires at 25
    bool changed;
    es.processDue(g, 10, changed);
    CHECK(g.edge(0).effects.size() == 2);
    CHECK(g.effectiveSpeedFactor(0) == 0.5 && g.effectiveDifficulty(0) == 4);
    es.processDue(g, 20, changed);           // oil gone, restriction must survive
    CHECK(g.edge(0).effects.size() == 1);
    CHECK(g.effectiveSpeedFactor(0) == 0.5 && g.effectiveDifficulty(0) == 2);
    es.processDue(g, 25, changed);
    CHECK(g.edge(0).effects.empty() && g.edge(0).status == EdgeStatus::Open);
}

TEST(events_overlapping_closures_and_shortcut_toggle) {
    Graph g = small();
    EventSystem es;
    es.scheduleRoadBlock(0, 1, 10);          // closes shortcut road until 10
    es.scheduleShortcutToggle(2, 1);         // toggles shortcut closed too
    es.scheduleRoadBlock(5, 1, 10);          // second closure until 15
    es.scheduleShortcutToggle(12, 1);        // re-opens the toggle's closure only
    bool changed;
    es.processDue(g, 10, changed);
    CHECK(!g.isOpen(1));                     // closure #2 + toggle still active
    es.processDue(g, 12, changed);
    CHECK(!g.isOpen(1));                     // toggle cleared, closure #2 remains
    es.processDue(g, 15, changed);
    CHECK(g.isOpen(1));
}

TEST(events_missing_or_invalid_targets_rejected) {
    Graph g = small();
    EventSystem es;
    es.scheduleRoadBlock(1, 99, 5);          // no such edge
    es.scheduleOilSpill(1, -1);
    es.scheduleShortcutToggle(1, 0);         // edge 0 is not a shortcut
    es.scheduleFuelStationToggle(1, 0);      // vertex 0 is not a station
    es.scheduleFuelStationToggle(1, 42);     // no such vertex
    es.scheduleNitroBooster(1, 2);           // vertex 2 is not a nitro pickup
    bool changed;
    std::vector<AppliedEvent> log = es.processDue(g, 1, changed);
    CHECK(log.size() == 6 && !changed);
    for (const AppliedEvent& a : log) { CHECK(!a.applied); CHECK(a.message.find("rejected") != std::string::npos); }
    CHECK(g.isOpen(0) && g.isOpen(1) && g.vertex(2).active);
    CHECK(!es.queue.hasPending());           // rejected events schedule no expiry
}

TEST(events_fuel_station_toggle_overlap) {
    Graph g = small();
    EventSystem es;
    es.scheduleFuelStationToggle(0, 2, 30);
    es.scheduleFuelStationToggle(10, 2, 30);
    bool changed;
    es.processDue(g, 10, changed);
    CHECK(!g.vertex(2).active);
    es.processDue(g, 30, changed);
    CHECK(!g.vertex(2).active);              // second shut-down still running
    es.processDue(g, 40, changed);
    CHECK(g.vertex(2).active);
}

TEST(events_nitro_booster_collect_and_expire) {
    Graph g = small();
    EventSystem es;
    es.scheduleNitroBooster(0, 3, 25);
    bool changed;
    es.processDue(g, 0, changed);
    CHECK(g.vertex(3).active);
    es.scheduleNitroBooster(1, 3, 25);       // invalid: already active
    std::vector<AppliedEvent> log = es.processDue(g, 1, changed);
    CHECK(log.size() == 1 && !log[0].applied);
    es.pickupCollected(g, 3);
    CHECK(!g.vertex(3).active);
    es.scheduleNitroBooster(10, 3, 25);      // respawn, expires at 35
    es.processDue(g, 25, changed);           // first booster's expiry must not remove the new spawn
    CHECK(g.vertex(3).active);
    es.processDue(g, 35, changed);
    CHECK(!g.vertex(3).active);
}

TEST(events_cancel_before_firing_no_effect) {
    Graph g = small();
    EventSystem es;
    int id = es.scheduleOilSpill(5, 0, 20);
    CHECK(es.queue.cancel(id));
    bool changed;
    CHECK(es.processDue(g, 100, changed).empty() && !changed);
    CHECK(g.edge(0).effects.empty());
}

TEST(events_on_real_circuit_block_and_reopen) {
    Graph g; std::string err;
    CHECK(loadTrack(dataPath("tracks/circuit1.txt"), g, err));
    EventSystem es;
    for (int e = 0; e < g.edgeCount(); ++e) es.scheduleRoadBlock(1, e, 10);   // close everything
    bool changed;
    es.processDue(g, 1, changed);
    for (int e = 0; e < g.edgeCount(); ++e) CHECK(!g.isOpen(e));
    es.processDue(g, 11, changed);
    for (int e = 0; e < g.edgeCount(); ++e) CHECK(g.isOpen(e));
}
