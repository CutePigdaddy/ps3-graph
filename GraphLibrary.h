#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <set>
#include <stack>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace graphlib {

class DiGraph;
class FlowNetwork;

struct Edge {
    int id = -1;
    int from = -1;
    int to = -1;
    double weight = 1.0;
};

struct MatchingResult {
    std::vector<int> edge_ids;
    std::vector<int> mate;

    int size() const { return static_cast<int>(edge_ids.size()); }
    bool empty() const { return edge_ids.empty(); }
};

struct Trail {
    std::vector<int> vertices;
    std::vector<int> edge_ids;

    bool empty() const { return vertices.empty(); }
};

struct ShortestPaths {
    std::vector<double> distance;
    std::vector<int> parent;
    bool has_negative_cycle = false;
};

struct MstResult {
    double weight = 0.0;
    std::vector<int> edge_ids;
    bool connected = false;
};

struct CycleResult {
    std::vector<int> vertices;
    double weight = 0.0;
    bool found = false;
};

struct PostmanResult {
    std::vector<int> vertices;
    std::vector<int> edge_ids;
    double weight = 0.0;
    bool found = false;
};

inline double infinity() { return std::numeric_limits<double>::infinity(); }
inline double negative_infinity() { return -std::numeric_limits<double>::infinity(); }
inline bool almost_equal(double a, double b, double eps = 1e-9) {
    if (std::isinf(a) || std::isinf(b)) return a == b;
    return std::fabs(a - b) <= eps * std::max({1.0, std::fabs(a), std::fabs(b)});
}

namespace detail {

class BlossomMatcher {
    int n_;
    std::vector<std::vector<int>> adj_;
    std::vector<int> match_, parent_, base_;
    std::vector<char> used_, blossom_;

    int lca(int a, int b) {
        std::vector<char> seen(n_, 0);
        while (true) {
            a = base_[a];
            seen[a] = 1;
            if (match_[a] == -1) break;
            a = parent_[match_[a]];
        }
        while (true) {
            b = base_[b];
            if (seen[b]) return b;
            b = parent_[match_[b]];
        }
    }

    void mark_path(int v, int b, int child) {
        while (base_[v] != b) {
            blossom_[base_[v]] = blossom_[base_[match_[v]]] = 1;
            parent_[v] = child;
            child = match_[v];
            v = parent_[match_[v]];
        }
    }

    bool find_path(int root) {
        std::fill(used_.begin(), used_.end(), 0);
        std::fill(parent_.begin(), parent_.end(), -1);
        std::iota(base_.begin(), base_.end(), 0);
        std::queue<int> q;
        q.push(root);
        used_[root] = 1;
        while (!q.empty()) {
            int v = q.front();
            q.pop();
            for (int to : adj_[v]) {
                if (base_[v] == base_[to] || match_[v] == to) continue;
                if (to == root || (match_[to] != -1 && parent_[match_[to]] != -1)) {
                    int curbase = lca(v, to);
                    std::fill(blossom_.begin(), blossom_.end(), 0);
                    mark_path(v, curbase, to);
                    mark_path(to, curbase, v);
                    for (int i = 0; i < n_; ++i) {
                        if (blossom_[base_[i]]) {
                            base_[i] = curbase;
                            if (!used_[i]) {
                                used_[i] = 1;
                                q.push(i);
                            }
                        }
                    }
                } else if (parent_[to] == -1) {
                    parent_[to] = v;
                    if (match_[to] == -1) {
                        int u = to;
                        while (u != -1) {
                            int pv = parent_[u], next = match_[pv];
                            match_[u] = pv;
                            match_[pv] = u;
                            u = next;
                        }
                        return true;
                    }
                    used_[match_[to]] = 1;
                    q.push(match_[to]);
                }
            }
        }
        return false;
    }

public:
    explicit BlossomMatcher(int n)
        : n_(n), adj_(n), match_(n, -1), parent_(n, -1), base_(n), used_(n, 0), blossom_(n, 0) {}

    void add_edge(int u, int v) { adj_[u].push_back(v); }

    std::vector<int> solve() {
        for (int v = 0; v < n_; ++v)
            if (match_[v] == -1) find_path(v);
        return match_;
    }
};

struct MatchingPairResult {
    double weight = 0.0;
    std::vector<std::pair<int, int>> pairs;
};

inline MatchingPairResult minimum_weight_perfect_matching(
    const std::vector<std::vector<double>>& cost) {
    int k = static_cast<int>(cost.size());
    if (k % 2 != 0) throw std::invalid_argument("perfect matching needs an even vertex count");
    MatchingPairResult out;
    if (k == 0) return out;
    if (k <= 20) {
        int full = (1 << k) - 1;
        std::vector<double> memo(1 << k, std::numeric_limits<double>::quiet_NaN());
        std::vector<int> choice(1 << k, -1);
        memo[0] = 0.0;
        std::function<double(int)> solve = [&](int mask) -> double {
            if (!std::isnan(memo[mask])) return memo[mask];
            int i = __builtin_ctz(static_cast<unsigned>(mask));
            int rest = mask ^ (1 << i);
            double best = infinity();
            int best_j = -1;
            for (int bits = rest; bits; bits &= bits - 1) {
                int j = __builtin_ctz(static_cast<unsigned>(bits));
                double sub = solve(rest ^ (1 << j));
                if (!std::isfinite(sub) || !std::isfinite(cost[i][j])) continue;
                double cand = cost[i][j] + sub;
                if (cand < best) {
                    best = cand;
                    best_j = j;
                }
            }
            memo[mask] = best;
            choice[mask] = best_j;
            return best;
        };
        out.weight = solve(full);
        if (!std::isfinite(out.weight)) throw std::invalid_argument("no perfect matching");
        int mask = full;
        while (mask) {
            int i = __builtin_ctz(static_cast<unsigned>(mask));
            int j = choice[mask];
            if (j < 0) throw std::invalid_argument("no perfect matching");
            out.pairs.push_back({i, j});
            mask ^= (1 << i) | (1 << j);
        }
        return out;
    }

    std::vector<char> used(k, 0);
    std::vector<std::pair<int, int>> current, best_pairs;
    double best = 0.0;
    bool feasible = true;
    for (int i = 0; i < k; ++i) {
        if (used[i]) continue;
        used[i] = 1;
        int pick = -1;
        for (int j = i + 1; j < k; ++j) {
            if (!used[j] && std::isfinite(cost[i][j]) &&
                (pick == -1 || cost[i][j] < cost[i][pick])) pick = j;
        }
        if (pick == -1) {
            feasible = false;
            break;
        }
        used[pick] = 1;
        best += cost[i][pick];
        best_pairs.push_back({i, pick});
    }
    if (!feasible) throw std::invalid_argument("no perfect matching");
    std::fill(used.begin(), used.end(), 0);
    std::function<void(double)> dfs = [&](double cur) {
        if (cur >= best) return;
        int a = -1;
        for (int i = 0; i < k; ++i)
            if (!used[i]) {
                a = i;
                break;
            }
        if (a == -1) {
            best = cur;
            best_pairs = current;
            return;
        }
        used[a] = 1;
        std::vector<int> cand;
        for (int j = a + 1; j < k; ++j)
            if (!used[j] && std::isfinite(cost[a][j])) cand.push_back(j);
        std::sort(cand.begin(), cand.end(), [&](int x, int y) {
            if (cost[a][x] != cost[a][y]) return cost[a][x] < cost[a][y];
            return x < y;
        });
        for (int b : cand) {
            if (cur + cost[a][b] >= best) continue;
            used[b] = 1;
            current.push_back({a, b});
            dfs(cur + cost[a][b]);
            current.pop_back();
            used[b] = 0;
        }
        used[a] = 0;
    };
    dfs(0.0);
    out.weight = best;
    out.pairs = best_pairs;
    return out;
}

inline int dmp_core(int n, const std::vector<std::vector<int>>& adj, int m) {
    std::vector<std::vector<bool>> emb(n, std::vector<bool>(n, false));
    std::vector<bool> vert(n, false);
    std::vector<std::vector<int>> faces;
    int embedded = 0;
    std::vector<int> parent(n, -1), state(n, 0), cyc;
    std::function<bool(int, int)> dfs = [&](int u, int p) {
        state[u] = 1;
        for (int v : adj[u]) {
            if (v == p) continue;
            if (state[v] == 1) {
                cyc.push_back(u);
                for (int x = u; x != v; x = parent[x]) cyc.push_back(parent[x]);
                return true;
            }
            if (state[v] == 0) {
                parent[v] = u;
                if (dfs(v, u)) return true;
            }
        }
        state[u] = 2;
        return false;
    };
    for (int s = 0; s < n && cyc.empty(); ++s)
        if (state[s] == 0) dfs(s, -1);
    if (cyc.empty()) return 1;
    auto rev = cyc;
    std::reverse(rev.begin(), rev.end());
    faces = {cyc, rev};
    auto mark = [&](int a, int b) {
        if (!emb[a][b]) {
            emb[a][b] = emb[b][a] = true;
            ++embedded;
        }
        vert[a] = vert[b] = true;
    };
    for (std::size_t i = 0; i < cyc.size(); ++i) mark(cyc[i], cyc[(i + 1) % cyc.size()]);
    while (embedded < m) {
        struct Piece {
            std::vector<int> contacts;
            std::vector<std::pair<int, int>> edges;
            std::vector<int> verts;
        };
        std::vector<Piece> pieces;
        for (int u = 0; u < n; ++u)
            for (int v : adj[u])
                if (u < v && !emb[u][v] && vert[u] && vert[v])
                    pieces.push_back({{u, v}, {{u, v}}, {}});
        std::vector<bool> seen(n, false);
        for (int s = 0; s < n; ++s) {
            if (vert[s] || seen[s]) continue;
            Piece pc;
            std::vector<int> comp;
            std::queue<int> q;
            q.push(s);
            seen[s] = true;
            while (!q.empty()) {
                int u = q.front();
                q.pop();
                comp.push_back(u);
                for (int v : adj[u]) {
                    if (vert[v]) pc.contacts.push_back(v);
                    else if (!seen[v]) {
                        seen[v] = true;
                        q.push(v);
                    }
                }
            }
            std::sort(pc.contacts.begin(), pc.contacts.end());
            pc.contacts.erase(std::unique(pc.contacts.begin(), pc.contacts.end()), pc.contacts.end());
            std::set<int> cs(comp.begin(), comp.end());
            for (int u : comp)
                for (int v : adj[u])
                    if (cs.count(v) ? u < v : vert[v]) pc.edges.push_back({u, v});
            pc.verts = comp;
            pieces.push_back(pc);
        }
        int best = -1, bestcnt = std::numeric_limits<int>::max();
        std::vector<std::vector<int>> adm(pieces.size());
        for (int pi = 0; pi < static_cast<int>(pieces.size()); ++pi) {
            std::set<int> cs(pieces[pi].contacts.begin(), pieces[pi].contacts.end());
            for (int fi = 0; fi < static_cast<int>(faces.size()); ++fi) {
                std::set<int> fs(faces[fi].begin(), faces[fi].end());
                bool ok = true;
                for (int c : cs)
                    if (!fs.count(c)) ok = false;
                if (ok) adm[pi].push_back(fi);
            }
            if (adm[pi].empty()) return -1;
            if (static_cast<int>(adm[pi].size()) < bestcnt) {
                bestcnt = static_cast<int>(adm[pi].size());
                best = pi;
            }
        }
        Piece& pc = pieces[best];
        std::vector<int> path;
        std::map<std::pair<int, int>, bool> pe;
        for (auto [a, b] : pc.edges) pe[{a, b}] = pe[{b, a}] = true;
        if (pc.contacts.size() >= 2) {
            int a = pc.contacts[0], b = pc.contacts[1];
            std::set<int> inner(pc.verts.begin(), pc.verts.end());
            std::map<int, int> par;
            par[a] = a;
            std::queue<int> q;
            q.push(a);
            while (!q.empty() && !par.count(b)) {
                int u = q.front();
                q.pop();
                for (auto& [e, yes] : pe) {
                    (void)yes;
                    if (e.first == u && !par.count(e.second)) {
                        int v = e.second;
                        if (v == b || inner.count(v)) {
                            par[v] = u;
                            q.push(v);
                        }
                    }
                }
            }
            for (int x = b; x != a; x = par[x]) path.push_back(x);
            path.push_back(a);
            std::reverse(path.begin(), path.end());
        } else {
            int c = pc.contacts[0];
            std::set<int> inner(pc.verts.begin(), pc.verts.end());
            std::map<int, int> par0;
            par0[c] = c;
            std::function<bool(int, int)> dfs2 = [&](int u, int p) {
                for (auto& [e, yes] : pe) {
                    (void)yes;
                    if (e.first != u) continue;
                    int v = e.second;
                    if (v == c && v != p) {
                        path.push_back(c);
                        for (int x = u; x != c; x = par0[x]) path.push_back(x);
                        std::reverse(path.begin(), path.end());
                        return true;
                    }
                    if (v != p && !par0.count(v)) {
                        par0[v] = u;
                        if (dfs2(v, u)) return true;
                    }
                }
                return false;
            };
            dfs2(c, -1);
            if (!path.empty()) {
                path.insert(path.begin(), c);
            } else {
                std::vector<int> inner_cyc;
                std::map<int, int> par2;
                std::vector<int> st(n, 0);
                std::function<bool(int, int)> dfs3 = [&](int u, int p) {
                    st[u] = 1;
                    for (auto& [e, yes] : pe) {
                        (void)yes;
                        if (e.first != u || !inner.count(e.second)) continue;
                        int v = e.second;
                        if (v == p) continue;
                        if (st[v] == 1) {
                            inner_cyc.push_back(u);
                            for (int x = u; x != v; x = par2[x]) inner_cyc.push_back(par2[x]);
                            return true;
                        }
                        if (st[v] == 0) {
                            par2[v] = u;
                            if (dfs3(v, u)) return true;
                        }
                    }
                    st[u] = 2;
                    return false;
                };
                for (int s : pc.verts)
                    if (st[s] == 0 && dfs3(s, -1)) break;
                if (inner_cyc.empty()) return -1;
                int w = inner_cyc.back();
                std::vector<int> C = inner_cyc;
                std::reverse(C.begin(), C.end());
                C.push_back(w);
                std::map<int, int> par;
                par[c] = c;
                std::queue<int> q;
                q.push(c);
                while (!q.empty() && !par.count(w)) {
                    int u = q.front();
                    q.pop();
                    for (auto& [e, yes] : pe) {
                        (void)yes;
                        if (e.first == u && !par.count(e.second)) {
                            int v = e.second;
                            if (v == w || inner.count(v)) {
                                par[v] = u;
                                q.push(v);
                            }
                        }
                    }
                }
                std::vector<int> P;
                for (int x = w; x != c; x = par[x]) P.push_back(x);
                P.push_back(c);
                std::reverse(P.begin(), P.end());
                path = P;
                path.insert(path.end(), C.begin() + 1, C.end() - 1);
                path.push_back(w);
                std::vector<int> RP = P;
                std::reverse(RP.begin(), RP.end());
                path.insert(path.end(), RP.begin() + 1, RP.end());
            }
        }
        int fi = adm[best][0];
        std::vector<int> F = faces[fi], F1, F2;
        if (path.front() != path.back()) {
            int a = path.front(), b = path.back();
            int i = static_cast<int>(std::find(F.begin(), F.end(), a) - F.begin());
            int j = i;
            for (int step = 1; step <= static_cast<int>(F.size()); ++step) {
                j = (i + step) % static_cast<int>(F.size());
                if (F[j] == b) break;
            }
            for (int t = i;; t = (t + 1) % static_cast<int>(F.size())) {
                F1.push_back(F[t]);
                if (t == j) break;
            }
            for (int t = j;; t = (t + 1) % static_cast<int>(F.size())) {
                F2.push_back(F[t]);
                if (t == i) break;
            }
            for (int t = static_cast<int>(path.size()) - 2; t >= 1; --t) F1.push_back(path[t]);
            for (std::size_t t = 1; t + 1 < path.size(); ++t) F2.push_back(path[t]);
        } else {
            int c = path.front();
            int i = static_cast<int>(std::find(F.begin(), F.end(), c) - F.begin());
            F1.assign(path.begin(), path.end() - 1);
            F2.assign(F.begin(), F.begin() + i + 1);
            F2.insert(F2.end(), path.begin() + 1, path.end());
            F2.insert(F2.end(), F.begin() + i + 1, F.end());
        }
        for (std::size_t t = 0; t + 1 < path.size(); ++t) mark(path[t], path[t + 1]);
        faces[fi] = F1;
        faces.push_back(F2);
    }
    return static_cast<int>(faces.size());
}

inline bool planar_report(int n, const std::vector<std::pair<int, int>>& edges, int& faces_out) {
    std::vector<std::vector<int>> og(n);
    for (auto [u, v] : edges) {
        og[u].push_back(v);
        og[v].push_back(u);
    }
    std::vector<int> comp(n, -1);
    int cc = 0;
    for (int s = 0; s < n; ++s) {
        if (comp[s] != -1) continue;
        comp[s] = cc;
        std::queue<int> q;
        q.push(s);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (int v : og[u])
                if (comp[v] == -1) {
                    comp[v] = cc;
                    q.push(v);
                }
        }
        ++cc;
    }
    int m = static_cast<int>(edges.size());
    int faces = 0;
    for (int ci = 0; ci < cc; ++ci) {
        std::vector<int> verts;
        for (int v = 0; v < n; ++v)
            if (comp[v] == ci) verts.push_back(v);
        std::map<int, std::set<int>> g;
        for (int v : verts) g[v] = {};
        for (auto [u, v] : edges)
            if (comp[u] == ci) {
                g[u].insert(v);
                g[v].insert(u);
            }
        bool changed = true;
        while (changed) {
            changed = false;
            for (int v : verts)
                if (g.count(v) && static_cast<int>(g[v].size()) <= 1) {
                    for (int w : g[v]) g[w].erase(v);
                    g.erase(v);
                    changed = true;
                }
        }
        std::vector<int> rv;
        std::map<int, int> id;
        for (auto& [v, nb] : g) {
            (void)nb;
            id[v] = static_cast<int>(rv.size());
            rv.push_back(v);
        }
        int rn = static_cast<int>(rv.size());
        std::vector<std::vector<int>> adj(rn);
        int rm = 0;
        for (auto& [v, nb] : g)
            for (int w : nb)
                if (v < w) {
                    adj[id[v]].push_back(id[w]);
                    adj[id[w]].push_back(id[v]);
                    ++rm;
                }
        int f = dmp_core(rn, adj, rm);
        if (f == -1) return false;
        faces += f;
    }
    faces -= (cc - 1);
    faces_out = faces;
    (void)m;
    return true;
}

} // namespace detail

