// Graph.cpp - adjacency-list track graph implementation (see Graph.h).
#include "core/Graph.h"
#include "core/Config.h"

namespace racing {

int Graph::addVertex(double x, double y, VertexType type, int checkpointOrder) {
    Vertex v;
    v.id = vertexCount();
    v.x = x; v.y = y; v.type = type; v.checkpointOrder = checkpointOrder;
    vertices_.push_back(v);
    adj_.emplace_back();
    return v.id;
}

int Graph::addEdge(int from, int to, double distance, double baseTime, double fuelCost,
                   int difficulty, bool isShortcut, bool directed) {
    if (!hasVertex(from) || !hasVertex(to)) return -1;
    Edge e;
    e.id = edgeCount();
    e.from = from; e.to = to;
    e.distance = distance; e.baseTime = baseTime; e.fuelCost = fuelCost;
    e.difficulty = difficulty; e.isShortcut = isShortcut; e.directed = directed;
    edges_.push_back(e);
    adj_[from].push_back(e.id);
    if (!directed && to != from) adj_[to].push_back(e.id);
    return e.id;
}

std::vector<int> Graph::neighbors(int u) const {
    std::vector<int> out;
    for (int e : adj_[u])
        if (isOpen(e)) out.push_back(otherEnd(e, u));
    return out;
}

// Status is derived, never stored independently: Blocked if any closure is active,
// otherwise Restricted if any temporary effect is active, otherwise Open.
void Graph::refreshStatus(int e) {
    Edge& ed = edges_[e];
    if (ed.blockCount > 0)          ed.status = EdgeStatus::Blocked;
    else if (!ed.effects.empty())   ed.status = EdgeStatus::Restricted;
    else                            ed.status = EdgeStatus::Open;
}

bool Graph::blockEdge(int e) {
    if (!hasEdge(e)) return false;
    edges_[e].blockCount++;
    refreshStatus(e);
    return true;
}

bool Graph::unblockEdge(int e) {
    if (!hasEdge(e) || edges_[e].blockCount == 0) return false;  // nothing to clear
    edges_[e].blockCount--;
    refreshStatus(e);
    return true;
}

bool Graph::setVertexActive(int v, bool active) {
    if (!hasVertex(v)) return false;
    vertices_[v].active = active;
    return true;
}

bool Graph::addEffect(int e, const EdgeEffect& effect) {
    if (!hasEdge(e)) return false;
    edges_[e].effects.push_back(effect);
    refreshStatus(e);
    return true;
}

bool Graph::removeEffect(int e, int effectId) {
    if (!hasEdge(e)) return false;
    std::vector<EdgeEffect>& list = edges_[e].effects;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].effectId == effectId) {
            list.erase(list.begin() + static_cast<long>(i));
            refreshStatus(e);
            return true;
        }
    }
    return false;  // already expired / never existed
}

int Graph::effectiveDifficulty(int e) const {
    int maxPenalty = 0;
    for (const EdgeEffect& f : edges_[e].effects)
        if (f.difficultyPenalty > maxPenalty) maxPenalty = f.difficultyPenalty;
    int d = edges_[e].difficulty + maxPenalty;
    return d > 5 ? 5 : d;
}

double Graph::effectiveSpeedFactor(int e) const {
    double factor = 1.0;
    for (const EdgeEffect& f : edges_[e].effects)
        if (f.speedFactor < factor) factor = f.speedFactor;
    return factor;
}

double Graph::effectiveTime(int e) const {
    return edges_[e].baseTime / effectiveSpeedFactor(e);
}

double Graph::effectiveFuel(int e) const {
    return edges_[e].fuelCost * config::fuelMultiplier(effectiveDifficulty(e));
}

double Graph::obstaclePenalty(int e) const {
    return edges_[e].effects.empty() ? 0.0 : 1.0;
}

void Graph::computeReferenceValues() {
    refD_ = refT_ = refF_ = 0;
    for (const Edge& e : edges_) {
        if (e.distance > refD_) refD_ = e.distance;
        if (e.baseTime > refT_) refT_ = e.baseTime;
        double f = e.fuelCost * config::fuelMultiplier(e.difficulty);
        if (f > refF_) refF_ = f;
    }
    if (refD_ <= 0) refD_ = 1;
    if (refT_ <= 0) refT_ = 1;
    if (refF_ <= 0) refF_ = 1;
}

int Graph::findVertexOfType(VertexType t) const {
    for (const Vertex& v : vertices_) if (v.type == t) return v.id;
    return -1;
}

int Graph::checkpointVertex(int order) const {
    for (const Vertex& v : vertices_) if (v.checkpointOrder == order) return v.id;
    return -1;
}

int Graph::checkpointCount() const {
    int count = 0;
    for (const Vertex& v : vertices_) if (v.checkpointOrder > 0) ++count;
    return count;
}

} // namespace racing
