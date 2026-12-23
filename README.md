# GraphLibrary.h 图算法库

《图论与算法》课程期末项目：C++17 **header-only** 图算法库，覆盖课本正文主要算法（含第 8 章近似算法）。

- 唯一库文件：`GraphLibrary.h`，全部在 `namespace graphlib` 内，只需 `#include "GraphLibrary.h"`，无第三方依赖、无 `main`、无控制台输入输出。
- `tests/`：自带测试 `test_graph_library.cpp`（22 组断言，含小规模暴力对拍）和三种一键脚本；编译产物默认写入 `tests/.build/`。
- 顶点、边 ID 均为 **0-based**；`Graph`/`DiGraph` 边权为 `double`，`FlowNetwork` 容量与流值为 `long long`。

## 1. 如何运行测试

环境要求：**g++（Windows 用 MinGW-w64）或 clang++，支持 C++17**；不要用 MSVC `cl`（内部用到 `__builtin_ctz`）。Python 3 仅脚本需要，库本身不依赖 Python。实测环境：MinGW g++ 15.2.0 + Python 3.11.7。

在仓库根目录执行（路径含空格请加引号）：

```bash
# 方式一：任意平台，推荐
python tests/run_tests.py

# 方式二：Git Bash / Linux / macOS
bash tests/run_tests.sh

# 方式三：Windows cmd.exe
tests\run_tests.bat
```

