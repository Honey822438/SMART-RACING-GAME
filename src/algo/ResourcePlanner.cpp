// ResourcePlanner.cpp - knapsack pickup choice + refuelling DP with feasibility repair.
#include "algo/ResourcePlanner.h"
#include "algo/ShortestPath.h"
#include "core/Config.h"
#include <cmath>

namespace racing {

int nitroBenefitTenths() {
    double saved = config::kNitroDuration * (1.0 - 1.0 / config::kNitroSpeedFactor);
    return static_cast<int>(std::lround(saved * 10));
}

int detourBudgetTenths(Preset p) {
    switch (p) {
        case Preset::Speed:   return 40;   // will detour a little for nitro
        case Preset::Balanced: return 30;
        case Preset::Safety:  return 20;
        case Preset::Economy: return 10;   // detours cost fuel
        case Preset::DistanceOnly: return 0;
    }
    return 0;
}

std::vector<RefuelStop> buildRefuelStops(const Graph& g, const std::vector<int>& vertices,
                                         const std::vector<int>& edges) {
    std::vector<RefuelStop> stops;
    for (size_t i = 0; i < vertices.size(); ++i) {
        const Vertex& v = g.vertex(vertices[i]);
        RefuelStop s;
        s.vertex = v.id;
        s.canBuy = (v.type == VertexType::FuelStation && v.active);
        s.fuelToNext = (i < edges.size()) ? fuelToUnits(g.effectiveFuel(edges[i])) : 0;
        stops.push_back(s);
    }
    return stops;
}

RefuelPlan planRefuelForRoute(const Graph& g, const std::vector<int>& vertices,
                              const std::vector<int>& edges, double currentFuel) {
    int capacity = fuelToUnitsFloor(config::kMaxFuel);
    int start = fuelToUnitsFloor(currentFuel);
    if (start > capacity) start = capacity;
    if (start < 0) start = 0;
    return refuelDP(buildRefuelStops(g, vertices, edges), capacity, start,
                    config::kMaxFuelPurchase * kFuelUnitsPerFuel, config::kRefuelStopTime);
}

namespace {
const CostWeights kTimeOnly{0, 1, 0, 0, 0};

// Best place to visit pickup p from the route: replace edge i (u->v) by u~>p~>v.
struct Insertion { int index = -1; double extraSeconds = 0; Path toP, fromP; };

// Best edge i in [lo, hi) to replace by u~>p~>v (least extra time; ties -> lower i).
Insertion bestInsertion(const Graph& g, const std::vector<int>& vertices, const std::vector<int>& edges, int p,
                        size_t lo, size_t hi) {
    Insertion best;
    for (size_t i = lo; i < hi && i < edges.size(); ++i) {
        // Skip if p is already visited next to this point (route positions i-1 .. i+2): that would
        // be no detour at all, or a back-and-forth shuttle that only games the 40-unit limit.
        bool nearby = false;
        for (size_t k = (i == 0 ? 0 : i - 1); k <= i + 2 && k < vertices.size(); ++k) nearby = nearby || vertices[k] == p;
        if (nearby) continue;
        ShortestPathResult a = dijkstra(g, vertices[i], p, kTimeOnly);
        ShortestPathResult b = dijkstra(g, p, vertices[i + 1], kTimeOnly);
        if (!a.path.found || !b.path.found) continue;
        // Costs are T/Tref, so multiply by Tref to get seconds.
        double extra = (a.cost + b.cost) * g.refTime() - g.effectiveTime(edges[i]);
        if (best.index == -1 || extra < best.extraSeconds - 1e-9) {
            best.index = static_cast<int>(i); best.extraSeconds = extra; best.toP = a.path; best.fromP = b.path;
        }
    }
    return best;
}
Insertion bestInsertion(const Graph& g, const std::vector<int>& vertices, const std::vector<int>& edges, int p) {
    return bestInsertion(g, vertices, edges, p, 0, edges.size());
}

bool onRoute(const std::vector<int>& vertices, int p) {
    for (int v : vertices) if (v == p) return true;
    return false;
}

// Splices the detour of `ins` into the route (edge ins.index replaced by toP + fromP).
void applyInsertion(std::vector<int>& vertices, std::vector<int>& edges, const Insertion& ins) {
    std::vector<int> nv(vertices.begin(), vertices.begin() + ins.index + 1);
    std::vector<int> ne(edges.begin(), edges.begin() + ins.index);
    for (size_t k = 1; k < ins.toP.vertices.size(); ++k) nv.push_back(ins.toP.vertices[k]);
    for (int e : ins.toP.edges) ne.push_back(e);
    for (size_t k = 1; k < ins.fromP.vertices.size(); ++k) nv.push_back(ins.fromP.vertices[k]);
    for (int e : ins.fromP.edges) ne.push_back(e);
    for (size_t k = ins.index + 2; k < vertices.size(); ++k) nv.push_back(vertices[k]);
    for (size_t k = ins.index + 1; k < edges.size(); ++k) ne.push_back(edges[k]);
    vertices.swap(nv);
    edges.swap(ne);
}

// Splices pickup p in at its best position (unchanged if already on route / unreachable).
void insertPickup(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges, int p) {
    if (onRoute(vertices, p)) return;
    Insertion ins = bestInsertion(g, vertices, edges, p);
    if (ins.index >= 0) applyInsertion(vertices, edges, ins);
}

// Lap segments of a route as edge-index ranges [lo, hi): a new segment starts after each
// visit of the Finish vertex (lap boundary). O(L).
std::vector<std::pair<size_t, size_t>> lapSegments(const Graph& g, const std::vector<int>& vertices) {
    int finish = g.findVertexOfType(VertexType::Finish);
    std::vector<std::pair<size_t, size_t>> segs;
    size_t lo = 0;
    for (size_t i = 1; i < vertices.size(); ++i) {
        if (vertices[i] == finish) { segs.push_back({lo, i}); lo = i; }
    }
    if (lo + 1 < vertices.size()) segs.push_back({lo, vertices.size() - 1});
    return segs;
}
} // namespace

double executePurchase(double fuel, int plannedUnits) {
    double planned = plannedUnits / static_cast<double>(kFuelUnitsPerFuel);
    double space = config::kMaxFuel - fuel;
    if (space < 0) space = 0;
    return fuel + (planned < space ? planned : space);
}

// First route edge that cannot be driven even when filling up (max purchase) at every station
// before it - the most fuel a car could possibly have there. -1 if there is none. O(L).
static int firstShortfall(const std::vector<RefuelStop>& stops, int start, int capacity, int maxBuy) {
    int f = start;
    for (size_t j = 0; j + 1 < stops.size(); ++j) {
        if (stops[j].canBuy) f = (f + maxBuy < capacity) ? f + maxBuy : capacity;
        if (f < stops[j].fuelToNext) return static_cast<int>(j);
        f -= stops[j].fuelToNext;
    }
    return -1;
}

RefuelPlan refuelWithStationDetours(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges,
                                    double currentFuel, std::vector<std::string>& notes) {
    RefuelPlan fuel = planRefuelForRoute(g, vertices, edges, currentFuel);
    // Hard bound so the loop always terminates.
    int activeStations = 0;
    for (const Vertex& v : g.vertices()) activeStations += (v.type == VertexType::FuelStation && v.active);
    int maxInsertions = 2 * activeStations * static_cast<int>(lapSegments(g, vertices).size());
    const int capacity = fuelToUnitsFloor(config::kMaxFuel);
    const int maxBuy = config::kMaxFuelPurchase * kFuelUnitsPerFuel;
    for (int inserted = 0; !fuel.feasible; ++inserted) {
        if (inserted >= maxInsertions) return fuel;                  // bound reached: infeasible
        int start = fuelToUnitsFloor(currentFuel);
        if (start > capacity) start = capacity;
        int k = firstShortfall(buildRefuelStops(g, vertices, edges), start, capacity, maxBuy);
        // If even unlimited filling works, the DP failure is about purchase limits further on;
        // then any position may help, so search the whole route.
        size_t hi = (k < 0) ? edges.size() : static_cast<size_t>(k) + 1;
        // Cheapest (least extra time) detour to an active station replacing an edge at or
        // before the shortfall, accepted only if the car can actually REACH the inserted
        // station (no shortfall before it, simulated with fill-ups at earlier stations).
        // Ties -> lower position, then lower station id. O(S * L * (V+E) log V).
        Insertion best;
        int bestStation = -1;
        for (const Vertex& v : g.vertices()) {
            if (v.type != VertexType::FuelStation || !v.active) continue;
            for (size_t i = 0; i < hi; ++i) {
                Insertion ins = bestInsertion(g, vertices, edges, v.id, i, i + 1);
                if (ins.index < 0) continue;
                if (bestStation != -1 && ins.extraSeconds >= best.extraSeconds - 1e-9) continue;
                std::vector<int> tv = vertices, te = edges;
                applyInsertion(tv, te, ins);
                int stationIndex = ins.index + static_cast<int>(ins.toP.edges.size());
                int k2 = firstShortfall(buildRefuelStops(g, tv, te), start, capacity, maxBuy);
                if (k2 >= 0 && k2 < stationIndex) continue;           // runs dry before the station
                best = ins;
                bestStation = v.id;
            }
        }
        if (bestStation == -1) return fuel;                          // no station can be reached in time
        applyInsertion(vertices, edges, best);
        notes.push_back("added fuel-station detour via vertex " + std::to_string(bestStation));
        fuel = planRefuelForRoute(g, vertices, edges, currentFuel);
    }
    return fuel;
}

std::vector<KnapsackItem> nitroCandidates(const Graph& g, const std::vector<int>& vertices,
                                          const std::vector<int>& edges, int room) {
    std::vector<KnapsackItem> items;
    int benefit = room > 0 ? nitroBenefitTenths() : 0;
    for (const Vertex& v : g.vertices()) {
        if (v.type != VertexType::NitroPickup || !v.active) continue;   // availability check
        KnapsackItem it;
        it.id = v.id;
        it.vertex = v.id;
        it.name = "nitro@" + std::to_string(v.id);
        it.benefit = benefit;
        if (onRoute(vertices, v.id)) {
            it.cost = 0;                                                 // zero-cost pickup
        } else {
            Insertion ins = bestInsertion(g, vertices, edges, v.id);
            if (ins.index < 0) continue;                                 // unreachable pickup
            double extra = ins.extraSeconds < 0 ? 0 : ins.extraSeconds;
            it.cost = static_cast<int>(std::ceil(extra * 10 - 1e-6));
        }
        items.push_back(it);
    }
    return items;
}

ResourcePlan planResources(const Graph& g, const RoutePlan& route, double currentFuel,
                           int nitroCharges, int budgetTenths, bool useGreedy) {
    ResourcePlan plan;
    if (!route.feasible) { plan.notes.push_back("no route: recovery policy applies"); return plan; }
    int room = config::kMaxNitro - nitroCharges;
    plan.candidates = nitroCandidates(g, route.vertices, route.edges, room);
    plan.choice = useGreedy ? greedyKnapsack(plan.candidates, budgetTenths)
                            : knapsack01(plan.candidates, budgetTenths);

    // Pickups to try, most valuable to keep first = zero/low detour first.
    std::vector<int> keep;   // indices into candidates
    for (int idx : plan.choice.selected) keep.push_back(idx);
    // (1) Nitro capacity: drop the most expensive detours until count <= room.
    while (static_cast<int>(keep.size()) > (room < 0 ? 0 : room)) {
        size_t worst = 0;
        for (size_t k = 1; k < keep.size(); ++k)
            if (plan.candidates[keep[k]].cost > plan.candidates[keep[worst]].cost) worst = k;
        plan.notes.push_back("nitro capacity: dropped " + plan.candidates[keep[worst]].name);
        keep.erase(keep.begin() + static_cast<long>(worst));
    }
    // (2) Fuel feasibility on the ACTUAL detoured route; drop costliest detour until feasible.
    while (true) {
        std::vector<int> vs = route.vertices, es = route.edges;
        for (int idx : keep) insertPickup(g, vs, es, plan.candidates[idx].vertex);
        std::vector<std::string> fuelNotes;
        RefuelPlan fuel = refuelWithStationDetours(g, vs, es, currentFuel, fuelNotes);
        for (const std::string& n : fuelNotes) plan.notes.push_back(n);
        if (fuel.feasible) {
            plan.feasible = true;
            plan.vertices = vs; plan.edges = es; plan.refuel = fuel;
            for (int idx : keep) plan.pickupVertices.push_back(plan.candidates[idx].vertex);
            return plan;
        }
        if (keep.empty()) {
            plan.notes.push_back("no feasible refuelling plan: insufficient fuel / stations");
            plan.vertices = route.vertices; plan.edges = route.edges; plan.refuel = fuel;
            return plan;
        }
        size_t worst = 0;
        for (size_t k = 1; k < keep.size(); ++k)
            if (plan.candidates[keep[k]].cost > plan.candidates[keep[worst]].cost) worst = k;
        plan.notes.push_back("fuel infeasible with " + plan.candidates[keep[worst]].name + ": dropped");
        keep.erase(keep.begin() + static_cast<long>(worst));
    }
}

} // namespace racing
