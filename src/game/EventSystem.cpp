// EventSystem.cpp - validation, application and automatic expiry of race events.
#include "game/EventSystem.h"
#include "core/Config.h"

namespace racing {

const char* eventTypeName(EventType t) {
    switch (t) {
        case EventType::RoadBlock:         return "RoadBlock";
        case EventType::ShortcutToggle:    return "ShortcutToggle";
        case EventType::OilSpill:          return "OilSpill";
        case EventType::SpeedRestriction:  return "SpeedRestriction";
        case EventType::FuelStationToggle: return "FuelStationToggle";
        case EventType::NitroBooster:      return "NitroBooster";
        case EventType::ExpireEffect:      return "Expire";
    }
    return "?";
}

int EventSystem::scheduleRoadBlock(double t, int edge, double duration) {
    return queue.schedule(EventType::RoadBlock, t, edge, duration);
}
int EventSystem::scheduleShortcutToggle(double t, int edge) {
    return queue.schedule(EventType::ShortcutToggle, t, edge, 0);
}
int EventSystem::scheduleOilSpill(double t, int edge, double duration) {
    return queue.schedule(EventType::OilSpill, t, edge, duration);
}
int EventSystem::scheduleSpeedRestriction(double t, int edge, double duration) {
    return queue.schedule(EventType::SpeedRestriction, t, edge, duration);
}
int EventSystem::scheduleFuelStationToggle(double t, int vertex, double duration) {
    return queue.schedule(EventType::FuelStationToggle, t, vertex, duration);
}
int EventSystem::scheduleNitroBooster(double t, int vertex, double duration) {
    return queue.schedule(EventType::NitroBooster, t, vertex, duration);
}

void EventSystem::ensureSize(const Graph& g) {
    if (shortcutClosed_.size() < static_cast<size_t>(g.edgeCount())) shortcutClosed_.resize(g.edgeCount(), false);
    if (stationOffCount_.size() < static_cast<size_t>(g.vertexCount())) stationOffCount_.resize(g.vertexCount(), 0);
    if (boosterSpawn_.size() < static_cast<size_t>(g.vertexCount())) boosterSpawn_.resize(g.vertexCount(), -1);
}

std::vector<AppliedEvent> EventSystem::processDue(Graph& g, double now, bool& graphChanged) {
    ensureSize(g);
    graphChanged = false;
    std::vector<AppliedEvent> log;
    while (queue.hasDue(now)) log.push_back(apply(g, queue.popNext(), graphChanged));
    return log;
}

void EventSystem::pickupCollected(Graph& g, int v) {
    ensureSize(g);
    if (!g.hasVertex(v)) return;
    g.setVertexActive(v, false);
    boosterSpawn_[v] = -1;           // its expiry will now do nothing
}

AppliedEvent EventSystem::apply(Graph& g, const Event& e, bool& graphChanged) {
    AppliedEvent out;
    out.event = e;
    int x = e.targetEdgeOrVertex;
    const std::string where = " (target " + std::to_string(x) + ")";
    auto reject = [&](const std::string& why) { out.applied = false; out.message = std::string(eventTypeName(e.type)) + " rejected: " + why + where; return out; };
    auto expireLater = [&]() {        // deterministic expiry: same target, time + duration
        if (e.duration > 0) queue.schedule(EventType::ExpireEffect, e.triggerTime + e.duration, x, 0, e.eventId, e.type);
    };
    out.applied = true;
    switch (e.type) {
        case EventType::RoadBlock:
            if (!g.hasEdge(x)) return reject("no such edge");
            g.blockEdge(x);
            expireLater();
            graphChanged = true;
            out.message = "road " + std::to_string(x) + " blocked";
            break;
        case EventType::ShortcutToggle:
            if (!g.hasEdge(x)) return reject("no such edge");
            if (!g.edge(x).isShortcut) return reject("edge is not a shortcut");
            if (shortcutClosed_[x]) { g.unblockEdge(x); shortcutClosed_[x] = false; out.message = "shortcut " + std::to_string(x) + " opened"; }
            else                    { g.blockEdge(x);   shortcutClosed_[x] = true;  out.message = "shortcut " + std::to_string(x) + " closed"; }
            graphChanged = true;
            break;
        case EventType::OilSpill:
            if (!g.hasEdge(x)) return reject("no such edge");
            g.addEffect(x, EdgeEffect{e.eventId, EffectKind::OilSpill, config::kOilSpillDifficultyPenalty, config::kOilSpillSpeedFactor});
            expireLater();
            graphChanged = true;
            out.message = "oil spill on road " + std::to_string(x);
            break;
        case EventType::SpeedRestriction:
            if (!g.hasEdge(x)) return reject("no such edge");
            g.addEffect(x, EdgeEffect{e.eventId, EffectKind::SpeedRestriction, 0, config::kSpeedRestrictionFactor});
            expireLater();
            graphChanged = true;
            out.message = "speed limit on road " + std::to_string(x);
            break;
        case EventType::FuelStationToggle:
            if (!g.hasVertex(x)) return reject("no such vertex");
            if (g.vertex(x).type != VertexType::FuelStation) return reject("vertex is not a fuel station");
            stationOffCount_[x]++;
            g.setVertexActive(x, false);
            expireLater();
            graphChanged = true;
            out.message = "fuel station " + std::to_string(x) + " closed";
            break;
        case EventType::NitroBooster:
            if (!g.hasVertex(x)) return reject("no such vertex");
            if (g.vertex(x).type != VertexType::NitroPickup) return reject("vertex is not a nitro pickup");
            if (g.vertex(x).active) return reject("pickup already active");   // invalid in current state
            g.setVertexActive(x, true);
            boosterSpawn_[x] = e.eventId;
            expireLater();
            graphChanged = true;
            out.message = "nitro booster at " + std::to_string(x);
            break;
        case EventType::ExpireEffect:
            // Restore exactly what the source event did; never touches other effects.
            switch (e.sourceType) {
                case EventType::RoadBlock: g.unblockEdge(x); out.message = "road " + std::to_string(x) + " reopened"; break;
                case EventType::OilSpill:
                case EventType::SpeedRestriction:
                    g.removeEffect(x, e.sourceEventId);
                    out.message = std::string(eventTypeName(e.sourceType)) + " on road " + std::to_string(x) + " expired";
                    break;
                case EventType::FuelStationToggle:
                    if (--stationOffCount_[x] == 0) g.setVertexActive(x, true);
                    out.message = "fuel station " + std::to_string(x) + (stationOffCount_[x] == 0 ? " reopened" : " still closed");
                    break;
                case EventType::NitroBooster:
                    if (boosterSpawn_[x] == e.sourceEventId) { g.setVertexActive(x, false); boosterSpawn_[x] = -1; }
                    out.message = "nitro booster at " + std::to_string(x) + " expired";
                    break;
                default:
                    out.message = "expire: nothing to undo";
                    break;
            }
            graphChanged = true;
            break;
    }
    return out;
}

} // namespace racing
