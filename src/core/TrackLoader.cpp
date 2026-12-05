// TrackLoader.cpp - circuit file parser and structural validator.
#include "core/TrackLoader.h"
#include <cmath>
#include <fstream>
#include <sstream>

namespace racing {

// Maps a type keyword to VertexType; returns false if unknown. O(1).
static bool parseType(const std::string& s, VertexType& t) {
    if (s == "START")        t = VertexType::Start;
    else if (s == "FINISH")  t = VertexType::Finish;
    else if (s == "CHECKPOINT") t = VertexType::Checkpoint;
    else if (s == "INTERSECTION") t = VertexType::Intersection;
    else if (s == "FUEL")    t = VertexType::FuelStation;
    else if (s == "NITRO")   t = VertexType::NitroPickup;
    else if (s == "DEADEND") t = VertexType::DeadEnd;
    else return false;
    return true;
}

bool loadTrack(const std::string& path, Graph& g, std::string& err) {
    g = Graph();
    std::ifstream in(path);
    if (!in) { err = "cannot open " + path; return false; }
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag)) continue;  // blank line
        std::string where = "line " + std::to_string(lineNo) + ": ";
        if (tag == "NAME") {
            std::getline(ss >> std::ws, g.name);
        } else if (tag == "V") {
            int id, cp; double x, y; std::string type; VertexType t;
            if (!(ss >> id >> x >> y >> type >> cp)) { err = where + "bad vertex record"; return false; }
            if (!parseType(type, t)) { err = where + "unknown vertex type " + type; return false; }
            if (id != g.vertexCount()) { err = where + "vertex ids must be 0,1,2,... in order"; return false; }
            g.addVertex(x, y, t, cp);
        } else if (tag == "E") {
            int id, from, to, diff, sc, dir; double d, tm, f;
            if (!(ss >> id >> from >> to >> d >> tm >> f >> diff >> sc >> dir)) {
                err = where + "bad edge record"; return false;
            }
            if (id != g.edgeCount()) { err = where + "edge ids must be 0,1,2,... in order"; return false; }
            if (g.addEdge(from, to, d, tm, f, diff, sc != 0, dir != 0) < 0) {
                err = where + "edge endpoint does not exist"; return false;
            }
        } else {
            err = where + "unknown record " + tag; return false;
        }
    }
    g.computeReferenceValues();
    return true;
}

std::vector<std::string> validateTrackStructure(const Graph& g) {
    std::vector<std::string> problems;
    int starts = 0, finishes = 0, deadEnds = 0, fuel = 0, nitro = 0, shortcuts = 0;
    int maxOrder = 0;
    for (const Vertex& v : g.vertices()) {
        if (v.type == VertexType::Start) ++starts;
        if (v.type == VertexType::Finish) ++finishes;
        if (v.type == VertexType::DeadEnd) ++deadEnds;
        if (v.type == VertexType::FuelStation) ++fuel;
        if (v.type == VertexType::NitroPickup) ++nitro;
        bool isCp = (v.type == VertexType::Checkpoint);
        if (isCp && v.checkpointOrder < 1)
            problems.push_back("checkpoint " + std::to_string(v.id) + " has no order");
        if (!isCp && v.checkpointOrder != -1)
            problems.push_back("vertex " + std::to_string(v.id) + " has an order but is not a checkpoint");
        if (v.checkpointOrder > maxOrder) maxOrder = v.checkpointOrder;
    }
    if (starts != 1)   problems.push_back("need exactly 1 START");
    if (finishes != 1) problems.push_back("need exactly 1 FINISH (lap boundary)");
    if (deadEnds < 1)  problems.push_back("need at least 1 DEADEND");
    if (fuel < 1)      problems.push_back("need at least 1 fuel station");
    if (nitro < 1)     problems.push_back("need at least 1 nitro pickup");
    // Checkpoint orders must be exactly 1..K, each used once, K >= 10.
    int k = g.checkpointCount();
    if (k < 10) problems.push_back("need at least 10 checkpoints, found " + std::to_string(k));
    if (maxOrder != k) problems.push_back("checkpoint orders must be 1..K without gaps");
    for (int order = 1; order <= maxOrder; ++order) {
        int count = 0;
        for (const Vertex& v : g.vertices()) if (v.checkpointOrder == order) ++count;
        if (count != 1) problems.push_back("checkpoint order " + std::to_string(order) + " used " + std::to_string(count) + " times");
    }
    for (const Edge& e : g.edges()) {
        std::string id = "edge " + std::to_string(e.id);
        if (e.isShortcut) ++shortcuts;
        if (e.from == e.to) problems.push_back(id + " is a self-loop");
        if (e.distance < 0 || e.baseTime < 0 || e.fuelCost < 0) problems.push_back(id + " has a negative attribute");
        if (e.difficulty < 1 || e.difficulty > 5) problems.push_back(id + " difficulty outside 1..5");
        // A* admissibility needs road length >= straight-line distance (PDF §5.2).
        const Vertex& a = g.vertex(e.from);
        const Vertex& b = g.vertex(e.to);
        double straight = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
        if (e.distance + 1e-9 < straight) problems.push_back(id + " shorter than straight-line distance");
    }
    if (shortcuts < 2) problems.push_back("need at least 2 shortcuts");
    return problems;
}

std::string dataPath(const std::string& relative) {
    const std::string candidates[] = {"data/" + relative, "../data/" + relative,
                                      std::string(PROJECT_DATA_DIR) + "/" + relative};
    for (const std::string& p : candidates) {
        std::ifstream f(p);
        if (f) return p;
    }
    return candidates[2];
}

} // namespace racing
