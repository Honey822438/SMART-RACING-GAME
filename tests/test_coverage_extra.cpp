// M9 tests: the remaining PDF §9.1 bullets not already covered explicitly by M1-M8 tests
// (branching graphs, sort stress cases, heap with duplicates, top-k edge cases).
#include "TestFramework.h"
#include "algo/BFS.h"
#include "algo/DFS.h"
#include "algo/HeapSort.h"
#include "algo/MergeSort.h"
#include "algo/MinHeap.h"
#include "algo/QuickSort.h"
#include "algo/ShortestPath.h"
#include "algo/TopK.h"
#include <algorithm>
#include <random>
using namespace racing;

// Branching: a vertex with 3 outgoing roads of different costs; every branch is reachable,
// Dijkstra picks the cheapest, BFS treats all branches as 1 edge.
TEST(graph_branching_three_way_junction) {
    Graph g;
    int s = g.addVertex(0, 0, VertexType::Start);
    int a = g.addVertex(10, -10, VertexType::Intersection);
    int b = g.addVertex(10, 0, VertexType::Intersection);
    int c = g.addVertex(10, 10, VertexType::Intersection);
    int t = g.addVertex(20, 0, VertexType::Finish);
    g.addEdge(s, a, 30, 3, 3, 1); g.addEdge(a, t, 30, 3, 3, 1);
    g.addEdge(s, b, 10, 1, 1, 1); g.addEdge(b, t, 10, 1, 1, 1);
    g.addEdge(s, c, 20, 2, 2, 1); g.addEdge(c, t, 20, 2, 2, 1);
    g.computeReferenceValues();
    CHECK(g.outEdges(s).size() == 3);
    BfsResult r = bfs(g, s);
    CHECK(r.dist[a] == 1 && r.dist[b] == 1 && r.dist[c] == 1 && r.dist[t] == 2);
    ShortestPathResult d = dijkstra(g, s, t, presetWeights(Preset::Balanced));
    CHECK(d.path.found && d.path.vertices.size() == 3 && d.path.vertices[1] == b);
    CHECK(enumerateRoutes(g, s, t, 10, 5).routes.size() == 3);
    CHECK(dfs(g, s).order.size() == 5);
}

// Quick sort must stay fast and correct on its classic bad inputs (median-of-three + 3-way).
TEST(quicksort_large_sorted_reverse_and_all_equal) {
    auto less = [](int x, int y) { return x < y; };
    const int n = 200000;
    std::vector<int> sorted(n), reverse(n), equal(n, 7);
    for (int i = 0; i < n; ++i) { sorted[i] = i; reverse[i] = n - i; }
    for (std::vector<int>* v : {&sorted, &reverse, &equal}) {
        std::vector<int> oracle = *v; std::sort(oracle.begin(), oracle.end());
        Counters c;
        quickSort(*v, less, &c);
        CHECK(*v == oracle);
        CHECK(c.comparisons < 40LL * n);            // ~n log n, far from n^2 = 4e10
    }
}

TEST(heapsort_and_mergesort_large_random_with_duplicates) {
    std::mt19937 rng(77);
    std::vector<int> a(100000);
    for (int& x : a) x = static_cast<int>(rng() % 100);
    std::vector<int> oracle = a; std::sort(oracle.begin(), oracle.end());
    auto less = [](int x, int y) { return x < y; };
    std::vector<int> h = a, m = a;
    heapSort(h, less); mergeSort(m, less);
    CHECK(h == oracle && m == oracle);
}

TEST(mergesort_is_stable) {
    // Pairs (key, original index); sort by key only -> equal keys keep index order.
    std::vector<std::pair<int, int>> v;
    for (int i = 0; i < 50; ++i) v.push_back({i % 3, i});
    mergeSort(v, [](const std::pair<int, int>& x, const std::pair<int, int>& y) { return x.first < y.first; });
    for (size_t i = 1; i < v.size(); ++i)
        if (v[i].first == v[i - 1].first) CHECK(v[i].second > v[i - 1].second);
}

TEST(heap_duplicates_and_empty_after_pops) {
    auto less = [](int x, int y) { return x < y; };
    MinHeap<int, decltype(less)> h(less);
    for (int x : {4, 1, 4, 1, 4, 0}) h.push(x);
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.pop());
    CHECK((out == std::vector<int>{0, 1, 1, 4, 4, 4}));
    CHECK(h.size() == 0);
}

TEST(topk_edge_cases) {
    auto less = [](int x, int y) { return x < y; };
    CHECK(topK(std::vector<int>{}, 3, less).empty());               // empty input
    CHECK(topK(std::vector<int>{5}, 3, less) == std::vector<int>{5});  // k > n
    CHECK(topK(std::vector<int>{5, 2}, 0, less).empty());           // k = 0
    std::vector<int> d{3, 3, 3, 1, 1};
    CHECK((topK(d, 3, less) == std::vector<int>{1, 1, 3}));        // duplicates
}
