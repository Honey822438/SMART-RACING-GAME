// ResourcePlanner.h - Act 3 in gameplay: which optional nitro pickups to collect
// (0/1 knapsack DP, or greedy for comparison) and where/how much to refuel (refuelling DP).
// Model (documented in ASSUMPTIONS.md):
//   item     = an ACTIVE nitro pickup vertex
//   cost c_i = extra driving time (tenths of a second) to visit it from the planned route
//              (0 if the route already passes it)
//   benefit  = time saved by one nitro charge in tenths: 4 s * (1 - 1/1.5) = 13
//              (0 when the nitro tank is already full)
//   budget B = detour-time budget of the chosen preset (tenths of a second)
// Fuel and nitro capacity are NOT folded into this budget: after the knapsack choice the
// planner (1) enforces nitro capacity and (2) runs the refuelling DP on the actual
// detoured route (adding fuel-station detours if needed); pickups are dropped until the
// whole plan is feasible.
#pragma once
#include "algo/Knapsack.h"
#include "algo/RefuelDP.h"
#include "algo/RoutePlanner.h"
#include "core/Cost.h"
#include "core/Graph.h"
#include <string>
#include <vector>

namespace racing {

int nitroBenefitTenths();          // 13 with the frozen config
int detourBudgetTenths(Preset p);  // per-preset detour budget (tenths of a second)

// Refuel stops along a route: one per vertex; canBuy = active fuel station; fuelToNext =
// effective fuel of the next edge in units (rounded up). O(L).
std::vector<RefuelStop> buildRefuelStops(const Graph& g, const std::vector<int>& vertices,
                                         const std::vector<int>& edges);

// Refuelling DP for a concrete route with the frozen rules (tank, max purchase, stop time).
RefuelPlan planRefuelForRoute(const Graph& g, const std::vector<int>& vertices,
                              const std::vector<int>& edges, double currentFuel);

// Carries out a planned purchase in the real game: buys min(planned, space left in tank).
// Because the DP rounds current fuel DOWN and consumption UP, real fuel >= the DP's
// estimate at every stop, so capping keeps it >= the estimate and the plan stays valid.
double executePurchase(double fuel, int plannedUnits);

// Refuelling DP on the route; if infeasible, finds the first road that cannot be driven
// even when filling up at every station before it, and splices in the cheapest (extra time)
// detour to an active station at or before that point; re-runs the DP and repeats. At most
// 2 x (#active stations) x (#laps of the route) detours are added, so it always terminates.
// Modifies the route in place. Station choice is a greedy heuristic; purchase amounts and
// stops are optimal (DP) for the resulting route.
RefuelPlan refuelWithStationDetours(const Graph& g, std::vector<int>& vertices, std::vector<int>& edges,
                                    double currentFuel, std::vector<std::string>& notes);

// Knapsack items for every active nitro pickup, with detour cost measured against the route.
// `room` = free nitro capacity (benefit 0 if room == 0). O(P * L * (V+E) log V).
std::vector<KnapsackItem> nitroCandidates(const Graph& g, const std::vector<int>& vertices,
                                          const std::vector<int>& edges, int room);

struct ResourcePlan {
    bool feasible = false;               // a complete legal plan exists
    std::vector<int> vertices, edges;    // final route including pickup detours
    std::vector<KnapsackItem> candidates;
    KnapsackResult choice;               // raw knapsack (DP or greedy) selection
    std::vector<int> pickupVertices;     // pickups actually kept after feasibility repair
    RefuelPlan refuel;                   // purchase per vertex of the final route
    std::vector<std::string> notes;      // why pickups were dropped, etc.
};

// Full recommendation for a racer: route -> knapsack pickups -> capacity repair ->
// detoured route -> refuelling DP -> drop pickups until feasible. Never returns an
// infeasible plan as feasible.
ResourcePlan planResources(const Graph& g, const RoutePlan& route, double currentFuel,
                           int nitroCharges, int budgetTenths, bool useGreedy = false);

} // namespace racing
