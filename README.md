# GraphLibrary.h 使用与测试说明

面向《图论与算法》（程龚编著，清华大学出版社）课程的 C++17 单头文件图算法库。本 README 同时面向人类使用者和自动化测试 agent：所有公开接口签名、前置条件、异常类型、返回值口径、课本伪代码对应关系与测试运行方式均在下文给出。**按本文档编写测试用例时，请先阅读「全局约定与易踩坑」，不要默认课本伪代码的记号与库完全一致（例如课本颜色是 1-based，库是 0-based）。**

---

## 1. 目录结构与文件边界

| 路径 | 说明 |
|---|---|
| `GraphLibrary.h` | **唯一的算法库交付文件**，header-only（`#pragma once`），全部在 `namespace graphlib` 内，无 `main`、无控制台输入输出、无可变全局图状态 |
| `README.md` | 本文档 |
| `tests/test_graph_library.cpp` | 自带测试主程序（纯 C++17 标准库、无第三方依赖），包含独立暴力对拍 oracle，可直接编译运行，也可作为 agent 编写新测试的范本 |
| `tests/run_tests.py` | Python 3 一键编译+运行脚本（仅用标准库），支持 `--compiler`、`--timeout`、`--ndebug` 等参数 |
| `tests/run_tests.sh` | Git Bash / Linux / macOS 入口脚本，转发参数给 `run_tests.py` |
| `tests/run_tests.bat` | Windows 命令提示符（cmd.exe）入口脚本 |
| `tests/.build/` | 测试脚本默认生成目录（编译产物 `graph_library_tests.exe`），**不会写到库根目录**，不会覆盖根目录原有的 `DFSSCC.exe` |

**重要边界**：根目录下的 `1/`、`2/`、…、`7/`、`复习/`、`DFSSCC.cpp`、`DFSSCC.exe`、`.vscode/` 是作者往期 OJ 作业归档，**与本次交付的 `GraphLibrary.h` 无关**。助教或其 agent 测试图算法库时**只应包含并使用 `GraphLibrary.h`**，不要编译或修改这些历史文件。

---

## 2. 编译环境要求

- **语言标准**：C++17（用到 `std::optional`、`structured bindings` 等）。
- **推荐编译器**：`g++`（Windows 推荐 MinGW-w64，Linux 原生 g++）或 `clang++`。
  - 实测环境：Windows 下 MinGW-w64 `g++ 15.2.0`、Python `3.11.7`（Python 仅测试脚本需要，库本身零 Python 依赖）。
- **不建议直接用 MSVC `cl`**：内部精确匹配子程序 `detail::minimum_weight_perfect_matching` 使用了 GCC/Clang 内建函数 `__builtin_ctz` 来取掩码最低置位位，MSVC 原生编译未做兼容。
- **头文件自包含**：使用者只需 `#include "GraphLibrary.h"`，库内部已包含所需全部标准头（`<vector>`, `<optional>`, `<functional>`, `<stdexcept>` 等）。
- **权值类型差异（易混）**：
  - `Graph` 和 `DiGraph` 的边权是 **`double`**（支持小数、负权，取决于具体算法）。
  - `FlowNetwork` 的容量与最大流值是 **`long long` 整数**。

---

## 3. 如何一键编译并运行测试

所有路径都可能包含空格（例如本仓库路径含 `My Project`），在 shell 中**请给完整路径加双引号**。

### 方式 A：任意平台（推荐）

```bash
python "tests/run_tests.py"
# 或指定编译器与超时（秒）
python "tests/run_tests.py" --compiler g++ --timeout 180
# 额外验证即使定义 NDEBUG（关掉标准 assert），测试断言依然生效
python "tests/run_tests.py" --ndebug
```

可选参数：

- `--compiler <路径或名称>`：指定 C++ 编译器；默认先读环境变量 `CXX`，再依次尝试 `g++`、`clang++`。
- `--build-dir <目录>`：指定构建产物目录（默认 `tests/.build/`）。
- `--timeout <秒>`：编译子进程与测试子进程各自的超时时间（默认 `180` 秒）。
- `--ndebug`：编译时加 `-DNDEBUG`。测试程序使用自定义 `CHECK(...)` 宏抛 `TestFailure` 异常，**不依赖标准 `assert`**，因此 `-DNDEBUG` 不会导致测试空转通过。
- `--std <标准>`：默认 `c++17`。

### 方式 B：Git Bash / Linux / macOS

```bash
bash "tests/run_tests.sh"
bash "tests/run_tests.sh" --ndebug
```

### 方式 C：Windows cmd.exe（双击或批处理调用）

```bat
tests\run_tests.bat
```

脚本会自动寻找**能真正运行**的 `python` 或 `py -3`（已规避 Windows 商店占位 `python3.exe` stub 问题）。

### 方式 D：不用 Python，纯手动 g++ 编译

Windows（Git Bash / PowerShell / cmd 均可，注意输出路径不要覆盖根目录已有 exe）：

```bash
g++ -std=c++17 -O2 -Wall -Wextra -I. "tests/test_graph_library.cpp" -o "tests/graph_library_tests_manual.exe"
./tests/graph_library_tests_manual.exe
```

Linux 同理（去掉 `.exe` 亦可）。

### 退出码与输出判读

- **退出码 `0`**：编译成功且所有测试组通过。测试程序末尾固定打印：
  `SUMMARY: total=22 passed=22 failed=0`，随后脚本打印 `[OK] All tests passed.`。
- **退出码 `1`**：编译失败、测试失败、子进程超时，或测试输出缺少成功汇总（防截断误判）。
- **退出码 `2`**：找不到编译器或 Python 环境异常。
- 测试程序标准输出全部为 **ASCII 字符**（避免 Windows GBK 控制台乱码干扰 agent 解析）。每个测试组一行 `[PASS] 组名`，失败为 `[FAIL] 组名 -> 失败行号与表达式`。

### 测试覆盖了什么（22 个测试组）

| 测试组 | 覆盖接口与验证手段 |
|---|---|
| `graph.empty_and_boundary` | 空图 `n=0`、单点 `n=1`、纯孤立点图、自环图的连通/树/二分/欧拉/匹配/覆盖/支配/染色边界返回值与异常 |
| `graph.storage_and_subgraphs` | 加顶点/加边、平行边、自环度数计 2、`neighbors`、`find_edge`、点导出/边导出子图紧凑编号、补图前置条件 |
| `graph.set_operations` | `graph_union`、`graph_intersection`、`graph_difference` 及多重集语义、不同 `n` 异常、大 `b` 小 `a` 回归用例 |
| `graph.bfs_dfs_components` | `bfs_order`、`dfs_order`、`bfs_distances`（不可达 `-1`）、`bfs_path`（不可达空、`s==t` 返回 `{s}`）、连通分支 |
| `graph.tarjan_deterministic_and_brute` | `articulation_points`、`bridges`、`biconnected_components`；120 组含重边自环随机图与「逐个删点/删边看连通分支数是否增加」暴力对拍 |
| `graph.bipartite_and_tree` | `is_bipartite`、`bipartition`（失败全 `-1`）、`is_tree`；随机二分图与随机生成树 |
| `graph.strong_orientation` | `strong_orientation`：无桥连通图给出强连通定向（用 SCC 数验证强连通）、有桥返回 `nullopt`、重边消除桥的情形 |
| `graph.euler_hierholzer` | `euler_trail`、`euler_trail_hierholzer`：闭迹/开迹有效性（边恰好各用一次且端点衔接）、孤立点允许规则、无解空 `Trail` |
| `shortest.undirected_dijkstra_bf_fw_johnson` / `shortest.directed_dijkstra_bf_fw_johnson` | `dijkstra`、`dijkstra_path`、`bellman_ford`、`floyd_warshall`、`johnson` 交叉对拍；负权抛异常；不可达负环 vs 全局负环差异 |
| `mst.prim_and_kruskal` | `prim`、`kruskal`：森林 `connected` 标志、生成树无环性与总权对拍、自环忽略与平行边、负权边 |
| `matching.general_blossom_brute` | `maximum_matching`、`blossom_matching`：结构互配校验 + 100 组小规模与 2^n 位掩码暴力最大匹配大小对拍；`detail` 精确匹配子程序 |
| `matching.bipartite_hk_hungarian_and_validation` | `hungarian_matching`、`hopcroft_karp_matching`、`maximum_bipartite_matching` 两种模式与暴力对拍；左右部重叠/重复/越界异常 |
| `matching.min_edge_cover_and_maximal` | `minimum_edge_cover` 覆盖性、大小 `n - ν`、`mate` 口径，以及极大匹配极大性；孤立点异常 |
| `approx.chapter8_algorithms` | 第 8 章 4 个近似算法：返回顶点集还是边集的正确性、独立集/点覆盖/支配集/边支配集合法性；点覆盖大小 `<= 2 * OPT`（暴力最优值验证） |
| `routing.chinese_postman_brute_optimum` | `chinese_postman`：闭迹与边覆盖合法性、总权 `weight` 与「全源最短路 + 暴力奇度点配对」精确最优值对拍、树公式 `2*m_total`、非连通返回 `found=false`、非 mutating |
| `routing.tsp_nn_and_christofides_brute_optimum` | 平面曼哈顿度量完全图上的 NN 与 Christofides：`vertices` 是长度 `n` 的无重复排列、闭合权计算、`Christofides <= 1.5 * OPT`（暴力 TSP 最优值）、非完全图 `found=false`、负权抛异常 |
| `coloring.edge_coloring_dcec_mg_dispatch` | 二分 DCEC 为正常边染色且恰好使用 `0..Δ-1` 共 `Δ` 色；MG `< Δ+1`；`edge_coloring()` 分派；自环/重边/非二分异常 |
| `coloring.greedy_vertex_coloring` | 贪心点染色正常性、颜色范围 `< Δ+1`、重边允许、自环抛异常 |
| `planarity.classic_and_structural_cases` | `is_planar`：K4、K5、K2,5、K3,3、Petersen 图、K5 细分图、立方体 Q3、不连通混合图、自环/平行边不变性、随机树 |
| `digraph.basics_scc_topological_sort` | `DiGraph` 有向邻接/度/重数、有向 BFS/DFS 方向性、SCC 集合正确性（按集合比较、不依赖外层顺序）、DAG 拓扑序合法性、有环返回 `{}` |
| `flow.ford_fulkerson_dinic_multisource_mincut` | CLRS 经典最大流值 `23`、FF==Dinic==`max_flow`、非 mutating（重复调用结果不变）、150 组随机网络与暴力最小割对拍、多源多汇超源超汇模型对拍 |

