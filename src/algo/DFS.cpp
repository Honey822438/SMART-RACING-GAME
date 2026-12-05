// DFS.cpp - iterative depth-first search and applications.
#include "algo/DFS.h"

namespace racing {

namespace {
// One stack frame of the iterative DFS: the vertex, the next adjacency index to try,
// and the edge we arrived by (-1 for a root).
struct Frame { int v; size_t next; int arrivalEdge; };
enum Color { White = 0, Grey = 1, Black = 2 };
}

DfsResult dfs(const Graph& g, int s, const StepCallback& onStep) {
    DfsResult r;
    r.reached.assign(g.vertexCount(), false);
    if (!g.hasVertex(s)) return r;
    std::vector<Frame> stack;
    stack.push_back({s, 0, -1});
    r.reached[s] = true;
    r.order.push_back(s);
    r.counters.visited = 1;
    if (onStep) onStep({StepKind::Visit, s, -1, 0});
    while (!stack.empty()) {
        Frame& top = stack.back();
        const std::vector<int>& out = g.outEdges(top.v);
        if (top.next == out.size()) {                 // all neighbours done: backtrack
            r.counters.expanded++;
            if (onStep) onStep({StepKind::Pop, top.v, -1, 0});
            stack.pop_back();
            continue;
        }
        int e = out[top.next++];
        r.counters.edgesExamined++;
        if (!g.isOpen(e)) continue;
        int v = g.otherEnd(e, top.v);
        if (onStep) onStep({StepKind::Examine, v, e, 0});
        if (r.reached[v]) continue;
        r.reached[v] = true;                          // discover v and go deeper
        r.order.push_back(v);
        r.counters.visited++;
        if (onStep) onStep({StepKind::Visit, v, e, 0});
        stack.push_back({v, 0, e});                   // may invalidate `top`; not used after this
    }
    return r;
}

CycleResult detectCycle(const Graph& g, const StepCallback& onStep) {
    CycleResult r;
    std::vector<int> color(g.vertexCount(), White);
    std::vector<Frame> stack;
    for (int root = 0; root < g.vertexCount() && !r.hasCycle; ++root) {
        if (color[root] != White) continue;
        color[root] = Grey;
        r.counters.visited++;
        stack.push_back({root, 0, -1});
        while (!stack.empty() && !r.hasCycle) {
            Frame& top = stack.back();
            const std::vector<int>& out = g.outEdges(top.v);
            if (top.next == out.size()) {
                color[top.v] = Black;                 // finished: no longer on the current path
                r.counters.expanded++;
                stack.pop_back();
                continue;
            }
            int e = out[top.next++];
            r.counters.edgesExamined++;
            if (!g.isOpen(e) || e == top.arrivalEdge) continue;  // don't walk back on the same road
            int v = g.otherEnd(e, top.v);
            if (onStep) onStep({StepKind::Examine, v, e, 0});
            if (color[v] == Grey) {                   // back edge to the current path => cycle
                r.hasCycle = true;
                r.fromVertex = top.v; r.toVertex = v; r.viaEdge = e;
                if (onStep) onStep({StepKind::Found, v, e, 0});
            } else if (color[v] == White) {
                color[v] = Grey;
                r.counters.visited++;
                if (onStep) onStep({StepKind::Visit, v, e, 0});
                stack.push_back({v, 0, e});
            }
        }
        stack.clear();
    }
    return r;
}

ComponentsResult connectedComponents(const Graph& g) {
    ComponentsResult r;
    int n = g.vertexCount();
    r.label.assign(n, -1);
    // Undirected view: every open edge links both endpoints (one-way roads included).
    std::vector<std::vector<int>> undirected(n);
    for (const Edge& e : g.edges()) {
        if (!g.isOpen(e.id)) continue;
        undirected[e.from].push_back(e.to);
        undirected[e.to].push_back(e.from);
    }
    std::vector<int> stack;
    for (int root = 0; root < n; ++root) {
        if (r.label[root] != -1) continue;
        r.label[root] = r.count;                      // new component
        r.counters.visited++;
        stack.push_back(root);
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            for (int v : undirected[u]) {
                r.counters.edgesExamined++;
                if (r.label[v] != -1) continue;
                r.label[v] = r.count;
                r.counters.visited++;
                stack.push_back(v);
            }
        }
        r.count++;
    }
    return r;
}