也可不用 Python，手动编译运行：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -I. tests/test_graph_library.cpp -o tests/graph_library_tests_manual.exe
./tests/graph_library_tests_manual.exe
```

**判读结果**：

- 通过：退出码 `0`，测试末尾打印 `SUMMARY: total=22 passed=22 failed=0`，脚本打印 `[OK] All tests passed.`。
- 退出码 `1`：编译失败 / 测试失败 / 超时；退出码 `2`：找不到编译器或 Python 环境。
- 测试输出为纯 ASCII，每组一行 `[PASS] 组名` 或 `[FAIL] 组名 -> 失败详情`。

`run_tests.py` 可选参数（`.sh` / `.bat` 会原样转发）：

| 参数 | 含义 |
|---|---|
| `--compiler <名称或路径>` | 指定编译器；默认依次尝试 `CXX` 环境变量、`g++`、`clang++` |
| `--timeout <秒>` | 编译与运行各自的超时，默认 `180` |
| `--ndebug` | 加 `-DNDEBUG` 再跑一遍（测试用自定义 `CHECK` 宏，不受 `assert` 关闭影响） |
| `--build-dir <目录>` | 构建产物目录，默认 `tests/.build/` |

## 2. 实现了什么

### `class Graph`（无向图，允许重边与自环，除个别算法显式拒绝）

| 类别 | 公开方法 |
|---|---|
| 建图与查询 | `Graph(n)`、`from_edges(n, pairs)`、`add_vertex()`、`add_edge(u,v,weight=1.0)`（返回边 ID）、`vertex_count()`、`edge_count()`、`edges()`、`edge(id)`、`incident_edge_ids(u)`、`neighbors(u)`、`degree(u)`（自环计 2）、`edge_multiplicity(u,v)`、`find_edge(u,v)`、`has_edge(u,v)` |
| 子图与补图 | `vertex_induced_subgraph(vs)`、`edge_induced_subgraph(es)`（均返回紧凑重编号的新图）、`complement()` |
| 遍历与连通 | `bfs_order(s)`、`bfs_distances(s)`、`bfs_path(s,t)`、`dfs_order(s)`、`connected_components()`、`is_connected()`、`articulation_points()`、`bridges()`（返回边 ID）、`biconnected_components()`、`bipartition()`、`is_bipartite()`、`is_tree()` |
| 欧拉与定向 | `euler_trail()` / `euler_trail_hierholzer()`（Hierholzer，两者等价）、`strong_orientation()`（返回 `std::optional<DiGraph>`，不连通或有桥返回 `nullopt`） |
| 最短路 | `dijkstra(s)`、`dijkstra_path(s,t)`、`bellman_ford(s)`、`floyd_warshall()`、`johnson()` |
| 最小生成树 | `prim()`、`kruskal()`（不连通时给生成森林，`connected=false`） |
| 匹配与覆盖 | `maximum_matching()` / `blossom_matching()`（一般图 Blossom）、`hungarian_matching(left,right)`（无权二分最大匹配）、`hopcroft_karp_matching(left,right)`、`maximum_bipartite_matching(left,right,use_hopcroft_karp=true)`、`maximal_matching()`（返回边 ID）、`minimum_edge_cover()` |
| 第 8 章近似 | `edge_dominating_set_approx()`（返回边 ID）、`maximum_independent_set_approx()`、`minimum_vertex_cover_approx()`（2-近似）、`minimum_dominating_set_approx()`（后三者返回顶点 ID） |
| 邮递员与 TSP | `chinese_postman()`（精确最优）、`tsp_nearest_neighbor(start=0)`、`tsp_christofides()`（度量权下 1.5-近似） |
| 染色 | `bipartite_edge_coloring()` / `dcec_edge_coloring()`（二分图精确 Δ 色）、`misra_gries_edge_coloring()`（≤Δ+1 色）、`edge_coloring()`（按是否二分自动分派）、`greedy_vertex_coloring()` |
| 平面性 | `is_planar()`（DMP，只返回 `bool`，支持不连通图、自环、重边） |

### `class DiGraph`（有向图）

- 建图/查询与 `Graph` 对应：`DiGraph(n)`、`from_edges`、`add_edge(u,v,weight)` 加弧 `u→v`，另有 `out_edge_ids` / `in_edge_ids` / `out_neighbors` / `in_neighbors` / `out_degree` / `in_degree`。
- `dijkstra`、`dijkstra_path`、`bellman_ford`、`floyd_warshall`、`johnson`、`bfs_order`、`bfs_distances`、`bfs_path`、`dfs_order`：与 `Graph` 同名同口径，但只沿出弧方向。
- `strongly_connected_components()`（Tarjan SCC）、`topological_sort()`（Kahn 最小堆，字典序最小拓扑序，有环返回 `{}`）。

### `class FlowNetwork`（非负整数容量有向网络）

- `FlowNetwork(n)`、`add_edge(u,v,cap)`（`cap < 0` 抛异常）、`capacity(id)`、`endpoints(id)`。
- `max_flow_ford_fulkerson(s,t)`、`max_flow_dinic(s,t)`、`max_flow(s,t)`（默认 Dinic）、`multi_source_sink_max_flow(sources,sinks)`（内部加超源超汇）。
- **只返回最大流值 `long long`**，不返回逐弧流量或最小割顶点集；自环弧忽略，平行弧/反向弧独立建模。

### 自由函数（`namespace graphlib`）

`graph_union(a,b)`、`graph_intersection(a,b)`、`graph_difference(a,b)`：要求两图顶点数相同，返回新图、保留 `a` 的顶点编号；交/差为一对一多重集语义，`graph_difference(g, e_prime)` 可表示课本删边 `G − E'`（`e_prime` 为同顶点数、只含待删边的辅助图）。

## 3. 调用示例

保存为 `example.cpp`（与 `GraphLibrary.h` 同目录，或用 `-I` 指向该目录）：

```cpp
#include "GraphLibrary.h"
#include <iostream>
#include <vector>

int main() {
    using namespace graphlib;

    Graph g(5);
    g.add_edge(0, 1, 4.0);
    g.add_edge(1, 2, 2.0);
    g.add_edge(0, 2, 5.0);
    g.add_edge(2, 3, 1.0);
    g.add_edge(3, 4, 3.0);

    ShortestPaths sp = g.dijkstra(0);
    std::vector<int> path = g.dijkstra_path(0, 4);  // {0, 2, 3, 4}
    MstResult mst = g.kruskal();

    Graph bip = Graph::from_edges(6, {{0, 3}, {0, 4}, {1, 4}, {2, 5}});
    MatchingResult bm = bip.hungarian_matching({0, 1, 2}, {3, 4, 5});

    FlowNetwork net(4);
    net.add_edge(0, 1, 3);
    net.add_edge(0, 2, 2);
    net.add_edge(1, 3, 2);
    net.add_edge(2, 3, 3);
    long long mf = net.max_flow(0, 3);  // 4

    DiGraph dg = DiGraph::from_edges(4, {{0, 1}, {1, 2}, {2, 0}, {2, 3}});
    std::vector<std::vector<int>> scc = dg.strongly_connected_components();
    std::vector<int> topo = DiGraph::from_edges(3, {{0, 1}, {1, 2}}).topological_sort();

    std::cout << "dist(0->4)=" << sp.distance[4]
              << " path_size=" << path.size()
              << " mst_weight=" << mst.weight
              << " bip_match_size=" << bm.size()
              << " max_flow=" << mf
              << " scc_count=" << scc.size()
              << " topo_size=" << topo.size() << "\n";
    return 0;
}
```