---

## 4. 最小可编译使用示例

将下面内容保存为 `example.cpp`，放在 `GraphLibrary.h` 同级目录（或编译时加 `-I` 指向 `GraphLibrary.h` 所在目录）：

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

编译运行：

```bash
g++ -std=c++17 -O2 -I. example.cpp -o example.exe && ./example.exe
# 预期输出：dist(0->4)=9 path_size=4 mst_weight=10 bip_match_size=3 max_flow=4 scc_count=2 topo_size=3
```

---

## 5. 全局约定与易踩坑（写测试前必读）

### 5.1 顶点、边 ID 与重编号

1. **顶点编号全部 `0-based`**：新建 `Graph(n)` / `DiGraph(n)` / `FlowNetwork(n)` 后合法顶点为 `0..n-1`。`add_vertex()` 追加并返回新顶点编号（当前 `n_`，随后 `n_+1`）。
2. **边 ID 稳定且 `0-based`**：每次 `add_edge` 按调用顺序分配 `0, 1, 2, ...` 并返回该 ID；`edge(id)` / `edges()[id]` 的 `.id` 与之相同。库中**没有任何算法会删除或重排原图边**（子图/补图/并交差运算是返回新图对象，新图内部重新编号）。
3. **允许重边与自环，除非某算法显式拒绝**：一般 `add_edge` 不做简单图检查。处理重边/自环的通用规则：
   - `Graph::degree(u)` 中自环计 **2**（与图论课本一致），平行边每条各计 1。
   - `Graph::incident_edge_ids(u)` 对自环只放一次该边 ID；`neighbors(u)` 按关联边列表展开（自环邻居是自己一次，平行边重复出现）。
   - `DiGraph` 自环对 `out_degree` 和 `in_degree` 各贡献 1。
   - 边染色（除贪心点染色外）要求**无自环且无重边的简单图**，否则抛 `std::invalid_argument`。
4. **导出子图返回紧凑重编号新图，且不返回映射表**：
   - `vertex_induced_subgraph(vertices)`：先把输入去重排序得到升序旧顶点列表，第 `i` 个旧顶点在新图中编号为 `i`；保留两端都在集合内的边（含平行边、自环与权重）。
   - `edge_induced_subgraph(edge_ids)`：端点集合去重排序后紧凑编号为 `0..k-1`；只包含给定端点，按输入 `edge_ids` 顺序加边（重复传同一 ID 会生成重边）。
   - 如果测试需要旧顶点 ID，请先自行保存 `vertices` 排序去重后的数组再索引。
5. **`const` 查询不修改原图**：`maximum_flow*`、`chinese_postman`、`tsp_*`、`dijkstra` 等所有 `const` 方法都不改变调用对象的边表、邻接表或容量；内部残量网络/多重集都是局部拷贝。可放心对同一对象连续调用多次或交叉调用比较。

### 5.2 距离、无穷与浮点比较

- **BFS 距离**：`bfs_distances(s)` 返回 `std::vector<int>`，`dist[s]=0`，**不可达为 `-1`**（课本记 `∞`）。
- **加权最短路距离**：`dijkstra` / `bellman_ford` 的 `distance` 不可达为 `infinity()`（即 `+inf`）；`floyd_warshall` / `johnson` 返回 `n×n` 矩阵，不可达同样为 `+inf`，`d[i][i]` 初始化为 `0`。
- **浮点权值比较**：请使用库提供的 `almost_equal(a, b, eps=1e-9)`（若两数同为无穷则比 `a==b`，否则比 `|a-b| <= eps*max({1,|a|,|b|})`），不要用 `==` 硬比累加小数。

### 5.3 颜色编号：库为 `0-based`，课本为 `1-based`

课本染色伪代码使用颜色 `1..Δ`（或 `1..Δ+1`），**本库所有染色方法返回 `0-based` 整数颜色**：

- `bipartite_edge_coloring()` / `dcec_edge_coloring()`：当 `m > 0` 时恰好使用 `Δ` 种颜色 `0..Δ-1`；`m == 0` 返回空 `vector<int>`。
- `misra_gries_edge_coloring()`：颜色在 `0..Δ`（小于 `Δ+1`）；`m == 0` 返回 `{}`。
- `edge_coloring()`：按 `is_bipartite()` 自动分派上述两者。
- `greedy_vertex_coloring()`：颜色在 `0..Δ`（大小为 `n` 的顶点颜色数组，下标为顶点编号）。

**写测试的正确姿势**：对返回的边颜色数组 `c`（长度 `m`，下标为边 ID），断言 `c[e.id]` 在同一顶点关联的不同边之间互不相同，且非空二分图最大色号 `== Δ-1`、一般图最大色号 `< Δ+1`。**不要断言具体哪条边是色号 0，也不要期望出现色号 `Δ`**（课本的 `1..Δ` 整体减 1 才是本库口径）。

### 5.4 匹配、覆盖、支配返回值的类型差异

| 方法 | 返回类型 | 核心字段里装的是**边 ID 还是顶点 ID** |
|---|---|---|
| `maximum_matching` / `blossom_matching` | `MatchingResult` | `edge_ids` 是匹配**边 ID**（已排序）；`mate[v]` 是顶点 `v` 的配偶顶点 ID（未匹配为 `-1`），`mate.size()==n` |
| `hungarian_matching` / `hopcroft_karp_matching` / `maximum_bipartite_matching` | `MatchingResult` | 同上，`mate.size()==n`（未传入左右部集合或不在匹配中的顶点 `mate` 为 `-1`） |
| `minimum_edge_cover` | `MatchingResult` | **只看 `edge_ids`**（已排序，含匹配边 + 为未覆盖点补的边）；**`mate` 字段只反映最初的最大匹配、不会更新补上的边！** |
| `maximal_matching` / `edge_dominating_set_approx` | `vector<int>` | 装的是**边 ID**（极大匹配的边 ID 列表） |
| `maximum_independent_set_approx` / `minimum_vertex_cover_approx` / `minimum_dominating_set_approx` | `vector<int>` | 装的是**顶点 ID**（已排序） |

其他关键语义：

