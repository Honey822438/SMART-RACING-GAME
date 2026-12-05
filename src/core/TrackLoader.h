// TrackLoader.h - read/validate circuit files.
// File format (one record per line, '#' starts a comment):
//   NAME <circuit name...>
//   V <id> <x> <y> <TYPE> <checkpointOrder|-1>
//        TYPE in START FINISH CHECKPOINT INTERSECTION FUEL NITRO DEADEND
//   E <id> <from> <to> <distance> <baseTime> <fuelCost> <difficulty 1..5> <shortcut 0/1> <directed 0/1>
// Ids must be 0,1,2,... in file order so that id == index.
#pragma once
#include "core/Graph.h"
#include <string>
#include <vector>

namespace racing {

// Parses a track file into g (g is cleared first). On failure returns false and
// sets err to "line N: reason". O(file size).
bool loadTrack(const std::string& path, Graph& g, std::string& err);

// Structural validation of a circuit against PDF §3.1/§4.1 (counts, value ranges,
// checkpoint numbering, A*-admissible distances). Returns a list of problems;
// empty = valid. O(V+E). Reachability/cycle checks are added in M2 using BFS/DFS.
std::vector<std::string> validateTrackStructure(const Graph& g);

// Resolves "tracks/circuit1.txt" against ./data, ../data or the build-time data dir.
std::string dataPath(const std::string& relative);

} // namespace racing
