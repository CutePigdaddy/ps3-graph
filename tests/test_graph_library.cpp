// Self-contained C++17 test suite for GraphLibrary.h (namespace graphlib).
// - Uses ONLY the C++ standard library (no external framework required).
// - Uses CHECK(...) macros that ALWAYS run (not disabled by -DNDEBUG).
// - Prints ASCII-only progress logs and returns 0 iff all tests pass.

#include "GraphLibrary.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace graphlib;

namespace {

struct TestFailure : std::runtime_error {
    explicit TestFailure(const std::string& msg) : std::runtime_error(msg) {}
};

void check_impl(bool ok, const char* expr, int line) {
    if (!ok) {
        std::ostringstream os;
        os << "line " << line << ": CHECK(" << expr << ") failed";
        throw TestFailure(os.str());
    }
}

void check_close_impl(double a, double b, const char* ea, const char* eb, int line) {
    if (!almost_equal(a, b, 1e-8)) {
        std::ostringstream os;
        os << "line " << line << ": " << ea << "=" << a << " != " << eb << "=" << b;
        throw TestFailure(os.str());
    }
}

#define CHECK(cond) ::check_impl(static_cast<bool>(cond), #cond, __LINE__)
#define CHECK_CLOSE(a, b) ::check_close_impl((a), (b), #a, #b, __LINE__)

template <typename Ex, typename Fn>
void expect_throw(Fn&& fn, int line) {
    bool caught_expected = false;
    try {
        fn();
    } catch (const Ex&) {
        caught_expected = true;
    } catch (const std::exception& ex) {
        std::ostringstream os;
        os << "line " << line << ": expected different exception type, got what()=" << ex.what();
        throw TestFailure(os.str());
    } catch (...) {
        std::ostringstream os;
        os << "line " << line << ": expected std::exception subtype, caught non-standard exception";
        throw TestFailure(os.str());
    }
    if (!caught_expected) {
        std::ostringstream os;
        os << "line " << line << ": expected exception was NOT thrown";
        throw TestFailure(os.str());
    }
}

#define EXPECT_THROW(Ex, expr) \
    ::expect_throw<Ex>([&]() { (void)(expr); }, __LINE__)

int g_total = 0;
int g_passed = 0;
int g_failed = 0;

template <typename Fn>
void run_test(const std::string& name, Fn&& fn) {
    ++g_total;
    try {
        fn();
        ++g_passed;
        std::cout << "[PASS] " << name << "\n";
    } catch (const std::exception& ex) {
        ++g_failed;
        std::cout << "[FAIL] " << name << " -> " << ex.what() << "\n";
    } catch (...) {
        ++g_failed;
        std::cout << "[FAIL] " << name << " -> unknown exception\n";
    }
}

// ---------------- Independent brute-force oracles (test-side only) ----------------

bool same_undirected_pair(const Edge& e, int a, int b) {
    return (e.from == a && e.to == b) || (e.from == b && e.to == a);
}

std::vector<int> sorted_unique(std::vector<int> v) {
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

// Connected component count on vertex set V \ removed, using only simple adjacency.
int component_count_without(const Graph& g, int removed_vertex, int removed_edge_id) {
    const int n = g.vertex_count();
    std::vector<char> seen(n, 0);
    int comps = 0;
    for (int s = 0; s < n; ++s) {
        if (s == removed_vertex || seen[s]) continue;
        ++comps;
        std::vector<int> stack{s};
        seen[s] = 1;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            for (int eid : g.incident_edge_ids(u)) {
                if (eid == removed_edge_id) continue;
                const Edge& e = g.edge(eid);
                if (e.from == u && e.to == u) continue;
                int v = (e.from == u ? e.to : e.from);
                if (v == removed_vertex || seen[v]) continue;
                seen[v] = 1;
                stack.push_back(v);
            }
        }
    }
    return comps;
}

int brute_max_matching_general(const Graph& g) {
    const int n = g.vertex_count();
    CHECK(n <= 16);
    std::vector<unsigned> adj_mask(n, 0);
    for (const Edge& e : g.edges()) {
        if (e.from == e.to) continue;
        adj_mask[e.from] |= (1u << e.to);
        adj_mask[e.to] |= (1u << e.from);
    }
    const int states = 1 << n;
    std::vector<int> memo(states, -1);
    std::function<int(int)> solve = [&](int mask) -> int {
        if (memo[mask] != -1) return memo[mask];
        if (!mask) return memo[mask] = 0;
        int low = __builtin_ctz(static_cast<unsigned>(mask));
        int best = solve(mask & ~(1 << low));  // leave low unmatched
        unsigned nb = adj_mask[low] & mask & ~(1u << low);
        for (unsigned bits = nb; bits; bits &= bits - 1) {
            int v = __builtin_ctz(bits);
            best = std::max(best, 1 + solve(mask & ~(1 << low) & ~(1 << v)));
        }
        return memo[mask] = best;
    };
    return solve(states - 1);
}

int brute_min_vertex_cover(const Graph& g) {
    const int n = g.vertex_count();
    CHECK(n <= 14);
    int best = n;
    for (int mask = 0; mask < (1 << n); ++mask) {
        if (__builtin_popcount(static_cast<unsigned>(mask)) >= best) continue;
        bool ok = true;
        for (const Edge& e : g.edges()) {
            if (e.from == e.to) continue;
            if (!((mask >> e.from) & 1) && !((mask >> e.to) & 1)) {
                ok = false;
                break;
            }
        }
        if (ok) best = __builtin_popcount(static_cast<unsigned>(mask));
    }
    return best;
}

long long brute_min_cut(const FlowNetwork& f, int s, int t) {
    const int n = f.vertex_count();
    CHECK(n <= 16);
    long long best = std::numeric_limits<long long>::max();
    const int total_masks = 1 << n;
    for (int mask = 0; mask < total_masks; ++mask) {
        if (!((mask >> s) & 1) || ((mask >> t) & 1)) continue;
        long long cap_sum = 0;
        for (int id = 0; id < f.edge_count(); ++id) {
            auto [u, v] = f.endpoints(id);
            if (u == v) continue;
            if (((mask >> u) & 1) && !((mask >> v) & 1)) cap_sum += f.capacity(id);
        }
        best = std::min(best, cap_sum);
    }
    return best;
}

std::vector<std::vector<double>> reference_undirected_apsp(const Graph& g) {
    int n = g.vertex_count();
    std::vector<std::vector<double>> d(n, std::vector<double>(n, infinity()));
    for (int i = 0; i < n; ++i) d[i][i] = 0.0;
    for (const Edge& e : g.edges()) {
        d[e.from][e.to] = std::min(d[e.from][e.to], e.weight);
        d[e.to][e.from] = std::min(d[e.to][e.from], e.weight);
    }
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (std::isfinite(d[i][k]) && std::isfinite(d[k][j]))
                    d[i][j] = std::min(d[i][j], d[i][k] + d[k][j]);
    return d;
}

double brute_min_pairing_cost(const std::vector<int>& odd, const std::vector<std::vector<double>>& d) {
    std::function<double(const std::vector<int>&)> rec = [&](const std::vector<int>& rem) -> double {
        if (rem.empty()) return 0.0;
        int a = rem.front();
        double best = infinity();
        for (std::size_t i = 1; i < rem.size(); ++i) {
            int b = rem[i];
            std::vector<int> next;
            for (std::size_t j = 1; j < rem.size(); ++j)
                if (static_cast<int>(j) != static_cast<int>(i)) next.push_back(rem[j]);
            double sub = rec(next);
            if (std::isfinite(sub)) best = std::min(best, d[a][b] + sub);
        }
        return best;
    };
    return rec(odd);
}

double brute_tsp_cycle_cost(const std::vector<std::vector<double>>& w) {
    const int n = static_cast<int>(w.size());
    std::vector<int> p;
    for (int i = 1; i < n; ++i) p.push_back(i);
    double best = infinity();
    do {
        double cur = w[0][p[0]];
        for (std::size_t i = 0; i + 1 < p.size(); ++i) cur += w[p[i]][p[i + 1]];
        cur += w[p.back()][0];
        best = std::min(best, cur);
    } while (std::next_permutation(p.begin(), p.end()));
    return best;
}

double cycle_cost_from_vertices(const std::vector<std::vector<double>>& w, const std::vector<int>& vs) {
    double sum = 0.0;
    for (std::size_t i = 0; i < vs.size(); ++i)
        sum += w[vs[i]][vs[(i + 1) % vs.size()]];
    return sum;
}

void verify_matching_structure(const Graph& g, const MatchingResult& m) {
    const int n = g.vertex_count();
    CHECK(static_cast<int>(m.mate.size()) == n);
    std::vector<int> from_edges(n, -1);
    for (int id : m.edge_ids) {
        CHECK(id >= 0 && id < g.edge_count());
        const Edge& e = g.edge(id);
        CHECK(e.from != e.to);
        CHECK(from_edges[e.from] == -1 && from_edges[e.to] == -1);
        from_edges[e.from] = e.to;
        from_edges[e.to] = e.from;
    }
    for (int u = 0; u < n; ++u) {
        CHECK(m.mate[u] == from_edges[u]);
        if (m.mate[u] != -1) {
            CHECK(m.mate[u] >= 0 && m.mate[u] < n);
            CHECK(g.has_edge(u, m.mate[u]));
            CHECK(m.mate[m.mate[u]] == u);
        }
    }
}

void verify_proper_edge_coloring(const Graph& g, const std::vector<int>& color, int max_colors_exclusive) {
    CHECK(static_cast<int>(color.size()) == g.edge_count());
    std::vector<std::set<int>> seen(g.vertex_count());
    for (int id = 0; id < g.edge_count(); ++id) {
        CHECK(color[id] >= 0 && color[id] < max_colors_exclusive);
        const Edge& e = g.edge(id);
        CHECK(seen[e.from].insert(color[id]).second);
        CHECK(seen[e.to].insert(color[id]).second);
    }
}

// ---------------- 1. Graph storage / boundary / set operations ----------------

void test_empty_and_boundary() {
    Graph z(0);
    CHECK(z.vertex_count() == 0 && z.edge_count() == 0);
    CHECK(!z.is_connected() && !z.is_tree() && z.is_bipartite() && z.is_planar());
    CHECK(z.connected_components().empty());
    CHECK(z.articulation_points().empty() && z.bridges().empty() && z.biconnected_components().empty());
    CHECK(z.bipartition().empty());
    CHECK(z.euler_trail().empty());
    CHECK(z.euler_trail_hierholzer().empty());
    CHECK(z.maximum_matching().empty() && z.blossom_matching().empty());
    CHECK(z.minimum_edge_cover().empty());
    CHECK(z.maximal_matching().empty() && z.edge_dominating_set_approx().empty());
    CHECK(z.maximum_independent_set_approx().empty() && z.minimum_vertex_cover_approx().empty());
    CHECK(z.minimum_dominating_set_approx().empty());
    CHECK(z.edge_coloring().empty() && z.bipartite_edge_coloring().empty());
    CHECK(z.dcec_edge_coloring().empty() && z.misra_gries_edge_coloring().empty());
    CHECK(z.greedy_vertex_coloring().empty());
    CHECK(z.floyd_warshall().empty());
    CHECK(!z.prim().connected && !z.kruskal().connected);
    CHECK(!z.chinese_postman().found && !z.tsp_nearest_neighbor().found && !z.tsp_christofides().found);
    auto so = z.strong_orientation();
    CHECK(so.has_value() && so->vertex_count() == 0);
    EXPECT_THROW(std::out_of_range, z.dijkstra(0));
    EXPECT_THROW(std::out_of_range, z.bfs_order(0));
    EXPECT_THROW(std::out_of_range, z.neighbors(0));
    EXPECT_THROW(std::out_of_range, z.add_edge(0, 0));
    EXPECT_THROW(std::invalid_argument, Graph(-1));

    Graph one(1);
    CHECK(one.is_connected() && one.is_tree() && one.is_bipartite() && one.is_planar());
    auto t1 = one.euler_trail();
    CHECK((t1.vertices == std::vector<int>{0}) && t1.edge_ids.empty());
    auto cp1 = one.chinese_postman();
    CHECK(cp1.found && (cp1.vertices == std::vector<int>{0}) && almost_equal(cp1.weight, 0.0));

    Graph iso(3);
    CHECK(iso.connected_components().size() == 3 && !iso.is_connected());
    CHECK(iso.biconnected_components().size() == 3);
    CHECK(!iso.is_tree());
    auto tiso = iso.euler_trail();
    CHECK((tiso.vertices == std::vector<int>{0}) && tiso.edge_ids.empty());
    CHECK((iso.minimum_dominating_set_approx() == std::vector<int>{0, 1, 2}));
    CHECK((iso.maximum_independent_set_approx() == std::vector<int>{0, 1, 2}));
    CHECK(iso.minimum_vertex_cover_approx().empty());
    EXPECT_THROW(std::invalid_argument, iso.minimum_edge_cover());
    CHECK(!iso.chinese_postman().found);
    CHECK(!iso.strong_orientation().has_value());

    Graph loop_only = Graph::from_edges(2, {{1, 1}});
    CHECK(loop_only.degree(1) == 2 && loop_only.degree(0) == 0);
    CHECK(loop_only.incident_edge_ids(1).size() == 1);
    CHECK(!loop_only.is_bipartite() && (loop_only.bipartition() == std::vector<int>(2, -1)));
    CHECK(loop_only.biconnected_components().size() == 2);
    CHECK(loop_only.is_planar());
    CHECK(!loop_only.chinese_postman().found);
    EXPECT_THROW(std::invalid_argument, loop_only.greedy_vertex_coloring());
    EXPECT_THROW(std::invalid_argument, loop_only.edge_coloring());
    EXPECT_THROW(std::invalid_argument, loop_only.bipartite_edge_coloring());
    EXPECT_THROW(std::invalid_argument, loop_only.misra_gries_edge_coloring());
}

void test_storage_and_subgraphs() {
    Graph g(4);
    CHECK(g.add_vertex() == 4);
    CHECK(g.add_vertex() == 5);
    CHECK(g.add_edge(0, 1, 2.5) == 0);
    CHECK(g.add_edge(1, 0, 3.5) == 1);   // parallel edge
    CHECK(g.add_edge(1, 1, 7.0) == 2);   // self-loop
    CHECK(g.add_edge(3, 4) == 3);
    CHECK(g.vertex_count() == 6 && g.edge_count() == 4);
    CHECK(g.edges()[2].weight == 7.0 && g.edge(2).id == 2);
    CHECK(g.degree(0) == 2 && g.degree(1) == 4);  // loop contributes 2
    CHECK(g.edge_multiplicity(0, 1) == 2 && g.edge_multiplicity(1, 0) == 2);
    CHECK(g.neighbors(1).size() == 3);            // parallel x2 + loop x1
    CHECK(g.find_edge(0, 1).has_value() && *g.find_edge(0, 1) == 0);
    CHECK(g.has_edge(1, 0) && !g.has_edge(0, 4));
    EXPECT_THROW(std::invalid_argument, g.add_edge(0, 2, std::numeric_limits<double>::quiet_NaN()));
    EXPECT_THROW(std::out_of_range, g.degree(6));
    EXPECT_THROW(std::out_of_range, g.edge(4));
    EXPECT_THROW(std::out_of_range, g.edge_multiplicity(0, 9));

    Graph sub = g.vertex_induced_subgraph({3, 1, 3, 0});
    // Kept original vertices sorted: {0, 1, 3} -> new indices {0, 1, 2}.
    CHECK(sub.vertex_count() == 3);
    CHECK(sub.edge_count() == 3);  // e0=(0,1), e1=(1,0), loop e2=(1,1)
    CHECK(sub.has_edge(0, 1) && sub.has_edge(1, 1));
    EXPECT_THROW(std::out_of_range, g.vertex_induced_subgraph({0, 99}));

    Graph esub = g.edge_induced_subgraph({3, 2});
    // Edge 3 endpoints {3,4}, edge 2 loop {1,1}; used sorted {1,3,4} -> new ids {0,1,2}.
    CHECK(esub.vertex_count() == 3 && esub.edge_count() == 2);
    CHECK(esub.has_edge(0, 0) && esub.has_edge(1, 2));

    Graph p = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}});
    Graph cp = p.complement();
    CHECK(cp.vertex_count() == 4 && cp.edge_count() == 3);
    CHECK(cp.has_edge(0, 2) && cp.has_edge(0, 3) && cp.has_edge(1, 3));
    Graph with_loop = Graph::from_edges(2, {{0, 0}});
    EXPECT_THROW(std::invalid_argument, with_loop.complement());
    Graph with_multi = Graph::from_edges(2, {{0, 1}, {0, 1}});
    EXPECT_THROW(std::invalid_argument, with_multi.complement());
}