bool reachableAvoiding(const Graph& g, int s, int t, int forbiddenEdge, Counters* counters) {
    if (!g.hasVertex(s) || !g.hasVertex(t)) return false;
    std::vector<bool> seen(g.vertexCount(), false);
    std::vector<int> stack{s};
    seen[s] = true;
    while (!stack.empty()) {
        int u = stack.back();
        stack.pop_back();
        if (u == t) return true;
        for (int e : g.outEdges(u)) {
            if (counters) counters->edgesExamined++;
            if (e == forbiddenEdge || !g.isOpen(e)) continue;
            int v = g.otherEnd(e, u);
            if (seen[v]) continue;
            seen[v] = true;
            if (counters) counters->visited++;
            stack.push_back(v);
        }
    }
    return false;
}

// True for vertex types that are part of the mandatory lap (never classified as dead ends).
static bool isMandatory(const Vertex& v) {
    return v.type == VertexType::Start || v.type == VertexType::Finish || v.checkpointOrder > 0;
}

std::vector<int> findDeadEnds(const Graph& g, int finish, Counters* counters) {
    std::vector<int> deadEnds;
    if (!g.hasVertex(finish)) return deadEnds;
    for (int v = 0; v < g.vertexCount(); ++v) {
        if (isMandatory(g.vertex(v))) continue;
        if (!reachableAvoiding(g, v, finish, -1, counters)) { deadEnds.push_back(v); continue; }
        // A car entering v along edge e (from u) is stuck in a dead end if the finish can no
        // longer be reached from v once e may not be used again (i.e. it must reverse).
        for (const Edge& e : g.edges()) {
            if (!g.isOpen(e.id) || e.from == e.to) continue;
            bool entersV = (e.to == v) || (!e.directed && e.from == v);
            if (!entersV) continue;
            if (!reachableAvoiding(g, v, finish, e.id, counters)) { deadEnds.push_back(v); break; }
        }
    }
    return deadEnds;
}

namespace {
// Recursive helper for enumerateRoutes. Depth is bounded by maxEdges, so recursion is safe.
struct Enumerator {
    const Graph& g;
    int t, maxRoutes, maxEdges;
    long maxStates;
    std::vector<bool> onPath;
    Path current;
    RouteEnumeration& out;

    void extend(int u) {
        if (static_cast<int>(out.routes.size()) >= maxRoutes) { out.truncated = true; return; }
        if (out.counters.states >= maxStates) { out.truncated = true; return; }   // work bound
        out.counters.states++;
        if (u == t) { out.routes.push_back(current); return; }
        if (static_cast<int>(current.edges.size()) >= maxEdges) { out.truncated = true; return; }
        for (int e : g.outEdges(u)) {
            out.counters.edgesExamined++;
            if (!g.isOpen(e)) continue;
            int v = g.otherEnd(e, u);
            if (onPath[v]) continue;                  // simple paths only
            onPath[v] = true; current.vertices.push_back(v); current.edges.push_back(e);
            extend(v);
            onPath[v] = false; current.vertices.pop_back(); current.edges.pop_back();
            if (static_cast<int>(out.routes.size()) >= maxRoutes || out.counters.states >= maxStates) {
                out.truncated = true;
                return;
            }
        }
    }
};
}

RouteEnumeration enumerateRoutes(const Graph& g, int s, int t, int maxRoutes, int maxEdges, long maxStates) {
    RouteEnumeration r;
    if (!g.hasVertex(s) || !g.hasVertex(t) || maxRoutes <= 0 || maxEdges < 0) return r;
    Enumerator en{g, t, maxRoutes, maxEdges, maxStates, std::vector<bool>(g.vertexCount(), false), Path(), r};
    en.onPath[s] = true;
    en.current.found = true;
    en.current.vertices.push_back(s);
    en.extend(s);
    return r;
}

std::vector<Path> alternativeRoutes(const Graph& g, int s, int t, const std::vector<int>& mainEdges,
                                    int maxRoutes, int maxEdges) {
    // Ask for one extra route because the main route itself may be among them.
    RouteEnumeration all = enumerateRoutes(g, s, t, maxRoutes + 1, maxEdges);
    std::vector<Path> alternatives;
    for (const Path& p : all.routes) {
        if (p.edges == mainEdges) continue;
        if (static_cast<int>(alternatives.size()) < maxRoutes) alternatives.push_back(p);
    }
    return alternatives;
}

} // namespace racing
