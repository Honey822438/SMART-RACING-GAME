// ExplorerScreen.cpp - Track Explorer / Route Planner (Acts 1-2).
// Pick start (left click) and destination (right click); run BFS, DFS, Dijkstra, A*,
// or compare routes. Shift+click on a road blocks/unblocks it (O(1) graph update).
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/RoutePlanner.h"
#include "algo/ShortestPath.h"
#include "gui/App.h"
#include "gui/Draw.h"
#include <string>

namespace gui {
using namespace racing;

namespace {
enum class Shown { None, Bfs, Dfs, Dijkstra, AStar, Compare };
struct ExplorerState {
    const Graph* forTrack = nullptr;   // reset selection when the circuit changes
    std::string trackName;
    int s = -1, t = -1;
    Preset preset = Preset::Balanced;
    Shown shown = Shown::None;
    std::vector<int> pathEdges;
    std::vector<Color> tint;
    std::vector<std::string> info;
    std::vector<RouteOption> options;
};
ExplorerState st;

const Color kCompareColors[] = {BLUE, RED, DARKGREEN, PURPLE, ORANGE, BROWN, PINK};

void addCounters(const Counters& c) {
    st.info.push_back(TextFormat("visited %lld  examined %lld  expanded %lld", c.visited, c.edgesExamined, c.expanded));
    st.info.push_back(TextFormat("relaxed %lld  heap push %lld  pop %lld", c.relaxed, c.heapPushes, c.heapPops));
}

void run(const Graph& g, Shown what) {
    st.shown = what; st.pathEdges.clear(); st.info.clear(); st.options.clear();
    st.tint.assign(g.vertexCount(), Color{0, 0, 0, 0});
    if (st.s < 0) { st.info.push_back("Left-click a start vertex first."); return; }
    bool needT = what != Shown::Dfs;
    if (needT && st.t < 0) { st.info.push_back("Right-click a destination vertex."); return; }
    CostWeights w = presetWeights(st.preset);
    switch (what) {
        case Shown::Bfs: {
            Counters c;
            Path p = bfsPath(g, st.s, st.t, &c);
            if (!p.found) { st.info.push_back("BFS: destination UNREACHABLE."); break; }
            st.pathEdges = p.edges;
            RouteTotals rt = routeTotals(g, p.edges, w);
            st.info.push_back(TextFormat("BFS: %zu edges (fewest roads, NOT min cost)", p.edges.size()));
            st.info.push_back(TextFormat("dist %.0f time %.1f fuel %.1f  %s cost %.4f", rt.distance, rt.time, rt.fuel, presetName(st.preset), rt.cost));
            addCounters(c);
            break;
        }
        case Shown::Dfs: {
            DfsResult r = dfs(g, st.s);
            for (size_t i = 0; i < r.order.size(); ++i) st.tint[r.order[i]] = Fade(SKYBLUE, 0.8f);
            std::string order = "order:";
            for (size_t i = 0; i < r.order.size() && i < 26; ++i) order += " " + std::to_string(r.order[i]);
            st.info.push_back(TextFormat("DFS from %d reached %zu vertices", st.s, r.order.size()));
            st.info.push_back(order);
            CycleResult cyc = detectCycle(g);
            st.info.push_back(cyc.hasCycle ? TextFormat("cycle: yes (back edge %d: %d->%d)", cyc.viaEdge, cyc.fromVertex, cyc.toVertex)
                                           : "cycle: no");
            st.info.push_back(TextFormat("connected components: %d", connectedComponents(g).count));
            std::string dead = "dead ends:";
            for (int d : findDeadEnds(g, g.findVertexOfType(VertexType::Finish))) dead += " " + std::to_string(d);
            st.info.push_back(dead);
            addCounters(r.counters);
            break;
        }
        case Shown::Dijkstra:
        case Shown::AStar: {
            ShortestPathResult r = what == Shown::Dijkstra ? dijkstra(g, st.s, st.t, w) : astar(g, st.s, st.t, w);
            const char* name = what == Shown::Dijkstra ? "Dijkstra" : "A*";
            if (!r.path.found) { st.info.push_back(TextFormat("%s: destination UNREACHABLE.", name)); break; }
            st.pathEdges = r.path.edges;
            RouteTotals rt = routeTotals(g, r.path.edges, w);
            st.info.push_back(TextFormat("%s (%s): %zu edges, cost %.4f", name, presetName(st.preset), r.path.edges.size(), r.cost));
            st.info.push_back(TextFormat("dist %.0f  time %.1f s  fuel %.1f", rt.distance, rt.time, rt.fuel));
            addCounters(r.counters);
            break;
        }
        case Shown::Compare: {
            st.options = compareRoutes(g, st.s, st.t, 1);
            if (st.options.empty()) st.info.push_back("Destination UNREACHABLE - nothing to compare.");
            break;
        }
        case Shown::None: break;
    }
}
} // namespace

void explorerScreen(App& app) {
    Graph& g = app.track;
    if (st.trackName != g.name || st.forTrack != &g) {          // new circuit -> default S/F
        st = ExplorerState{};
        st.forTrack = &g; st.trackName = g.name;
        st.s = g.findVertexOfType(VertexType::Start);
        st.t = g.findVertexOfType(VertexType::Finish);
    }
    Rectangle map{20, 60, 830, 700};
    View view = fitView(g, map);

    // Input on the map.
    Vector2 m = GetMousePosition();
    if (CheckCollisionPointRec(m, map)) {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        if (shift && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            int e = pickEdge(g, view, m);
            if (e >= 0) {
                if (g.isOpen(e)) g.blockEdge(e); else g.unblockEdge(e);
                if (st.shown != Shown::None) run(g, st.shown);     // recalculate after the change
            }
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            int v = pickVertex(g, view, m);
            if (v >= 0) { st.s = v; if (st.shown != Shown::None) run(g, st.shown); }
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            int v = pickVertex(g, view, m);
            if (v >= 0) { st.t = v; if (st.shown != Shown::None) run(g, st.shown); }
        }
    }

    drawText(TextFormat("Track Explorer - %s", g.name.c_str()), 20, 15, 28, DARKBLUE);
    panel(map);
    drawTrack(g, view, st.tint.empty() ? nullptr : &st.tint, true);
    if (st.shown == Shown::Compare) {
        for (size_t i = st.options.size(); i-- > 0;)
            drawPath(g, view, st.options[i].path.edges, Fade(kCompareColors[i % 7], 0.75f), 9.f - 1.f * i);
    } else {
        drawPath(g, view, st.pathEdges, Fade(BLUE, 0.7f), 7);
    }
    if (st.s >= 0) DrawCircleLinesV(view.vertex(g, st.s), 15, GREEN), drawText("S", (int)view.vertex(g, st.s).x - 22, (int)view.vertex(g, st.s).y - 8, 18, DARKGREEN);
    if (st.t >= 0) DrawCircleLinesV(view.vertex(g, st.t), 15, RED), drawText("T", (int)view.vertex(g, st.t).x - 22, (int)view.vertex(g, st.t).y + 4, 18, RED);
    drawLegend(20, 768);

    // Right panel.
    float px = 865, py = 60;
    drawText(TextFormat("start %d   destination %d", st.s, st.t), (int)px, (int)py, 18, DARKGRAY);
    if (button({px, py + 30, 90, 40}, "BFS", st.shown == Shown::Bfs)) run(g, Shown::Bfs);
    if (button({px + 98, py + 30, 90, 40}, "DFS", st.shown == Shown::Dfs)) run(g, Shown::Dfs);
    if (button({px + 196, py + 30, 100, 40}, "Dijkstra", st.shown == Shown::Dijkstra)) run(g, Shown::Dijkstra);
    if (button({px + 304, py + 30, 90, 40}, "A*", st.shown == Shown::AStar)) run(g, Shown::AStar);
    if (button({px, py + 78, 240, 40}, "Compare routes", st.shown == Shown::Compare)) run(g, Shown::Compare);
    if (button({px + 248, py + 78, 146, 40}, "Reset track")) { app.loadCircuit(app.circuit); st.trackName.clear(); return; }
    drawText("Cost preset:", (int)px, (int)py + 132, 18, DARKGRAY);
    const Preset ps[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety};
    for (int i = 0; i < 4; ++i)
        if (button({px + i * 99.f, py + 156, 95, 36}, presetName(ps[i]), st.preset == ps[i])) {
            st.preset = ps[i];
            if (st.shown != Shown::None) run(g, st.shown);
        }

    int y = (int)py + 210;
    for (const std::string& line : st.info) { drawText(line.c_str(), (int)px, y, 17, BLACK); y += 24; }
    if (st.shown == Shown::Compare && !st.options.empty()) {
        drawMono(TextFormat("%-20s %5s %6s %5s %7s", "Route", "Dist", "Time", "Fuel", "Cost"), (int)px + 16, y, 14, GRAY); y += 20;
        for (size_t i = 0; i < st.options.size(); ++i) {
            const RouteOption& o = st.options[i];
            DrawRectangle((int)px, y + 3, 10, 10, kCompareColors[i % 7]);
            drawMono(TextFormat("%-20s %5.0f %6.1f %5.1f %7.4f", o.label.c_str(), o.totals.distance, o.totals.time,
                                o.totals.fuel, o.totals.cost), (int)px + 16, y, 14, BLACK);
            y += 22;
        }
        drawText("(cost of each route under its own preset;", (int)px, y + 4, 14, GRAY);
        drawText(" BFS/DFS rows use Balanced)", (int)px, y + 20, 14, GRAY);
        y += 44;
    }

    // Reachable / unreachable checkpoints from the start (BFS over open roads).
    if (st.s >= 0) {
        BfsResult r = bfs(g, st.s);
        std::string unreach;
        int ok = 0;
        for (int k = 1; k <= g.checkpointCount(); ++k) {
            int v = g.checkpointVertex(k);
            if (v >= 0 && r.dist[v] >= 0) ++ok; else unreach += " C" + std::to_string(k);
        }
        drawText(TextFormat("Checkpoints reachable from start: %d/%d", ok, g.checkpointCount()), (int)px, 690, 17, DARKGREEN);
        if (!unreach.empty()) drawText(("UNREACHABLE:" + unreach).c_str(), (int)px, 712, 17, RED);
    }
    drawText("L-click start, R-click dest, Shift+click road = block", (int)px, 740, 15, GRAY);
    if (button({1150, 10, 110, 36}, "Menu")) app.screen = Screen::Menu;
}

} // namespace gui