void test_set_operations() {
    Graph a = Graph::from_edges(3, {{0, 1}, {0, 1}, {1, 2}});
    Graph b = Graph::from_edges(3, {{0, 1}, {2, 0}});
    Graph u = graph_union(a, b);
    Graph in = graph_intersection(a, b);
    Graph df = graph_difference(a, b);
    CHECK(u.vertex_count() == 3 && u.edge_count() == 4);   // a keeps all 3, b skips (0,1) and adds (0,2)
    CHECK(u.has_edge(0, 2) && u.has_edge(1, 2));
    CHECK(in.edge_count() == 1 && in.has_edge(0, 1));
    CHECK(df.edge_count() == 2);  // removes one (0,1), leaves one (0,1) + (1,2)
    CHECK(df.has_edge(1, 2));
    Graph bad = Graph(4);
    EXPECT_THROW(std::invalid_argument, graph_union(a, bad));
    EXPECT_THROW(std::invalid_argument, graph_intersection(a, bad));
    EXPECT_THROW(std::invalid_argument, graph_difference(a, bad));

    // Regression: b has MORE edges than a; intersection must never index b edge IDs into a-sized buffer.
    Graph small_a = Graph::from_edges(4, {{0, 1}});
    Graph big_b = Graph::from_edges(4, {{2, 3}, {1, 0}, {0, 2}, {1, 3}, {2, 3}});
    Graph isect = graph_intersection(small_a, big_b);
    CHECK(isect.edge_count() == 1 && isect.has_edge(0, 1));
}

