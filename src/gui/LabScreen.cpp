// LabScreen.cpp - Algorithm Lab: step-by-step playback of BFS, DFS, Dijkstra, A*, 0/1 knapsack
// and the three sorts on the CURRENT track / championship data.
// How it works: we call the SAME library function the game uses, passing a StepCallback that
// records every Step into a vector. Playback then replays steps 0..cursor to colour the view.
// Keys: Space = next step, A = auto play, E = jump to end, R = restart, D = sort data source.
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/Knapsack.h"
#include "algo/ShortestPath.h"
#include "game/Championship.h"
#include "gui/App.h"
#include "gui/Draw.h"
#include <algorithm>
#include <string>

namespace gui {
using namespace racing;

namespace {
enum class Algo { Bfs, Dfs, Dijkstra, AStar, Knapsack, Merge, Quick, Heap };
const char* algoName(Algo a) {
    const char* n[] = {"BFS", "DFS", "Dijkstra", "A*", "Knapsack", "Merge sort", "Quick sort", "Heap sort"};
    return n[static_cast<int>(a)];
}
bool isGraphAlgo(Algo a) { return a <= Algo::AStar; }
bool isSort(Algo a) { return a >= Algo::Merge; }

struct LabState {
    Algo algo = Algo::Bfs;
    std::string trackName;
    int s = -1, t = -1;
    Preset preset = Preset::Balanced;
    std::vector<Step> steps;
    size_t cursor = 0;                 // number of steps applied
    bool autoPlay = false;
    int frame = 0;
    bool built = false;
    std::vector<std::string> summary;  // final result lines (shown at the end)
    std::vector<int> resultPath;
    // knapsack
    std::vector<KnapsackItem> items;
    int budget = 10;
    // sorts
    bool sampleData = false;
    std::vector<std::vector<ChampionshipEntry>> snapshots;   // array state after each step (index 0 = input)
};
LabState st;

std::vector<KnapsackItem> pdfItems() {             // PDF §5.3 example: greedy 30, DP 48 at B = 10
    return {{0, "A", 6, 30, -1}, {1, "B", 5, 24, -1}, {2, "C", 5, 24, -1}};
}

// Deterministic 14-racer sample with ties (incl. a case that needs the racer-id tie-break).
std::vector<ChampionshipEntry> sampleEntries() {
    std::vector<ChampionshipEntry> v;
    unsigned x = 12345;
    for (int i = 0; i < 14; ++i) {
        x = x * 1103515245u + 12345u;
        ChampionshipEntry e; e.racerId = i;
        e.totalPoints = 20 + static_cast<int>((x >> 16) % 6) * 10;
        e.wins = static_cast<int>((x >> 8) % 2);
        e.sumOfFinishPositions = 6;
        e.bestFastestLap = 100 + static_cast<int>((x >> 4) % 3);
        v.push_back(e);
    }
    return v;
}

void build(App& app) {
    st.steps.clear(); st.cursor = 0; st.summary.clear(); st.resultPath.clear(); st.snapshots.clear();
    st.built = true;
    auto rec = [](const Step& s) { st.steps.push_back(s); };
    const Graph& g = app.track;
    CostWeights w = presetWeights(st.preset);
    switch (st.algo) {
        case Algo::Bfs: {
            Counters c;
            Path p = bfsPath(g, st.s, st.t, &c, rec);
            st.resultPath = p.edges;
            st.summary.push_back(p.found ? TextFormat("path: %zu edges (fewest)", p.edges.size()) : "UNREACHABLE");
            st.summary.push_back(TextFormat("visited %lld, edges examined %lld", c.visited, c.edgesExamined));
            break;
        }
        case Algo::Dfs: {
            DfsResult r = dfs(g, st.s, rec);
            st.summary.push_back(TextFormat("discovered %zu vertices", r.order.size()));
            st.summary.push_back(TextFormat("visited %lld, edges examined %lld", r.counters.visited, r.counters.edgesExamined));
            break;
        }
        case Algo::Dijkstra:
        case Algo::AStar: {
            ShortestPathResult r = st.algo == Algo::Dijkstra ? dijkstra(g, st.s, st.t, w, rec) : astar(g, st.s, st.t, w, -1, rec);
            st.resultPath = r.path.edges;
            st.summary.push_back(r.path.found ? TextFormat("cost %.4f, %zu edges (%s)", r.cost, r.path.edges.size(), presetName(st.preset))
                                              : "UNREACHABLE");
            st.summary.push_back(TextFormat("expanded %lld relaxed %lld", r.counters.expanded, r.counters.relaxed));
            st.summary.push_back(TextFormat("heap push %lld pop %lld", r.counters.heapPushes, r.counters.heapPops));
            break;
        }
        case Algo::Knapsack: {
            st.items = pdfItems(); st.budget = 10;
            KnapsackResult dp = knapsack01(st.items, st.budget, rec);
            KnapsackResult gr = greedyKnapsack(st.items, st.budget);
            std::string sel = "DP picks:", gsel = "Greedy picks:";
            for (int i : dp.selected) sel += " " + st.items[i].name;
            for (int i : gr.selected) gsel += " " + st.items[i].name;
            st.summary.push_back(TextFormat("DP best value %d (cost %d), %lld states", dp.bestValue, dp.totalCost, dp.counters.states));
            st.summary.push_back(sel);
            st.summary.push_back(TextFormat("Greedy value %d (cost %d)", gr.bestValue, gr.totalCost));
            st.summary.push_back(gsel + "  -> greedy is NOT optimal here");
            break;
        }
        case Algo::Merge:
        case Algo::Quick:
        case Algo::Heap: {
            std::vector<ChampionshipEntry> v = (st.sampleData || app.championship.racesRun() == 0)
                                                   ? sampleEntries() : app.championship.entries();
            st.snapshots.push_back(v);
            SortMethod m = st.algo == Algo::Merge ? SortMethod::Merge : st.algo == Algo::Quick ? SortMethod::Quick : SortMethod::Heap;
            Counters c;
            sortStandings(v, m, &c, [&v](const Step& s) { st.steps.push_back(s); st.snapshots.push_back(v); });
            st.summary.push_back(TextFormat("%lld comparisons, %lld moves/swaps", c.comparisons, c.swaps));
            st.summary.push_back(TextFormat("winner: racer %d (%d pts)", v[0].racerId, v[0].totalPoints));
            break;
        }
    }
}

void drawGraphTrace(App& app, Rectangle map) {
    const Graph& g = app.track;
    View view = fitView(g, map);
    // Replay steps 0..cursor.
    std::vector<Color> tint(g.vertexCount(), Color{0, 0, 0, 0});
    std::vector<int> edgeMark(g.edgeCount(), 0);           // 1 examined, 2 used to reach (push/relax)
    std::vector<double> label(g.vertexCount(), -1);
    long tally[9] = {0};
    for (size_t i = 0; i < st.cursor; ++i) {
        const Step& s = st.steps[i];
        tally[static_cast<int>(s.kind)]++;
        if (s.edge >= 0 && s.edge < g.edgeCount()) edgeMark[s.edge] = std::max(edgeMark[s.edge], s.kind == StepKind::Examine ? 1 : 2);
        if (s.vertex < 0 || s.vertex >= g.vertexCount()) continue;
        if (s.kind == StepKind::Push || s.kind == StepKind::Relax) { tint[s.vertex] = Fade(GOLD, 0.8f); label[s.vertex] = s.value; }
        if (s.kind == StepKind::Visit || s.kind == StepKind::Pop) tint[s.vertex] = Fade(LIME, 0.8f);
    }
    drawTrack(g, view, &tint, true);
    for (int e = 0; e < g.edgeCount(); ++e)
        if (edgeMark[e]) drawEdge(g, view, e, edgeMark[e] == 2 ? Fade(BLUE, 0.6f) : Fade(SKYBLUE, 0.6f), edgeMark[e] == 2 ? 5.f : 3.f);
    for (int v = 0; v < g.vertexCount(); ++v)
        if (label[v] >= 0 && (st.algo == Algo::Dijkstra || st.algo == Algo::AStar || st.algo == Algo::Bfs)) {
            Vector2 p = view.vertex(g, v);
            drawText(st.algo == Algo::Bfs ? TextFormat("%.0f", label[v]) : TextFormat("%.3f", label[v]), (int)p.x - 14, (int)p.y + 10, 13, DARKBROWN);
        }
    if (st.cursor > 0) {                                   // highlight the current step
        const Step& s = st.steps[st.cursor - 1];
        if (s.edge >= 0) drawEdge(g, view, s.edge, RED, 6);
        if (s.vertex >= 0) DrawCircleLinesV(view.vertex(g, s.vertex), 16, RED);
    }
    if (st.cursor == st.steps.size()) drawPath(g, view, st.resultPath, Fade(RED, 0.6f), 8);
    DrawCircleLinesV(view.vertex(g, st.s), 18, GREEN);
    if (st.t >= 0 && st.algo != Algo::Dfs) DrawCircleLinesV(view.vertex(g, st.t), 18, MAROON);

    // Live counters from the replayed trace.
    int x = 900, y = 380;
    drawText("Live counters (steps so far):", x, y, 18, DARKGRAY);
    if (st.algo == Algo::Bfs || st.algo == Algo::Dfs) {
        drawText(TextFormat("visited %ld   examined %ld", tally[(int)StepKind::Visit], tally[(int)StepKind::Examine]), x, y + 24, 18, BLACK);
        drawText(TextFormat("pushed %ld   popped %ld", tally[(int)StepKind::Push], tally[(int)StepKind::Pop]), x, y + 48, 18, BLACK);
    } else {
        drawText(TextFormat("expanded (pop) %ld   stale skipped %ld", tally[(int)StepKind::Pop], tally[(int)StepKind::Skip]), x, y + 24, 18, BLACK);
        drawText(TextFormat("relaxed (push) %ld", tally[(int)StepKind::Relax]), x, y + 48, 18, BLACK);
    }
    drawText("gold = in frontier, green = done, blue = tree edge", x, y + 78, 15, GRAY);
    drawText("L-click start, R-click target", x, y + 98, 15, GRAY);
    // Click to choose start/target.
    Vector2 m = GetMousePosition();
    if (CheckCollisionPointRec(m, map)) {
        int v = pickVertex(g, view, m);
        if (v >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { st.s = v; build(app); }
        if (v >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) { st.t = v; build(app); }
    }
}

void drawKnapsackTrace(Rectangle area) {
    int m = static_cast<int>(st.items.size()), B = st.budget;
    std::vector<std::vector<int>> cell(m + 1, std::vector<int>(B + 1, -1));
    for (int b = 0; b <= B; ++b) cell[0][b] = 0;
    std::vector<std::vector<bool>> chosen(m + 1, std::vector<bool>(B + 1, false));
    int comps = 0;
    for (size_t i = 0; i < st.cursor; ++i) {
        const Step& s = st.steps[i];
        if (s.vertex < 0 || s.vertex > m || s.edge < 0 || s.edge > B) continue;
        if (s.kind == StepKind::Info) { cell[s.vertex][s.edge] = static_cast<int>(s.value); ++comps; }
        if (s.kind == StepKind::Found) chosen[s.vertex][s.edge] = true;
    }
    int cw = 62, ch = 46, x0 = (int)area.x + 140, y0 = (int)area.y + 60;
    drawText("dp[i][b] = best benefit using items 1..i with budget b", (int)area.x + 20, (int)area.y + 15, 20, BLACK);
    for (int b = 0; b <= B; ++b) drawText(TextFormat("b=%d", b), x0 + b * cw + 12, y0 - 24, 16, GRAY);
    for (int i = 0; i <= m; ++i) {
        drawText(i == 0 ? "(none)" : TextFormat("%s c=%d v=%d", st.items[i - 1].name.c_str(), st.items[i - 1].cost, st.items[i - 1].benefit),
                 (int)area.x + 5, y0 + i * ch + 14, 15, BLACK);
        for (int b = 0; b <= B; ++b) {
            Rectangle r{(float)x0 + b * cw, (float)y0 + i * ch, (float)cw - 2, (float)ch - 2};
            bool current = st.cursor > 0 && st.steps[st.cursor - 1].vertex == i && st.steps[st.cursor - 1].edge == b;
            DrawRectangleRec(r, current ? GOLD : chosen[i][b] ? Fade(LIME, 0.7f) : cell[i][b] >= 0 ? Color{40, 60, 95, 255} : Color{45, 48, 58, 255});
            if (cell[i][b] >= 0) drawText(TextFormat("%d", cell[i][b]), (int)r.x + 16, (int)r.y + 13, 18, BLACK);
        }
    }
    drawText(TextFormat("cells filled %d / %d", comps, m * (B + 1)), 900, 380, 18, BLACK);
    drawText("green = reconstruction (item taken)", 900, 404, 15, GRAY);
}

void drawSortTrace(Rectangle area) {
    size_t idx = st.cursor < st.snapshots.size() ? st.cursor : st.snapshots.size() - 1;
    const std::vector<ChampionshipEntry>& v = st.snapshots[idx];
    int n = static_cast<int>(v.size());
    if (n == 0) { drawText("No data", (int)area.x + 20, (int)area.y + 20, 20, GRAY); return; }
    int maxPts = 1;
    for (const auto& e : v) maxPts = std::max(maxPts, e.totalPoints);
    float bw = (area.width - 40) / n;
    int a = -1, b = -1; StepKind kind = StepKind::Info;
    if (st.cursor > 0) { a = st.steps[st.cursor - 1].vertex; b = st.steps[st.cursor - 1].edge; kind = st.steps[st.cursor - 1].kind; }
    long comps = 0, moves = 0;
    for (size_t i = 0; i < st.cursor; ++i) (st.steps[i].kind == StepKind::Examine ? comps : moves)++;
    for (int i = 0; i < n; ++i) {
        float h = (area.height - 140) * v[i].totalPoints / maxPts;
        Rectangle r{area.x + 20 + i * bw, area.y + area.height - 70 - h, bw - 6, h};
        Color c = (i == a || i == b) ? (kind == StepKind::Swap ? RED : GOLD) : racerColor(v[i].racerId);
        DrawRectangleRec(r, Fade(c, 0.8f));
        drawText(TextFormat("%d", v[i].totalPoints), (int)r.x + 2, (int)r.y - 18, 14, BLACK);
        drawText(TextFormat("id%d", v[i].racerId), (int)r.x + 2, (int)(area.y + area.height - 64), 14, DARKGRAY);
        drawText(TextFormat("w%d", v[i].wins), (int)r.x + 2, (int)(area.y + area.height - 46), 14, GRAY);
    }
    drawText("bars = points (best first after sorting); gold = compared, red = moved/swapped", (int)area.x + 20, (int)area.y + 10, 16, GRAY);
    drawText(TextFormat("comparisons %ld   moves %ld", comps, moves), 900, 380, 18, BLACK);
    drawText(st.sampleData ? "data: 14-racer sample (D = toggle)" : "data: championship table (D = toggle)", 900, 404, 15, GRAY);
}
} // namespace

void labScreen(App& app) {
    const Graph& g = app.track;
    if (st.trackName != g.name) {
        st.trackName = g.name;
        st.s = g.findVertexOfType(VertexType::Start);
        st.t = g.checkpointVertex(3) >= 0 ? g.checkpointVertex(3) : g.findVertexOfType(VertexType::Finish);
        st.built = false;
    }
    if (!st.built) build(app);

    drawText(TextFormat("Algorithm Lab - %s on %s", algoName(st.algo), g.name.c_str()), 20, 15, 28, DARKBLUE);
    if (button({1150, 10, 110, 36}, "Menu")) app.screen = Screen::Menu;
    for (int i = 0; i < 8; ++i) {
        Algo a = static_cast<Algo>(i);
        if (button({20.f + i * 108, 55, 104, 36}, algoName(a), st.algo == a)) { st.algo = a; build(app); }
    }

    // Playback input.
    if (IsKeyPressed(KEY_SPACE) && st.cursor < st.steps.size()) ++st.cursor;
    if (IsKeyPressed(KEY_A)) st.autoPlay = !st.autoPlay;
    if (IsKeyPressed(KEY_E)) st.cursor = st.steps.size();
    if (IsKeyPressed(KEY_R)) st.cursor = 0;
    if (IsKeyPressed(KEY_D) && isSort(st.algo)) { st.sampleData = !st.sampleData; build(app); }
    if (st.autoPlay && ++st.frame % 6 == 0 && st.cursor < st.steps.size()) ++st.cursor;

    Rectangle area{20, 100, 860, 660};
    panel(area);
    if (isGraphAlgo(st.algo)) drawGraphTrace(app, area);
    else if (st.algo == Algo::Knapsack) drawKnapsackTrace(area);
    else drawSortTrace(area);

    // Side panel: step info, presets, summary.
    int x = 900;
    drawText(TextFormat("Step %zu / %zu %s", st.cursor, st.steps.size(), st.autoPlay ? "(auto)" : ""), x, 105, 22, BLACK);
    if (st.cursor > 0) {
        const Step& s = st.steps[st.cursor - 1];
        const char* kinds[] = {"Visit", "Examine", "Push", "Pop", "Relax", "Skip (stale)", "Found", "Info", "Swap"};
        drawText(TextFormat("%s  v/i=%d  e/j=%d  value=%.3f", kinds[static_cast<int>(s.kind)], s.vertex, s.edge, s.value), x, 135, 17, DARKBLUE);
    }
    drawText("Space next  A auto  E end  R restart", x, 162, 16, GRAY);
    if (st.algo == Algo::Dijkstra || st.algo == Algo::AStar) {
        const Preset ps[] = {Preset::Balanced, Preset::Speed, Preset::Economy, Preset::Safety};
        for (int i = 0; i < 4; ++i)
            if (button({(float)x + i * 92, 190, 88, 32}, presetName(ps[i]), st.preset == ps[i])) { st.preset = ps[i]; build(app); }
    }
    drawText("Result (whole run):", x, 240, 18, DARKGRAY);
    for (size_t i = 0; i < st.summary.size(); ++i) drawText(st.summary[i].c_str(), x, 262 + (int)i * 22, 16, BLACK);
    drawText("Same library function as the game; the", x, 700, 15, GRAY);
    drawText("trace is recorded through a StepCallback.", x, 718, 15, GRAY);
}

} // namespace gui