```bash
g++ -std=c++17 -O2 -I. example.cpp -o example.exe && ./example.exe
# 预期输出：dist(0->4)=9 path_size=4 mst_weight=10 bip_match_size=3 max_flow=4 scc_count=2 topo_size=3
```

## 4. 写测试用例前必读的约定

返回结构体（均在 `graphlib` 下）：

```cpp
struct Edge           { int id, from, to; double weight; };
struct MatchingResult { std::vector<int> edge_ids, mate; int size() const; bool empty() const; };
struct Trail          { std::vector<int> vertices, edge_ids; bool empty() const; };
struct ShortestPaths  { std::vector<double> distance; std::vector<int> parent; bool has_negative_cycle; };
struct MstResult      { double weight; std::vector<int> edge_ids; bool connected; };
struct CycleResult    { std::vector<int> vertices; double weight; bool found; };
struct PostmanResult  { std::vector<int> vertices, edge_ids; double weight; bool found; };
// 辅助：infinity()、negative_infinity()、almost_equal(a,b,eps=1e-9)（浮点比较请用它，处理 inf）
```

1. **编号与存储**：顶点 `0..n-1`，`add_edge` 按顺序分配并返回边 ID，原图边不会被删除或重排；导出子图/补图/并交差都返回新图。`const` 方法（含最短路、最大流、邮递员、TSP）不修改原对象，可重复调用。
2. **异常**：下标越界抛 `std::out_of_range`；非法输入抛 `std::invalid_argument`（如 NaN 权、Dijkstra/邮递员/TSP 遇负权边、二分匹配左右部各自重复或相交、边染色非简单图、`minimum_edge_cover` 有孤立点、最大流 `s==t`、补图含自环或重边）；`johnson()` 在全图任意位置有负环时抛 `std::domain_error("negative cycle")`。
3. **距离**：`bfs_distances` 不可达为 `-1`；加权最短路的 `distance` / 矩阵不可达为 `+inf`，`d[i][i]=0`。`bellman_ford(s).has_negative_cycle` 只反映**从 `s` 可达**的负环。
4. **颜色全部 0-based**（课本为 1-based）：边染色返回长度 `m`、下标为边 ID 的数组，二分 DCEC 在 `m>0` 时恰用 `0..Δ-1`，Misra–Gries 色号 `< Δ+1`；`greedy_vertex_coloring` 返回长度 `n` 的顶点颜色数组，色号 `< Δ+1`。断言合法性/色数即可，不要断言具体边的色号。
5. **匹配类返回值**：`MatchingResult.edge_ids` 是边 ID（已排序），`mate[v]` 是配偶顶点（未匹配 `-1`）。`minimum_edge_cover` 只看 `edge_ids`（大小 `n-ν`），其 `mate` 仅是初始最大匹配、不含补边。`hungarian_matching` 等二分匹配必须显式传 `left`/`right` 顶点列表，不会自动二划分。
6. **欧拉迹**：`Trail` 满足 `vertices.size() == edge_ids.size() + 1`。`euler_trail` 允许额外孤立顶点；`m==0` 且 `n>=1` 返回 `vertices={0}`；无解返回空 `Trail`（不抛异常）。
7. **中国邮递员**：要求全图连通（含无孤立点），否则（及 `n==0`、无边）返回 `found=false`；成功时闭回路从顶点 0 出发回到 0，`edge_ids` 可重复（重走重复计权），`weight` 为实际行走总权且为最优值。
8. **TSP**：`n<3` 直接 `found=false`；底层图非完全图（含 `+inf` 边）`found=false`；`CycleResult.vertices` 是长度 `n` 的排列、**不重复起点**，`weight` **已含回到起点的闭合边**。NN 无近似比保证，Christofides 的 1.5 近似比仅在度量权下成立。
9. **SCC 与拓扑**：`strongly_connected_components()` 内层升序、**外层顺序不固定**，请按集合比较；`topological_sort()` 返回字典序最小拓扑序，有环或自环返回空向量。
10. **图运算**：并/交/差要求两图 `n` 相同，否则抛 `invalid_argument`；`graph_union` 保留 `a` 全部边，只补 `b` 中结果里尚无同端点对的边；交/差按无序端点对做一对一抵消，不比较权重。