// ---------------- 2. Traversal, components, Tarjan, bipartite, tree, orientation ----------------

void test_bfs_dfs_components() {
    Graph g = Graph::from_edges(7, {{0, 1}, {1, 2}, {2, 3}, {4, 5}});
    auto d = g.bfs_distances(0);
    CHECK((d == std::vector<int>{0, 1, 2, 3, -1, -1, -1}));
    CHECK(g.bfs_path(0, 3) == std::vector<int>({0, 1, 2, 3}));
    CHECK(g.bfs_path(3, 0) == std::vector<int>({3, 2, 1, 0}));
    CHECK(g.bfs_path(0, 5).empty());
    CHECK(g.bfs_path(2, 2) == std::vector<int>({2}));
    auto bo = g.bfs_order(4);
    CHECK(bo.size() == 2 && bo[0] == 4 && bo[1] == 5);
    auto so = g.dfs_order(0);
    CHECK(so.size() == 4 && so[0] == 0);
    CHECK(sorted_unique(so) == std::vector<int>({0, 1, 2, 3}));
    CHECK(g.connected_components().size() == 3);
    CHECK(!g.is_connected());
}

void test_tarjan_deterministic_and_brute() {
    // Two triangles connected by bridge (2,3), parallel edge on (0,1), isolated vertex 6.
    Graph g(7);
    g.add_edge(0, 1);
    g.add_edge(1, 2);
    g.add_edge(2, 0);
    g.add_edge(0, 1);  // parallel edge between 0 and 1
    g.add_edge(2, 3);  // bridge id = 4
    g.add_edge(3, 4);
    g.add_edge(4, 5);
    g.add_edge(5, 3);
    CHECK(g.articulation_points() == std::vector<int>({2, 3}));
    CHECK(g.bridges() == std::vector<int>({4}));
    auto blocks = g.biconnected_components();
    // Blocks: {0,1,2}, bridge block {2,3}, {3,4,5}, singleton {6}.
    CHECK(blocks.size() == 4);

    std::mt19937 rng(20261223);
    for (int it = 0; it < 120; ++it) {
        int n = 1 + static_cast<int>(rng() % 9);
        Graph r(n);
        for (int u = 0; u < n; ++u) {
            for (int v = u; v < n; ++v) {
                int p = 5 + static_cast<int>(rng() % 40);
                if (static_cast<int>(rng() % 100) < p) {
                    r.add_edge(u, v);
                    if (u != v && rng() % 4 == 0) r.add_edge(u, v);  // occasional parallel edge
                }
            }
        }
        int base_comp = static_cast<int>(r.connected_components().size());
        std::vector<int> exp_cut, exp_bridge;
        for (int v = 0; v < n; ++v)
            if (component_count_without(r, v, -1) > base_comp) exp_cut.push_back(v);
        for (int id = 0; id < r.edge_count(); ++id)
            if (component_count_without(r, -1, id) > base_comp) exp_bridge.push_back(id);
        CHECK(r.articulation_points() == exp_cut);
        CHECK(r.bridges() == exp_bridge);

        // Structural invariants of biconnected_components:
        std::vector<char> vertex_in_some_block(n, 0);
        for (const auto& b : r.biconnected_components()) {
            CHECK(!b.empty());
            CHECK(std::is_sorted(b.begin(), b.end()));
            for (int v : b) {
                CHECK(v >= 0 && v < n);
                vertex_in_some_block[v] = 1;
            }
        }
        for (int v = 0; v < n; ++v) CHECK(vertex_in_some_block[v]);
    }
}

void test_bipartite_and_tree() {
    Graph c4 = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}});
    CHECK(c4.is_bipartite() && c4.bipartition().size() == 4);
    auto side = c4.bipartition();
    for (const Edge& e : c4.edges()) CHECK(side[e.from] != side[e.to]);

    Graph c5 = Graph::from_edges(5, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}});
    CHECK(!c5.is_bipartite() && (c5.bipartition() == std::vector<int>(5, -1)));
    CHECK(!c5.is_tree());

    Graph path = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}});
    CHECK(path.is_tree() && path.is_bipartite());

    std::mt19937 rng(77);
    for (int it = 0; it < 100; ++it) {
        int nl = 1 + static_cast<int>(rng() % 5), nr = 1 + static_cast<int>(rng() % 5);
        Graph b(nl + nr);
        for (int i = 0; i < nl; ++i)
            for (int j = 0; j < nr; ++j)
                if (rng() % 2 == 0) b.add_edge(i, nl + j);
        CHECK(b.is_bipartite());
        auto bi = b.bipartition();
        CHECK(bi != std::vector<int>(nl + nr, -1));
        for (const Edge& e : b.edges()) CHECK(bi[e.from] != bi[e.to]);
        // Random spanning trees via random parent attachment
        if (nl + nr >= 2) {
            Graph t(nl + nr);
            std::vector<int> perm(nl + nr);
            std::iota(perm.begin(), perm.end(), 0);
            std::shuffle(perm.begin(), perm.end(), rng);
            for (int i = 1; i < nl + nr; ++i) t.add_edge(perm[i], perm[rng() % i]);
            CHECK(t.is_tree());
        }
    }
}

void test_strong_orientation() {
    Graph c4 = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}});
    auto oriented = c4.strong_orientation();
    CHECK(oriented.has_value());
    CHECK(oriented->vertex_count() == 4 && oriented->edge_count() == 4);
    CHECK(oriented->strongly_connected_components().size() == 1);
    for (const Edge& e : oriented->edges()) CHECK(c4.has_edge(e.from, e.to));

    Graph bridge = Graph::from_edges(3, {{0, 1}, {1, 2}});
    CHECK(!bridge.strong_orientation().has_value());

    // Parallel pair makes otherwise bridged connection bridgeless.
    Graph parallel_bridge = Graph::from_edges(2, {{0, 1}, {0, 1}});
    auto so2 = parallel_bridge.strong_orientation();
    CHECK(so2.has_value() && so2->strongly_connected_components().size() == 1);
}

void verify_trail_valid(const Graph& g, const Trail& t, bool expect_closed) {
    const int m = g.edge_count();
    CHECK(static_cast<int>(t.edge_ids.size()) == m);
    CHECK(static_cast<int>(t.vertices.size()) == m + 1);
    std::vector<char> used(m, 0);
    for (int i = 0; i < m; ++i) {
        int eid = t.edge_ids[i];
        CHECK(eid >= 0 && eid < m);
        CHECK(!used[eid]);
        used[eid] = 1;
        CHECK(same_undirected_pair(g.edge(eid), t.vertices[i], t.vertices[i + 1]));
    }
    if (expect_closed) CHECK(t.vertices.front() == t.vertices.back());
}

