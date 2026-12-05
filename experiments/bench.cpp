// racing_bench: the five experimental studies of PDF §7. Writes raw CSVs to results/.
//   ./build/racing_bench            (all experiments)
//   ./build/racing_bench 3          (only experiment 3)
// Rules followed (PDF §7):
//   * Release build (-O2), same machine and same input instances for competing algorithms.
//   * 1 warm-up run + 5 timed runs; we report mean, sample std, median.
//   * Only the algorithm call is timed (std::chrono::steady_clock). Input generation, copying the
//     input, file I/O and correctness checks are OUTSIDE the timed region. Data-structure
//     initialisation that the algorithm does itself (dist arrays, heap, DP table) IS included.
//   * Correctness checks run separately after timing; any failure aborts with exit code 1.
//   * Fixed seeds everywhere -> identical inputs on every run.
// The functions benchmarked are exactly the ones the game uses (racing_core).
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/HeapSort.h"
#include "algo/Knapsack.h"
#include "algo/MergeSort.h"
#include "algo/QuickSort.h"
#include "algo/ShortestPath.h"
#include "algo/TopK.h"
#include "algo/UnionFind.h"
#include "core/Graph.h"
#include "core/TrackLoader.h"
#include "game/Championship.h"
#include "game/EventQueue.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>
using namespace racing;

#ifndef PROJECT_RESULTS_DIR
#define PROJECT_RESULTS_DIR "results"
#endif

namespace {

constexpr int kWarmup = 1, kRuns = 5;

// ---------------------------------------------------------------- timing helpers
struct Stats { double mean = 0, stddev = 0, median = 0; };

Stats summarize(std::vector<double> v) {
    Stats s;
    for (double x : v) s.mean += x;
    s.mean /= v.size();
    for (double x : v) s.stddev += (x - s.mean) * (x - s.mean);
    s.stddev = v.size() > 1 ? std::sqrt(s.stddev / (v.size() - 1)) : 0;
    std::sort(v.begin(), v.end());                       // oracle-side helper, not a graded sort
    s.median = v.size() % 2 ? v[v.size() / 2] : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2;
    return s;
}

// Runs setup() (untimed) then run(data) (timed), kWarmup + kRuns times. Returns ms statistics.
template <typename Setup, typename Run>
Stats timeIt(Setup setup, Run run) {
    std::vector<double> ms;
    for (int r = 0; r < kWarmup + kRuns; ++r) {
        auto data = setup();
        auto t0 = std::chrono::steady_clock::now();
        run(data);
        auto t1 = std::chrono::steady_clock::now();
        if (r >= kWarmup) ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    return summarize(ms);
}

void require(bool ok, const std::string& what) {
    if (!ok) { std::cerr << "CORRECTNESS CHECK FAILED: " << what << "\n"; std::exit(1); }
}

// ---------------------------------------------------------------- CSV writer
class Csv {
public:
    Csv(const std::string& name, const std::string& header) : out_(std::string(PROJECT_RESULTS_DIR) + "/" + name) {
        if (!out_) { std::cerr << "cannot write results/" << name << "\n"; std::exit(1); }
        out_ << header << "\n";
        std::cout << "  -> results/" << name << "\n";
    }
    template <typename... A> void row(const A&... a) {
        std::ostringstream ss; int i = 0;
        ((ss << (i++ ? "," : "") << a), ...);
        out_ << ss.str() << "\n";
    }
private:
    std::ofstream out_;
};

// ---------------------------------------------------------------- random graph generator
// Jittered grid of V vertices (coordinates documented: cell = 100 units, jitter +-30).
//  sparse: each vertex linked to its right and lower grid neighbour  -> E ~ 2V
//  dense : sparse + 6 extra roads per vertex to random vertices within +-3 cells -> E ~ 8V
// Road attributes: distance = euclid * U(1, 1.5) (so distance >= straight line),
// time = distance / U(20, 40), fuel = distance * U(0.04, 0.06), difficulty U{1..5}.
Graph randomGraph(int V, bool dense, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> U(0, 1);
    Graph g;
    int side = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(V))));
    for (int i = 0; i < V; ++i)
        g.addVertex((i % side) * 100 + (U(rng) - 0.5) * 60, (i / side) * 100 + (U(rng) - 0.5) * 60, VertexType::Intersection);
    auto road = [&](int a, int b) {
        double dx = g.vertex(a).x - g.vertex(b).x, dy = g.vertex(a).y - g.vertex(b).y;
        double d = std::sqrt(dx * dx + dy * dy) * (1 + 0.5 * U(rng));
        g.addEdge(a, b, d, d / (20 + 20 * U(rng)), d * (0.04 + 0.02 * U(rng)), 1 + static_cast<int>(rng() % 5));
    };
    for (int i = 0; i < V; ++i) {
        int r = i % side;
        if (r + 1 < side && i + 1 < V) road(i, i + 1);
        if (i + side < V) road(i, i + side);
    }
    if (dense)
        for (int i = 0; i < V; ++i)
            for (int k = 0; k < 6; ++k) {
                int dr = static_cast<int>(rng() % 7) - 3, dc = static_cast<int>(rng() % 7) - 3;
                int row = i / side + dr, col = i % side + dc;
                int j = row * side + col;
                if (row < 0 || col < 0 || col >= side || j >= V || j == i) continue;
                road(i, j);
            }
    g.computeReferenceValues();
    return g;
}