- **`hungarian_matching(left, right)` 是课本算法 5.1 的无权二分图最大匹配**（匈牙利增广路算法），**不是**带权任务分配匈牙利算法！它内部调用 `maximum_bipartite_matching(left, right, false)`。
- **二分匹配必须显式传 `left` 和 `right` 两个顶点列表**，库不会自动替你调 `bipartition()`。`Graph` 是无向的：只要边的一端在 `left`、另一端在 `right` 就会被采用（传入顺序无关），同一侧内部的边与自环被忽略；重边只保留 ID 最小的一条参与匹配。若 `left` 内部重复、`right` 内部重复、`left` 与 `right` 有交集，均抛 `std::invalid_argument`。
- 若只给你一个 `Graph` 二分图而不知道从哪侧取点：用 `auto side = g.bipartition();`（保证非空合法二分图返回 `0`/`1` 数组），把 `side[v]==0` 的放进 `left`、`side[v]==1` 的放进 `right`。
- 判断完美匹配是否存在：没有单独的 `perfect_matching()` 方法，用 `g.maximum_matching().edge_ids.size() * 2 == n`（且 `n` 为偶数、无未匹配孤立点问题；注意有孤立点时若匹配边数不足以覆盖 `n/2` 自然不满足）。
- `minimum_edge_cover` 的前置条件是**图不含孤立顶点（`degree(v)==0`）**。库实现按 `adj_[v].empty()` 判定：若存在孤立点抛 `std::invalid_argument`；若某点只有自环（`degree(v)>0` 但最大匹配盖不住它），会补一条自环边 ID 放入 `edge_ids`。
- `minimum_vertex_cover_approx` 是 2-近似算法（返回极大匹配的端点并集），大小恰为极大匹配边数的 2 倍，**不要把它当成精确最小点覆盖或二分图 König 定理最小点覆盖来断言最小值**。

### 5.5 欧拉迹与中国邮递员（`PostmanResult` / `Trail`）

- **`Trail`**：`vertices` 是依次经过的顶点序列，`edge_ids[i]` 是从 `vertices[i]` 走到 `vertices[i+1]` 所经过的原始边 ID，满足 `vertices.size() == edge_ids.size() + 1`。`Trail::empty()` 看的是 `vertices.empty()`。
- **`euler_trail()` / `euler_trail_hierholzer()`（Hierholzer 算法，两者完全等价）**：
  - `m == 0`：`n == 0` 返回空 `Trail`；`n >= 1` 返回 `vertices = {0}, edge_ids = {}`（非空，注意不是默认空 Trail！）。
  - `m > 0` 成功条件：奇度顶点数为 `0` 或 `2`，且所有**度数大于 0** 的顶点属于同一个连通分支——**图里允许存在额外的孤立顶点！**（这一点与 `is_connected()` 和 `chinese_postman()` 不同！）
  - 失败时返回 `Trail{}`（`vertices` 和 `edge_ids` 均为空），不抛异常。
  - 支持无向自环。
- **`chinese_postman()`**：
  - 成功时返回闭回路：`vertices` 从顶点 `0` 出发并最终回到 `0`，`vertices.size() == edge_ids.size() + 1`；`edge_ids` **允许出现重复的边 ID**（表示同一条原边被重复行走），每条原边 ID 至少出现一次；`weight` 是实际行走的总权（重复走重复计权），已用暴力最优值对拍确认是最小值。
  - **`found=false` 的情形**（不抛异常）：`n == 0`；`n >= 2` 且没有任何边；**`!is_connected()`**——注意本库 `is_connected()` 要求全部 `n` 个顶点连通，所以「一条连通路径外加一个孤立顶点」也会导致 `found=false`（做邮递员测试时请保证整张图连通、无孤立点）。
  - **负权边抛 `std::invalid_argument`**。支持自环（自环度 2 不影响奇偶性，且只计一次行走权）。

### 5.6 旅行商问题 TSP（`tsp_nearest_neighbor` / `tsp_christofides`）

- **`CycleResult.vertices` 长度为 `n`，不重复起点**：`vertices` 是 `0..n-1` 的一个排列（Christofides 顺序起点是 `0`；NN 顺序起点是参数 `start`），末尾**不会**再重复写一次起点。检验回路总权时请把最后一条边 `(vertices.back(), vertices[0])` 加上。
- **`CycleResult.weight` 已经包含回到起点的闭合边权**。自环不参与完全图边权矩阵；重边取最小权。
- 前置与异常/返回值优先级（**顺序固定**）：
  1. 若 `n < 3`：直接返回 `found=false`（即使图有负权或 `start` 越界也不抛异常，因尚未检查）。
  2. NN 若 `start` 越界：抛 `std::out_of_range`。
  3. 扫描所有边：只要存在**负权边**（包括自环负权）抛 `std::invalid_argument`。
  4. 构造对称最小权矩阵后，检查任意 `i<j` 是否都有**有限**权值（即底层完全图，缺失边或为 `+inf` 的边都会导致失败）：不满足则返回 `found=false`（不抛异常）。
- **近似比前提**：`tsp_christofides` 只在权值满足三角不等式（度量 TSP）时保证 `<= 1.5 * OPT`；`tsp_nearest_neighbor` 没有常数近似比保证，测试 NN 应检查排列合法性与权计算一致，不要断言 `<= 1.5*OPT`。

### 5.7 最短路负环判定口径（Bellman–Ford vs Johnson）

- `dijkstra` / `dijkstra_path`：只要原图中存在**任意一条权值为负的边**（即使从 `s` 不可达）就抛 `std::invalid_argument`（判定范围是整张图的边表）。
- `bellman_ford(s)`：`has_negative_cycle` 只在**存在从 `s` 可达的负权环**时为 `true`；图另一角不可达的负环不会触发。无向图里只要存在一条从 `s` 可达的负权边（`u—v` 权 `w<0`），由于往返权 `2w<0`，就会触发负环标志。`bellman_ford` 在 `has_negative_cycle=true` 时的 `distance` 不保证有意义（不继续无限松弛），测试时应只断言 `has_negative_cycle`。
- `johnson()`：初始势全部为 0（等价于课本/CLRS 的超级源连向所有顶点），因此**只要全图任何位置（包括从某些源不可达的分支）有负权环**就抛 `std::domain_error("negative cycle")`；无负环时返回正确的全源最短路矩阵（平行边取最小松弛结果）。

### 5.8 有向图强连通分支（SCC）与拓扑排序

- `DiGraph::strongly_connected_components()` 内层向量按顶点升序排列，**外层顺序是 Tarjan 完成顺序，不是拓扑序也不是字典序**。断言时请把每个分量排序后放进 `std::set<std::vector<int>>` 或 `std::multiset` 比较集合结构，不要硬编码外层下标顺序。
- `topological_sort()` 用最小堆 Kahn 算法，返回字典序最小的合法拓扑序列；若存在环或自环返回**空 `vector<int>`**（合法 DAG 非空时返回长度 `n` 的顶点排列）。

### 5.9 自由图运算（并、交、差）的多重集语义

三者都要求 `a.vertex_count() == b.vertex_count()`，否则抛 `std::invalid_argument`；返回图的顶点数等于 `a` 的顶点数（编号 `0..n-1` 保持不变，权重取自 `a`）。端点对匹配时不区分方向（`u,v` 与 `v,u` 视为同一对），并检查的是边而非精确权重。

- **`graph_union(a, b)`**：先把 `a` 的所有边（含重边）全部放入结果，再逐条检查 `b` 的边：只有当结果图中**还没有**该无序端点对的边时才加入。因此 `a` 中已有的重边会保留，而 `b` 中与 `a` 同端点对的平行边不会额外叠加。
- **`graph_intersection(a, b)` / `graph_difference(a, b)`**：做**一对一的边配对抵消**（多重集交集/差集），`a` 中第 `k` 条同端点边会消耗 `b` 中至多一条未消耗的同类边；`graph_intersection` 返回匹配上的边，`graph_difference` 返回未匹配剩余的 `a` 边（并保留全部 `n` 个顶点）。
- **表达课本删边 `G − E'`**：构造一个与 `G` 顶点数相同的辅助图 `e_prime`（只把要删的边加进去），调用 `graph_difference(g, e_prime)` 即可精确实现「删掉这些边、保留全部顶点、保留剩余重边」。

---

## 6. 返回结构体定义速查

以下结构体都在 `namespace graphlib` 下，可直接用聚合初始化或字段名访问：