void test_euler_hierholzer() {
    Graph cyc = Graph::from_edges(5, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}});
    verify_trail_valid(cyc, cyc.euler_trail(), true);
    verify_trail_valid(cyc, cyc.euler_trail_hierholzer(), true);

    // Open Euler trail: path-like graph with exactly 2 odd vertices.
    Graph open_e = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}, {3, 1}});
    // Degrees: 0:1, 1:3, 2:2, 3:2 -> odd = {0,1}? deg1: edges 1-0,1-2,1-3 = 3 odd; deg3: 3-2,3-1 = 2.
    auto t_open = open_e.euler_trail();
    verify_trail_valid(open_e, t_open, false);
    std::set<int> endpoints{t_open.vertices.front(), t_open.vertices.back()};
    CHECK((endpoints == std::set<int>{0, 1}));

    Graph star = Graph::from_edges(4, {{0, 1}, {0, 2}, {0, 3}});
    CHECK(star.euler_trail().empty());  // 4 odd vertices -> none

    Graph disconnected_e = Graph::from_edges(5, {{0, 1}, {1, 2}, {2, 0}, {3, 4}});
    CHECK(disconnected_e.euler_trail().empty());

    // Loop handling: a figure with self-loop on a cycle stays Eulerian.
    Graph loop_on_cyc = Graph::from_edges(3, {{0, 1}, {1, 2}, {2, 0}, {0, 0}});
    verify_trail_valid(loop_on_cyc, loop_on_cyc.euler_trail(), true);
}

// ---------------- 3. Shortest paths and MST ----------------

void verify_dijkstra_against_bf(const ShortestPaths& sp, const ShortestPaths& bf) {
    CHECK(!bf.has_negative_cycle);
    CHECK(!sp.has_negative_cycle);
    CHECK(sp.distance.size() == bf.distance.size());
    for (std::size_t i = 0; i < sp.distance.size(); ++i) {
        CHECK(almost_equal(sp.distance[i], bf.distance[i]));
    }
}

void test_shortest_paths_undirected() {
    Graph g(5);
    g.add_edge(0, 1, 4.0);
    g.add_edge(0, 2, 1.0);
    g.add_edge(2, 1, 2.0);
    g.add_edge(1, 3, 1.0);
    g.add_edge(2, 3, 5.0);
    // Vertex 4 isolated.
    auto sp = g.dijkstra(0);
    CHECK(almost_equal(sp.distance[0], 0.0));
    CHECK(almost_equal(sp.distance[1], 3.0));
    CHECK(almost_equal(sp.distance[2], 1.0));
    CHECK(almost_equal(sp.distance[3], 4.0));
    CHECK(std::isinf(sp.distance[4]));
    CHECK(g.dijkstra_path(0, 3) == std::vector<int>({0, 2, 1, 3}));
    CHECK(g.dijkstra_path(0, 4).empty());
    verify_dijkstra_against_bf(sp, g.bellman_ford(0));

    auto fw = g.floyd_warshall();
    CHECK(almost_equal(fw[0][3], 4.0) && almost_equal(fw[3][0], 4.0));
    CHECK(std::isinf(fw[0][4]) && almost_equal(fw[2][2], 0.0));
    auto jw = g.johnson();
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) CHECK_CLOSE(fw[i][j], jw[i][j]);

    Graph neg(3);
    neg.add_edge(0, 1, 2.0);
    neg.add_edge(1, 2, -5.0);  // undirected negative edge -> 2-cycle negative cost
    EXPECT_THROW(std::invalid_argument, neg.dijkstra(0));
    auto neg_bf = neg.bellman_ford(0);
    CHECK(neg_bf.has_negative_cycle);
    EXPECT_THROW(std::domain_error, neg.johnson());
    // Unreachable negative component: BF from 0 does NOT flag negative cycle.
    Graph unreach_neg = Graph::from_edges(4, {{0, 1}, {2, 3}});
    unreach_neg.add_edge(3, 2, -10.0);
    CHECK(!unreach_neg.bellman_ford(0).has_negative_cycle);
    EXPECT_THROW(std::domain_error, unreach_neg.johnson());  // Johnson checks whole graph

    std::mt19937 rng(314159);
    for (int it = 0; it < 60; ++it) {
        int n = 2 + static_cast<int>(rng() % 9);
        Graph rg(n);
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % 3 == 0) rg.add_edge(u, v, static_cast<double>(1 + rng() % 20));
        int s = static_cast<int>(rng() % n);
        verify_dijkstra_against_bf(rg.dijkstra(s), rg.bellman_ford(s));
        auto f1 = rg.floyd_warshall(), f2 = rg.johnson();
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) CHECK_CLOSE(f1[i][j], f2[i][j]);
    }
}

void test_shortest_paths_directed() {
    DiGraph d(5);
    d.add_edge(0, 1, 4.0);
    d.add_edge(0, 2, 5.0);
    d.add_edge(2, 1, -2.0);
    d.add_edge(1, 3, 3.0);
    auto bf = d.bellman_ford(0);
    CHECK(!bf.has_negative_cycle);
    CHECK_CLOSE(bf.distance[1], 3.0);
    CHECK_CLOSE(bf.distance[3], 6.0);
    EXPECT_THROW(std::invalid_argument, d.dijkstra(0));  // negative weight

    DiGraph nonneg = DiGraph::from_edges(4, {{0, 1}, {1, 2}});
    nonneg.add_edge(2, 3, 4.0);
    CHECK(nonneg.dijkstra(0).distance[3] == 6.0);
    CHECK(nonneg.dijkstra_path(0, 3) == std::vector<int>({0, 1, 2, 3}));
    CHECK(std::isinf(nonneg.dijkstra(3).distance[0]));  // directed: 3 cannot reach 0

    DiGraph negcyc(4);
    negcyc.add_edge(0, 1, 1.0);
    negcyc.add_edge(1, 2, -4.0);
    negcyc.add_edge(2, 1, 1.0);
    CHECK(negcyc.bellman_ford(0).has_negative_cycle);
    EXPECT_THROW(std::domain_error, negcyc.johnson());

    auto fw = d.floyd_warshall();
    auto jw = d.johnson();
    CHECK(std::isinf(d.floyd_warshall()[0][4]));  // vertex 4 unreachable
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j) CHECK_CLOSE(fw[i][j], jw[i][j]);

    std::mt19937 rng(271828);
    for (int it = 0; it < 50; ++it) {
        int n = 2 + static_cast<int>(rng() % 8);
        DiGraph rd(n);
        for (int u = 0; u < n; ++u)
            for (int v = 0; v < n; ++v)
                if (u != v && rng() % 3 == 0)
                    rd.add_edge(u, v, static_cast<double>(static_cast<int>(rng() % 25) - 5));
        // Check negative-cycle presence consistency between BF and Johnson.
        bool any_neg_cyc_from_s = rd.bellman_ford(0).has_negative_cycle;
        bool all_s_bf_clean = true;
        for (int s = 0; s < n; ++s)
            if (rd.bellman_ford(s).has_negative_cycle) all_s_bf_clean = false;
        (void)any_neg_cyc_from_s;
        if (all_s_bf_clean) {
            // Super-source BF check for unreachable negative cycles:
            DiGraph ext(n + 1);
            for (int u = 0; u < n; ++u) {
                ext.add_edge(n, u, 0.0);
                for (int id : rd.out_edge_ids(u)) ext.add_edge(u, rd.edge(id).to, rd.edge(id).weight);
            }
            bool global_neg = ext.bellman_ford(n).has_negative_cycle;
            if (!global_neg) {
                auto a = rd.floyd_warshall(), b = rd.johnson();
                for (int i = 0; i < n; ++i)
                    for (int j = 0; j < n; ++j) CHECK_CLOSE(a[i][j], b[i][j]);
            } else {
                EXPECT_THROW(std::domain_error, rd.johnson());
            }
        } else {
            EXPECT_THROW(std::domain_error, rd.johnson());
        }
    }
}

