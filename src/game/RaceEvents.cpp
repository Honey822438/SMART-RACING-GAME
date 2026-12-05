// RaceEvents.cpp - seeded event script.
#include "game/RaceEvents.h"
#include <random>
#include <vector>

namespace racing {

void scheduleRaceEvents(EventSystem& es, const Graph& g, unsigned seed) {
    std::mt19937 rng(seed);
    std::vector<int> roads, shortcuts, stations, nitros;
    for (const Edge& e : g.edges()) (e.isShortcut ? shortcuts : roads).push_back(e.id);
    for (const Vertex& v : g.vertices()) {
        if (v.type == VertexType::FuelStation) stations.push_back(v.id);
        if (v.type == VertexType::NitroPickup) nitros.push_back(v.id);
    }
    auto pick = [&](const std::vector<int>& v) { return v[rng() % v.size()]; };
    auto at = [&](int lo, int hi) { return static_cast<double>(lo + static_cast<int>(rng() % static_cast<unsigned>(hi - lo + 1))); };
    if (!roads.empty()) {
        es.scheduleRoadBlock(at(15, 60), pick(roads), 30);
        es.scheduleRoadBlock(at(90, 160), pick(roads), 30);
        es.scheduleOilSpill(at(10, 120), pick(roads));
        es.scheduleOilSpill(at(60, 200), pick(roads));
        es.scheduleSpeedRestriction(at(20, 150), pick(roads));
    }
    if (!shortcuts.empty()) {
        int s = pick(shortcuts);
        es.scheduleShortcutToggle(40, s);
        es.scheduleShortcutToggle(90, s);
    }
    if (!stations.empty()) es.scheduleFuelStationToggle(at(30, 120), pick(stations));
    if (!nitros.empty()) es.scheduleNitroBooster(at(50, 150), pick(nitros));
}

} // namespace racing
