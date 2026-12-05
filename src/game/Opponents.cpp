// Opponents.cpp - shortcut splicing (opponent 2) and fixed detours (opponent 1).
#include "game/Opponents.h"
#include "algo/ShortestPath.h"

namespace racing {

// True if the vertex is part of the mandatory lap order (must not be skipped).
static bool mandatory(const Graph& g, int v) {
    const Vertex& x = g.vertex(v);
    return x.checkpointOrder > 0 || x.type == VertexType::Finish;
}

void spliceShortcuts(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges) {
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Edge& s : g.edges()) {
            if (!s.isShortcut || !g.isOpen(s.id)) continue;
            for (size_t i = 0; i < vertices.size() && !changed; ++i) {
                int a = vertices[i];
                if (a != s.from && (s.directed || a != s.to)) continue;   // must start at a legal end
                int b = (a == s.from) ? s.to : s.from;
                for (size_t j = i + 1; j < vertices.size(); ++j) {
                    if (vertices[j] == b) {
                        if (j == i + 1 && edges[i] == s.id) break;        // already using it
                        // splice: vertices[i] -s-> vertices[j]
                        std::vector<int> nv(vertices.begin(), vertices.begin() + i + 1);
                        std::vector<int> ne(edges.begin(), edges.begin() + i);
                        ne.push_back(s.id);
                        for (size_t k = j; k < vertices.size(); ++k) nv.push_back(vertices[k]);
                        for (size_t k = j; k < edges.size(); ++k) ne.push_back(edges[k]);
                        vertices.swap(nv); edges.swap(ne);
                        changed = true;
                        break;
                    }
                    if (mandatory(g, vertices[j])) break;                 // would skip a checkpoint
                }
            }
            if (changed) break;
        }
    }
}

bool detourAroundBlocked(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges, size_t from) {
    const CostWeights w = presetWeights(Preset::Balanced);
    for (size_t k = from; k < edges.size(); ++k) {
        if (g.isOpen(edges[k])) continue;
        ShortestPathResult d = dijkstra(g, vertices[k], vertices[k + 1], w);
        if (!d.path.found) return false;
        std::vector<int> nv(vertices.begin(), vertices.begin() + k + 1);
        std::vector<int> ne(edges.begin(), edges.begin() + k);
        for (size_t x = 1; x < d.path.vertices.size(); ++x) nv.push_back(d.path.vertices[x]);
        for (int e : d.path.edges) ne.push_back(e);
        for (size_t x = k + 2; x < vertices.size(); ++x) nv.push_back(vertices[x]);
        for (size_t x = k + 1; x < edges.size(); ++x) ne.push_back(edges[x]);
        vertices.swap(nv); edges.swap(ne);
        k += d.path.edges.size() - 1;               // continue after the inserted detour
    }
    return true;
}

} // namespace racing