class Graph {
private:
    int n_ = 0;
    std::vector<Edge> edges_;
    std::vector<std::vector<int>> adj_;

    int other_end(int edge_id, int u) const {
        const Edge& e = edges_[edge_id];
        return e.from == u ? e.to : e.from;
    }
    void require_vertex(int v) const {
        if (v < 0 || v >= n_) throw std::out_of_range("vertex out of range");
    }
    void require_edge(int id) const {
        if (id < 0 || id >= static_cast<int>(edges_.size()))
            throw std::out_of_range("edge id out of range");
    }
    void add_raw_edge(int u, int v, double weight) {
        int id = static_cast<int>(edges_.size());
        edges_.push_back({id, u, v, weight});
        adj_[u].push_back(id);
        if (v != u) adj_[v].push_back(id);
    }

    bool complete_weight_matrix(std::vector<std::vector<double>>& w) const {
        w.assign(n_, std::vector<double>(n_, infinity()));
        for (const Edge& e : edges_) {
            if (e.weight < 0) throw std::invalid_argument("TSP requires nonnegative weights");
            if (e.from == e.to) continue;
            if (e.weight < w[e.from][e.to]) {
                w[e.from][e.to] = e.weight;
                w[e.to][e.from] = e.weight;
            }
        }
        for (int i = 0; i < n_; ++i)
            for (int j = i + 1; j < n_; ++j)
                if (!std::isfinite(w[i][j])) return false;
        return true;
    }

    struct TarjanOutput {
        std::vector<int> articulation;
        std::vector<int> bridges;
        std::vector<std::vector<int>> blocks;
    };

    TarjanOutput tarjan_core() const {
        std::vector<int> dfn(n_, -1), low(n_, 0), parent(n_, -1), parent_edge(n_, -1);
        std::vector<int> child(n_, 0), iter(n_, 0);
        std::vector<char> is_cut(n_, 0), covered(n_, 0);
        std::vector<int> edge_stack;
        TarjanOutput out;
        int timer = 0;

        for (int root = 0; root < n_; ++root) {
            if (dfn[root] != -1) continue;
            std::vector<int> st;
            dfn[root] = low[root] = timer++;
            st.push_back(root);
            while (!st.empty()) {
                int u = st.back();
                bool descended = false;
                while (iter[u] < static_cast<int>(adj_[u].size())) {
                    int id = adj_[u][iter[u]++];
                    const Edge& e = edges_[id];
                    if (e.from == e.to) continue;
                    int v = other_end(id, u);
                    if (dfn[v] == -1) {
                        parent[v] = u;
                        parent_edge[v] = id;
                        ++child[u];
                        edge_stack.push_back(id);
                        dfn[v] = low[v] = timer++;
                        st.push_back(v);
                        descended = true;
                        break;
                    }
                    if (id != parent_edge[u] && dfn[v] < dfn[u]) {
                        edge_stack.push_back(id);
                        low[u] = std::min(low[u], dfn[v]);
                    }
                }
                if (descended) continue;
                st.pop_back();
                if (parent[u] != -1) {
                    int p = parent[u];
                    low[p] = std::min(low[p], low[u]);
                    if (low[u] > dfn[p]) out.bridges.push_back(parent_edge[u]);
                    if (low[u] >= dfn[p]) {
                        if (parent[p] != -1 || child[p] > 1) is_cut[p] = 1;
                        std::vector<int> block;
                        while (true) {
                            int id = edge_stack.back();
                            edge_stack.pop_back();
                            const Edge& e = edges_[id];
                            block.push_back(e.from);
                            block.push_back(e.to);
                            if (id == parent_edge[u]) break;
                        }
                        std::sort(block.begin(), block.end());
                        block.erase(std::unique(block.begin(), block.end()), block.end());
                        for (int v : block) covered[v] = 1;
                        out.blocks.push_back(std::move(block));
                    }
                } else if (child[u] > 1) {
                    is_cut[u] = 1;
                }
            }
        }
        for (int v = 0; v < n_; ++v) {
            if (is_cut[v]) out.articulation.push_back(v);
            if (!covered[v]) out.blocks.push_back({v});
        }
        std::sort(out.bridges.begin(), out.bridges.end());
        std::sort(out.blocks.begin(), out.blocks.end());
        return out;
    }

public:
    explicit Graph(int n = 0) : n_(n) {
        if (n < 0) throw std::invalid_argument("negative vertex count");
        adj_.resize(n_);
    }

