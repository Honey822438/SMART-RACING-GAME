// M1 tests: track files, loader errors and structural validator (PDF §4.1).
#include "TestFramework.h"
#include "core/Cost.h"
#include "core/TrackLoader.h"
#include <cstdio>
#include <fstream>
#include <limits>
using namespace racing;

static Graph loadOrEmpty(const std::string& file) {
    Graph g; std::string err;
    if (!loadTrack(dataPath("tracks/" + file), g, err)) testfw::reportFailure(err.c_str(), __FILE__, __LINE__);
    return g;
}

TEST(tracks_all_three_load_and_validate) {
    const char* files[] = {"circuit1.txt", "circuit2.txt", "circuit3.txt"};
    for (const char* f : files) {
        Graph g = loadOrEmpty(f);
        CHECK(g.vertexCount() > 0);
        CHECK(!g.name.empty());
        std::vector<std::string> problems = validateTrackStructure(g);
        for (const std::string& p : problems) testfw::reportFailure(p.c_str(), f, 0);
        CHECK(problems.empty());
        CHECK(g.checkpointCount() >= 10);
    }
}

// Writes text to a temporary file and tries to load it.
static bool loadText(const std::string& text, std::string& err) {
    const char* path = "racing_test_tmp_track.txt";
    { std::ofstream out(path); out << text; }
    Graph g;
    bool ok = loadTrack(path, g, err);
    std::remove(path);
    return ok;
}

TEST(tracks_loader_reports_errors) {
    std::string err;
    Graph g;
    CHECK(!loadTrack("no/such/file.txt", g, err));
    CHECK(!loadText("V 0 0 0 ROCKET -1\n", err));             // unknown type
    CHECK(err.find("line 1") != std::string::npos);
    CHECK(!loadText("V 1 0 0 START -1\n", err));              // id not sequential
    CHECK(!loadText("V 0 0 0 START -1\nE 0 0 3 1 1 1 1 0 0\n", err));  // missing endpoint
    CHECK(!loadText("V 0 0 0 START\n", err));                 // too few fields
    CHECK(!loadText("Q 1 2 3\n", err));                       // unknown record
    CHECK(loadText("# only a comment\n\nNAME Tiny\nV 0 0 0 START -1\n", err));
}

TEST(tracks_validator_rejects_bad_track) {
    Graph g;
    g.addVertex(0, 0, VertexType::Start);
    g.addVertex(100, 0, VertexType::Checkpoint, 1);
    g.addVertex(200, 0, VertexType::Checkpoint, 3);          // gap: order 2 missing
    g.addEdge(0, 1, 50, 1, 1, 1);                             // shorter than straight line (100)
    g.addEdge(1, 2, 100, 1, 1, 9);                            // difficulty out of range
    std::vector<std::string> p = validateTrackStructure(g);
    auto has = [&](const std::string& s) {
        for (const std::string& x : p) if (x.find(s) != std::string::npos) return true;
        return false;
    };
    CHECK(has("FINISH"));
    CHECK(has("at least 10 checkpoints"));
    CHECK(has("without gaps"));
    CHECK(has("straight-line"));
    CHECK(has("difficulty"));
    CHECK(has("shortcuts"));
    CHECK(has("DEADEND"));
}

// ---- Test-only oracle: exhaustive search over all simple paths (exponential, small legs only).
static void allPathsBest(const Graph& g, int u, int t, const CostWeights& w, std::vector<bool>& seen,
                         std::vector<int>& path, double cost, double& best, std::vector<int>& bestPath) {
    if (u == t) { if (cost < best) { best = cost; bestPath = path; } return; }
    for (int e : g.outEdges(u)) {
        if (!g.isOpen(e)) continue;
        int v = g.otherEnd(e, u);
        if (seen[v]) continue;
        seen[v] = true; path.push_back(e);
        allPathsBest(g, v, t, w, seen, path, cost + edgeCost(g, e, w), best, bestPath);
        seen[v] = false; path.pop_back();
    }
}
static std::vector<int> bestLeg(const Graph& g, int s, int t, Preset p) {
    std::vector<bool> seen(g.vertexCount(), false);
    seen[s] = true;
    std::vector<int> path, bestPath;
    double best = std::numeric_limits<double>::infinity();
    allPathsBest(g, s, t, presetWeights(p), seen, path, 0, best, bestPath);
    return bestPath;
}

TEST(tracks_circuit1_presets_choose_different_routes) {
    Graph g = loadOrEmpty("circuit1.txt");
    int c3 = g.checkpointVertex(3), c4 = g.checkpointVertex(4);
    std::vector<int> speed = bestLeg(g, c3, c4, Preset::Speed);
    std::vector<int> safety = bestLeg(g, c3, c4, Preset::Safety);
    std::vector<int> economy = bestLeg(g, c3, c4, Preset::Economy);
    CHECK(!speed.empty() && !safety.empty() && !economy.empty());
    CHECK(speed.size() == 1 && g.edge(speed[0]).isShortcut);  // takes the dirt shortcut
    CHECK(speed != safety);
    CHECK(speed != economy);
    CHECK(safety != economy);
}