---

## 5. 方法输入输出一览

参数 `n` 为顶点数，`u/v/s/t` 为顶点编号（`0..n-1`），`id` 为边 ID，`weight` 为 `double`。下表方法名省略类前缀，异常统一见第 4 节。

### 5.1 `Graph`（无向图）

**构造与存储**

| 方法 | 输入 | 输出 |
|---|---|---|
| `Graph(n = 0)` | 顶点数 `n` | `n` 个孤立顶点的图对象 |
| `from_edges(n, pairs)` | `pairs`：`vector<pair<int,int>>` 无序边端点 | 建好的 `Graph`（边权全 `1.0`） |
| `add_vertex()` | 无 | 新顶点编号 `int` |
| `vertex_count()` / `edge_count()` | 无 | 顶点数 / 边数 `int` |
| `edges()` | 无 | `const vector<Edge>&`，下标即边 ID |
| `edge(id)` | 边 ID | `const Edge&`（`id/from/to/weight`） |
| `incident_edge_ids(u)` | 顶点 `u` | `const vector<int>&`：关联边 ID（自环只出现一次） |
| `add_edge(u, v, weight = 1.0)` | 两端点与边权 | 新边 ID `int` |
| `neighbors(u)` | 顶点 `u` | `vector<int>` 邻居（重边重复、自环给 `u` 一次） |
| `degree(u)` | 顶点 `u` | 度数 `int`（自环计 2） |
| `edge_multiplicity(u, v)` | 两顶点 | 无序端点对的重边条数 `int` |
| `find_edge(u, v)` | 两顶点 | `optional<int>`：一条边的 ID，无则 `nullopt` |
| `has_edge(u, v)` | 两顶点 | `bool` |

**子图与补图**

| 方法 | 输入 | 输出 |
|---|---|---|
| `vertex_induced_subgraph(vertices)` | 顶点 ID 列表 | 点导出子图 `Graph`（顶点排序去重后紧凑重编号为 `0..k-1`） |
| `edge_induced_subgraph(edge_ids)` | 边 ID 列表 | 边导出子图 `Graph`（只含这些边的端点，紧凑重编号） |
| `complement()` | 无（要求简单图） | 补图 `Graph`，新边权 `1.0` |

**遍历、连通与二分**

| 方法 | 输入 | 输出 |
|---|---|---|
| `bfs_order(s)` / `dfs_order(s)` | 起点 `s` | `vector<int>`：从 `s` 可达顶点的 BFS / DFS 访问顺序 |
| `bfs_distances(s)` | 起点 `s` | `vector<int>` 长度 `n`：最少边数，不可达 `-1` |
| `bfs_path(s, t)` | 起点、终点 | `vector<int>` 路径顶点；不可达 `{}`，`s==t` 为 `{s}` |
| `connected_components()` | 无 | `vector<vector<int>>`：各连通分支顶点列表（内层升序） |
| `is_connected()` | 无 | `bool`（`n==0` 为 `false`） |
| `articulation_points()` | 无 | `vector<int>` 割点顶点 ID（升序） |
| `bridges()` | 无 | `vector<int>` 桥的边 ID（升序） |
| `biconnected_components()` | 无 | `vector<vector<int>>` 点双连通块顶点列表（孤立点成单点块） |
| `bipartition()` | 无 | `vector<int>` 长度 `n` 的 `0/1` 二划分；非二分或含自环返回全 `-1` |
| `is_bipartite()` | 无 | `bool` |
| `is_tree()` | 无 | `bool`（`n>0 && m==n-1 && 连通`） |