// ================================================================ Experiment 1: BFS / DFS
void experiment1() {
    std::cout << "Experiment 1 - BFS and DFS\n";
    Csv csv("exp1_bfs_dfs.csv",
            "graph,V,E,V_plus_E,algorithm,mean_ms,std_ms,median_ms,visited,edges_examined,ns_per_V_plus_E");
    for (bool dense : {false, true})
        for (int V : {1000, 5000, 20000, 50000, 100000, 200000}) {
            Graph g = randomGraph(V, dense, 100u + V);
            long long VE = g.vertexCount() + g.edgeCount();
            const char* kind = dense ? "dense" : "sparse";
            BfsResult b; DfsResult d;
            Stats tb = timeIt([] { return 0; }, [&](int) { b = bfs(g, 0); });
            Stats td = timeIt([] { return 0; }, [&](int) { d = dfs(g, 0); });
            csv.row(kind, V, g.edgeCount(), VE, "BFS", tb.mean, tb.stddev, tb.median, b.counters.visited,
                    b.counters.edgesExamined, tb.mean * 1e6 / VE);
            csv.row(kind, V, g.edgeCount(), VE, "DFS", td.mean, td.stddev, td.median, d.counters.visited,
                    d.counters.edgesExamined, td.mean * 1e6 / VE);

            // ---- correctness (untimed) ----
            // BFS certificate: dist[s]=0; every open edge changes dist by <= 1; every other reached
            // vertex has a neighbour exactly one closer -> dist is the minimum edge count.
            require(b.dist[0] == 0, "bfs source");
            for (const Edge& e : g.edges()) require(std::abs(b.dist[e.from] - b.dist[e.to]) <= 1, "bfs edge slack");
            for (int v = 1; v < g.vertexCount(); ++v) {
                bool ok = false;
                for (int e : g.outEdges(v)) ok = ok || b.dist[g.otherEnd(e, v)] == b.dist[v] - 1;
                require(ok, "bfs parent exists");
            }
            // DFS: same reachable set as BFS; components and cycle agree with union-find.
            require(d.order.size() == b.order.size(), "dfs reaches same set as bfs");
            UnionFind uf(g.vertexCount());
            for (const Edge& e : g.edges()) uf.unite(e.from, e.to);
            ComponentsResult comp = connectedComponents(g);
            require(comp.count == uf.setCount(), "components == union-find sets");
            bool cycleExpected = g.edgeCount() > g.vertexCount() - comp.count;   // forest has V - c edges
            require(detectCycle(g).hasCycle == cycleExpected, "cycle detection");
            std::printf("  %-6s V=%-7d E=%-8d BFS %8.3f ms  DFS %8.3f ms  (checks OK)\n", kind, V, g.edgeCount(), tb.mean, td.mean);
        }
}

