// RefuelDP.cpp - minimum-stop-time refuelling plan over a fixed route.
#include "algo/RefuelDP.h"
#include <cmath>
#include <limits>

namespace racing {

int fuelToUnits(double fuel) {
    return static_cast<int>(std::ceil(fuel * kFuelUnitsPerFuel - 1e-6));
}
int fuelToUnitsFloor(double fuel) {
    return static_cast<int>(std::floor(fuel * kFuelUnitsPerFuel + 1e-6));
}

RefuelPlan refuelDP(const std::vector<RefuelStop>& stops, int capacity, int startFuel,
                    int maxBuy, double stopTime, const StepCallback& onStep) {
    RefuelPlan plan;
    int m = static_cast<int>(stops.size());
    if (m == 0 || capacity < 0 || startFuel < 0 || startFuel > capacity) return plan;
    const double kInf = std::numeric_limits<double>::infinity();
    // dp[j][f] and, for reconstruction, the previous fuel level and the purchase made.
    std::vector<std::vector<double>> dp(m, std::vector<double>(capacity + 1, kInf));
    std::vector<std::vector<int>> prevFuel(m, std::vector<int>(capacity + 1, -1));
    std::vector<std::vector<int>> bought(m, std::vector<int>(capacity + 1, 0));
    dp[0][startFuel] = 0;

    for (int j = 0; j + 1 < m; ++j) {
        int need = stops[j].fuelToNext;
        int buyLimit = stops[j].canBuy ? maxBuy : 0;
        for (int f = 0; f <= capacity; ++f) {
            if (dp[j][f] == kInf) continue;              // unreachable state: skip
            plan.counters.states++;
            if (onStep) onStep({StepKind::Visit, j, f, dp[j][f]});
            for (int a = 0; a <= buyLimit && f + a <= capacity; ++a) {
                if (f + a < need) continue;              // cannot reach next stop with this much
                int next = f + a - need;
                double t = dp[j][f] + (a > 0 ? stopTime : 0.0);
                if (t < dp[j + 1][next]) {               // strict: first (smallest a, f) wins ties
                    dp[j + 1][next] = t;
                    prevFuel[j + 1][next] = f;
                    bought[j + 1][next] = a;
                    plan.counters.relaxed++;
                }
            }
        }
    }
    // Best arrival state: least time, then most fuel left.
    int bestF = -1;
    for (int f = capacity; f >= 0; --f)
        if (dp[m - 1][f] < kInf && (bestF == -1 || dp[m - 1][f] < dp[m - 1][bestF])) bestF = f;
    if (bestF == -1) return plan;                        // infeasible: no way to reach the end
    plan.feasible = true;
    plan.totalStopTime = dp[m - 1][bestF];
    plan.arrivalFuel = bestF;
    plan.purchase.assign(m, 0);
    for (int j = m - 1, f = bestF; j > 0; --j) {         // walk back through stored choices
        plan.purchase[j - 1] = bought[j][f];
        f = prevFuel[j][f];
    }
    for (int a : plan.purchase) plan.stopsMade += (a > 0);
    if (onStep) onStep({StepKind::Found, m - 1, bestF, plan.totalStopTime});
    return plan;
}

} // namespace racing