**欧拉迹与强连通定向**

| 方法 | 输入 | 输出 |
|---|---|---|
| `euler_trail()` / `euler_trail_hierholzer()` | 无 | `Trail`：欧拉迹（顶点序列 + 边 ID 序列）；无解返回空 `Trail`，规则见第 4 节第 6 条 |
| `strong_orientation()` | 无 | `optional<DiGraph>`：强连通定向后的有向图；不连通或有桥返回 `nullopt` |

**最短路与最小生成树**

| 方法 | 输入 | 输出 |
|---|---|---|
| `dijkstra(s)` | 源点 `s`（全图不得有负权边） | `ShortestPaths`：`distance`（不可达 `+inf`）、`parent` |
| `dijkstra_path(s, t)` | 源点、终点 | `vector<int>` 最短路径顶点；不可达 `{}` |
| `bellman_ford(s)` | 源点 `s` | `ShortestPaths`：另含 `has_negative_cycle`（仅看 `s` 可达负环） |
| `floyd_warshall()` | 无 | `vector<vector<double>>`：`n×n` 全源最短路矩阵 |
| `johnson()` | 无 | 同上；全图任意负环抛 `domain_error` |
| `prim()` / `kruskal()` | 无 | `MstResult`：`weight` 总权、`edge_ids` 树/森林边 ID、`connected` 是否连通成树 |

**匹配、覆盖与第 8 章近似**

| 方法 | 输入 | 输出 |
|---|---|---|
| `maximum_matching()` / `blossom_matching()` | 无 | `MatchingResult`：一般图最大匹配（`edge_ids` 边 ID + `mate` 配偶表） |
| `maximum_bipartite_matching(left, right, use_hopcroft_karp = true)` | 左右部顶点 ID 列表；`false` 走简单 DFS 增广 | `MatchingResult`：二分图最大匹配 |
| `hungarian_matching(left, right)` | 左右部顶点 ID 列表 | 同上（无权匈牙利算法，非带权分配） |
| `hopcroft_karp_matching(left, right)` | 左右部顶点 ID 列表 | 同上（Hopcroft–Karp） |
| `maximal_matching()` | 无 | `vector<int>`：极大匹配的边 ID |
| `minimum_edge_cover()` | 无（要求无孤立点） | `MatchingResult`：`edge_ids` 为最小边覆盖（大小 `n-ν`），`mate` 仅为初始最大匹配 |
| `edge_dominating_set_approx()` | 无 | `vector<int>`：边支配集的边 ID（2-近似） |
| `maximum_independent_set_approx()` | 无 | `vector<int>`：独立集顶点 ID（升序） |
| `minimum_vertex_cover_approx()` | 无 | `vector<int>`：点覆盖顶点 ID（2-近似，非精确最优） |
| `minimum_dominating_set_approx()` | 无 | `vector<int>`：支配集顶点 ID（升序） |

**中国邮递员与 TSP**

| 方法 | 输入 | 输出 |
|---|---|---|
| `chinese_postman()` | 无（要求全图连通、非负权） | `PostmanResult`：从 0 出发回到 0 的最优闭邮路，`edge_ids` 可重复，`weight` 为总权；无解 `found=false` |
| `tsp_nearest_neighbor(start = 0)` | 起点 `start`（要求完全图、非负权） | `CycleResult`：长度 `n` 的顶点排列（不重复起点）+ 含闭合边的 `weight`；`n<3` 或非完全图 `found=false` |
| `tsp_christofides()` | 无（同上） | `CycleResult`，口径同上；度量权下 ≤1.5 倍最优 |

**染色与平面性**

| 方法 | 输入 | 输出 |
|---|---|---|
| `bipartite_edge_coloring()` / `dcec_edge_coloring()` | 无（要求二分简单图） | `vector<int>` 长度 `m`：每条的边颜色，`m>0` 时恰用 `0..Δ-1` |
| `misra_gries_edge_coloring()` | 无（要求简单图） | `vector<int>` 长度 `m`：边颜色，色号 `< Δ+1` |
| `edge_coloring()` | 无（要求简单图） | 同上，按是否二分自动选 DCEC 或 Misra–Gries |
| `greedy_vertex_coloring()` | 无（允许重边，禁自环） | `vector<int>` 长度 `n`：顶点颜色，色号 `< Δ+1` |
| `is_planar()` | 无 | `bool`：是否可平面嵌入（不输出嵌入） |