| 类型 | 字段（含默认值） | 辅助方法 |
|---|---|---|
| `Edge` | `int id = -1; int from = -1; int to = -1; double weight = 1.0;` | 无 |
| `MatchingResult` | `std::vector<int> edge_ids; std::vector<int> mate;` | `int size() const`（返回 `edge_ids.size()`）、`bool empty() const`（看 `edge_ids`） |
| `Trail` | `std::vector<int> vertices; std::vector<int> edge_ids;` | `bool empty() const`（看 `vertices.empty()`） |
| `ShortestPaths` | `std::vector<double> distance; std::vector<int> parent; bool has_negative_cycle = false;` | 无（`parent[v]` 为 `s` 到 `v` 最短路上前驱，起点/不可达点为 `-1`） |
| `MstResult` | `double weight = 0.0; std::vector<int> edge_ids; bool connected = false;` | 无（`connected` 表示是否是一棵覆盖全部 `n` 个顶点的生成树；为 `false` 时仍是生成森林，`edge_ids` 有森林边） |
| `CycleResult` | `std::vector<int> vertices; double weight = 0.0; bool found = false;` | 无 |
| `PostmanResult` | `std::vector<int> vertices; std::vector<int> edge_ids; double weight = 0.0; bool found = false;` | 无 |

辅助函数：

- `double infinity()`：返回 `std::numeric_limits<double>::infinity()`。
- `double negative_infinity()`：返回负无穷。
- `bool almost_equal(double a, double b, double eps = 1e-9)`：带无穷处理的浮点近似相等判断。

---

## 7. 完整公开 API 参考

以下表格列出库中**当前全部公开类方法与自由函数**（签名以 `GraphLibrary.h` 为准）。若助教按课本测试，优先使用本章列出的方法名；标为“额外补充/课外阅读”的接口在库中存在且已测试，可直接调用，但不属于课本正文编号算法。

### 7.1 构造、存储与基础查询

#### `class Graph`（无向图，允许自环与平行边）

| 签名 | 语义 / 返回值 | 异常与前置条件 | 复杂度参考 |
|---|---|---|---|
| `explicit Graph(int n = 0)` | 创建 `n` 个孤立顶点、`0` 条边的图 | `n < 0` 抛 `invalid_argument` | `O(n)` |
| `static Graph from_edges(int n, const std::vector<std::pair<int,int>>& pairs)` | 按顺序加入 `(u,v)` 无向边（默认权 `1.0`） | `n<0` 或端点越界抛异常 | `O(n + m)` |
| `int add_vertex()` | 新增孤立顶点并返回其编号（原 `n`） | — | `O(1)` |
| `int vertex_count() const` / `int edge_count() const` | 顶点数 `n` / 边数 `m`（自环、重边各算一条） | — | `O(1)` |
| `const std::vector<Edge>& edges() const` | 全部边列表（下标即边 ID） | — | `O(1)` |
| `const Edge& edge(int id) const` | 取边 ID 为 `id` 的边 | `id` 越界抛 `out_of_range` | `O(1)` |
| `const std::vector<int>& incident_edge_ids(int u) const` | 关联边 ID 列表（自环只出现一次） | `u` 越界抛 `out_of_range` | `O(deg(u))` 返回 |
| `int add_edge(int u, int v, double weight = 1.0)` | 加无向边，返回新边 ID | `u/v` 越界抛 `out_of_range`；`weight` 为 NaN 抛 `invalid_argument`；负权或 `±inf` 可存入（由具体算法再判） | `O(1)` |
| `std::vector<int> neighbors(int u) const` | 邻居列表（按关联边展开，重边重复、自环给 `u` 一次） | `u` 越界抛 `out_of_range` | `O(deg_list(u))` |
| `int degree(int u) const` | 度数（**自环计 2**，平行边各计 1） | `u` 越界抛 `out_of_range` | `O(deg_list(u))` |
| `int edge_multiplicity(int u, int v) const` | `(u,v)` 无序端点对的重边条数（含 `u==v` 的自环条数） | 端点越界抛 `out_of_range` | `O(deg(u))` |
| `std::optional<int> find_edge(int u, int v) const` | 找到一条 `(u,v)` 边则返回其 ID（通常是最早加入的一条），否则 `nullopt` | 端点越界抛 `out_of_range` | `O(deg(u))` |
| `bool has_edge(int u, int v) const` | 是否存在无序端点对为 `{u,v}` 的边（`u==v` 查自环） | 端点越界抛 `out_of_range` | `O(deg(u))` |
| `Graph vertex_induced_subgraph(const std::vector<int>& vertices) const` | 点导出子图 `G[V']`，紧凑升序重编号，保留权与重边自环 | 集合中任一顶越界抛 `out_of_range` | `O(n + m)` |
| `Graph edge_induced_subgraph(const std::vector<int>& edge_ids) const` | 边导出子图 `G[E']`，端点紧凑重编号，仅保留端点 | 边 ID 越界抛 `out_of_range` | `O(k log k + n)` |
| `Graph complement() const` | 补图 `Ḡ`（顶点不变，补全未连边，新边权 `1.0`） | 有自环或有重边抛 `invalid_argument` | `O(n² + n·m)` |

#### 自由图运算（均在 `namespace graphlib` 下，`inline`）

| 签名 | 说明 |
|---|---|
| `Graph graph_union(const Graph& a, const Graph& b)` | 共顶点集并集（见 5.9） |
| `Graph graph_intersection(const Graph& a, const Graph& b)` | 共顶点集多重集交集（见 5.9） |
| `Graph graph_difference(const Graph& a, const Graph& b)` | 多重集差集，保留 `a` 的全部顶点，可表示课本 `G − E'` |

#### `class DiGraph`（有向图）

| 签名 | 说明与差异 |
|---|---|
| `explicit DiGraph(int n = 0)` / `static DiGraph from_edges(int n, const std::vector<std::pair<int,int>>& pairs)` | 同 `Graph`，但 `pairs` 中 `(u,v)` 表示有向弧 `u → v` |
| `int add_vertex()` / `int vertex_count()` / `int edge_count()` / `const std::vector<Edge>& edges()` / `const Edge& edge(int id)` | 同 `Graph` |
| `const std::vector<int>& out_edge_ids(int u) const` / `const std::vector<int>& in_edge_ids(int u) const` | 出弧 / 入弧的边 ID 列表（自环在各自列表中各出现一次） |
| `int add_edge(int u, int v, double weight = 1.0)` | 加有向弧 `u→v`，返回 `0-based` 弧 ID；异常同 `Graph`（负权可存，最短路算法各自判） |
| `std::vector<int> out_neighbors(int u) const` / `std::vector<int> in_neighbors(int u) const` | 出邻点 / 入邻点列表（平行弧重复） |
| `int out_degree(int u) const` / `int in_degree(int u) const` | 出度 / 入度（自环对出度、入度各贡献 1） |
| `int edge_multiplicity(int u, int v) const` | **有向**弧 `u→v` 的重数（不统计 `v→u`） |
| `bool has_edge(int u, int v) const` / `std::optional<int> find_edge(int u, int v) const` | 是否有弧 `u→v` / 找其边 ID |
| 最短路、BFS/DFS 系列 | `dijkstra` / `dijkstra_path` / `bellman_ford` / `floyd_warshall` / `johnson` / `bfs_order` / `dfs_order` / `bfs_distances` / `bfs_path` 均与 `Graph` 同名同口径，但**只沿出弧方向松弛/遍历**（`bellman_ford` 在无向 `Graph` 里双向松弛，在 `DiGraph` 里只沿 `u→v` 松弛） |

注：`DiGraph` 没有 `neighbors`、`complement`、匹配/染色/MST 等无向图方法。

#### `class FlowNetwork`（容量非负整数的有向网络）

| 签名 | 语义 / 返回值 | 异常与前置条件 |
|---|---|---|
| `explicit FlowNetwork(int n = 0)` | 创建 `n` 个顶点、无弧网络 | `n < 0` 抛 `invalid_argument` |
| `int add_vertex()` / `int vertex_count()` / `int edge_count()` | 顶点管理；`edge_count()` 返回已加弧条数（平行弧独立计数） | — |
| `long long capacity(int id) const` / `std::pair<int,int> endpoints(int id) const` | 弧 `id` 的原始容量 / `(from, to)` 端点对 | `id` 越界抛 `out_of_range` |
| `int add_edge(int u, int v, long long cap)` | 加容量为 `cap` 的弧，返回弧 ID；允许平行弧、反向弧、容量 0、自环 | `u/v` 越界抛 `out_of_range`；`cap < 0` 抛 `invalid_argument` |
| `long long max_flow_ford_fulkerson(int s, int t) const` | 课本算法 7.4 最大流值（内部 DFS 找增广路） | `s/t` 越界抛 `out_of_range`；`s == t` 抛 `invalid_argument("source equals sink")` |
| `long long max_flow_dinic(int s, int t) const` / `long long max_flow(int s, int t) const` | Dinic 算法求最大流值；`max_flow` 是 Dinic 的默认入口 | 同上 |
| `long long multi_source_sink_max_flow(const std::vector<int>& sources, const std::vector<int>& sinks) const` | 多源多汇最大流（内部加超源、超汇及大容量连接弧求 Dinic） | 若 `sources` 或 `sinks` 任一为空立即返回 `0`（不做参数校验）；源重复、源与汇交集非空抛 `invalid_argument`；顶点越界抛 `out_of_range` |