// ================================================================ Experiment 2: Dijkstra / A*
void experiment2() {
    std::cout << "Experiment 2 - Dijkstra and A*\n";
    Csv csv("exp2_dijkstra_astar.csv",
            "graph,V,E,preset,query,source,target,algorithm,mean_ms,std_ms,expanded,relaxed,heap_push,heap_pop,cost");
    Csv sum("exp2_summary.csv",
            "graph,V,E,preset,queries,dijkstra_ms,astar_ms,dijkstra_expanded,astar_expanded,astar_fewer,astar_equal,astar_more,heuristic_ratio");
    const Preset presets[] = {Preset::DistanceOnly, Preset::Balanced, Preset::Safety};

    auto runGraph = [&](const std::string& name, const Graph& g, const std::vector<std::pair<int, int>>& queries, bool perQueryRows) {
        for (Preset p : presets) {
            CostWeights w = presetWeights(p);
            double ratio = heuristicRatio(g, w);
            double dms = 0, ams = 0; long long dexp = 0, aexp = 0; int fewer = 0, equal = 0, more = 0;
            for (size_t q = 0; q < queries.size(); ++q) {
                int s = queries[q].first, t = queries[q].second;
                ShortestPathResult d, a;
                Stats td = timeIt([] { return 0; }, [&](int) { d = dijkstra(g, s, t, w); });
                Stats ta = timeIt([] { return 0; }, [&](int) { a = astar(g, s, t, w, ratio); });
                require(d.path.found == a.path.found, "same reachability");
                require(std::fabs(d.cost - a.cost) <= 1e-9 * std::max(1.0, d.cost), "Dijkstra cost == A* cost");
                if (perQueryRows) {
                    csv.row(name, g.vertexCount(), g.edgeCount(), presetName(p), q, s, t, "Dijkstra", td.mean, td.stddev,
                            d.counters.expanded, d.counters.relaxed, d.counters.heapPushes, d.counters.heapPops, d.cost);
                    csv.row(name, g.vertexCount(), g.edgeCount(), presetName(p), q, s, t, "AStar", ta.mean, ta.stddev,
                            a.counters.expanded, a.counters.relaxed, a.counters.heapPushes, a.counters.heapPops, a.cost);
                }
                dms += td.mean; ams += ta.mean; dexp += d.counters.expanded; aexp += a.counters.expanded;
                if (a.counters.expanded < d.counters.expanded) ++fewer;
                else if (a.counters.expanded == d.counters.expanded) ++equal;
                else ++more;
            }
            sum.row(name, g.vertexCount(), g.edgeCount(), presetName(p), queries.size(), dms, ams, dexp, aexp, fewer, equal, more, ratio);
            std::printf("  %-18s %-12s Dijkstra %9.3f ms exp %9lld | A* %9.3f ms exp %9lld | A* fewer/equal/more %d/%d/%d\n",
                        name.c_str(), presetName(p), dms, dexp, ams, aexp, fewer, equal, more);
        }
    };

    // Hand-designed circuits: every ordered pair (s != t).
    for (int c = 1; c <= 3; ++c) {
        Graph g; std::string err;
        require(loadTrack(dataPath("tracks/circuit" + std::to_string(c) + ".txt"), g, err), err);
        std::vector<std::pair<int, int>> q;
        for (int s = 0; s < g.vertexCount(); ++s)
            for (int t = 0; t < g.vertexCount(); ++t) if (s != t) q.push_back({s, t});
        runGraph("circuit" + std::to_string(c), g, q, false);
    }
    // Random graphs: 10 fixed (s,t) pairs per graph.
    for (bool dense : {false, true})
        for (int V : {1000, 10000, 100000}) {
            Graph g = randomGraph(V, dense, 200u + V);
            std::mt19937 rng(7u + V);
            std::vector<std::pair<int, int>> q;
            for (int i = 0; i < 10; ++i) q.push_back({static_cast<int>(rng() % V), static_cast<int>(rng() % V)});
            runGraph(std::string(dense ? "dense" : "sparse") + "_" + std::to_string(V), g, q, true);
        }
}

// ================================================================ Experiment 3: DP / Greedy
std::string ids(const std::vector<KnapsackItem>& items, const std::vector<int>& sel) {
    std::string s;
    for (int i : sel) s += (s.empty() ? "" : " ") + items[i].name;
    return s.empty() ? "-" : s;
}

