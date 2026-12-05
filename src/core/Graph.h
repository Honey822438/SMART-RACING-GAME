// Graph.h - track graph G=(V,E) stored as adjacency lists of edge ids (PDF §3.1).
// Memory O(V+E). All dynamic updates (block, unblock, service on/off, effects)
// change one record in place - the graph is never rebuilt.
#pragma once
#include "core/Types.h"
#include <string>
#include <vector>

namespace racing {

class Graph {
public:
    std::string name;  // circuit name (for display)

    // Adds a vertex; its id is its index. O(1) amortized.
    int addVertex(double x, double y, VertexType type, int checkpointOrder = -1);
    // Adds an edge; undirected edges are listed in both endpoints' adjacency lists.
    // Returns the edge id, or -1 if an endpoint does not exist. O(1) amortized.
    int addEdge(int from, int to, double distance, double baseTime, double fuelCost,
                int difficulty, bool isShortcut = false, bool directed = false);

    int vertexCount() const { return static_cast<int>(vertices_.size()); }
    int edgeCount()   const { return static_cast<int>(edges_.size()); }
    bool hasVertex(int v) const { return v >= 0 && v < vertexCount(); }
    bool hasEdge(int e)   const { return e >= 0 && e < edgeCount(); }

    const Vertex& vertex(int v) const { return vertices_[v]; }
    const Edge&   edge(int e)   const { return edges_[e]; }
    const std::vector<Vertex>& vertices() const { return vertices_; }
    const std::vector<Edge>&   edges()    const { return edges_; }

    // Ids of edges leaving u (includes blocked ones; use isOpen to filter). O(1).
    const std::vector<int>& outEdges(int u) const { return adj_[u]; }
    // The endpoint of edge e that is not u. O(1).
    int otherEnd(int e, int u) const { return edges_[e].from == u ? edges_[e].to : edges_[e].from; }
    // True if the edge may be used by routing/driving (not Blocked). O(1).
    bool isOpen(int e) const { return edges_[e].status != EdgeStatus::Blocked; }
    // Traversable (non-blocked) neighbour vertices of u. O(deg u). Convenience for UI/tests;
    // the algorithms loop over outEdges() directly to avoid allocating.
    std::vector<int> neighbors(int u) const;

    // ---- dynamic updates, all O(1) except effect operations O(#effects on edge) ----
    bool blockEdge(int e);               // adds one closure; status -> Blocked
    bool unblockEdge(int e);             // removes one closure; Open/Restricted when none left
    bool setVertexActive(int v, bool active);
    bool addEffect(int e, const EdgeEffect& effect);
    bool removeEffect(int e, int effectId); // removes only that effect

    // ---- effective edge state, recomputed from ALL active effects (§4.5) ----
    // Rule: difficulty = min(5, base + MAX penalty of active effects);
    //       speed factor = MIN (strictest) cap of active effects.
    int    effectiveDifficulty(int e) const;
    double effectiveSpeedFactor(int e) const;
    double effectiveTime(int e) const;      // baseTime / speedFactor
    double effectiveFuel(int e) const;      // fuelCost * (1 + 0.1*(effDifficulty-1))
    double obstaclePenalty(int e) const;    // 1 if any effect active, else 0

    // ---- reference values for cost normalisation (§3.3) ----
    // Max of each base attribute over all edges, computed once after loading so that
    // costs are stable during a race. A zero maximum is replaced by 1 (avoid /0).
    void computeReferenceValues();
    double refDistance() const { return refD_; }
    double refTime()     const { return refT_; }
    double refFuel()     const { return refF_; }

    // Helpers for track data.
    int findVertexOfType(VertexType t) const;   // first vertex of that type, -1 if none
    int checkpointVertex(int order) const;      // vertex with that checkpoint order, -1 if none
    int checkpointCount() const;                // number of mandatory checkpoints

private:
    void refreshStatus(int e);  // status from blockCount and effects
    std::vector<Vertex> vertices_;
    std::vector<Edge> edges_;
    std::vector<std::vector<int>> adj_;  // adj_[u] = ids of edges usable from u
    double refD_ = 1, refT_ = 1, refF_ = 1;
};

} // namespace racing