**最大流重要口径**：
- **只返回最大流数值 `long long`，不返回逐弧流量 `f`、不公开残余网络、不提供最小割 `(S,T)` 顶点集输出**。
- 容量是整数，结果精确；自环弧被忽略；平行弧与反向弧各自正确建模，不会互相串容量。
- 所有最大流方法都是 `const`、不修改原 `FlowNetwork`，对同一实例连续调 `max_flow_ford_fulkerson`、`max_flow_dinic`、`max_flow` 结果完全一致（测试已验证）。

### 7.2 遍历、连通、树与二分

| 所属 | 签名 | 课本对应与页码 | 返回值 / 前置条件与异常 |
|---|---|---|---|
| `Graph` / `DiGraph` | `std::vector<int> bfs_order(int s) const` | 算法 2.3 BFS（p.25） | 从 `s` 出发可达顶点的 BFS 访问顺序；`s` 越界抛 `out_of_range` |
| `Graph` / `DiGraph` | `std::vector<int> dfs_order(int s) const` | 算法 2.1 DFS（p.15） | 从 `s` 出发可达顶点的 DFS 先序访问顺序（只覆盖 `s` 所在连通分支/可达集，不是全图多源 DFS） |
| `Graph` / `DiGraph` | `std::vector<int> bfs_distances(int s) const` | 算法 2.3 的距离数组 | 边数最少步数，不可达为 `-1` |
| `Graph` / `DiGraph` | `std::vector<int> bfs_path(int s, int t) const` | 练习级路径输出 | 一条最少边路径顶点列表；不可达返回 `{}`，`s==t` 返回 `{s}`；越界抛 `out_of_range` |
| `Graph` | `std::vector<std::vector<int>> connected_components() const` | 2.2 连通分支（p.14 起） | 每个内层向量升序，外层按最小未访问顶点升序；`n==0` 返回 `{}` |
| `Graph` | `bool is_connected() const` | 连通性判定 | `n > 0` 且连通分支数 `== 1`。因此 **`Graph(0)` 为 `false`，`Graph(1)` 为 `true`**；孤立顶点各算一个分支 |
| `Graph` | `std::vector<int> articulation_points() const` | 算法 2.2 DFSCV（p.19） | 割点顶点 ID 升序列表（Tarjan 一次 DFS 完成，支持不连通图、重边、自环忽略） |
| `Graph` | `std::vector<int> bridges() const` | p.22 割边判定 | 桥（割边）的**边 ID** 升序列表（平行边中的单条不是桥，与暴力删边判据一致） |
| `Graph` | `std::vector<std::vector<int>> biconnected_components() const` | 算法 4.1 DFSBlk（p.49–50） | 点双连通分量（块）顶点列表；桥单独构成 `{u,v}` 二元块，孤立顶点/未被块覆盖顶点各成 `{v}` 单点块；内外均有序。纯自环不属于非平凡块 |
| `Graph` | `std::vector<int> bipartition() const` | 算法 3.1 DFSBpt（p.36） | 算法用 BFS 二染色实现（数学结果等价），支持不连通图；成功返回长度 `n` 的 `0`/`1` 数组；**非二分图或含自环返回全 `-1` 向量（长度 `n`）** |
| `Graph` | `bool is_bipartite() const` | 同上 | `bipartition()` 成功或 `n==0` 时 `true` |
| `Graph` | `bool is_tree() const` | p.33 树判定 | `n > 0 && edge_count() == n - 1 && is_connected()`（含重边/自环自然不满足边数条件） |

### 7.3 欧拉迹、定向与哈密顿

| 所属 | 签名 | 课本对应 | 返回值 / 口径 |
|---|---|---|---|
| `Graph` | `Trail euler_trail_hierholzer() const` / `Trail euler_trail() const` | 算法 3.3 Hierholzer（p.42） | 见 5.5 节详细规则；`euler_trail()` 是前者别名；无解返回空 `Trail`（不抛异常） |
| `Graph` | `std::optional<DiGraph> strong_orientation() const` | 算法 7.1 计算强连通定向（p.99） | 若 `n==0` 返回已构造的空 `DiGraph(0)`（optional 非空）；若 `!is_connected()`（含孤立点）或 `!bridges().empty()` 返回 `std::nullopt`；否则 DFS 树边指父子、回边指祖先方向定向为 `DiGraph` 并返回，权重拷贝，支持自环与重边。测试请用返回有向图的 `strongly_connected_components().size() == 1` 验证强连通 |

**哈密顿路/圈说明**：库中**没有** `hamiltonian_path()` / `hamiltonian_cycle()`（原精确回溯版本已按范围决策删除）。课本 3.4.2 本身也只讲归约到 TSP 并建议使用 TSP 近似算法处理。如需近似路线可使用 `tsp_nearest_neighbor` / `tsp_christofides`（要求完全图前提，非完全图返回 `found=false`）。

### 7.4 最短路与最小生成树（`Graph` 和 `DiGraph` 同名接口除 MST 外均具备）

| 签名（`Graph::` 与 `DiGraph::` 相同） | 课本对应 | 返回值与异常 |
|---|---|---|
| `ShortestPaths dijkstra(int s) const` | 算法 6.1（p.74） | 不可达 `distance = inf`；**图内存在任意负权边抛 `invalid_argument`**；`s` 越界抛 `out_of_range` |
| `std::vector<int> dijkstra_path(int s, int t) const` | 算法 6.1 扩展 | 顶点列表；不可达 `{}`，`s==t` 为 `{s}`；内部先调 `dijkstra(s)` |
| `ShortestPaths bellman_ford(int s) const` | 课外阅读（p.75 / p.104） | `has_negative_cycle` 仅反映**从 `s` 可达**的负环；距离不可达为 `inf` |
| `std::vector<std::vector<double>> floyd_warshall() const` | 课外阅读（p.76），6.3.2 正文 p.84 点名 | `n×n` 矩阵，平行边取最小，不抛负环异常（若有负环，`d[i][i]` 可能变为负值或继续被松弛拉低） |
| `std::vector<std::vector<double>> johnson() const` | 额外补充（课本未讲 Johnson 全源最短路） | 全图任意位置有负环抛 `std::domain_error`；否则 `n×n` 精确矩阵 |
| `MstResult prim() const`（仅 `Graph`） | 算法 6.2 Prim（p.78） | 忽略自环；支持不连通图求最小生成森林（`connected` 表示是否连通成一棵树）；`n==0` 返回 `weight=0, connected=false`；复杂度 `O(m log m)` |
| `MstResult kruskal() const`（仅 `Graph`） | 算法 6.3 Kruskal（p.80） | 同上，DSU 并查集；权相同时优先选较小边 ID；`O(m log m)` |

### 7.5 匹配、边覆盖与第 8 章近似算法（`Graph`）