### 5.2 `DiGraph`（有向图）

| 方法 | 输入 | 输出 |
|---|---|---|
| `DiGraph(n = 0)` / `from_edges(n, pairs)` | `pairs` 中 `(u,v)` 表示弧 `u→v` | 有向图对象 |
| `add_vertex()` / `vertex_count()` / `edge_count()` | 同 `Graph` | 同 `Graph` |
| `edges()` / `edge(id)` | 同 `Graph` | 同 `Graph` |
| `out_edge_ids(u)` / `in_edge_ids(u)` | 顶点 `u` | `const vector<int>&`：出弧 / 入弧的边 ID |
| `add_edge(u, v, weight = 1.0)` | 弧 `u→v` 与权 | 新弧 ID `int` |
| `out_neighbors(u)` / `in_neighbors(u)` | 顶点 `u` | `vector<int>` 出邻点 / 入邻点 |
| `out_degree(u)` / `in_degree(u)` | 顶点 `u` | 出度 / 入度 `int`（自环各计 1） |
| `edge_multiplicity(u, v)` | 两顶点 | 弧 `u→v` 的重数（不含 `v→u`） |
| `has_edge(u, v)` / `find_edge(u, v)` | 两顶点 | 是否有弧 `u→v` / 其边 ID（`optional<int>`） |
| `dijkstra(s)` / `dijkstra_path(s,t)` / `bellman_ford(s)` / `floyd_warshall()` / `johnson()` | 同 `Graph` | 同 `Graph`，但只沿出弧方向计算 |
| `bfs_order(s)` / `dfs_order(s)` / `bfs_distances(s)` / `bfs_path(s,t)` | 同 `Graph` | 同 `Graph`，但只沿出弧方向遍历 |
| `strongly_connected_components()` | 无 | `vector<vector<int>>`：各 SCC 顶点列表（内层升序，外层顺序不固定） |
| `topological_sort()` | 无 | `vector<int>`：字典序最小拓扑序；有环或自环返回 `{}` |

### 5.3 `FlowNetwork`（整数容量网络）

| 方法 | 输入 | 输出 |
|---|---|---|
| `FlowNetwork(n = 0)` | 顶点数 `n` | 空网络对象 |
| `add_vertex()` / `vertex_count()` / `edge_count()` | 无 | 新顶点编号 / 顶点数 / 弧数 |
| `add_edge(u, v, cap)` | 弧 `u→v`，`long long cap >= 0` | 新弧 ID `int` |
| `capacity(id)` / `endpoints(id)` | 弧 ID | 容量 `long long` / `pair<int,int>` 端点 |
| `max_flow_ford_fulkerson(s, t)` | 源点、汇点（`s != t`） | 最大流值 `long long` |
| `max_flow_dinic(s, t)` / `max_flow(s, t)` | 同上 | 同上（`max_flow` 默认走 Dinic） |
| `multi_source_sink_max_flow(sources, sinks)` | 源点列表、汇点列表 | 多源多汇最大流值 `long long`（任一列表为空返回 `0`） |

### 5.4 自由函数与辅助函数（`graphlib::`）

| 函数 | 输入 | 输出 |
|---|---|---|
| `graph_union(a, b)` | 两个顶点数相同的 `const Graph&` | 并集 `Graph`：保留 `a` 全部边，补 `b` 中尚无同端点对的边 |
| `graph_intersection(a, b)` | 同上 | 多重集交集 `Graph`（无序端点对一对一配对） |
| `graph_difference(a, b)` | 同上 | 多重集差集 `Graph`：保留 `a` 全部顶点，可表示 `G − E'` |
| `infinity()` / `negative_infinity()` | 无 | `double` 正 / 负无穷 |
| `almost_equal(a, b, eps = 1e-9)` | 两个 `double` | `bool`：带无穷处理的近似相等 |