void check_mst_valid(const Graph& g, const MstResult& mst, bool expect_connected) {
    CHECK(mst.connected == expect_connected);
    if (g.vertex_count() == 0) {
        CHECK(mst.edge_ids.empty());
        return;
    }
    int expected_edges = expect_connected ? g.vertex_count() - 1 : 0;
    if (expect_connected) CHECK(static_cast<int>(mst.edge_ids.size()) == expected_edges);
    // Cycle check with local DSU.
    std::vector<int> parent(g.vertex_count());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> find = [&](int x) { return parent[x] == x ? x : parent[x] = find(parent[x]); };
    double wsum = 0.0;
    for (int id : mst.edge_ids) {
        const Edge& e = g.edge(id);
        CHECK(e.from != e.to);
        int a = find(e.from), b = find(e.to);
        CHECK(a != b);
        parent[a] = b;
        wsum += e.weight;
    }
    CHECK_CLOSE(wsum, mst.weight);
}

void test_mst() {
    Graph g(5);
    g.add_edge(0, 1, 10.0);
    g.add_edge(0, 2, 1.0);
    g.add_edge(2, 1, 2.0);
    g.add_edge(1, 3, 3.0);
    g.add_edge(2, 3, 6.0);
    g.add_edge(0, 0, -100.0);  // self-loop ignored by MST (weight even negative)
    g.add_edge(0, 2, 0.5);     // parallel lighter edge
    g.add_edge(3, 4, 4.0);     // connect vertex 4
    auto p = g.prim(), k = g.kruskal();
    check_mst_valid(g, p, true);
    check_mst_valid(g, k, true);
    CHECK_CLOSE(p.weight, k.weight);
    // MST edges: (0,2)0.5 + (2,1)2 + (1,3)3 + (3,4)4 = 9.5.
    CHECK_CLOSE(p.weight, 9.5);

    Graph disc = Graph::from_edges(5, {{0, 1}, {2, 3}});
    CHECK(!disc.prim().connected && !disc.kruskal().connected);
    CHECK_CLOSE(disc.prim().weight, disc.kruskal().weight);

    std::mt19937 rng(999);
    for (int it = 0; it < 80; ++it) {
        int n = 1 + static_cast<int>(rng() % 12);
        Graph r(n);
        for (int u = 0; u < n; ++u)
            for (int v = u; v < n; ++v)
                if (rng() % 3 == 0)
                    r.add_edge(u, v, static_cast<double>(static_cast<int>(rng() % 30) - 5));
        auto a = r.prim(), b = r.kruskal();
        CHECK(a.connected == b.connected);
        CHECK_CLOSE(a.weight, b.weight);
        if (n > 0 && a.connected) {
            check_mst_valid(r, a, true);
            check_mst_valid(r, b, true);
        }
    }
}

// ---------------- 4. Matching and Chapter 8 approximations ----------------

void test_general_matching_blossom() {
    Graph g = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 0}, {0, 3}});
    auto m = g.maximum_matching();
    verify_matching_structure(g, m);
    CHECK(m.size() == 2);  // e.g. (1,2)+(0,3) beats greedy (0,1) alone
    CHECK(g.blossom_matching().size() == 2);

    // Exact minimum-weight perfect matching helper used by Chinese postman / Christofides:
    std::vector<std::vector<double>> cost{{0, 4, 1, 3}, {4, 0, 2, 5}, {1, 2, 0, 7}, {3, 5, 7, 0}};
    auto mwp = detail::minimum_weight_perfect_matching(cost);
    CHECK(almost_equal(mwp.weight, 5.0));  // pairing (0,3)+(1,2) = 3+2 = 5 beats (0,2)+(1,3)=1+5=6
    CHECK(mwp.pairs.size() == 2);
    EXPECT_THROW(std::invalid_argument, detail::minimum_weight_perfect_matching(std::vector<std::vector<double>>(3, std::vector<double>(3, 1.0))));

    std::mt19937 rng(12345);
    for (int it = 0; it < 100; ++it) {
        int n = 1 + static_cast<int>(rng() % 12);  // n <= 12 for brute bitmask oracle
        Graph r(n);
        for (int u = 0; u < n; ++u)
            for (int v = u; v < n; ++v)
                if (rng() % 3 == 0) r.add_edge(u, v);
        auto mr = r.maximum_matching();
        verify_matching_structure(r, mr);
        CHECK(mr.size() == brute_max_matching_general(r));
    }
}

void test_bipartite_matching_and_validation() {
    std::mt19937 rng(54321);
    for (int it = 0; it < 100; ++it) {
        int nl = static_cast<int>(rng() % 7), nr = static_cast<int>(rng() % 7);
        Graph b(nl + nr);
        for (int i = 0; i < nl; ++i)
            for (int j = 0; j < nr; ++j)
                if (rng() % 2 == 0) b.add_edge(i, nl + j);
        std::vector<int> L(nl), R(nr);
        std::iota(L.begin(), L.end(), 0);
        std::iota(R.begin(), R.end(), nl);
        int expected = brute_max_matching_general(b);
        auto h = b.hungarian_matching(L, R);
        auto hk = b.hopcroft_karp_matching(L, R);
        auto mbf = b.maximum_bipartite_matching(L, R, false);
        auto mhk = b.maximum_bipartite_matching(L, R, true);
        verify_matching_structure(b, h);
        verify_matching_structure(b, hk);
        verify_matching_structure(b, mbf);
        verify_matching_structure(b, mhk);
        CHECK(h.size() == expected && hk.size() == expected);
        CHECK(mbf.size() == expected && mhk.size() == expected);
        // mate vector of bipartite matching has size n and -1 outside matched
        for (int u = 0; u < nl; ++u)
            if (h.mate[u] != -1) CHECK(h.mate[u] >= nl && h.mate[u] < nl + nr);
    }

    Graph bip = Graph::from_edges(4, {{0, 2}, {1, 3}});
    EXPECT_THROW(std::invalid_argument, bip.hungarian_matching({0, 1}, {1, 3}));
    EXPECT_THROW(std::invalid_argument, bip.hungarian_matching({0, 0}, {2, 3}));
    EXPECT_THROW(std::invalid_argument, bip.hopcroft_karp_matching({0, 2}, {3, 2}));
    EXPECT_THROW(std::out_of_range, bip.hopcroft_karp_matching({0, 9}, {2, 3}));
}

void test_min_edge_cover_and_maximal_matching() {
    Graph g = Graph::from_edges(6, {{0, 1}, {1, 2}, {3, 4}, {4, 5}});
    auto ec = g.minimum_edge_cover();
    std::vector<char> covered(g.vertex_count(), 0);
    std::set<int> unique_ids;
    for (int id : ec.edge_ids) {
        CHECK(unique_ids.insert(id).second);
        covered[g.edge(id).from] = covered[g.edge(id).to] = 1;
    }
    for (int v = 0; v < g.vertex_count(); ++v) CHECK(covered[v]);
    CHECK(static_cast<int>(ec.edge_ids.size()) == g.vertex_count() - g.maximum_matching().size());

    auto mm = g.maximal_matching();
    std::vector<char> sat(g.vertex_count(), 0);
    std::vector<char> chosen(g.edge_count(), 0);
    for (int id : mm) {
        chosen[id] = 1;
        CHECK(!sat[g.edge(id).from] && !sat[g.edge(id).to]);
        sat[g.edge(id).from] = sat[g.edge(id).to] = 1;
    }
    for (const Edge& e : g.edges())
        if (e.from != e.to) CHECK(chosen[e.id] || sat[e.from] || sat[e.to]);

    Graph isolated_in_middle(4);
    isolated_in_middle.add_edge(0, 1);
    EXPECT_THROW(std::invalid_argument, isolated_in_middle.minimum_edge_cover());
}