| 签名 | 课本对应 | 返回值 / 前置条件 |
|---|---|---|
| `MatchingResult maximum_matching() const` | Blossom 花算法（p.66–68 缩花/扩花，练习 5.4） | 一般图最大基数匹配（内部 `detail::BlossomMatcher`），忽略自环与平行重复，结果精确 |
| `MatchingResult blossom_matching() const` | 同上 | `maximum_matching()` 别名 |
| `MatchingResult maximum_bipartite_matching(const std::vector<int>& left, const std::vector<int>& right, bool use_hopcroft_karp = true) const` | 算法 5.3 HK（p.63）/ 练习二分匹配 | 默认走 Hopcroft–Karp，传 `false` 走简单 DFS 增广（Kuhn）；参数约束见 5.4 |
| `MatchingResult hungarian_matching(const std::vector<int>& left, const std::vector<int>& right) const` | 算法 5.1 匈牙利算法（p.60） | 无权二分最大匹配（**非**带权分配），内部走简单 DFS 增广；5.2 DFSAP 为其内部增广子过程 |
| `MatchingResult hopcroft_karp_matching(const std::vector<int>& left, const std::vector<int>& right) const` | 算法 5.3 HK（p.63），含 5.4 HKInit / 5.5 HKBFS（p.64） | 等价于 `maximum_bipartite_matching(left, right, true)` |
| `vector<int> maximal_matching() const` | 算法 8.2 极大边独立集（p.120） | 返回**边 ID** 列表（按边 ID 贪心选取互不邻接的边） |
| `MatchingResult minimum_edge_cover() const` | 算法 8.1 最小边覆盖集（p.118） | `edge_ids` 大小 `= n - ν`（`ν` 为最大匹配数）；无孤立点前提，否则抛 `invalid_argument`；**勿用 `mate` 校验补边** |
| `vector<int> edge_dominating_set_approx() const` | 最小边支配集 2-近似（定理 8.7，p.120） | 返回**边 ID** 列表（实现即 `maximal_matching()`），极小极大匹配边集即为合法边支配集 |
| `vector<int> maximum_independent_set_approx() const` | 算法 8.3（p.126） | 返回**顶点 ID** 升序列表；每轮选当前最小唯一邻居度数顶点（平局取小编号）并删闭邻域，结果确为独立集 |
| `vector<int> minimum_vertex_cover_approx() const` | 算法 8.4（p.129） | 返回**顶点 ID** 升序列表（极大匹配端点并集）；满足 `|C| <= 2 * OPT` 且覆盖所有非环边 |
| `vector<int> minimum_dominating_set_approx() const` | 算法 8.5（p.130） | 返回**顶点 ID** 升序列表；每轮选最大邻居度数顶点（平局取小编号）并支配其闭邻域，孤立点也会被单独选入，保证支配全图 |

### 7.6 中国邮递员与 TSP（`Graph`）

| 签名 | 课本对应 | 返回值与性能警告 |
|---|---|---|
| `PostmanResult chinese_postman() const` | 算法 6.4 Edmonds–Johnson（p.84） | 精确最小闭邮路（结果精确非近似）；非连通/含孤立点等返回 `found=false`，负权抛 `invalid_argument`。**内部精确最小权完美匹配子程序为指数级，奇度点数 `k` 建议 `<= 16`，谨慎不超过 `20`**（详见第 8 节） |
| `CycleResult tsp_nearest_neighbor(int start = 0) const` | 算法 6.5 NN（p.87） | 贪心最近邻 Hamilton 圈，复杂度 `O(n²)`；口径见 5.6 |
| `CycleResult tsp_christofides() const` | 算法 6.6 Christofides–Serdyukov（p.89） | `O(n²)` Prim 生成树 + 奇度点精确最小权完美匹配 + 欧拉回路捷径化；度量权保证 `1.5` 近似且结果精确；奇度点规模限制同邮递员 |

### 7.7 染色（`Graph`）

| 签名 | 课本对应 | 返回值 / 前置条件 |
|---|---|---|
| `std::vector<int> bipartite_edge_coloring() const` / `std::vector<int> dcec_edge_coloring() const` | 算法 9.1 DCEC（p.136）；内嵌 9.2 MDMatching（p.137）与 9.3 EulerPartition（p.138）逻辑 | 两者等价；长度 `m`、下标为边 ID 的颜色数组，`m>0` 时恰用 `0..Δ-1` 共 `Δ` 色；自环/重边/非二分抛 `invalid_argument` |
| `std::vector<int> misra_gries_edge_coloring() const` | 算法 9.4 Misra–Gries（p.140–141） | 长度 `m` 颜色数组，色号 `< Δ+1`；自环/重边抛 `invalid_argument` |
| `std::vector<int> edge_coloring() const` | 便利分派封装 | 简单图二分走 DCEC，否则走 MG；自环/重边抛 `invalid_argument` |
| `std::vector<int> greedy_vertex_coloring() const` | 算法 9.5（p.147） | 长度 `n`、下标为顶点的颜色数组；按度降序（同度按编号升序）贪心染最小可用色，色号 `< Δ+1`；允许重边，**自环抛 `invalid_argument`** |

注：算法 9.2 `MDMatching` 与 9.3 `EulerPartition` **没有单独暴露公开成员函数**，其逻辑以内部 lambda/子过程完整集成在 `bipartite_edge_coloring()` 内。测试它们请通过 DCEC 的整体输出性质（正常 Δ-边染色）来验证，不要尝试调用 `g.md_matching()` 或 `g.euler_partition()`。

### 7.8 平面图判定、SCC 与拓扑（`Graph` / `DiGraph`）

| 所属 | 签名 | 课本对应 | 返回值 / 口径 |
|---|---|---|---|
| `Graph` | `bool is_planar() const` | 算法 10.1 DMP（p.155）+ 练习 10.5 推广 | 完整 DMP 判定（内部 `detail::dmp_core` / `detail::planar_report`），支持不连通图、块分解、自环与平行边（自环/平行边不影响平面性）。**只返回 `bool`，不输出平面嵌入或面边界列表**；非 2 连通图也可直接测 |
| `DiGraph` | `std::vector<std::vector<int>> strongly_connected_components() const` | 算法 7.2 Tarjan SCC（p.100）/ 算法 7.3 DFSSCC（p.101） | 迭代 Tarjan；内层排序，外层顺序不固定；无向/有向连通口径见 5.8 |
| `DiGraph` | `std::vector<int> topological_sort() const` | 额外补充工具（课本未讲拓扑排序） | Kahn 最小堆，字典序最小拓扑序；有环或自环返回 `{}` |
| `graphlib::detail` | `detail::minimum_weight_perfect_matching(const std::vector<std::vector<double>>& cost)` 返回 `detail::MatchingPairResult{double weight; std::vector<std::pair<int,int>> pairs;}` | 课本 p.83 提到但未展开的精确 MWPPM 替代子程序 | 输入 `k×k` 对称代价矩阵（下标 `0..k-1`）；`k` 为奇数抛 `invalid_argument`；`k==0` 返回空配对；不存在有限完美匹配抛 `invalid_argument`。`k<=20` 用 `O(2^k k²)` 位掩码 DP，`k>20` 用指数 DFS 分支限界。**属于 `detail` 内部命名空间，助教测试建议只通过 `chinese_postman` / `tsp_christofides` 间接验证，或直接小 `k` 验证** |

---

## 8. 性能与规模红线（助教 agent 设计测试规模必读）

### 8.1 最高优先级：邮递员 / Christofides 的奇度点数量上限

虽然结果精确，但 `chinese_postman()` 与 `tsp_christofides()` 中把「多项式加权花算法（MWPPM）」替换成了**精确指数级子程序**（按课程“太过复杂的算法暂不加”约定）：

- 邮递员问题中，参与完美匹配的顶点数是**原图奇度顶点的个数 `k`**。
  - **典型陷阱**：一棵随机树（或随机无向图）通常有 `~n/2` 个奇度点！如果助教生成一棵 `n = 100` 的树去测 `chinese_postman()`，`k ≈ 50`，精确匹配子程序会指数爆炸导致超时。**要测树的最优邮路公式 `2 * sum_w`，请选 `n` 很小或专门构造奇度点很少的树（例如一条长路径加少量分叉，使奇度点 `<= 16`）**——例如纯路径 `0-1-2-...-(n-1)` 只有 2 个奇度点，`n` 取 1000 也能瞬间出结果（其最优值 `= 2 * 边权和 - 两端点最短距离`，可在测试中直接套公式对拍）。
- Christofides 中参与匹配的是 **MST 中奇数度数顶点的个数 `k_tree`**。平面随机点云完全图的 MST 奇度点通常不算太多，但为保证不超时也建议 `n` 控制在几十到一两百以内（若发现超时，优先缩小规模或检查实例奇度点数量）。
- 参考安全线：`k <= 16` 极快（毫秒级）；`16 < k <= 20` 位掩码 DP 仍可接受（单次数百毫秒到秒级，视机器而定）；`k > 20` 进入指数 DFS，可能非常慢，测试请勿踏入。

### 8.2 其他接口常规复杂度与建议规模