    static Graph from_edges(int n, const std::vector<std::pair<int, int>>& pairs) {
        Graph g(n);
        for (const auto& [u, v] : pairs) g.add_edge(u, v);
        return g;
    }

    int add_vertex() {
        adj_.emplace_back();
        return n_++;
    }
    int vertex_count() const { return n_; }
    int edge_count() const { return static_cast<int>(edges_.size()); }
    const std::vector<Edge>& edges() const { return edges_; }
    const Edge& edge(int id) const { require_edge(id); return edges_[id]; }
    const std::vector<int>& incident_edge_ids(int u) const {
        require_vertex(u);
        return adj_[u];
    }

    int add_edge(int u, int v, double weight = 1.0) {
        require_vertex(u);
        require_vertex(v);
        if (std::isnan(weight)) throw std::invalid_argument("edge weight is NaN");
        int id = static_cast<int>(edges_.size());
        add_raw_edge(u, v, weight);
        return id;
    }

    std::vector<int> neighbors(int u) const {
        require_vertex(u);
        std::vector<int> result;
        result.reserve(adj_[u].size());
        for (int id : adj_[u]) result.push_back(other_end(id, u));
        return result;
    }

    int degree(int u) const {
        require_vertex(u);
        int result = 0;
        for (int id : adj_[u]) result += (edges_[id].from == edges_[id].to ? 2 : 1);
        return result;
    }

    int edge_multiplicity(int u, int v) const {
        require_vertex(u);
        require_vertex(v);
        int count = 0;
        for (int id : adj_[u]) {
            const Edge& e = edges_[id];
            if ((e.from == u && e.to == v) || (e.to == u && e.from == v)) ++count;
        }
        return count;
    }

    std::optional<int> find_edge(int u, int v) const {
        require_vertex(u);
        require_vertex(v);
        for (int id : adj_[u]) {
            const Edge& e = edges_[id];
            if ((e.from == u && e.to == v) || (e.to == u && e.from == v)) return id;
        }
        return std::nullopt;
    }

    bool has_edge(int u, int v) const { return find_edge(u, v).has_value(); }

    Graph vertex_induced_subgraph(const std::vector<int>& vertices) const {
        std::vector<int> keep = vertices;
        std::sort(keep.begin(), keep.end());
        keep.erase(std::unique(keep.begin(), keep.end()), keep.end());
        std::vector<int> map_id(n_, -1);
        for (std::size_t i = 0; i < keep.size(); ++i) {
            require_vertex(keep[i]);
            map_id[keep[i]] = static_cast<int>(i);
        }
        Graph result(static_cast<int>(keep.size()));
        for (const Edge& e : edges_) {
            if (map_id[e.from] != -1 && map_id[e.to] != -1)
                result.add_raw_edge(map_id[e.from], map_id[e.to], e.weight);
        }
        return result;
    }

    Graph edge_induced_subgraph(const std::vector<int>& edge_ids) const {
        std::vector<int> ids = edge_ids;
        for (int id : ids) require_edge(id);
        std::vector<int> used;
        used.reserve(ids.size() * 2);
        for (int id : ids) {
            used.push_back(edges_[id].from);
            used.push_back(edges_[id].to);
        }
        std::sort(used.begin(), used.end());
        used.erase(std::unique(used.begin(), used.end()), used.end());
        std::vector<int> map_id(n_, -1);
        for (std::size_t i = 0; i < used.size(); ++i) map_id[used[i]] = static_cast<int>(i);
        Graph result(static_cast<int>(used.size()));
        for (int id : ids) {
            const Edge& e = edges_[id];
            result.add_raw_edge(map_id[e.from], map_id[e.to], e.weight);
        }
        return result;
    }

    Graph complement() const {
        for (const Edge& e : edges_) {
            if (e.from == e.to || edge_multiplicity(e.from, e.to) > 1)
                throw std::invalid_argument("complement requires a simple loopless graph");
        }
        Graph result(n_);
        for (int u = 0; u < n_; ++u)
            for (int v = u + 1; v < n_; ++v)
                if (!has_edge(u, v)) result.add_raw_edge(u, v, 1.0);
        return result;
    }