void test_approx_algorithms() {
    // Star K_{1,4}: exact cases for min-degree MIS and max-degree domination greedy.
    Graph star = Graph::from_edges(5, {{0, 1}, {0, 2}, {0, 3}, {0, 4}});
    CHECK(star.maximum_independent_set_approx() == std::vector<int>({1, 2, 3, 4}));
    CHECK(star.minimum_dominating_set_approx() == std::vector<int>({0}));
    CHECK(star.minimum_vertex_cover_approx() == std::vector<int>({0, 1}));  // endpoints of greedy matching

    std::mt19937 rng(98765);
    for (int it = 0; it < 100; ++it) {
        int n = 1 + static_cast<int>(rng() % 11);  // n <= 11 for brute vertex cover
        Graph r(n);
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % 3 == 0) r.add_edge(u, v);

        auto indep = r.maximum_independent_set_approx();
        CHECK(sorted_unique(indep) == indep);
        for (std::size_t i = 0; i < indep.size(); ++i)
            for (std::size_t j = i + 1; j < indep.size(); ++j)
                CHECK(!r.has_edge(indep[i], indep[j]));

        auto cover = r.minimum_vertex_cover_approx();
        std::set<int> cover_set(cover.begin(), cover.end());
        for (const Edge& e : r.edges())
            if (e.from != e.to) CHECK(cover_set.count(e.from) || cover_set.count(e.to));
        int opt_vc = brute_min_vertex_cover(r);
        CHECK(static_cast<int>(cover.size()) <= 2 * opt_vc);

        auto dom = r.minimum_dominating_set_approx();
        std::vector<char> dominated(n, 0);
        for (int v : dom) {
            dominated[v] = 1;
            for (int u : r.neighbors(v)) dominated[u] = 1;
        }
        for (int v = 0; v < n; ++v) CHECK(dominated[v]);

        auto eds = r.edge_dominating_set_approx();
        CHECK(eds == r.maximal_matching());
        // Edge domination validity on simple graph r: every non-loop edge touches a chosen edge.
        for (const Edge& e : r.edges()) {
            bool hit = false;
            for (int id : eds) {
                const Edge& me = r.edge(id);
                if (me.from == e.from || me.from == e.to || me.to == e.from || me.to == e.to) hit = true;
            }
            CHECK(hit);
        }
    }
}

// ---------------- 5. Chinese postman and TSP ----------------

void verify_postman_result(const Graph& g, const PostmanResult& res) {
    CHECK(res.found);
    CHECK(res.vertices.size() == res.edge_ids.size() + 1);
    CHECK(!res.vertices.empty() && res.vertices.front() == res.vertices.back());
    std::vector<int> use_count(g.edge_count(), 0);
    double wsum = 0.0;
    for (std::size_t i = 0; i < res.edge_ids.size(); ++i) {
        int id = res.edge_ids[i];
        CHECK(id >= 0 && id < g.edge_count());
        use_count[id]++;
        wsum += g.edge(id).weight;
        CHECK(same_undirected_pair(g.edge(id), res.vertices[i], res.vertices[i + 1]));
    }
    for (int id = 0; id < g.edge_count(); ++id) CHECK(use_count[id] >= 1);
    CHECK_CLOSE(wsum, res.weight);
}

void test_chinese_postman() {
    Graph cyc(4);
    cyc.add_edge(0, 1, 2.0);
    cyc.add_edge(1, 2, 3.0);
    cyc.add_edge(2, 3, 4.0);
    cyc.add_edge(3, 0, 5.0);
    auto r0 = cyc.chinese_postman();
    verify_postman_result(cyc, r0);
    CHECK_CLOSE(r0.weight, 14.0);  // Eulerian graph: traverse each edge once

    Graph tree = Graph::from_edges(4, {{0, 1}, {0, 2}, {0, 3}});
    CHECK(tree.chinese_postman().found);
    CHECK_CLOSE(tree.chinese_postman().weight, 6.0);  // tree total weight 3 -> 2*3
    Graph wtree(4);
    wtree.add_edge(0, 1, 3.0);
    wtree.add_edge(0, 2, 5.0);
    wtree.add_edge(0, 3, 2.0);
    auto rt = wtree.chinese_postman();
    verify_postman_result(wtree, rt);
    CHECK_CLOSE(rt.weight, 20.0);  // tree postman = 2 * total edge weight

    Graph disc = Graph::from_edges(4, {{0, 1}, {2, 3}});
    CHECK(!disc.chinese_postman().found);
    // Isolated vertex makes is_connected() false under library's all-vertex convention.
    Graph with_iso(4);
    with_iso.add_edge(0, 1);
    with_iso.add_edge(1, 2);
    CHECK(!with_iso.is_connected());
    CHECK(!with_iso.chinese_postman().found);

    Graph negw(2);
    negw.add_edge(0, 1, -1.0);
    EXPECT_THROW(std::invalid_argument, negw.chinese_postman());

    std::mt19937 rng(424242);
    for (int it = 0; it < 80; ++it) {
        int n = 2 + static_cast<int>(rng() % 7);  // n <= 8, small odd set for exact oracle
        Graph r(n);
        // Build connected backbone (random tree) then extra edges, weights 1..9.
        std::vector<int> perm(n);
        std::iota(perm.begin(), perm.end(), 0);
        std::shuffle(perm.begin(), perm.end(), rng);
        for (int i = 1; i < n; ++i)
            r.add_edge(perm[i], perm[rng() % i], 1.0 + static_cast<double>(rng() % 9));
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (!r.has_edge(u, v) && rng() % 4 == 0)
                    r.add_edge(u, v, 1.0 + static_cast<double>(rng() % 9));
        CHECK(r.is_connected());
        auto res = r.chinese_postman();
        verify_postman_result(r, res);
        auto d = reference_undirected_apsp(r);
        std::vector<int> odd;
        for (int v = 0; v < n; ++v)
            if (r.degree(v) % 2 == 1) odd.push_back(v);
        double expected = 0.0;
        for (const Edge& e : r.edges()) expected += e.weight;
        expected += brute_min_pairing_cost(odd, d);
        CHECK_CLOSE(res.weight, expected);
        // Non-mutating and repeatable:
        auto again = r.chinese_postman();
        CHECK_CLOSE(again.weight, res.weight);
        CHECK(r.edge_count() >= n - 1);
    }
}

Graph make_metric_complete_graph(int n, std::mt19937& rng) {
    std::vector<std::pair<int, int>> pts(n);
    for (auto& p : pts) p = {static_cast<int>(rng() % 50), static_cast<int>(rng() % 50)};
    Graph g(n);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            int w = std::abs(pts[i].first - pts[j].first) + std::abs(pts[i].second - pts[j].second);
            if (w == 0) w = 1;  // distinct points assumed; positive weights
            g.add_edge(i, j, static_cast<double>(w));
        }
    return g;
}

void test_tsp() {
    std::mt19937 rng(13579);
    for (int n = 3; n <= 7; ++n) {
        for (int rep = 0; rep < 8; ++rep) {
            Graph g = make_metric_complete_graph(n, rng);
            double opt = brute_tsp_cycle_cost(reference_undirected_apsp(g));
            auto cr = g.tsp_christofides();
            CHECK(cr.found && cr.vertices.size() == static_cast<std::size_t>(n));
            CHECK(sorted_unique(cr.vertices) == [&]() { std::vector<int> v(n); std::iota(v.begin(), v.end(), 0); return v; }());
            auto w = reference_undirected_apsp(g);
            CHECK_CLOSE(cr.weight, cycle_cost_from_vertices(w, cr.vertices));
            CHECK(cr.weight <= 1.5 * opt + 1e-6);

            int start = rep % n;
            auto nn = g.tsp_nearest_neighbor(start);
            CHECK(nn.found && nn.vertices.size() == static_cast<std::size_t>(n));
            CHECK(nn.vertices[0] == start);
            CHECK(sorted_unique(nn.vertices) == sorted_unique(cr.vertices));
            CHECK(sorted_unique(nn.vertices) == sorted_unique(cr.vertices));
            CHECK_CLOSE(nn.weight, cycle_cost_from_vertices(w, nn.vertices));

            CHECK(g.edge_count() == n * (n - 1) / 2);  // non-mutating
        }
    }
    Graph incomplete = Graph::from_edges(4, {{0, 1}, {1, 2}, {2, 3}});
    CHECK(!incomplete.tsp_nearest_neighbor().found && !incomplete.tsp_christofides().found);
    Graph small(2);
    small.add_edge(0, 1, 5.0);
    CHECK(!small.tsp_nearest_neighbor().found && !small.tsp_christofides().found);
    Graph negw(3);
    negw.add_edge(0, 1, -1.0);
    negw.add_edge(1, 2, 2.0);
    negw.add_edge(2, 0, 3.0);
    EXPECT_THROW(std::invalid_argument, negw.tsp_nearest_neighbor());
    EXPECT_THROW(std::invalid_argument, negw.tsp_christofides());
}

// ---------------- 6. Coloring ----------------