| 算法族 | 实现 | 建议测试规模 |
|---|---|---|
| BFS / DFS / 连通分支 / Tarjan 割点桥块 / 二分染色 / SCC | 邻接表线性扫描，迭代栈避免递归爆栈（Tarjan 内部迭代实现） | `n, m` 可达数万（课本伪代码正确性对拍建议 `n <= 10^4` 级别即可） |
| Dijkstra | 二叉堆优先队列 `O(m log n)` | `n` 数千到数万均可 |
| Bellman–Ford | 快照式 `n-1` 轮松弛 `O(nm)`，每轮拷贝距离数组 | `n <= 300, m <= 2000` 内对拍很快 |
| Floyd–Warshall / Johnson | `O(n³)` 三重循环 / `O(n m log n)`（每源一次堆 Dijkstra） | Floyd 建议 `n <= 200`；Johnson 更适合稀疏中等图 |
| Prim / Kruskal | 堆 Prim `O(m log m)` / Kruskal `O(m log m)` | `n, m` 数千轻松 |
| 一般图 Blossom 最大匹配 | 标准缩花/扩花实现 | 测试对拍暴力用 `n <= 12`；性能自测可到 `n` 数百（匹配正确性以互配与已知特殊图最优值验证） |
| 二分匹配（HK / Kuhn） | HK `O(E sqrt(V))`（带分层 BFS），Kuhn `O(nl * E)` | `nl, nr` 数百轻松 |
| `is_planar()`（DMP） | 块分解 + 片段嵌入 | 建议 `n <= 60`（小规模判定极快；非 2 连通或高稠密大图未针对工程极限做特化） |
| 贪心点染色 / 边染色 | 邻接扫描 / DCEC 多轮匹配与欧拉划分 / MG 换色链 | `n <= 100, m <= 500` 对拍很方便 |

---

## 9. 课本《图论与算法》33 个编号伪代码逐项对照表

页码均为课本页脚页码。状态含义：
- **直接公开**：有同名或等价公开方法可直接调用。
- **内部集成**：逻辑完整实现，作为宿主方法的内部子程序运行，不单独暴露成员函数名。
- **未收录**：按课程范围决策不保留在库中（助教请勿调用）。

| 编号 | 算法名称（课本页码） | 状态 | GraphLibrary.h 对应接口 | 口径提示 |
|---|---|---|---|---|
| 算法 2.1 | DFS（p.15） | 直接公开 | `Graph::dfs_order(s)`、`DiGraph::dfs_order(s)` | 只遍历 `s` 可达集，不是全图多源外循环版；返回访问顺序数组 |
| 算法 2.2 | DFSCV（割点，p.19） | 直接公开 | `Graph::articulation_points()` | 已做不连通多根推广，返回升序顶点表；桥用 `bridges()` |
| 算法 2.3 | BFS（p.25） | 直接公开 | `Graph::bfs_order(s)`、`bfs_distances(s)`、`bfs_path(s,t)`（`DiGraph` 同名） | 不可达距离为 `-1` 而非课本 `∞` |
| 算法 3.1 | DFSBpt（判二分图，p.36） | 直接公开 | `Graph::bipartition()`、`is_bipartite()` | 用 BFS 染色实现（等价，支持不连通图）；二分失败返回全 `-1` 而非空向量 |
| 算法 3.2 | Fleury（p.40） | **未收录** | 无（原 `euler_trail_fleury` 已按用户决定删除） | 欧拉链路请用算法 3.3 `euler_trail_hierholzer()` / `euler_trail()` |
| 算法 3.3 | Hierholzer（p.42） | 直接公开 | `Graph::euler_trail_hierholzer()` / `euler_trail()` | 允许孤立点；无解空 `Trail`；无边图 `n>=1` 返回 `{0}` |
| 算法 4.1 | DFSBlk（块/点双连通分量，p.49–50） | 直接公开 | `Graph::biconnected_components()` | 返回点块列表，桥成二元块、孤立点成单点块；内部不重编号 |
| 算法 5.1 | 匈牙利算法（p.60） | 直接公开 | `Graph::hungarian_matching(left, right)` | 需显式传左右部顶点列表；返回无权二分最大匹配 |
| 算法 5.2 | DFSAP（p.61，5.1 内部 DFS 增广子程序） | 内部集成 | 内嵌于 `hungarian_matching`（即 `maximum_bipartite_matching(..., false)`） | 通过 `hungarian_matching` 结果间接验证 |
| 算法 5.3 | HK（Hopcroft–Karp，p.63） | 直接公开 | `Graph::hopcroft_karp_matching(left, right)` 或 `maximum_bipartite_matching(left, right, true)` | 需传 `left, right` |
| 算法 5.4 | HKInit（p.64） | 内部集成 | 内嵌于 `hopcroft_karp_matching`（HK 初始匹配/阶段初始化逻辑） | 不单列公开方法 |
| 算法 5.5 | HKBFS（p.64） | 内部集成 | 内嵌于 `hopcroft_karp_matching` 的分层 BFS 子过程 | 不单列公开方法；另有 p.64–65 文字描述的 HKPaths 也已集成在 HK 中 |
| 算法 6.1 | Dijkstra（p.74） | 直接公开 | `Graph::dijkstra(s)`、`dijkstra_path(s,t)`（`DiGraph` 同名） | 额外给 `parent` 与路径恢复；负权抛 `invalid_argument` |
| 算法 6.2 | Prim（p.78） | 直接公开 | `Graph::prim()` | 不连通图返回生成森林且 `connected=false`（课本默认连通图） |
| 算法 6.3 | Kruskal（p.80） | 直接公开 | `Graph::kruskal()` | 同 Prim 森林口径 |
| 算法 6.4 | Edmonds–Johnson 中国邮递员（p.84） | 直接公开（子程序替换） | `Graph::chinese_postman()` | 结果精确；最小权完美匹配用精确指数级子程序代替多项式版，注意奇度点 `k` 上限；奇度点距离用 Dijkstra（课本 p.84 复杂度分析写 Floyd–Warshall，非负权下结果相同）；要求全图无孤立点连通 |
| 算法 6.5 | 最近邻点 NN（p.87） | 直接公开 | `Graph::tsp_nearest_neighbor(start=0)` | `vertices` 长度 `n` 不含重复起点，权含闭合边；非完全图/无有限权/`n<3` 返回 `found=false` |
| 算法 6.6 | Christofides–Serdyukov（p.89） | 直接公开（子程序替换） | `Graph::tsp_christofides()` | 完美匹配用精确指数级子程序替代多项式版，度量权下 1.5 近似与精确最优匹配均成立；规模限制见第 8 节 |
| 算法 7.1 | 计算强连通定向（p.99） | 直接公开 | `Graph::strong_orientation()` | 返回 `std::optional<DiGraph>`；不可定向（不连通或含桥）为 `nullopt` |
| 算法 7.2 | Tarjan SCC（p.100） | 直接公开 | `DiGraph::strongly_connected_components()` | 用 Tarjan 覆盖两种 SCC 伪代码目标；外层顺序不固定 |
| 算法 7.3 | DFSSCC（p.101） | 直接公开 | `DiGraph::strongly_connected_components()` | 同上（采用 Tarjan 一次 DFS 实现，数学结果与 DFSSCC 相同） |
| 算法 7.4 | Ford–Fulkerson（p.110） | 直接公开（返回值口径收窄） | `FlowNetwork::max_flow_ford_fulkerson(s, t)` | 只返回最大流值 `long long`（整数容量），不返回逐弧流量函数 `f`；不改原网络 |
| 算法 8.1 | 最小边覆盖集（p.118） | 直接公开 | `Graph::minimum_edge_cover()` | 无孤立点前提（违反抛 `invalid_argument`）；看 `edge_ids` 而非 `mate` |
| 算法 8.2 | 极大边独立集（p.120） | 直接公开 | `Graph::maximal_matching()`、`edge_dominating_set_approx()` | 返回**边 ID** 列表，用于最小边支配集 2-近似 |
| 算法 8.3 | 最大点独立集近似（p.126） | 直接公开 | `Graph::maximum_independent_set_approx()` | 采用课本“每轮重算最小邻居度”的主版；返回**顶点 ID** 列表 |
| 算法 8.4 | 最小点覆盖集近似（p.129） | 直接公开 | `Graph::minimum_vertex_cover_approx()` | 极大匹配端点法（2-近似），返回**顶点 ID** 列表，非精确最小点覆盖 |
| 算法 8.5 | 最小点支配集近似（p.130） | 直接公开 | `Graph::minimum_dominating_set_approx()` | 每轮最大度删闭邻域，返回**顶点 ID** 列表 |
| 算法 9.1 | DCEC（p.136） | 直接公开 | `Graph::bipartite_edge_coloring()` / `dcec_edge_coloring()` | **颜色 `0..Δ-1`（课本 `1..Δ`）** |
| 算法 9.2 | MDMatching（p.137） | 内部集成 | `bipartite_edge_coloring()` 内部 `mdmatching` 子过程（基于子集 HK 匹配） | 不单独暴露 `md_matching()` 方法 |
| 算法 9.3 | EulerPartition（p.138） | 内部集成 | `bipartite_edge_coloring()` 内部欧拉划分 lambda | 不单独暴露 `euler_partition()` 方法 |
| 算法 9.4 | Misra–Gries（p.140–141） | 直接公开 | `Graph::misra_gries_edge_coloring()`，便利分派 `edge_coloring()` | 简单图前提；颜色 `0..Δ`（0-based） |
| 算法 9.5 | 正常顶点染色近似（p.147） | 直接公开 | `Graph::greedy_vertex_coloring()` | 按度降序+最小可用色；颜色 `0..Δ`（0-based）；允许重边、禁自环 |
| 算法 10.1 | DMP（p.155） | 直接公开（仅判定口径） | `Graph::is_planar()`（内部 `detail::dmp_core` / `planar_report`） | 已按练习 10.5 推广到任意图；公开只返回 `bool`，**不输出平面嵌入/面边界** |