    std::vector<int> bfs_order(int s) const {
        require_vertex(s);
        std::vector<int> result;
        std::vector<char> seen(n_, 0);
        std::queue<int> q;
        seen[s] = 1;
        q.push(s);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            result.push_back(u);
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                if (!seen[v]) {
                    seen[v] = 1;
                    q.push(v);
                }
            }
        }
        return result;
    }

    std::vector<int> dfs_order(int s) const {
        require_vertex(s);
        std::vector<int> result;
        std::vector<char> seen(n_, 0);
        std::vector<int> st{s};
        seen[s] = 1;
        while (!st.empty()) {
            int u = st.back();
            st.pop_back();
            result.push_back(u);
            for (auto it = adj_[u].rbegin(); it != adj_[u].rend(); ++it) {
                int v = other_end(*it, u);
                if (!seen[v]) {
                    seen[v] = 1;
                    st.push_back(v);
                }
            }
        }
        return result;
    }

    std::vector<int> bfs_distances(int s) const {
        require_vertex(s);
        std::vector<int> dist(n_, -1);
        std::queue<int> q;
        dist[s] = 0;
        q.push(s);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                if (dist[v] == -1) {
                    dist[v] = dist[u] + 1;
                    q.push(v);
                }
            }
        }
        return dist;
    }

    std::vector<int> bfs_path(int s, int t) const {
        require_vertex(s);
        require_vertex(t);
        std::vector<int> parent(n_, -1);
        std::queue<int> q;
        parent[s] = s;
        q.push(s);
        while (!q.empty() && parent[t] == -1) {
            int u = q.front();
            q.pop();
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                if (parent[v] == -1) {
                    parent[v] = u;
                    q.push(v);
                }
            }
        }
        if (parent[t] == -1) return {};
        std::vector<int> path;
        for (int v = t;; v = parent[v]) {
            path.push_back(v);
            if (v == s) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    std::vector<std::vector<int>> connected_components() const {
        std::vector<std::vector<int>> result;
        std::vector<char> seen(n_, 0);
        for (int s = 0; s < n_; ++s) {
            if (seen[s]) continue;
            std::vector<int> comp;
            std::queue<int> q;
            seen[s] = 1;
            q.push(s);
            while (!q.empty()) {
                int u = q.front();
                q.pop();
                comp.push_back(u);
                for (int id : adj_[u]) {
                    int v = other_end(id, u);
                    if (!seen[v]) {
                        seen[v] = 1;
                        q.push(v);
                    }
                }
            }
            std::sort(comp.begin(), comp.end());
            result.push_back(std::move(comp));
        }
        return result;
    }

    bool is_connected() const {
        return n_ > 0 && connected_components().size() == 1;
    }

    std::vector<int> articulation_points() const { return tarjan_core().articulation; }
    std::vector<int> bridges() const { return tarjan_core().bridges; }
    std::vector<std::vector<int>> biconnected_components() const { return tarjan_core().blocks; }

    std::vector<int> bipartition() const {
        std::vector<int> color(n_, -1);
        std::queue<int> q;
        for (int s = 0; s < n_; ++s) {
            if (color[s] != -1) continue;
            color[s] = 0;
            q.push(s);
            while (!q.empty()) {
                int u = q.front();
                q.pop();
                for (int id : adj_[u]) {
                    int v = other_end(id, u);
                    if (v == u) return std::vector<int>(n_, -1);
                    if (color[v] == -1) {
                        color[v] = color[u] ^ 1;
                        q.push(v);
                    } else if (color[v] == color[u]) {
                        return std::vector<int>(n_, -1);
                    }
                }
            }
        }
        return color;
    }

    bool is_bipartite() const {
        return !n_ || bipartition()[0] != -1;
    }

    bool is_tree() const {
        return n_ > 0 && edge_count() == n_ - 1 && is_connected();
    }

    std::optional<DiGraph> strong_orientation() const;

    Trail euler_trail_hierholzer() const {
        if (edges_.empty()) {
            if (n_ == 0) return {};
            return {{0}, {}};
        }
        int odd = 0, start = -1;
        for (int v = 0; v < n_; ++v) {
            if (degree(v) % 2 == 1) {
                ++odd;
                if (start == -1) start = v;
            }
        }
        if (odd != 0 && odd != 2) return {};
        if (start == -1) {
            for (int v = 0; v < n_; ++v) {
                if (degree(v) > 0) {
                    start = v;
                    break;
                }
            }
        }
        std::vector<char> seen(n_, 0);
        std::queue<int> q;
        seen[start] = 1;
        q.push(start);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                if (!seen[v]) {
                    seen[v] = 1;
                    q.push(v);
                }
            }
        }
        for (int v = 0; v < n_; ++v)
            if (degree(v) > 0 && !seen[v]) return {};

        const int m = edge_count();
        std::vector<char> used(m, 0);
        std::vector<std::size_t> ptr(n_, 0);
        std::vector<int> st_v{start}, st_e, trail_edges;
        while (!st_v.empty()) {
            int u = st_v.back();
            while (ptr[u] < adj_[u].size() && used[adj_[u][ptr[u]]]) ++ptr[u];
            if (ptr[u] < adj_[u].size()) {
                int id = adj_[u][ptr[u]++];
                if (used[id]) continue;
                used[id] = 1;
                st_v.push_back(other_end(id, u));
                st_e.push_back(id);
            } else {
                st_v.pop_back();
                if (!st_e.empty()) {
                    trail_edges.push_back(st_e.back());
                    st_e.pop_back();
                }
            }
        }
        if (static_cast<int>(trail_edges.size()) != m) return {};
        std::reverse(trail_edges.begin(), trail_edges.end());
        std::vector<int> vertices{start};
        int cur = start;
        for (int id : trail_edges) {
            cur = other_end(id, cur);
            vertices.push_back(cur);
        }
        return {std::move(vertices), std::move(trail_edges)};
    }

    Trail euler_trail() const { return euler_trail_hierholzer(); }

    ShortestPaths dijkstra(int s) const {
        require_vertex(s);
        for (const Edge& e : edges_)
            if (e.weight < 0) throw std::invalid_argument("Dijkstra requires nonnegative weights");
        ShortestPaths out;
        out.distance.assign(n_, infinity());
        out.parent.assign(n_, -1);
        out.distance[s] = 0.0;
        using Item = std::pair<double, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        pq.push({0.0, s});
        while (!pq.empty()) {
            auto [du, u] = pq.top();
            pq.pop();
            if (du > out.distance[u]) continue;
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                double nd = du + edges_[id].weight;
                if (nd < out.distance[v]) {
                    out.distance[v] = nd;
                    out.parent[v] = u;
                    pq.push({nd, v});
                }
            }
        }
        return out;
    }

    std::vector<int> dijkstra_path(int s, int t) const {
        ShortestPaths sp = dijkstra(s);
        require_vertex(t);
        if (!std::isfinite(sp.distance[t])) return {};
        std::vector<int> path;
        for (int v = t;; v = sp.parent[v]) {
            path.push_back(v);
            if (v == s) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    ShortestPaths bellman_ford(int s) const {
        require_vertex(s);
        ShortestPaths out;
        out.distance.assign(n_, infinity());
        out.parent.assign(n_, -1);
        out.distance[s] = 0.0;
        auto relax = [&](int u, int v, double w) {
            if (!std::isfinite(out.distance[u])) return;
            double nd = out.distance[u] + w;
            if (nd < out.distance[v]) {
                out.distance[v] = nd;
                out.parent[v] = u;
            }
        };
        for (int it = 0; it < n_ - 1; ++it) {
            bool changed = false;
            std::vector<double> snapshot = out.distance;
            for (const Edge& e : edges_) {
                relax(e.from, e.to, e.weight);
                if (e.from != e.to) relax(e.to, e.from, e.weight);
            }
            for (int v = 0; v < n_; ++v)
                if (out.distance[v] < snapshot[v]) changed = true;
            if (!changed) break;
        }
        for (const Edge& e : edges_) {
            if (std::isfinite(out.distance[e.from]) &&
                out.distance[e.to] > out.distance[e.from] + e.weight) {
                out.has_negative_cycle = true;
                break;
            }
            if (std::isfinite(out.distance[e.to]) &&
                out.distance[e.from] > out.distance[e.to] + e.weight) {
                out.has_negative_cycle = true;
                break;
            }
        }
        return out;
    }

    std::vector<std::vector<double>> floyd_warshall() const {
        std::vector<std::vector<double>> d(n_, std::vector<double>(n_, infinity()));
        for (int i = 0; i < n_; ++i) d[i][i] = 0.0;
        for (const Edge& e : edges_) {
            if (e.weight < d[e.from][e.to]) d[e.from][e.to] = e.weight;
            if (e.weight < d[e.to][e.from]) d[e.to][e.from] = e.weight;
        }
        for (int k = 0; k < n_; ++k)
            for (int i = 0; i < n_; ++i) {
                if (!std::isfinite(d[i][k])) continue;
                for (int j = 0; j < n_; ++j) {
                    if (!std::isfinite(d[k][j])) continue;
                    double nd = d[i][k] + d[k][j];
                    if (nd < d[i][j]) d[i][j] = nd;
                }
            }
        return d;
    }

    std::vector<std::vector<double>> johnson() const {
        std::vector<double> h(n_, 0.0);
        for (int it = 0; it < n_ - 1; ++it) {
            bool changed = false;
            for (const Edge& e : edges_) {
                if (h[e.from] + e.weight < h[e.to]) {
                    h[e.to] = h[e.from] + e.weight;
                    changed = true;
                }
                if (e.from != e.to && h[e.to] + e.weight < h[e.from]) {
                    h[e.from] = h[e.to] + e.weight;
                    changed = true;
                }
            }
            if (!changed) break;
        }
        for (const Edge& e : edges_) {
            if (h[e.from] + e.weight < h[e.to] ||
                (e.from != e.to && h[e.to] + e.weight < h[e.from]))
                throw std::domain_error("negative cycle");
        }
        std::vector<std::vector<double>> result(n_, std::vector<double>(n_, infinity()));
        using Item = std::pair<double, int>;
        for (int s = 0; s < n_; ++s) {
            std::vector<double> dist(n_, infinity());
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
            dist[s] = 0.0;
            pq.push({0.0, s});
            while (!pq.empty()) {
                auto [du, u] = pq.top();
                pq.pop();
                if (du > dist[u]) continue;
                for (int id : adj_[u]) {
                    const Edge& e = edges_[id];
                    int v = other_end(id, u);
                    double rw = e.weight + h[u] - h[v];
                    if (rw < 0 && rw > -1e-12) rw = 0;
                    double nd = du + rw;
                    if (nd < dist[v]) {
                        dist[v] = nd;
                        pq.push({nd, v});
                    }
                }
            }
            for (int v = 0; v < n_; ++v)
                if (std::isfinite(dist[v])) result[s][v] = dist[v] - h[s] + h[v];
        }
        return result;
    }

    MstResult prim() const {
        MstResult out;
        if (n_ == 0) return out;
        std::vector<char> used(n_, 0);
        using Item = std::tuple<double, int, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        for (int root = 0; root < n_; ++root) {
            if (used[root]) continue;
            pq.push({0.0, -1, root});
            while (!pq.empty()) {
                auto [w, id, u] = pq.top();
                pq.pop();
                if (used[u]) continue;
                used[u] = 1;
                if (id != -1) {
                    out.weight += w;
                    out.edge_ids.push_back(id);
                }
                for (int eid : adj_[u]) {
                    const Edge& e = edges_[eid];
                    if (e.from == e.to) continue;
                    int v = other_end(eid, u);
                    if (!used[v]) pq.push({e.weight, eid, v});
                }
            }
        }
        out.connected = n_ > 0 && static_cast<int>(out.edge_ids.size()) == n_ - 1;
        return out;
    }

    MstResult kruskal() const {
        MstResult out;
        if (n_ == 0) return out;
        std::vector<int> ids;
        ids.reserve(edges_.size());
        for (const Edge& e : edges_) if (e.from != e.to) ids.push_back(e.id);
        std::sort(ids.begin(), ids.end(), [&](int a, int b) {
            if (edges_[a].weight != edges_[b].weight) return edges_[a].weight < edges_[b].weight;
            return a < b;
        });
        std::vector<int> parent(n_), rank(n_, 0);
        std::iota(parent.begin(), parent.end(), 0);
        std::function<int(int)> find = [&](int x) {
            while (parent[x] != x) {
                parent[x] = parent[parent[x]];
                x = parent[x];
            }
            return x;
        };
        for (int id : ids) {
            const Edge& e = edges_[id];
            int a = find(e.from), b = find(e.to);
            if (a == b) continue;
            if (rank[a] < rank[b]) std::swap(a, b);
            parent[b] = a;
            if (rank[a] == rank[b]) ++rank[a];
            out.edge_ids.push_back(id);
            out.weight += e.weight;
        }
        out.connected = static_cast<int>(out.edge_ids.size()) == n_ - 1;
        return out;
    }

    MatchingResult maximum_matching() const {
        detail::BlossomMatcher matcher(n_);
        std::set<std::pair<int, int>> seen;
        for (const Edge& e : edges_) {
            if (e.from == e.to) continue;
            int a = std::min(e.from, e.to), b = std::max(e.from, e.to);
            if (seen.insert({a, b}).second) {
                matcher.add_edge(e.from, e.to);
                matcher.add_edge(e.to, e.from);
            }
        }
        MatchingResult out;
        out.mate = matcher.solve();
        for (int u = 0; u < n_; ++u) {
            if (out.mate[u] > u) {
                auto id = find_edge(u, out.mate[u]);
                if (id) out.edge_ids.push_back(*id);
            }
        }
        std::sort(out.edge_ids.begin(), out.edge_ids.end());
        return out;
    }

    MatchingResult blossom_matching() const { return maximum_matching(); }

    MatchingResult maximum_bipartite_matching(const std::vector<int>& left,
                                              const std::vector<int>& right,
                                              bool use_hopcroft_karp = true) const {
        std::vector<int> left_id(n_, -1), right_id(n_, -1);
        for (int i = 0; i < static_cast<int>(left.size()); ++i) {
            require_vertex(left[i]);
            if (left_id[left[i]] != -1) throw std::invalid_argument("duplicate left vertex");
            left_id[left[i]] = i;
        }
        for (int i = 0; i < static_cast<int>(right.size()); ++i) {
            require_vertex(right[i]);
            if (left_id[right[i]] != -1) throw std::invalid_argument("left/right sets overlap");
            if (right_id[right[i]] != -1) throw std::invalid_argument("duplicate right vertex");
            right_id[right[i]] = i;
        }
        int nl = static_cast<int>(left.size()), nr = static_cast<int>(right.size());
        std::vector<std::map<int, int>> best(nl);
        for (const Edge& e : edges_) {
            if (e.from == e.to) continue;
            int li = -1, ri = -1;
            if (left_id[e.from] != -1 && right_id[e.to] != -1) {
                li = left_id[e.from];
                ri = right_id[e.to];
            } else if (left_id[e.to] != -1 && right_id[e.from] != -1) {
                li = left_id[e.to];
                ri = right_id[e.from];
            }
            if (li == -1) continue;
            auto it = best[li].find(ri);
            if (it == best[li].end() || e.id < it->second) best[li][ri] = e.id;
        }
        std::vector<std::vector<std::pair<int, int>>> adj(nl);
        for (int u = 0; u < nl; ++u) adj[u].assign(best[u].begin(), best[u].end());
        std::vector<int> pu(nl, -1), pv(nr, -1);

        if (use_hopcroft_karp) {
            std::vector<int> dist(nl);
            std::function<bool()> bfs = [&]() {
                std::queue<int> q;
                for (int u = 0; u < nl; ++u) {
                    if (pu[u] == -1) {
                        dist[u] = 0;
                        q.push(u);
                    } else {
                        dist[u] = -1;
                    }
                }
                bool found = false;
                while (!q.empty()) {
                    int u = q.front();
                    q.pop();
                    for (auto [r, id] : adj[u]) {
                        (void)id;
                        int w = pv[r];
                        if (w == -1) found = true;
                        else if (dist[w] == -1) {
                            dist[w] = dist[u] + 1;
                            q.push(w);
                        }
                    }
                }
                return found;
            };
            std::function<bool(int)> dfs = [&](int u) -> bool {
                for (auto [r, id] : adj[u]) {
                    (void)id;
                    int w = pv[r];
                    if (w == -1 || (dist[w] == dist[u] + 1 && dfs(w))) {
                        pu[u] = r;
                        pv[r] = u;
                        return true;
                    }
                }
                dist[u] = -1;
                return false;
            };
            while (bfs())
                for (int u = 0; u < nl; ++u)
                    if (pu[u] == -1) dfs(u);
        } else {
            for (int s = 0; s < nl; ++s) {
                std::vector<char> seen(nr, 0);
                std::function<bool(int)> dfs = [&](int u) -> bool {
                    for (auto [r, id] : adj[u]) {
                        (void)id;
                        if (seen[r]) continue;
                        seen[r] = 1;
                        if (pv[r] == -1 || dfs(pv[r])) {
                            pu[u] = r;
                            pv[r] = u;
                            return true;
                        }
                    }
                    return false;
                };
                dfs(s);
            }
        }

        MatchingResult out;
        out.mate.assign(n_, -1);
        for (int u = 0; u < nl; ++u) {
            if (pu[u] == -1) continue;
            int r = pu[u];
            out.mate[left[u]] = right[r];
            out.mate[right[r]] = left[u];
            for (auto [rr, id] : adj[u]) {
                if (rr == r) {
                    out.edge_ids.push_back(id);
                    break;
                }
            }
        }
        std::sort(out.edge_ids.begin(), out.edge_ids.end());
        return out;
    }

    MatchingResult hungarian_matching(const std::vector<int>& left,
                                      const std::vector<int>& right) const {
        return maximum_bipartite_matching(left, right, false);
    }

    MatchingResult hopcroft_karp_matching(const std::vector<int>& left,
                                          const std::vector<int>& right) const {
        return maximum_bipartite_matching(left, right, true);
    }

    std::vector<int> maximal_matching() const {
        std::vector<int> result;
        std::vector<char> saturated(n_, 0);
        for (const Edge& e : edges_) {
            if (e.from == e.to || saturated[e.from] || saturated[e.to]) continue;
            saturated[e.from] = saturated[e.to] = 1;
            result.push_back(e.id);
        }
        return result;
    }

    MatchingResult minimum_edge_cover() const {
        MatchingResult out = maximum_matching();
        std::vector<char> covered(n_, 0);
        for (int id : out.edge_ids) {
            covered[edges_[id].from] = 1;
            covered[edges_[id].to] = 1;
        }
        for (int v = 0; v < n_; ++v) {
            if (covered[v]) continue;
            if (adj_[v].empty()) throw std::invalid_argument("edge cover requires no isolated vertex");
            int id = adj_[v][0];
            out.edge_ids.push_back(id);
            covered[v] = 1;
            covered[other_end(id, v)] = 1;
        }
        std::sort(out.edge_ids.begin(), out.edge_ids.end());
        return out;
    }

    std::vector<int> edge_dominating_set_approx() const { return maximal_matching(); }

    std::vector<int> maximum_independent_set_approx() const {
        std::vector<char> active(n_, 1);
        std::vector<int> result;
        while (true) {
            int best = -1, best_deg = std::numeric_limits<int>::max();
            for (int v = 0; v < n_; ++v) {
                if (!active[v]) continue;
                std::set<int> nb;
                for (int id : adj_[v]) {
                    int u = other_end(id, v);
                    if (u != v && active[u]) nb.insert(u);
                }
                if (static_cast<int>(nb.size()) < best_deg) {
                    best_deg = static_cast<int>(nb.size());
                    best = v;
                }
            }
            if (best == -1) break;
            result.push_back(best);
            active[best] = 0;
            for (int id : adj_[best]) {
                int u = other_end(id, best);
                if (u != best) active[u] = 0;
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    std::vector<int> minimum_vertex_cover_approx() const {
        std::vector<int> cover;
        for (int id : maximal_matching()) {
            cover.push_back(edges_[id].from);
            cover.push_back(edges_[id].to);
        }
        std::sort(cover.begin(), cover.end());
        cover.erase(std::unique(cover.begin(), cover.end()), cover.end());
        return cover;
    }

    std::vector<int> minimum_dominating_set_approx() const {
        std::vector<char> active(n_, 1);
        std::vector<int> result;
        while (true) {
            int best = -1, best_deg = -1;
            for (int v = 0; v < n_; ++v) {
                if (!active[v]) continue;
                std::set<int> nb;
                for (int id : adj_[v]) {
                    int u = other_end(id, v);
                    if (u != v && active[u]) nb.insert(u);
                }
                if (static_cast<int>(nb.size()) > best_deg) {
                    best_deg = static_cast<int>(nb.size());
                    best = v;
                }
            }
            if (best == -1) break;
            result.push_back(best);
            active[best] = 0;
            for (int id : adj_[best]) {
                int u = other_end(id, best);
                if (u != best) active[u] = 0;
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    PostmanResult chinese_postman() const {
        PostmanResult out;
        if (n_ == 0) return out;
        if (edges_.empty()) {
            if (n_ == 1) {
                out.found = true;
                out.vertices = {0};
            }
            return out;
        }
        if (!is_connected()) return out;
        for (const Edge& e : edges_)
            if (e.weight < 0) throw std::invalid_argument("postman requires nonnegative weights");
        std::vector<int> odd;
        for (int v = 0; v < n_; ++v)
            if (degree(v) % 2 == 1) odd.push_back(v);
        int k = static_cast<int>(odd.size());
        std::vector<std::vector<double>> cost(k, std::vector<double>(k, 0.0));
        for (int i = 0; i < k; ++i) {
            auto dist = dijkstra(odd[i]).distance;
            for (int j = 0; j < k; ++j) cost[i][j] = dist[odd[j]];
        }
        detail::MatchingPairResult matching = detail::minimum_weight_perfect_matching(cost);
        std::vector<int> multiset_ids;
        multiset_ids.reserve(edges_.size() * 2);
        for (const Edge& e : edges_) multiset_ids.push_back(e.id);

        auto edge_path = [&](int s, int t) {
            std::vector<double> dist(n_, infinity());
            std::vector<int> pv(n_, -1), pe(n_, -1);
            using Item = std::pair<double, int>;
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
            dist[s] = 0.0;
            pq.push({0.0, s});
            while (!pq.empty()) {
                auto [du, u] = pq.top();
                pq.pop();
                if (du > dist[u]) continue;
                for (int id : adj_[u]) {
                    int v = other_end(id, u);
                    double nd = du + edges_[id].weight;
                    if (nd < dist[v]) {
                        dist[v] = nd;
                        pv[v] = u;
                        pe[v] = id;
                        pq.push({nd, v});
                    }
                }
            }
            std::vector<int> rev;
            for (int v = t; v != s; v = pv[v]) rev.push_back(pe[v]);
            std::reverse(rev.begin(), rev.end());
            return rev;
        };

        for (auto [i, j] : matching.pairs) {
            auto path_edges = edge_path(odd[i], odd[j]);
            multiset_ids.insert(multiset_ids.end(), path_edges.begin(), path_edges.end());
        }

        int m = static_cast<int>(multiset_ids.size());
        std::vector<std::vector<int>> occ_adj(n_);
        for (int occ = 0; occ < m; ++occ) {
            const Edge& e = edges_[multiset_ids[occ]];
            occ_adj[e.from].push_back(occ);
            if (e.to != e.from) occ_adj[e.to].push_back(occ);
        }
        std::vector<char> used_occ(m, 0);
        std::vector<std::size_t> ptr(n_, 0);
        std::vector<int> st_v{0}, st_occ, trail_occ;
        while (!st_v.empty()) {
            int u = st_v.back();
            while (ptr[u] < occ_adj[u].size() && used_occ[occ_adj[u][ptr[u]]]) ++ptr[u];
            if (ptr[u] < occ_adj[u].size()) {
                int occ = occ_adj[u][ptr[u]++];
                if (used_occ[occ]) continue;
                used_occ[occ] = 1;
                const Edge& e = edges_[multiset_ids[occ]];
                int v = (e.from == u ? e.to : e.from);
                st_v.push_back(v);
                st_occ.push_back(occ);
            } else {
                st_v.pop_back();
                if (!st_occ.empty()) {
                    trail_occ.push_back(st_occ.back());
                    st_occ.pop_back();
                }
            }
        }
        if (static_cast<int>(trail_occ.size()) != m) return out;
        std::reverse(trail_occ.begin(), trail_occ.end());
        out.vertices = {0};
        int cur = 0;
        for (int occ : trail_occ) {
            int id = multiset_ids[occ];
            const Edge& e = edges_[id];
            cur = (e.from == cur ? e.to : e.from);
            out.vertices.push_back(cur);
            out.edge_ids.push_back(id);
            out.weight += e.weight;
        }
        out.found = true;
        return out;
    }

    CycleResult tsp_nearest_neighbor(int start = 0) const {
        CycleResult out;
        if (n_ < 3) return out;
        require_vertex(start);
        std::vector<std::vector<double>> w;
        if (!complete_weight_matrix(w)) return out;
        std::vector<char> visited(n_, 0);
        std::vector<int> order;
        order.reserve(n_);
        int cur = start;
        visited[cur] = 1;
        order.push_back(cur);
        double total = 0.0;
        for (int step = 1; step < n_; ++step) {
            int next = -1;
            for (int v = 0; v < n_; ++v) {
                if (visited[v]) continue;
                if (next == -1 || w[cur][v] < w[cur][next]) next = v;
            }
            total += w[cur][next];
            visited[next] = 1;
            order.push_back(next);
            cur = next;
        }
        total += w[cur][start];
        out.vertices = std::move(order);
        out.weight = total;
        out.found = true;
        return out;
    }

    CycleResult tsp_christofides() const {
        CycleResult out;
        if (n_ < 3) return out;
        std::vector<std::vector<double>> w;
        if (!complete_weight_matrix(w)) return out;
        std::vector<double> key(n_, infinity());
        std::vector<int> parent(n_, -1);
        std::vector<char> in_tree(n_, 0);
        std::vector<std::pair<int, int>> multiedges;
        key[0] = 0.0;
        for (int it = 0; it < n_; ++it) {
            int u = -1;
            for (int v = 0; v < n_; ++v)
                if (!in_tree[v] && (u == -1 || key[v] < key[u])) u = v;
            in_tree[u] = 1;
            if (parent[u] != -1) multiedges.push_back({parent[u], u});
            for (int v = 0; v < n_; ++v) {
                if (!in_tree[v] && w[u][v] < key[v]) {
                    key[v] = w[u][v];
                    parent[v] = u;
                }
            }
        }
        std::vector<int> tree_deg(n_, 0);
        for (auto [u, v] : multiedges) {
            ++tree_deg[u];
            ++tree_deg[v];
        }
        std::vector<int> odd;
        for (int v = 0; v < n_; ++v)
            if (tree_deg[v] % 2 == 1) odd.push_back(v);
        int k = static_cast<int>(odd.size());
        std::vector<std::vector<double>> cost(k, std::vector<double>(k, 0.0));
        for (int i = 0; i < k; ++i)
            for (int j = 0; j < k; ++j) cost[i][j] = w[odd[i]][odd[j]];
        auto matching = detail::minimum_weight_perfect_matching(cost);
        for (auto [i, j] : matching.pairs) multiedges.push_back({odd[i], odd[j]});

        int m = static_cast<int>(multiedges.size());
        std::vector<std::vector<int>> occ_adj(n_);
        for (int occ = 0; occ < m; ++occ) {
            auto [u, v] = multiedges[occ];
            occ_adj[u].push_back(occ);
            occ_adj[v].push_back(occ);
        }
        std::vector<char> used_occ(m, 0);
        std::vector<std::size_t> ptr(n_, 0);
        std::vector<int> st_v{0}, st_occ, trail_occ;
        while (!st_v.empty()) {
            int u = st_v.back();
            while (ptr[u] < occ_adj[u].size() && used_occ[occ_adj[u][ptr[u]]]) ++ptr[u];
            if (ptr[u] < occ_adj[u].size()) {
                int occ = occ_adj[u][ptr[u]++];
                if (used_occ[occ]) continue;
                used_occ[occ] = 1;
                auto [a, b] = multiedges[occ];
                st_v.push_back(a == u ? b : a);
                st_occ.push_back(occ);
            } else {
                st_v.pop_back();
                if (!st_occ.empty()) {
                    trail_occ.push_back(st_occ.back());
                    st_occ.pop_back();
                }
            }
        }
        if (static_cast<int>(trail_occ.size()) != m) return out;
        std::reverse(trail_occ.begin(), trail_occ.end());
        std::vector<int> euler_vertices{0};
        int cur = 0;
        for (int occ : trail_occ) {
            auto [a, b] = multiedges[occ];
            cur = (a == cur ? b : a);
            euler_vertices.push_back(cur);
        }
        std::vector<char> seen(n_, 0);
        std::vector<int> cycle;
        for (int v : euler_vertices) {
            if (!seen[v]) {
                seen[v] = 1;
                cycle.push_back(v);
            }
        }
        if (static_cast<int>(cycle.size()) != n_) return out;
        double total = 0.0;
        for (int i = 0; i < n_; ++i) total += w[cycle[i]][cycle[(i + 1) % n_]];
        out.vertices = std::move(cycle);
        out.weight = total;
        out.found = true;
        return out;
    }

    std::vector<int> bipartite_edge_coloring() const {
        const int m = edge_count();
        for (const Edge& e : edges_) {
            if (e.from == e.to) throw std::invalid_argument("edge coloring requires no self-loop");
            if (edge_multiplicity(e.from, e.to) > 1)
                throw std::invalid_argument("edge coloring requires a simple graph");
        }
        if (m == 0) return {};
        if (!is_bipartite()) throw std::invalid_argument("graph is not bipartite");
        std::vector<int> side = bipartition();
        std::vector<int> result(m, -1);
        int next_color = 0;

        auto subset_max_matching = [&](const std::vector<int>& subset,
                                       const std::vector<char>& allow_x,
                                       const std::vector<char>& allow_y) {
            std::vector<std::vector<int>> adj_left(n_);
            for (int id : subset) {
                const Edge& e = edges_[id];
                int x, y;
                if (side[e.from] == 0 && side[e.to] == 1) {
                    x = e.from;
                    y = e.to;
                } else if (side[e.to] == 0 && side[e.from] == 1) {
                    x = e.to;
                    y = e.from;
                } else {
                    continue;
                }
                if (allow_x[x] && allow_y[y]) adj_left[x].push_back(y);
            }
            std::vector<int> pu(n_, -1), pv(n_, -1), dist(n_);
            auto bfs = [&]() {
                std::queue<int> q;
                std::fill(dist.begin(), dist.end(), -1);
                for (int x = 0; x < n_; ++x) {
                    if (side[x] == 0 && allow_x[x] && pu[x] == -1) {
                        dist[x] = 0;
                        q.push(x);
                    }
                }
                bool found = false;
                while (!q.empty()) {
                    int x = q.front();
                    q.pop();
                    for (int y : adj_left[x]) {
                        int w = pv[y];
                        if (w == -1) found = true;
                        else if (dist[w] == -1) {
                            dist[w] = dist[x] + 1;
                            q.push(w);
                        }
                    }
                }
                return found;
            };
            std::function<bool(int)> dfs = [&](int x) -> bool {
                for (int y : adj_left[x]) {
                    int w = pv[y];
                    if (w == -1 || (dist[w] == dist[x] + 1 && dfs(w))) {
                        pu[x] = y;
                        pv[y] = x;
                        return true;
                    }
                }
                dist[x] = -1;
                return false;
            };
            while (bfs())
                for (int x = 0; x < n_; ++x)
                    if (side[x] == 0 && allow_x[x] && pu[x] == -1) dfs(x);
            std::vector<int> matching;
            for (int x = 0; x < n_; ++x) {
                if (side[x] == 0 && allow_x[x] && pu[x] != -1) {
                    auto id = find_edge(x, pu[x]);
                    if (id) matching.push_back(*id);
                }
            }
            std::sort(matching.begin(), matching.end());
            return matching;
        };

        auto mdmatching = [&](const std::vector<int>& subset, int delta) {
            std::vector<int> deg(n_, 0);
            for (int id : subset) {
                const Edge& e = edges_[id];
                ++deg[e.from];
                ++deg[e.to];
            }
            std::vector<char> all_x(n_, 0), all_y(n_, 0), high_x(n_, 0), high_y(n_, 0);
            for (int v = 0; v < n_; ++v) {
                if (side[v] == 0) {
                    all_x[v] = 1;
                    if (deg[v] == delta) high_x[v] = 1;
                } else {
                    all_y[v] = 1;
                    if (deg[v] == delta) high_y[v] = 1;
                }
            }
            std::vector<int> m1 = subset_max_matching(subset, high_x, all_y);
            std::vector<int> m2 = subset_max_matching(subset, all_x, high_y);
            std::set<int> s1(m1.begin(), m1.end()), s2(m2.begin(), m2.end());
            std::vector<int> symmetric;
            for (int id : s1) if (!s2.count(id)) symmetric.push_back(id);
            for (int id : s2) if (!s1.count(id)) symmetric.push_back(id);
            std::set<int> matched;
            for (int id : s1) if (s2.count(id)) matched.insert(id);

            std::vector<std::vector<int>> m_adj(n_);
            for (int id : symmetric) {
                const Edge& e = edges_[id];
                m_adj[e.from].push_back(id);
                m_adj[e.to].push_back(id);
            }
            std::vector<char> comp_seen(m, 0), trail_used(m, 0);
            for (int seed : symmetric) {
                if (comp_seen[seed]) continue;
                std::vector<int> comp_vertices, comp_edges;
                std::set<int> comp_set;
                std::queue<int> q;
                const Edge& se = edges_[seed];
                comp_seen[seed] = 1;
                comp_edges.push_back(seed);
                comp_set.insert(se.from);
                comp_set.insert(se.to);
                q.push(se.from);
                q.push(se.to);
                std::vector<char> vertex_seen(n_, 0);
                vertex_seen[se.from] = vertex_seen[se.to] = 1;
                while (!q.empty()) {
                    int u = q.front();
                    q.pop();
                    for (int id : m_adj[u]) {
                        if (!comp_seen[id]) {
                            comp_seen[id] = 1;
                            comp_edges.push_back(id);
                            const Edge& e = edges_[id];
                            for (int w : {e.from, e.to}) {
                                comp_set.insert(w);
                                if (!vertex_seen[w]) {
                                    vertex_seen[w] = 1;
                                    q.push(w);
                                }
                            }
                        }
                    }
                }
                comp_vertices.assign(comp_set.begin(), comp_set.end());
                std::vector<int> deg_local(n_, 0), deg_mp(n_, 0);
                for (int id : comp_edges) {
                    const Edge& e = edges_[id];
                    ++deg_mp[e.from];
                    ++deg_mp[e.to];
                }
                for (int id : subset) {
                    const Edge& e = edges_[id];
                    ++deg_local[e.from];
                    ++deg_local[e.to];
                }
                int start = -1;
                for (int v : comp_vertices) {
                    if (deg_mp[v] == 1 && deg_local[v] == delta) {
                        start = v;
                        break;
                    }
                }
                if (start == -1) {
                    for (int v : comp_vertices)
                        if (deg_mp[v] == 1) {
                            start = v;
                            break;
                        }
                }
                if (start == -1) start = comp_vertices.front();
                std::vector<int> walk;
                int cur = start;
                while (true) {
                    int pick = -1;
                    for (int id : m_adj[cur]) {
                        if (!trail_used[id] && comp_seen[id]) {
                            pick = id;
                            break;
                        }
                    }
                    if (pick == -1) break;
                    trail_used[pick] = 1;
                    walk.push_back(pick);
                    const Edge& e = edges_[pick];
                    cur = (e.from == cur ? e.to : e.from);
                }
                for (std::size_t i = 0; i < walk.size(); i += 2) matched.insert(walk[i]);
            }
            return std::vector<int>(matched.begin(), matched.end());
        };

        std::function<void(const std::vector<int>&)> dcec =
            [&](const std::vector<int>& subset) {
                if (subset.empty()) return;
                std::vector<int> deg(n_, 0);
                int delta = 0;
                for (int id : subset) {
                    const Edge& e = edges_[id];
                    ++deg[e.from];
                    ++deg[e.to];
                }
                for (int v = 0; v < n_; ++v) delta = std::max(delta, deg[v]);
                if (delta == 1) {
                    int c = next_color++;
                    for (int id : subset) result[id] = c;
                    return;
                }
                std::vector<int> remaining = subset;
                if (delta % 2 == 1) {
                    std::vector<int> matched = mdmatching(remaining, delta);
                    int c = next_color++;
                    std::vector<char> removed(m, 0);
                    for (int id : matched) {
                        result[id] = c;
                        removed[id] = 1;
                    }
                    std::vector<int> next;
                    for (int id : remaining) if (!removed[id]) next.push_back(id);
                    remaining.swap(next);
                    if (remaining.empty()) return;
                }
                std::vector<int> local_deg(n_, 0);
                std::vector<char> alive(m, 0);
                for (int id : remaining) {
                    alive[id] = 1;
                    const Edge& e = edges_[id];
                    ++local_deg[e.from];
                    ++local_deg[e.to];
                }
                int left_edges = static_cast<int>(remaining.size());
                std::vector<int> e1, e2;
                while (left_edges > 0) {
                    int start = -1;
                    for (int v = 0; v < n_; ++v)
                        if (local_deg[v] > 0 && local_deg[v] % 2 == 1) {
                            start = v;
                            break;
                        }
                    if (start == -1)
                        for (int v = 0; v < n_; ++v)
                            if (local_deg[v] > 0) {
                                start = v;
                                break;
                            }
                    std::vector<int> trail;
                    int cur = start;
                    while (true) {
                        int pick = -1;
                        for (int id : adj_[cur])
                            if (alive[id]) {
                                pick = id;
                                break;
                            }
                        if (pick == -1) break;
                        alive[pick] = 0;
                        --left_edges;
                        const Edge& e = edges_[pick];
                        --local_deg[e.from];
                        --local_deg[e.to];
                        trail.push_back(pick);
                        cur = (e.from == cur ? e.to : e.from);
                    }
                    for (int i = 0; i < static_cast<int>(trail.size()); ++i)
                        (i % 2 == 0 ? e1 : e2).push_back(trail[i]);
                }
                dcec(e1);
                dcec(e2);
            };

        std::vector<int> all_edges(m);
        std::iota(all_edges.begin(), all_edges.end(), 0);
        dcec(all_edges);
        return result;
    }

    std::vector<int> dcec_edge_coloring() const { return bipartite_edge_coloring(); }

    std::vector<int> edge_coloring() const {
        const int m = edge_count();
        for (const Edge& e : edges_) {
            if (e.from == e.to) throw std::invalid_argument("edge coloring requires no self-loop");
            if (edge_multiplicity(e.from, e.to) > 1)
                throw std::invalid_argument("edge coloring requires a simple graph");
        }
        if (m == 0) return {};
        if (is_bipartite()) return bipartite_edge_coloring();
        return misra_gries_edge_coloring();
    }

    std::vector<int> misra_gries_edge_coloring() const {
        const int m = edge_count();
        for (const Edge& e : edges_) {
            if (e.from == e.to) throw std::invalid_argument("edge coloring requires no self-loop");
            if (edge_multiplicity(e.from, e.to) > 1)
                throw std::invalid_argument("edge coloring requires a simple graph");
        }
        if (m == 0) return {};
        int delta = 0;
        for (int v = 0; v < n_; ++v) delta = std::max(delta, degree(v));
        int k = delta + 1;
        std::vector<int> color(m, -1);
        auto edge_at = [&](int a, int b) {
            auto id = find_edge(a, b);
            return id ? *id : -1;
        };
        auto edge_with_color = [&](int v, int c, int exclude = -1) {
            for (int id : adj_[v])
                if (id != exclude && color[id] == c) return id;
            return -1;
        };
        auto first_free = [&](int v) {
            for (int c = 0; c < k; ++c)
                if (edge_with_color(v, c) == -1) return c;
            return -1;
        };
        for (int id = 0; id < m; ++id) {
            int u = edges_[id].from, v = edges_[id].to;
            std::vector<int> fan{v};
            std::vector<char> in_fan(n_, 0);
            in_fan[v] = 1;
            while (true) {
                int w = fan.back();
                int f = first_free(w);
                int nxt = -1;
                if (f >= 0) {
                    for (int eid : adj_[u]) {
                        int x = other_end(eid, u);
                        if (!in_fan[x] && color[eid] == f) {
                            nxt = x;
                            break;
                        }
                    }
                }
                if (nxt == -1) break;
                fan.push_back(nxt);
                in_fan[nxt] = 1;
            }
            int c = first_free(u);
            int d = first_free(fan.back());
            if (edge_with_color(u, d) == -1) {
                for (std::size_t j = 0; j + 1 < fan.size(); ++j)
                    color[edge_at(u, fan[j])] = color[edge_at(u, fan[j + 1])];
                color[edge_at(u, fan.back())] = d;
            } else {
                int cur = u, expect = d, prev = -1;
                while (true) {
                    int pick = -1;
                    for (int eid : adj_[cur]) {
                        if (eid == id || color[eid] != expect) continue;
                        int x = other_end(eid, cur);
                        if (x == prev) continue;
                        pick = eid;
                        break;
                    }
                    if (pick == -1) break;
                    int x = other_end(pick, cur);
                    int next_expect = (expect == c ? d : c);
                    color[pick] = next_expect;
                    prev = cur;
                    cur = x;
                    expect = next_expect;
                }
                int idx = -1;
                for (int i = 0; i < static_cast<int>(fan.size()); ++i) {
                    if (edge_with_color(fan[i], d) != -1) continue;
                    bool ok = true;
                    for (int j = 0; j < i; ++j) {
                        int nxt_edge = edge_at(u, fan[j + 1]);
                        if (nxt_edge < 0 || edge_with_color(fan[j], color[nxt_edge]) != -1) {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) {
                        idx = i;
                        break;
                    }
                }
                if (idx < 0) throw std::logic_error("Misra-Gries fan reduction failed");
                for (int j = 0; j < idx; ++j)
                    color[edge_at(u, fan[j])] = color[edge_at(u, fan[j + 1])];
                color[edge_at(u, fan[idx])] = d;
            }
        }
        return color;
    }

    std::vector<int> greedy_vertex_coloring() const {
        for (const Edge& e : edges_)
            if (e.from == e.to) throw std::invalid_argument("vertex coloring requires no self-loop");
        std::vector<int> order(n_);
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            if (degree(a) != degree(b)) return degree(a) > degree(b);
            return a < b;
        });
        std::vector<int> color(n_, -1);
        for (int u : order) {
            std::set<int> used;
            for (int id : adj_[u]) {
                int v = other_end(id, u);
                if (color[v] != -1) used.insert(color[v]);
            }
            int c = 0;
            while (used.count(c)) ++c;
            color[u] = c;
        }
        return color;
    }

    bool is_planar() const {
        std::set<std::pair<int, int>> simple;
        for (const Edge& e : edges_) {
            if (e.from == e.to) continue;
            simple.insert({std::min(e.from, e.to), std::max(e.from, e.to)});
        }
        if (n_ >= 3 && static_cast<int>(simple.size()) > 3 * n_ - 6) return false;
        std::vector<std::pair<int, int>> list(simple.begin(), simple.end());
        int faces = 0;
        return detail::planar_report(n_, list, faces);
    }
};

inline Graph graph_union(const Graph& a, const Graph& b) {
    if (a.vertex_count() != b.vertex_count())
        throw std::invalid_argument("graphs must have the same vertex count");
    Graph result(a.vertex_count());
    for (const Edge& e : a.edges()) result.add_edge(e.from, e.to, e.weight);
    for (const Edge& e : b.edges()) {
        bool seen = false;
        for (int id : result.incident_edge_ids(e.from)) {
            const Edge& r = result.edge(id);
            if ((r.from == e.from && r.to == e.to) || (r.from == e.to && r.to == e.from)) {
                seen = true;
                break;
            }
        }
        if (!seen) result.add_edge(e.from, e.to, e.weight);
    }
    return result;
}

inline Graph graph_intersection(const Graph& a, const Graph& b) {
    if (a.vertex_count() != b.vertex_count())
        throw std::invalid_argument("graphs must have the same vertex count");
    Graph result(a.vertex_count());
    std::vector<char> used(b.edge_count(), 0);
    for (const Edge& e : a.edges()) {
        int found = -1;
        for (int id : b.incident_edge_ids(e.from)) {
            if (used[id]) continue;
            const Edge& o = b.edge(id);
            if ((o.from == e.from && o.to == e.to) || (o.from == e.to && o.to == e.from)) {
                found = id;
                break;
            }
        }
        if (found != -1) {
            used[found] = 1;
            result.add_edge(e.from, e.to, e.weight);
        }
    }
    return result;
}

inline Graph graph_difference(const Graph& a, const Graph& b) {
    if (a.vertex_count() != b.vertex_count())
        throw std::invalid_argument("graphs must have the same vertex count");
    Graph result(a.vertex_count());
    std::vector<char> matched(b.edge_count(), 0);
    for (const Edge& e : a.edges()) {
        int found = -1;
        for (int id : b.incident_edge_ids(e.from)) {
            if (matched[id]) continue;
            const Edge& o = b.edge(id);
            if ((o.from == e.from && o.to == e.to) || (o.from == e.to && o.to == e.from)) {
                found = id;
                break;
            }
        }
        if (found == -1) result.add_edge(e.from, e.to, e.weight);
        else matched[found] = 1;
    }
    return result;
}

class DiGraph {
private:
    int n_ = 0;
    std::vector<Edge> edges_;
    std::vector<std::vector<int>> out_;
    std::vector<std::vector<int>> in_;

    void require_vertex(int v) const {
        if (v < 0 || v >= n_) throw std::out_of_range("vertex out of range");
    }
    void require_edge(int id) const {
        if (id < 0 || id >= static_cast<int>(edges_.size()))
            throw std::out_of_range("edge id out of range");
    }

public:
    explicit DiGraph(int n = 0) : n_(n) {
        if (n < 0) throw std::invalid_argument("negative vertex count");
        out_.resize(n_);
        in_.resize(n_);
    }

    static DiGraph from_edges(int n, const std::vector<std::pair<int, int>>& pairs) {
        DiGraph g(n);
        for (const auto& [u, v] : pairs) g.add_edge(u, v);
        return g;
    }

    int add_vertex() {
        out_.emplace_back();
        in_.emplace_back();
        return n_++;
    }
    int vertex_count() const { return n_; }
    int edge_count() const { return static_cast<int>(edges_.size()); }
    const std::vector<Edge>& edges() const { return edges_; }
    const Edge& edge(int id) const { require_edge(id); return edges_[id]; }
    const std::vector<int>& out_edge_ids(int u) const { require_vertex(u); return out_[u]; }
    const std::vector<int>& in_edge_ids(int u) const { require_vertex(u); return in_[u]; }

    int add_edge(int u, int v, double weight = 1.0) {
        require_vertex(u);
        require_vertex(v);
        if (std::isnan(weight)) throw std::invalid_argument("edge weight is NaN");
        int id = static_cast<int>(edges_.size());
        edges_.push_back({id, u, v, weight});
        out_[u].push_back(id);
        in_[v].push_back(id);
        return id;
    }

    std::vector<int> out_neighbors(int u) const {
        require_vertex(u);
        std::vector<int> result;
        result.reserve(out_[u].size());
        for (int id : out_[u]) result.push_back(edges_[id].to);
        return result;
    }
    std::vector<int> in_neighbors(int u) const {
        require_vertex(u);
        std::vector<int> result;
        result.reserve(in_[u].size());
        for (int id : in_[u]) result.push_back(edges_[id].from);
        return result;
    }
    int out_degree(int u) const { require_vertex(u); return static_cast<int>(out_[u].size()); }
    int in_degree(int u) const { require_vertex(u); return static_cast<int>(in_[u].size()); }

    int edge_multiplicity(int u, int v) const {
        require_vertex(u);
        require_vertex(v);
        int count = 0;
        for (int id : out_[u]) if (edges_[id].to == v) ++count;
        return count;
    }
    bool has_edge(int u, int v) const { return edge_multiplicity(u, v) > 0; }
    std::optional<int> find_edge(int u, int v) const {
        require_vertex(u);
        require_vertex(v);
        for (int id : out_[u]) if (edges_[id].to == v) return id;
        return std::nullopt;
    }

    ShortestPaths dijkstra(int s) const {
        require_vertex(s);
        for (const Edge& e : edges_)
            if (e.weight < 0) throw std::invalid_argument("Dijkstra requires nonnegative weights");
        ShortestPaths out;
        out.distance.assign(n_, infinity());
        out.parent.assign(n_, -1);
        out.distance[s] = 0.0;
        using Item = std::pair<double, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        pq.push({0.0, s});
        while (!pq.empty()) {
            auto [du, u] = pq.top();
            pq.pop();
            if (du > out.distance[u]) continue;
            for (int id : out_[u]) {
                const Edge& e = edges_[id];
                double nd = du + e.weight;
                if (nd < out.distance[e.to]) {
                    out.distance[e.to] = nd;
                    out.parent[e.to] = u;
                    pq.push({nd, e.to});
                }
            }
        }
        return out;
    }

    std::vector<int> dijkstra_path(int s, int t) const {
        ShortestPaths sp = dijkstra(s);
        require_vertex(t);
        if (!std::isfinite(sp.distance[t])) return {};
        std::vector<int> path;
        for (int v = t;; v = sp.parent[v]) {
            path.push_back(v);
            if (v == s) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    ShortestPaths bellman_ford(int s) const {
        require_vertex(s);
        ShortestPaths out;
        out.distance.assign(n_, infinity());
        out.parent.assign(n_, -1);
        out.distance[s] = 0.0;
        for (int it = 0; it < n_ - 1; ++it) {
            std::vector<double> before = out.distance;
            for (const Edge& e : edges_) {
                if (!std::isfinite(out.distance[e.from])) continue;
                double nd = out.distance[e.from] + e.weight;
                if (nd < out.distance[e.to]) {
                    out.distance[e.to] = nd;
                    out.parent[e.to] = e.from;
                }
            }
            if (out.distance == before) break;
        }
        for (const Edge& e : edges_) {
            if (std::isfinite(out.distance[e.from]) &&
                out.distance[e.to] > out.distance[e.from] + e.weight) {
                out.has_negative_cycle = true;
                break;
            }
        }
        return out;
    }

    std::vector<std::vector<double>> floyd_warshall() const {
        std::vector<std::vector<double>> d(n_, std::vector<double>(n_, infinity()));
        for (int i = 0; i < n_; ++i) d[i][i] = 0.0;
        for (const Edge& e : edges_)
            if (e.weight < d[e.from][e.to]) d[e.from][e.to] = e.weight;
        for (int k = 0; k < n_; ++k)
            for (int i = 0; i < n_; ++i) {
                if (!std::isfinite(d[i][k])) continue;
                for (int j = 0; j < n_; ++j) {
                    if (!std::isfinite(d[k][j])) continue;
                    double nd = d[i][k] + d[k][j];
                    if (nd < d[i][j]) d[i][j] = nd;
                }
            }
        return d;
    }

    std::vector<std::vector<double>> johnson() const {
        std::vector<double> h(n_, 0.0);
        for (int it = 0; it < n_ - 1; ++it) {
            bool changed = false;
            for (const Edge& e : edges_) {
                if (h[e.from] + e.weight < h[e.to]) {
                    h[e.to] = h[e.from] + e.weight;
                    changed = true;
                }
            }
            if (!changed) break;
        }
        for (const Edge& e : edges_)
            if (h[e.from] + e.weight < h[e.to])
                throw std::domain_error("negative cycle");
        std::vector<std::vector<double>> result(n_, std::vector<double>(n_, infinity()));
        using Item = std::pair<double, int>;
        for (int s = 0; s < n_; ++s) {
            std::vector<double> dist(n_, infinity());
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
            dist[s] = 0.0;
            pq.push({0.0, s});
            while (!pq.empty()) {
                auto [du, u] = pq.top();
                pq.pop();
                if (du > dist[u]) continue;
                for (int id : out_[u]) {
                    const Edge& e = edges_[id];
                    double rw = e.weight + h[u] - h[e.to];
                    if (rw < 0 && rw > -1e-12) rw = 0;
                    double nd = du + rw;
                    if (nd < dist[e.to]) {
                        dist[e.to] = nd;
                        pq.push({nd, e.to});
                    }
                }
            }
            for (int v = 0; v < n_; ++v)
                if (std::isfinite(dist[v])) result[s][v] = dist[v] - h[s] + h[v];
        }
        return result;
    }

    std::vector<int> bfs_order(int s) const {
        require_vertex(s);
        std::vector<int> result;
        std::vector<char> seen(n_, 0);
        std::queue<int> q;
        seen[s] = 1;
        q.push(s);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            result.push_back(u);
            for (int id : out_[u]) {
                int v = edges_[id].to;
                if (!seen[v]) {
                    seen[v] = 1;
                    q.push(v);
                }
            }
        }
        return result;
    }

    std::vector<int> dfs_order(int s) const {
        require_vertex(s);
        std::vector<int> result;
        std::vector<char> seen(n_, 0);
        std::vector<int> st{s};
        seen[s] = 1;
        while (!st.empty()) {
            int u = st.back();
            st.pop_back();
            result.push_back(u);
            for (auto it = out_[u].rbegin(); it != out_[u].rend(); ++it) {
                int v = edges_[*it].to;
                if (!seen[v]) {
                    seen[v] = 1;
                    st.push_back(v);
                }
            }
        }
        return result;
    }

    std::vector<int> bfs_distances(int s) const {
        require_vertex(s);
        std::vector<int> dist(n_, -1);
        std::queue<int> q;
        dist[s] = 0;
        q.push(s);
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (int id : out_[u]) {
                int v = edges_[id].to;
                if (dist[v] == -1) {
                    dist[v] = dist[u] + 1;
                    q.push(v);
                }
            }
        }
        return dist;
    }

    std::vector<int> bfs_path(int s, int t) const {
        require_vertex(s);
        require_vertex(t);
        std::vector<int> parent(n_, -1);
        std::queue<int> q;
        parent[s] = s;
        q.push(s);
        while (!q.empty() && parent[t] == -1) {
            int u = q.front();
            q.pop();
            for (int id : out_[u]) {
                int v = edges_[id].to;
                if (parent[v] == -1) {
                    parent[v] = u;
                    q.push(v);
                }
            }
        }
        if (parent[t] == -1) return {};
        std::vector<int> path;
        for (int v = t;; v = parent[v]) {
            path.push_back(v);
            if (v == s) break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    std::vector<std::vector<int>> strongly_connected_components() const {
        std::vector<int> dfn(n_, -1), low(n_, 0), next(n_, 0), comp(n_, -1);
        std::vector<char> on_stack(n_, 0);
        std::vector<int> tarjan_stack, dfs_stack;
        std::vector<std::vector<int>> components;
        int timer = 0;
        for (int start = 0; start < n_; ++start) {
            if (dfn[start] != -1) continue;
            dfn[start] = low[start] = timer++;
            tarjan_stack.push_back(start);
            on_stack[start] = 1;
            dfs_stack.push_back(start);
            while (!dfs_stack.empty()) {
                int u = dfs_stack.back();
                if (next[u] < static_cast<int>(out_[u].size())) {
                    int v = edges_[out_[u][next[u]++]].to;
                    if (dfn[v] == -1) {
                        dfn[v] = low[v] = timer++;
                        tarjan_stack.push_back(v);
                        on_stack[v] = 1;
                        dfs_stack.push_back(v);
                    } else if (on_stack[v]) {
                        low[u] = std::min(low[u], dfn[v]);
                    }
                } else {
                    dfs_stack.pop_back();
                    if (low[u] == dfn[u]) {
                        std::vector<int> component;
                        while (true) {
                            int w = tarjan_stack.back();
                            tarjan_stack.pop_back();
                            on_stack[w] = 0;
                            comp[w] = static_cast<int>(components.size());
                            component.push_back(w);
                            if (w == u) break;
                        }
                        std::sort(component.begin(), component.end());
                        components.push_back(std::move(component));
                    }
                    if (!dfs_stack.empty()) {
                        int p = dfs_stack.back();
                        low[p] = std::min(low[p], low[u]);
                    }
                }
            }
        }
        return components;
    }

    std::vector<int> topological_sort() const {
        std::vector<int> indeg(n_, 0);
        for (const Edge& e : edges_) ++indeg[e.to];
        std::priority_queue<int, std::vector<int>, std::greater<int>> pq;
        for (int v = 0; v < n_; ++v)
            if (indeg[v] == 0) pq.push(v);
        std::vector<int> result;
        while (!pq.empty()) {
            int u = pq.top();
            pq.pop();
            result.push_back(u);
            for (int id : out_[u])
                if (--indeg[edges_[id].to] == 0) pq.push(edges_[id].to);
        }
        if (static_cast<int>(result.size()) != n_) return {};
        return result;
    }
};

class FlowNetwork {
private:
    struct FlowArc {
        int from;
        int to;
        long long capacity;
    };
    int n_ = 0;
    std::vector<FlowArc> arcs_;

    void require_vertex(int v) const {
        if (v < 0 || v >= n_) throw std::out_of_range("vertex out of range");
    }

    struct ResidualEdge {
        int to;
        int rev;
        long long cap;
    };

    static std::vector<std::vector<ResidualEdge>> build_residual(
        int n, const std::vector<FlowArc>& arcs) {
        std::vector<std::vector<ResidualEdge>> g(n);
        for (const FlowArc& a : arcs) {
            if (a.from == a.to) continue;
            int ri = static_cast<int>(g[a.to].size());
            int rj = static_cast<int>(g[a.from].size());
            g[a.from].push_back({a.to, ri, a.capacity});
            g[a.to].push_back({a.from, rj, 0});
        }
        return g;
    }

    static long long run_ford_fulkerson(std::vector<std::vector<ResidualEdge>>& g,
                                        int s, int t) {
        const long long inf_cap = std::numeric_limits<long long>::max() / 4;
        long long flow = 0;
        while (true) {
            std::vector<char> seen(g.size(), 0);
            std::function<long long(int, long long)> dfs = [&](int u, long long pushed) -> long long {
                if (u == t) return pushed;
                seen[u] = 1;
                for (ResidualEdge& e : g[u]) {
                    if (e.cap <= 0 || seen[e.to]) continue;
                    long long got = dfs(e.to, std::min(pushed, e.cap));
                    if (got > 0) {
                        e.cap -= got;
                        g[e.to][e.rev].cap += got;
                        return got;
                    }
                }
                return 0LL;
            };
            long long pushed = dfs(s, inf_cap);
            if (pushed == 0) break;
            flow += pushed;
        }
        return flow;
    }

    static long long run_dinic(std::vector<std::vector<ResidualEdge>>& g, int s, int t) {
        int n = static_cast<int>(g.size());
        const long long inf_cap = std::numeric_limits<long long>::max() / 4;
        long long flow = 0;
        while (true) {
            std::vector<int> level(n, -1);
            std::queue<int> q;
            level[s] = 0;
            q.push(s);
            while (!q.empty()) {
                int u = q.front();
                q.pop();
                for (const ResidualEdge& e : g[u])
                    if (e.cap > 0 && level[e.to] == -1) {
                        level[e.to] = level[u] + 1;
                        q.push(e.to);
                    }
            }
            if (level[t] == -1) break;
            std::vector<int> ptr(n, 0);
            std::function<long long(int, long long)> dfs = [&](int u, long long pushed) -> long long {
                if (u == t || pushed == 0) return pushed;
                for (int& cid = ptr[u]; cid < static_cast<int>(g[u].size()); ++cid) {
                    ResidualEdge& e = g[u][cid];
                    if (e.cap <= 0 || level[e.to] != level[u] + 1) continue;
                    long long got = dfs(e.to, std::min(pushed, e.cap));
                    if (got > 0) {
                        e.cap -= got;
                        g[e.to][e.rev].cap += got;
                        return got;
                    }
                }
                return 0LL;
            };
            while (long long pushed = dfs(s, inf_cap)) flow += pushed;
        }
        return flow;
    }

public:
    explicit FlowNetwork(int n = 0) : n_(n) {
        if (n < 0) throw std::invalid_argument("negative vertex count");
    }
    int add_vertex() { return n_++; }
    int vertex_count() const { return n_; }
    int edge_count() const { return static_cast<int>(arcs_.size()); }
    long long capacity(int id) const {
        if (id < 0 || id >= static_cast<int>(arcs_.size()))
            throw std::out_of_range("arc id out of range");
        return arcs_[id].capacity;
    }
    std::pair<int, int> endpoints(int id) const {
        if (id < 0 || id >= static_cast<int>(arcs_.size()))
            throw std::out_of_range("arc id out of range");
        return {arcs_[id].from, arcs_[id].to};
    }
    int add_edge(int u, int v, long long cap) {
        require_vertex(u);
        require_vertex(v);
        if (cap < 0) throw std::invalid_argument("negative capacity");
        int id = static_cast<int>(arcs_.size());
        arcs_.push_back({u, v, cap});
        return id;
    }

    long long max_flow_ford_fulkerson(int s, int t) const {
        require_vertex(s);
        require_vertex(t);
        if (s == t) throw std::invalid_argument("source equals sink");
        auto residual = build_residual(n_, arcs_);
        return run_ford_fulkerson(residual, s, t);
    }

    long long max_flow_dinic(int s, int t) const {
        require_vertex(s);
        require_vertex(t);
        if (s == t) throw std::invalid_argument("source equals sink");
        auto residual = build_residual(n_, arcs_);
        return run_dinic(residual, s, t);
    }

    long long max_flow(int s, int t) const { return max_flow_dinic(s, t); }

    long long multi_source_sink_max_flow(const std::vector<int>& sources,
                                         const std::vector<int>& sinks) const {
        if (sources.empty() || sinks.empty()) return 0;
        std::vector<char> is_source(n_, 0);
        for (int s : sources) {
            require_vertex(s);
            if (is_source[s]) throw std::invalid_argument("duplicate source");
            is_source[s] = 1;
        }
        for (int t : sinks) {
            require_vertex(t);
            if (is_source[t]) throw std::invalid_argument("source and sink sets overlap");
        }
        const long long inf_cap = std::numeric_limits<long long>::max() / 8;
        std::vector<FlowArc> extended = arcs_;
        int super_source = n_, super_sink = n_ + 1;
        for (int s : sources) extended.push_back({super_source, s, inf_cap});
        for (int t : sinks) extended.push_back({t, super_sink, inf_cap});
        auto residual = build_residual(n_ + 2, extended);
        return run_dinic(residual, super_source, super_sink);
    }
};

inline std::optional<DiGraph> Graph::strong_orientation() const {
    if (n_ == 0) return DiGraph(0);
    if (!is_connected() || !bridges().empty()) return std::nullopt;
    DiGraph result(n_);
    std::vector<int> dfn(n_, -1);
    std::vector<char> oriented(edges_.size(), 0);
    int timer = 0;
    for (int root = 0; root < n_; ++root) {
        if (dfn[root] != -1) continue;
        std::vector<int> iter(n_, 0), st;
        dfn[root] = timer++;
        st.push_back(root);
        while (!st.empty()) {
            int u = st.back();
            if (iter[u] >= static_cast<int>(adj_[u].size())) {
                st.pop_back();
                continue;
            }
            int id = adj_[u][iter[u]++];
            if (oriented[id]) continue;
            oriented[id] = 1;
            const Edge& e = edges_[id];
            int v = other_end(id, u);
            if (e.from == e.to) {
                result.add_edge(u, v, e.weight);
            } else if (dfn[v] == -1) {
                dfn[v] = timer++;
                result.add_edge(u, v, e.weight);
                st.push_back(v);
            } else if (dfn[v] < dfn[u]) {
                result.add_edge(u, v, e.weight);
            } else {
                result.add_edge(v, u, e.weight);
            }
        }
    }
    return result;
}

} // namespace graphlib