void experiment3() {
    std::cout << "Experiment 3 - DP and Greedy (0/1 knapsack)\n";
    Csv csv("exp3_knapsack.csv",
            "case,m,B,dp_value,greedy_value,brute_value,greedy_gap_pct,dp_states,dp_ms,greedy_ms,brute_ms,dp_selected,greedy_selected");
    auto mk = [](std::vector<std::pair<int, int>> cb, const char* names) {
        std::vector<KnapsackItem> v;
        for (size_t i = 0; i < cb.size(); ++i) v.push_back({static_cast<int>(i), std::string(1, names[i]), cb[i].first, cb[i].second, -1});
        return v;
    };
    auto runCase = [&](const std::string& name, const std::vector<KnapsackItem>& items, int B, bool brute) {
        KnapsackResult d, g, b;
        Stats td = timeIt([] { return 0; }, [&](int) { d = knapsack01(items, B); });
        Stats tg = timeIt([] { return 0; }, [&](int) { g = greedyKnapsack(items, B); });
        Stats tb;
        if (brute) {
            tb = timeIt([] { return 0; }, [&](int) { b = bruteForceKnapsack(items, B); });
            require(b.bestValue == d.bestValue, "DP == brute force (" + name + ")");
        }
        require(g.bestValue <= d.bestValue && d.totalCost <= B && g.totalCost <= B, "greedy <= DP, budgets");
        double gap = d.bestValue ? 100.0 * (d.bestValue - g.bestValue) / d.bestValue : 0;
        bool named = items.size() <= 26 && items[0].name.size() == 1;
        csv.row(name, items.size(), B, d.bestValue, g.bestValue, brute ? std::to_string(b.bestValue) : "", gap, d.counters.states,
                td.mean, tg.mean, brute ? std::to_string(tb.mean) : "", named ? ids(items, d.selected) : "",
                named ? ids(items, g.selected) : "");
        return std::make_pair(d.bestValue, g.bestValue);
    };
    auto pdf = runCase("pdf_example", mk({{6, 30}, {5, 24}, {5, 24}}, "ABC"), 10, true);
    require(pdf.first == 48 && pdf.second == 30, "PDF example DP 48 / greedy 30");
    auto c1 = runCase("greedy_worse_1", mk({{1, 2}, {10, 15}}, "AB"), 10, true);
    auto c2 = runCase("greedy_worse_2", mk({{5, 10}, {4, 7}, {4, 7}, {2, 3}}, "PQRS"), 8, true);
    require(c1.second < c1.first && c2.second < c2.first, "greedy strictly worse in both new cases");
    std::printf("  PDF example: DP %d greedy %d | case1 DP %d greedy %d | case2 DP %d greedy %d\n",
                pdf.first, pdf.second, c1.first, c1.second, c2.first, c2.second);

    // Random instances: costs U{1..max(1,B/4)}, benefits U{1..100}. Brute force for m <= 20.
    for (int m : {5, 10, 15, 20, 50, 100, 200, 500})
        for (int B : {10, 50, 100, 500, 1000}) {
            std::mt19937 rng(300u + m * 1000u + B);
            std::vector<KnapsackItem> items;
            for (int i = 0; i < m; ++i) {
                KnapsackItem it; it.id = i; it.name = "i" + std::to_string(i);
                it.cost = 1 + static_cast<int>(rng() % std::max(1, B / 4));
                it.benefit = 1 + static_cast<int>(rng() % 100);
                items.push_back(it);
            }
            runCase("random", items, B, m <= 20);
        }
    std::printf("  random instances done (brute force agreed with DP for every m <= 20)\n");
}