### 课本正文其他非编号算法 / 课后练习常见诉求在本库中的获取方式

| 课本需求 | 本库用法 |
|---|---|
| 树判定（p.33） | `g.is_tree()` |
| 欧拉迹存在性判定并输出（练习 3.22） | `g.euler_trail()`，用 `.empty()` 或 `!t.vertices.empty()` 判断存在性 |
| 点/边导出子图（1.3.1） | `g.vertex_induced_subgraph(vs)` / `g.edge_induced_subgraph(es)`（紧凑重编号，见 5.1） |
| 补图（p.10） | `g.complement()` |
| 共顶点集交、并（p.10） | `graph_intersection(g, h)` / `graph_union(g, h)` |
| 课本删边 `G − E'`（保留全部顶点） | `graph_difference(g, edges_subset_graph)`（`edges_subset_graph` 为同 `n` 的辅助图，见 5.9） |
| 桥判定（p.22） | `g.bridges()` 是否包含目标边 ID，或直接用返回列表 |
| 多源多汇流网络转化（p.112） | `fn.multi_source_sink_max_flow(sources, sinks)` |
| 最小权完美匹配 MWPPM（p.83） | 课本自述“算法较为复杂，这里不展开介绍”，属“太过复杂暂不加”范围；库内仅有精确指数级 `detail::minimum_weight_perfect_matching` 供邮递员/Christofides 内部调用 |

### 库中有、但课本正文未讲授（或仅课外阅读提及）的补充接口

- **课本完全没有**：`johnson()`（Johnson 全源最短路；注意课本里出现的“约翰逊”是邮递员算法合作者 E. L. Johnson，不是全源最短路）、`max_flow_dinic()` / `max_flow()`（Dinic 最大流）、`topological_sort()`（拓扑排序）。
- **课外阅读灰框提及**：`bellman_ford()`（p.75/p.104 课外阅读）、`floyd_warshall()`（一般介绍在 p.76/p.104 课外阅读，6.3.2 正文 p.84 复杂度分析点名引用）。
- **便利封装/别名**：`edge_coloring()`（二分→DCEC、非二分→MG 自动分派）、`blossom_matching()`、`dcec_edge_coloring()`、`maximum_bipartite_matching()`、`dijkstra_path()`、`bfs_path()` 等。

这些接口均已实现并纳入测试，助教 agent 若只做课本正文考核可以不测它们；若调用，行为完全遵循本文档。

---

## 10. 刻意未收录 / 不提供的内容（防止 agent 幻觉调用）

以下接口**在当前 `GraphLibrary.h` 中不存在**，测试代码调用它们会导致编译失败（`has no member named ...`）：

1. `euler_trail_fleury()`（算法 3.2 Fleury，用户明确决定不要）
2. `edge_connectivity()` / `vertex_connectivity()`（课本 p.55 连通度归约最大流，用户明确决定不要；测试连通度可用 `FlowNetwork` 按 Menger 定理自行建模，或按删边/删点暴力）
3. `condensation()`（强连通分量浓缩图构造，p.98/p.103 练习，用户明确决定不要；可用 `strongly_connected_components()` 自行聚合）
4. `hamiltonian_path()` / `hamiltonian_cycle()`（精确回溯求解器，课本正文未给回溯伪代码，用户明确决定不要）
5. 多项式时间加权最小权完美匹配公开方法（花算法 LP 变体；课本 p.83 明说不展开）
6. `md_matching()` / `euler_partition()` 独立公开成员函数（逻辑内嵌于 DCEC）
7. 最大流逐弧流量 `f` 返回、残量网络快照、公开最小割 `(S,T)` 顶点集方法（如 `min_cut()` 不存在；可自行在 `FlowNetwork` 上按容量约束测试流值，或用最小割暴力枚举小图容量上界对比）
8. 平面嵌入坐标 / 面边界顶点列表输出（`is_planar()` 只给布尔判定）
9. 带权分配版匈牙利算法（`hungarian_matching` 是无权二分最大匹配；带权小匹配可借助 `detail` 下精确匹配子程序或自行建模）
10. 单独的 `is_forest()`、`are_connected(u,v)`、`is_strongly_connected()`、`is_weakly_connected()`、`remove_edge()` / `remove_vertex()` 原地删除方法。可用组合表达式替代：
    - `is_forest`：`g.is_tree()` 的森林版判据为 `g.edge_count() == g.vertex_count() - (int)g.connected_components().size()`（无重边自环简单图下）。
    - 两点无向连通：`g.bfs_distances(u)[v] != -1`。
    - 有向可达：`dg.bfs_distances(u)[v] != -1`。
    - 强连通判定：`n > 0 && dg.strongly_connected_components().size() == 1`。
11. 邻接矩阵 / 关联矩阵导出方法、图不交并 `G+H` 与联 `G∨H` 方法（均可由 `edges()` 和 `add_edge` 在测试侧几行代码构造）。

---

## 11. 给助教 agent 写自定义测试时的建议模板

1. **复用测试入口思路**：直接包含 `GraphLibrary.h`，用 `g++ -std=c++17 -O2 -Wall -Wextra -I<库目录> your_test.cpp -o your_test` 编译运行（注意输出可执行文件放到临时目录或 `tests/` 下，不要覆盖根目录 `DFSSCC.exe`）。
2. **不要用会被 `-DNDEBUG` 屏蔽的 `assert`** 作为唯一判据：仿照 `tests/test_graph_library.cpp` 里的 `CHECK(cond)` 宏，失败时抛异常或打印非零退出码。
3. **优先检查数学不变量而非唯一解**（多数算法输出不唯一）：
   - 最短路：比距离矩阵/向量（`almost_equal`），或验证路径边权之和等于距离、路径端点正确。
   - MST：验证 `edge_ids.size() == n - 1`（连通图）、无环（自建 DSU 检查）、边都在原图且总权等于 `weight`、Prim 与 Kruskal 总权相等。
   - 匹配/覆盖/染色/欧拉迹：检查结构合法性 + 基数关系或近似比，而不是比对具体边序。
   - 随机小规模对拍：用 `std::mt19937` 固定种子（保证可复现），小图用暴力枚举（位掩码最大匹配、最小割枚举子集、TSP `next_permutation`）做 ground truth。
4. **异常测试**：用 `try { ...; 失败; } catch (const 期望异常类型&) { 通过; }` 的显式模式验证上文各表列出的 `std::out_of_range` / `std::invalid_argument` / `std::domain_error`，注意区分不同异常类型（它们都继承自 `std::exception`，不要笼统只 catch `std::exception` 就认为类型对）。

---

## 12. 本次范围调整说明

- 按用户决定，从 `GraphLibrary.h` 中删除了 5 组共 6 个方法：`euler_trail_fleury`、`edge_connectivity`、`vertex_connectivity`、`condensation`、`hamiltonian_path`、`hamiltonian_cycle`（纯删除，无内部调用依赖）。本 README 与测试脚本均已同步，不再引用这些方法。
- 测试过程中额外修复了 `graph_intersection` 内部临时 `used` 数组容量的一处笔误（原按 `a.edge_count()` 分配却用 `b` 的边 ID 索引，当 `b` 边数多于 `a` 时存在越界风险；现按 `b.edge_count()` 分配，并加入了对应回归测试用例）。算法数学语义未作任何改动。
