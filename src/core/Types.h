// Types.h - plain data records of the game (PDF §3.1, §3.2).
#pragma once
#include <string>
#include <vector>

namespace racing {

// ---- Track graph records (§3.1) ----
enum class VertexType { Start, Finish, Checkpoint, Intersection, FuelStation, NitroPickup, DeadEnd };
enum class EdgeStatus { Open, Blocked, Restricted };

struct Vertex {
    int id = -1;
    double x = 0, y = 0;          // map coordinates (used by the A* heuristic and drawing)
    VertexType type = VertexType::Intersection;
    int checkpointOrder = -1;     // 1..K for mandatory checkpoints, -1 = none
    bool active = true;           // service availability (fuel station / nitro pickup)
};

// One temporary effect on an edge (oil spill or speed restriction). Several may be
// active on the same edge at once; each is stored separately with its own id (§4.5).
enum class EffectKind { OilSpill, SpeedRestriction };
struct EdgeEffect {
    int effectId = -1;            // id of the event that created it (used to remove it on expiry)
    EffectKind kind = EffectKind::OilSpill;
    int difficultyPenalty = 0;    // added to base difficulty
    double speedFactor = 1.0;     // fraction of normal speed allowed (1.0 = no cap)
};

struct Edge {
    int id = -1;
    int from = -1, to = -1;
    double distance = 0;          // non-negative road length
    double baseTime = 0;          // seconds at normal speed
    double fuelCost = 0;          // base fuel before the difficulty multiplier
    int difficulty = 1;           // 1 (easy) .. 5 (hard)
    EdgeStatus status = EdgeStatus::Open;
    bool isShortcut = false;
    bool directed = false;        // true = one-way from -> to
    int blockCount = 0;           // number of active closures (overlapping closures stack)
    std::vector<EdgeEffect> effects; // active temporary effects
};

// ---- Racing / championship records (§3.2) ----
enum class Strategy { Human, FixedRoute, ShortcutLover, ShortestDistance };
enum class RacerStatus { Racing, Waiting, Finished, DNF };

struct Racer {
    int id = 0;
    std::string name;
    bool isHuman = false;
    Strategy strategyType = Strategy::Human;
    int currentVertex = -1;
    double fuel = 0;
    int nitroCharges = 0;
    int lap = 0;                  // laps completed
    int nextCheckpoint = 1;       // order number of the next required checkpoint
    int checkpointsCompleted = 0; // total over the race (used for time-limit ranking)
    double totalTime = 0;
    RacerStatus status = RacerStatus::Racing;
};

struct RaceResult {
    int raceId = 0;
    int racerId = 0;
    int finishPosition = 0;       // 1-based
    double finishTime = 0;        // seconds (time limit if not finished)
    double fastestLap = 0;        // seconds; 0 = no lap completed
    int bonusPoints = 0;
    int pointsAwarded = 0;
    bool finished = false;
    int lapsCompleted = 0;
};

struct ChampionshipEntry {
    int racerId = 0;
    int totalPoints = 0;
    int wins = 0;
    int sumOfFinishPositions = 0;
    double bestFastestLap = 0;    // 0 = none recorded (treated as worst)
};

// Event types with their fixed priority (lower fires first on equal time, §4.5).
enum class EventType {
    RoadBlock = 1, ShortcutToggle = 2, OilSpill = 3, SpeedRestriction = 4,
    FuelStationToggle = 5, NitroBooster = 6,
    ExpireEffect = 7               // automatically scheduled clear/restore action
};

struct Event {
    int eventId = 0;
    EventType type = EventType::RoadBlock;
    double triggerTime = 0;
    int priority = 0;
    long insertionSequence = 0;
    int targetEdgeOrVertex = -1;
    double duration = 0;          // 0 = until reversed/cleared
    bool cancelled = false;
    // For ExpireEffect only: which event this expiry undoes.
    int sourceEventId = -1;
    EventType sourceType = EventType::RoadBlock;
};

} // namespace racing