// ================================================================ Experiment 4: event heap
void experiment4() {
    std::cout << "Experiment 4 - Event priority queue\n";
    Csv csv("exp4_events.csv",
            "n,cancelled,expiries,insert_mean_ms,insert_std_ms,extract_mean_ms,extract_std_ms,heap_push,heap_pop,comparisons,swaps,popped,order_ok");
    const EventType types[] = {EventType::RoadBlock, EventType::ShortcutToggle, EventType::OilSpill,
                               EventType::SpeedRestriction, EventType::FuelStationToggle, EventType::NitroBooster};
    for (int n : {1000, 10000, 100000, 1000000}) {
        // Fixed workload: many equal timestamps (time in [0, n/10)), random types -> priority ties,
        // and the insertion sequence decides the rest. 20% get an expiry event; 10% are cancelled.
        struct Spec { EventType type; double t; int target; double dur; };
        std::vector<Spec> specs;
        std::mt19937 rng(400u + n);
        for (int i = 0; i < n; ++i)
            specs.push_back({types[rng() % 6], static_cast<double>(rng() % std::max(1, n / 10)), static_cast<int>(rng() % 50),
                             (rng() % 5 == 0) ? 20.0 : 0.0});
        std::vector<int> toCancel;
        for (int i = 0; i < n; ++i) if (rng() % 10 == 0) toCancel.push_back(i);

        // Fill: schedule all events + expiries, apply cancellations (timed = insertion phase).
        auto fill = [&](EventQueue& q) {
            std::vector<int> idsv; idsv.reserve(specs.size());
            for (const Spec& s : specs) {
                int id = q.schedule(s.type, s.t, s.target, s.dur);
                idsv.push_back(id);
                if (s.dur > 0) q.schedule(EventType::ExpireEffect, s.t + s.dur, s.target, 0, id, s.type);
            }
            for (int i : toCancel) q.cancel(idsv[i]);
        };
        Stats ins = timeIt([] { return 0; }, [&](int) { EventQueue q; fill(q); });
        Stats ext = timeIt([&] { auto q = std::make_unique<EventQueue>(); fill(*q); return q; },
                           [](std::unique_ptr<EventQueue>& q) { while (q->hasPending()) q->popNext(); });

        // Correctness + counters on one separate run.
        EventQueue q; fill(q);
        long long pushes = q.counters.heapPushes;
        std::vector<Event> out;
        while (q.hasPending()) out.push_back(q.popNext());
        EventLess less;
        bool ok = true;
        for (size_t i = 1; i < out.size(); ++i) ok = ok && !less(out[i], out[i - 1]);   // non-decreasing key
        for (const Event& e : out) ok = ok && !e.cancelled;
        long long expiries = 0;
        for (const Spec& s : specs) expiries += s.dur > 0;
        require(ok, "event order (time, priority, sequence)");
        require(static_cast<long long>(out.size()) == n + expiries - static_cast<long long>(toCancel.size()), "live events popped");
        csv.row(n, toCancel.size(), expiries, ins.mean, ins.stddev, ext.mean, ext.stddev, pushes, q.counters.heapPops,
                q.counters.comparisons, q.counters.swaps, out.size(), ok ? 1 : 0);
        std::printf("  n=%-8d insert %9.3f ms  extract %9.3f ms  pops %lld  order OK\n", n, ins.mean, ext.mean, q.counters.heapPops);
    }
}

// ================================================================ Experiment 5: sorting / top-k
std::vector<ChampionshipEntry> entries(int n, const std::string& dist, unsigned seed) {
    std::mt19937 rng(seed);
    std::vector<ChampionshipEntry> v(n);
    bool dup = dist == "duplicates";
    for (int i = 0; i < n; ++i) {
        ChampionshipEntry& e = v[i];
        e.racerId = i;
        e.totalPoints = static_cast<int>(rng() % (dup ? 5 : 1000000));
        e.wins = static_cast<int>(rng() % (dup ? 2 : 10));
        e.sumOfFinishPositions = static_cast<int>(rng() % (dup ? 3 : 100));
        e.bestFastestLap = dup ? 100.0 : 50.0 + (rng() % 10000) / 100.0;
    }
    if (dist == "sorted" || dist == "reverse") {
        mergeSort(v, championshipLess);                       // our own sort builds the sorted inputs
        if (dist == "reverse") std::reverse(v.begin(), v.end());
    }
    return v;
}