void test_edge_coloring_all_variants() {
    Graph k23(5);
    for (int u = 0; u < 2; ++u)
        for (int v = 2; v < 5; ++v) k23.add_edge(u, v);
    auto bc = k23.bipartite_edge_coloring();
    verify_proper_edge_coloring(k23, bc, 3);
    CHECK(k23.dcec_edge_coloring().size() == bc.size());

    EXPECT_THROW(std::invalid_argument, Graph::from_edges(3, {{0, 1}, {1, 2}, {2, 0}}).bipartite_edge_coloring());
    Graph multibip = Graph::from_edges(2, {{0, 1}, {0, 1}});
    EXPECT_THROW(std::invalid_argument, multibip.bipartite_edge_coloring());
    EXPECT_THROW(std::invalid_argument, multibip.misra_gries_edge_coloring());
    EXPECT_THROW(std::invalid_argument, multibip.edge_coloring());

    std::mt19937 rng(112233);
    int exact_delta_dcec_count = 0;
    for (int it = 0; it < 250; ++it) {
        int nl = 1 + static_cast<int>(rng() % 7), nr = 1 + static_cast<int>(rng() % 7);
        Graph b(nl + nr);
        for (int i = 0; i < nl; ++i)
            for (int j = 0; j < nr; ++j)
                if (rng() % 2 == 0) b.add_edge(i, nl + j);
        int delta = 0;
        for (int v = 0; v < nl + nr; ++v) delta = std::max(delta, b.degree(v));
        if (b.edge_count() == 0) {
            CHECK(b.bipartite_edge_coloring().empty());
        } else {
            auto c = b.bipartite_edge_coloring();
            verify_proper_edge_coloring(b, c, delta);
            int distinct = static_cast<int>(std::set<int>(c.begin(), c.end()).size());
            CHECK(distinct == delta && *std::max_element(c.begin(), c.end()) == delta - 1);
            exact_delta_dcec_count++;
            auto cd = b.edge_coloring();  // dispatcher picks DCEC
            verify_proper_edge_coloring(b, cd, delta);
        }

        // General simple graph for Misra-Gries and dispatcher.
        int n = 1 + static_cast<int>(rng() % 14);
        Graph g(n);
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % 3 == 0) g.add_edge(u, v);
        int gd = 0;
        for (int v = 0; v < n; ++v) gd = std::max(gd, g.degree(v));
        if (g.edge_count() > 0) {
            auto mg = g.misra_gries_edge_coloring();
            verify_proper_edge_coloring(g, mg, gd + 1);
            auto any = g.edge_coloring();
            verify_proper_edge_coloring(g, any, g.is_bipartite() ? std::max(1, gd) : gd + 1);
        } else {
            CHECK(g.misra_gries_edge_coloring().empty() && g.edge_coloring().empty());
        }
    }
    // Sanity: library DCEC is designed to use exactly Delta colors; verify count on all nonempty cases.
    CHECK(exact_delta_dcec_count > 150);
}

void test_greedy_vertex_coloring() {
    Graph g = Graph::from_edges(5, {{0, 1}, {1, 2}, {2, 0}, {3, 4}});
    auto c = g.greedy_vertex_coloring();
    CHECK(c.size() == 5);
    for (const Edge& e : g.edges()) CHECK(c[e.from] != c[e.to]);
    CHECK(g.is_bipartite() == false);  // contains triangle
    Graph bip_multi = Graph::from_edges(2, {{0, 1}, {0, 1}});
    auto cm = bip_multi.greedy_vertex_coloring();
    CHECK(cm.size() == 2 && cm[0] != cm[1]);

    std::mt19937 rng(445566);
    for (int it = 0; it < 150; ++it) {
        int n = 1 + static_cast<int>(rng() % 30);
        Graph r(n);
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % 2 == 0) r.add_edge(u, v);
        auto vc = r.greedy_vertex_coloring();
        CHECK(vc.size() == static_cast<std::size_t>(n));
        int delta = 0, mx = 0;
        for (int v = 0; v < n; ++v) delta = std::max(delta, r.degree(v));
        for (int x : vc) {
            CHECK(x >= 0);
            mx = std::max(mx, x);
        }
        CHECK(mx < delta + 1);
        for (const Edge& e : r.edges()) CHECK(vc[e.from] != vc[e.to]);
    }
}

// ---------------- 7. Planarity ----------------

Graph complete_graph(int n) {
    Graph g(n);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) g.add_edge(i, j);
    return g;
}

Graph complete_bipartite_graph(int a, int b) {
    Graph g(a + b);
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j) g.add_edge(i, a + j);
    return g;
}

Graph petersen_graph() {
    Graph g(10);
    for (int i = 0; i < 5; ++i) {
        g.add_edge(i, (i + 1) % 5);              // outer 5-cycle
        g.add_edge(i, i + 5);                    // spokes
        g.add_edge(i + 5, (i + 2) % 5 + 5);      // inner star
    }
    return g;
}

void test_planarity() {
    CHECK(complete_graph(4).is_planar());
    CHECK(!complete_graph(5).is_planar());
    CHECK(complete_bipartite_graph(2, 5).is_planar());
    CHECK(!complete_bipartite_graph(3, 3).is_planar());
    CHECK(!petersen_graph().is_planar());

    // Subdivision of K5 (insert a vertex on two edges) stays nonplanar.
    Graph sub_k5 = complete_graph(5);
    Graph sub_div(7);
    // Build explicit K5 with edges (0,1) and (0,2) subdivided via 5 and 6:
    sub_div = Graph::from_edges(7, {
        {0, 5}, {5, 1}, {0, 6}, {6, 2},
        {0, 3}, {0, 4}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}
    });
    CHECK(!sub_div.is_planar());

    // Cube graph Q3 is planar (n=8, m=12, bipartite planar with m=12 <= 2*8-4=12).
    Graph cube(8);
    for (int u = 0; u < 8; ++u)
        for (int bit = 0; bit < 3; ++bit) {
            int v = u ^ (1 << bit);
            if (u < v) cube.add_edge(u, v);
        }
    CHECK(cube.is_planar());

    // Disconnected: planar + K_{3,3} is nonplanar; planar + planar is planar.
    Graph union_non = complete_bipartite_graph(3, 3);
    Graph k4 = complete_graph(4);
    Graph mixed(10);
    for (const Edge& e : k4.edges()) mixed.add_edge(e.from, e.to);
    for (const Edge& e : union_non.edges()) mixed.add_edge(e.from + 4, e.to + 4);
    CHECK(!mixed.is_planar());

    Graph two_planar(8);
    for (const Edge& e : k4.edges()) {
        two_planar.add_edge(e.from, e.to);
        two_planar.add_edge(e.from + 4, e.to + 4);
    }
    // Add loops and parallel edges to planar graph: planarity preserved.
    two_planar.add_edge(0, 0);
    two_planar.add_edge(0, 1);
    CHECK(two_planar.is_planar());

    std::mt19937 rng(777777);
    for (int it = 0; it < 60; ++it) {
        int n = 2 + static_cast<int>(rng() % 40);
        Graph tree(n);
        std::vector<int> perm(n);
        std::iota(perm.begin(), perm.end(), 0);
        std::shuffle(perm.begin(), perm.end(), rng);
        for (int i = 1; i < n; ++i) tree.add_edge(perm[i], perm[rng() % i]);
        CHECK(tree.is_planar());  // all trees are planar
    }
}

// ---------------- 8. DiGraph and FlowNetwork ----------------