void experiment5() {
    std::cout << "Experiment 5 - Sorting and top-k\n";
    Csv csv("exp5_sorting.csv", "distribution,n,algorithm,mean_ms,std_ms,median_ms,comparisons,moves");
    Csv csvk("exp5_topk.csv", "n,k,method,mean_ms,std_ms,comparisons,heap_push,heap_pop");
    for (const std::string dist : {"random", "sorted", "reverse", "duplicates"})
        for (int n : {1000, 10000, 100000, 1000000}) {
            std::vector<ChampionshipEntry> base = entries(n, dist, 500u + n);
            std::vector<ChampionshipEntry> oracle = base;
            std::stable_sort(oracle.begin(), oracle.end(), championshipLess);   // test oracle only
            for (SortMethod m : {SortMethod::Merge, SortMethod::Quick, SortMethod::Heap}) {
                Stats t = timeIt([&] { return base; }, [&](std::vector<ChampionshipEntry>& v) { sortStandings(v, m); });
                std::vector<ChampionshipEntry> v = base;
                Counters c;
                sortStandings(v, m, &c);
                for (int i = 0; i < n; ++i) require(v[i].racerId == oracle[i].racerId, "sort matches comparator order");
                csv.row(dist, n, sortMethodName(m), t.mean, t.stddev, t.median, c.comparisons, c.swaps);
                std::printf("  %-10s n=%-8d %-10s %9.3f ms  %11lld comparisons\n", dist.c_str(), n, sortMethodName(m), t.mean, c.comparisons);
            }
        }
    // Top-k vs full sort on random input.
    for (int n : {10000, 100000, 1000000}) {
        std::vector<ChampionshipEntry> base = entries(n, "random", 600u + n);
        std::vector<ChampionshipEntry> oracle = base;
        std::stable_sort(oracle.begin(), oracle.end(), championshipLess);
        Stats full = timeIt([&] { return base; }, [](std::vector<ChampionshipEntry>& v) { sortStandings(v, SortMethod::Merge); });
        Counters fc; { std::vector<ChampionshipEntry> v = base; sortStandings(v, SortMethod::Merge, &fc); }
        std::vector<int> ks;                                  // distinct k values only
        for (int k : {1, 10, 100, 1000, n / 10, n / 2, n}) if (ks.empty() || ks.back() != k) ks.push_back(k);
        for (int k : ks) {
            std::vector<ChampionshipEntry> top;
            Stats t = timeIt([] { return 0; }, [&](int) { top = topKStandings(base, k); });
            Counters c; top = topKStandings(base, k, &c);
            for (int i = 0; i < k; ++i) require(top[i].racerId == oracle[i].racerId, "top-k == prefix of full sort");
            csvk.row(n, k, "topk_heap", t.mean, t.stddev, c.comparisons, c.heapPushes, c.heapPops);
            csvk.row(n, k, "full_merge_sort", full.mean, full.stddev, fc.comparisons, 0, 0);
            std::printf("  n=%-8d k=%-8d top-k %9.3f ms  vs full merge sort %9.3f ms\n", n, k, t.mean, full.mean);
        }
    }
}

// ---------------------------------------------------------------- environment record
void writeEnv() {
    std::ofstream env(std::string(PROJECT_RESULTS_DIR) + "/env.txt");
    std::ifstream cpu("/proc/cpuinfo"), mem("/proc/meminfo");
    std::string line, model = "unknown", memTotal = "unknown";
    int cores = 0;
    while (std::getline(cpu, line)) {
        if (line.rfind("model name", 0) == 0) { model = line.substr(line.find(':') + 2); ++cores; }
    }
    while (std::getline(mem, line)) if (line.rfind("MemTotal", 0) == 0) memTotal = line.substr(line.find(':') + 1);
    env << "CPU: " << model << " (" << cores << " logical cores; benchmark is single-threaded)\n"
        << "RAM:" << memTotal << "\n"
        << "Compiler: g++ " << __VERSION__ << ", C++17\n"
        << "Build: CMake Release (-O2 -DNDEBUG)\n"
        << "Timing: std::chrono::steady_clock, " << kWarmup << " warm-up + " << kRuns << " timed runs, mean/std/median in ms\n"
        << "Timed region: algorithm call only (includes its own internal allocations: dist arrays, heap, DP table);\n"
        << "  excludes input generation, input copies, file I/O and correctness checks.\n";
    std::cout << "  -> results/env.txt\n";
}

} // namespace

int main(int argc, char** argv) {
    int only = argc > 1 ? std::atoi(argv[1]) : 0;
    std::cout << "racing_bench - writing raw results to " << PROJECT_RESULTS_DIR << "\n";
    writeEnv();
    if (!only || only == 1) experiment1();
    if (!only || only == 2) experiment2();
    if (!only || only == 3) experiment3();
    if (!only || only == 4) experiment4();
    if (!only || only == 5) experiment5();
    std::cout << "All correctness checks passed.\n";
    return 0;
}