void test_digraph_basics_and_scc_topo() {
    DiGraph d(6);
    d.add_edge(0, 1, 2.0);
    d.add_edge(1, 0, 3.0);
    d.add_edge(0, 1, 4.0);  // parallel arc in same direction
    d.add_edge(1, 2, 1.0);
    d.add_edge(2, 1, 1.0);
    d.add_edge(2, 3, 1.0);
    d.add_edge(4, 4, 5.0);  // self-loop: in and out each count it once
    CHECK(d.edge_multiplicity(0, 1) == 2 && d.edge_multiplicity(1, 0) == 1);
    CHECK(d.out_degree(0) == 2 && d.in_degree(0) == 1);
    CHECK(d.in_degree(4) == 1 && d.out_degree(4) == 1);
    CHECK(d.out_edge_ids(0).size() == 2 && d.in_edge_ids(0).size() == 1);
    CHECK(d.has_edge(0, 1) && !d.has_edge(0, 2));
    CHECK(d.out_neighbors(0) == std::vector<int>({1, 1}));
    CHECK(d.in_neighbors(0) == std::vector<int>({1}));
    EXPECT_THROW(std::out_of_range, d.add_edge(0, 6));
    EXPECT_THROW(std::invalid_argument, d.add_edge(0, 1, std::numeric_limits<double>::quiet_NaN()));

    // Reachability follows arc direction.
    CHECK(d.bfs_distances(0)[3] == 3);
    CHECK(d.bfs_distances(3)[0] == -1);
    CHECK(d.bfs_path(0, 3) == std::vector<int>({0, 1, 2, 3}));
    CHECK(d.bfs_path(3, 0).empty());
    auto dfo = d.dfs_order(0);
    CHECK(sorted_unique(dfo) == std::vector<int>({0, 1, 2, 3}));

    auto scc = d.strongly_connected_components();
    std::vector<std::vector<int>> norm;
    for (auto c : scc) norm.push_back(sorted_unique(c));
    std::sort(norm.begin(), norm.end());
    std::vector<std::vector<int>> expected{{0, 1, 2}, {3}, {4}, {5}};
    CHECK(norm == expected);

    DiGraph dag = DiGraph::from_edges(6, {{5, 2}, {5, 0}, {4, 0}, {4, 1}, {2, 3}, {3, 1}});
    auto topo = dag.topological_sort();
    CHECK(topo.size() == 6);
    std::vector<int> pos(6, -1);
    for (int i = 0; i < 6; ++i) pos[topo[i]] = i;
    for (const Edge& e : dag.edges()) CHECK(pos[e.from] < pos[e.to]);

    DiGraph cyclic = DiGraph::from_edges(3, {{0, 1}, {1, 2}, {2, 0}});
    CHECK(cyclic.topological_sort().empty());

    std::mt19937 rng(31415);
    for (int it = 0; it < 50; ++it) {
        int n = 2 + static_cast<int>(rng() % 12);
        DiGraph rd(n);
        for (int u = 0; u < n; ++u)
            for (int v = 0; v < n; ++v)
                if (rng() % 4 == 0) rd.add_edge(u, v, 1.0 + (rng() % 5));
        auto sp = rd.dijkstra(0), bf = rd.bellman_ford(0);
        verify_dijkstra_against_bf(sp, bf);
        CHECK(rd.bfs_distances(0)[0] == 0);
        auto sccs = rd.strongly_connected_components();
        int total = 0;
        std::vector<char> seen(n, 0);
        for (const auto& c : sccs) {
            total += static_cast<int>(c.size());
            for (int v : c) {
                CHECK(!seen[v]);
                seen[v] = 1;
            }
        }
        CHECK(total == n);
    }
}

void test_flow_network() {
    // CLRS textbook example with max flow value 23.
    FlowNetwork clrs(6);
    clrs.add_edge(0, 1, 16);
    clrs.add_edge(0, 2, 13);
    clrs.add_edge(1, 2, 10);
    clrs.add_edge(2, 1, 4);
    clrs.add_edge(1, 3, 12);
    clrs.add_edge(3, 2, 9);
    clrs.add_edge(2, 4, 14);
    clrs.add_edge(4, 3, 7);
    clrs.add_edge(3, 5, 20);
    clrs.add_edge(4, 5, 4);
    CHECK(clrs.max_flow_ford_fulkerson(0, 5) == 23);
    CHECK(clrs.max_flow_dinic(0, 5) == 23);
    CHECK(clrs.max_flow(0, 5) == 23);
    CHECK(clrs.max_flow_ford_fulkerson(0, 5) == 23);  // non-mutating
    CHECK(clrs.capacity(0) == 16 && clrs.endpoints(0) == std::make_pair(0, 1));
    EXPECT_THROW(std::invalid_argument, clrs.max_flow(2, 2));
    EXPECT_THROW(std::out_of_range, clrs.max_flow(0, 6));
    EXPECT_THROW(std::out_of_range, clrs.capacity(10));
    EXPECT_THROW(std::out_of_range, clrs.endpoints(10));
    EXPECT_THROW(std::invalid_argument, clrs.add_edge(0, 1, -5));

    // Multi-source multi-sink cross-check against manual super-source/sink graph.
    FlowNetwork ms(7);
    ms.add_edge(0, 2, 10);
    ms.add_edge(1, 2, 8);
    ms.add_edge(2, 3, 6);
    ms.add_edge(2, 4, 12);
    ms.add_edge(3, 5, 7);
    ms.add_edge(4, 6, 9);
    long long ms_flow = ms.multi_source_sink_max_flow({0, 1}, {5, 6});
    FlowNetwork manual(9);
    for (int id = 0; id < ms.edge_count(); ++id) {
        auto [u, v] = ms.endpoints(id);
        manual.add_edge(u, v, ms.capacity(id));
    }
    const long long BIG = 1000000;
    manual.add_edge(7, 0, BIG);
    manual.add_edge(7, 1, BIG);
    manual.add_edge(5, 8, BIG);
    manual.add_edge(6, 8, BIG);
    CHECK(ms_flow == manual.max_flow_dinic(7, 8));
    CHECK(ms.multi_source_sink_max_flow({}, {5, 6}) == 0);
    CHECK(ms.multi_source_sink_max_flow({0, 1}, {}) == 0);
    EXPECT_THROW(std::invalid_argument, ms.multi_source_sink_max_flow({0, 0}, {5}));
    EXPECT_THROW(std::invalid_argument, ms.multi_source_sink_max_flow({0, 5}, {5}));

    std::mt19937 rng(86420);
    for (int it = 0; it < 150; ++it) {
        int n = 2 + static_cast<int>(rng() % 7);  // n <= 8 for min-cut enumeration
        int s = 0, t = n - 1;
        FlowNetwork f(n);
        for (int u = 0; u < n; ++u)
            for (int v = 0; v < n; ++v)
                if (rng() % 4 == 0) f.add_edge(u, v, static_cast<long long>(rng() % 8));
        long long expected_cut = brute_min_cut(f, s, t);
        CHECK(f.max_flow_dinic(s, t) == expected_cut);
        CHECK(f.max_flow_ford_fulkerson(s, t) == expected_cut);
        CHECK(f.max_flow(s, t) == expected_cut);
    }
}

}  // namespace

int main(int argc, char** argv) {
    bool verbose_ok = true;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [--help]\n";
            return 0;
        }
    }
    (void)verbose_ok;

    std::cout << "GraphLibrary.h self-contained test suite\n";
    std::cout << "=========================================\n";

    run_test("graph.empty_and_boundary", test_empty_and_boundary);
    run_test("graph.storage_and_subgraphs", test_storage_and_subgraphs);
    run_test("graph.set_operations", test_set_operations);
    run_test("graph.bfs_dfs_components", test_bfs_dfs_components);
    run_test("graph.tarjan_deterministic_and_brute", test_tarjan_deterministic_and_brute);
    run_test("graph.bipartite_and_tree", test_bipartite_and_tree);
    run_test("graph.strong_orientation", test_strong_orientation);
    run_test("graph.euler_hierholzer", test_euler_hierholzer);
    run_test("shortest.undirected_dijkstra_bf_fw_johnson", test_shortest_paths_undirected);
    run_test("shortest.directed_dijkstra_bf_fw_johnson", test_shortest_paths_directed);
    run_test("mst.prim_and_kruskal", test_mst);
    run_test("matching.general_blossom_brute", test_general_matching_blossom);
    run_test("matching.bipartite_hk_hungarian_and_validation", test_bipartite_matching_and_validation);
    run_test("matching.min_edge_cover_and_maximal", test_min_edge_cover_and_maximal_matching);
    run_test("approx.chapter8_algorithms", test_approx_algorithms);
    run_test("routing.chinese_postman_brute_optimum", test_chinese_postman);
    run_test("routing.tsp_nn_and_christofides_brute_optimum", test_tsp);
    run_test("coloring.edge_coloring_dcec_mg_dispatch", test_edge_coloring_all_variants);
    run_test("coloring.greedy_vertex_coloring", test_greedy_vertex_coloring);
    run_test("planarity.classic_and_structural_cases", test_planarity);
    run_test("digraph.basics_scc_topological_sort", test_digraph_basics_and_scc_topo);
    run_test("flow.ford_fulkerson_dinic_multisource_mincut", test_flow_network);

    std::cout << "=========================================\n";
    std::cout << "SUMMARY: total=" << g_total << " passed=" << g_passed
              << " failed=" << g_failed << "\n";
    return g_failed == 0 ? 0 : 1;
}
