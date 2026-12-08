window.DOCS_DATA = window.DOCS_DATA || {};

window.DOCS_DATA['spatial_hash'] = {
  id: 'spatial_hash',
  title: "ecs::spatial_hash\\<Coord, Dim> — 空间哈希",
  category: 'ecs',
  icon: 'E',
  order: 45,
  content: `## ecs::spatial_hash\\<Coord, Dim> — 空间哈希

命名空间 \`ecs\`。所有接口 \`noexcept\`。按 entity 键控的空间索引（碰撞 broadphase）：维护实体的位置，提供 AABB / 半径 / 邻居 / 候选对查询。独立于 ECS storage，可单独使用。单线程组件。

### 模板参数与类型

| 参数/类型 | 说明 |
|------|------|
| \`Coord\` | 坐标标量，必须为浮点类型（默认 \`float\`），否则编译错误 |
| \`Dim\` | 维度，必须在 [1, 4] 内（默认 2），否则编译错误 |
| \`position_type\` | \`std::array<Coord, Dim>\`，所有位置接口的输入/输出类型 |
| \`cell_coord_type\` | \`std::array<int64_t, Dim>\`，网格单元坐标类型 |

负坐标与极大有限坐标可安全使用；位置含 NaN / 无穷视为非法参数。

### 构造

| 接口 | 说明 |
|------|------|
| \`spatial_hash()\` | 默认构造，\`cell_size = 1\` |
| \`explicit spatial_hash(Coord cell_size, operating_message* om = nullptr)\` | 指定单元边长；\`cell_size\` 非正或非有限时上报 \`invalid_argument\` 并兜底为 1；\`om\` 为注入的外部错误对象，空则用内部对象 |
| \`spatial_hash(Coord cell_size, operating_message& om)\` | 引用注入重载 |

### 修改

| 接口 | 说明 |
|------|------|
| \`insert(entity e, const position_type& p)\` | 插入实体及位置，成功返回 true；实体无效 / 位置非有限 / 重复插入 / 容量超限返回 false 并上报 |
| \`update(entity e, const position_type& p)\` | 更新已插入实体的位置；实体未插入返回 false（\`not_found\`）；容量失败时旧状态完整保留 |
| \`remove(entity e)\` | 移除实体；实体无效或未插入返回 false 并上报 |
| \`clear()\` | 清空全部实体与单元 |
| \`reserve(size_t n)\` | 预留容量；\`n = 0\` 不生效，超大值收敛到上限 |

### 查询（回调版）

回调版返回命中条数；查询为 const 操作。

| 接口 | 回调签名 | 说明 |
|------|---------|------|
| \`query_aabb(const position_type& min, const position_type& max, Fn&& fn) const\` | \`fn(entity)\` | 轴对齐包围盒查询，**含边界**；任一分量 \`min > max\` 静默返回 0；min/max 非有限上报 \`invalid_argument\` 返回 0 |
| \`query_radius(const position_type& center, Coord r, Fn&& fn) const\` | \`fn(entity)\` | 半径查询，距离平方 ≤ r² 命中（含边界）；\`r < 0\` 或 center/r 非有限上报 \`invalid_argument\` 返回 0 |
| \`for_each_neighbor(entity e, Coord r, Fn&& fn) const\` | \`fn(entity)\` | 以 e 的当前位置为中心的半径邻居，**排除 e 自身**，返回邻居数；e 无效 / 未插入 / r 非法时返回 0 并上报 |
| \`query_pairs(Fn&& fn) const\` | \`fn(entity a, entity b)\` | broadphase 候选对：仅报告位于同一或相邻单元（各维单元坐标差 ≤ 1）的实体对，每无序对恰好一次，返回对数；不足 2 个实体返回 0 |

### 查询（std::vector 输出版）

结果**追加**到输出容器，不清空原有内容；返回追加条数。

| 接口 | 说明 |
|------|------|
| \`query_aabb(min, max, std::vector<entity>& out) const\` | AABB 查询结果追加到 \`out\` |
| \`query_radius(center, r, std::vector<entity>& out) const\` | 半径查询结果追加到 \`out\` |
| \`query_pairs(std::vector<std::pair<entity, entity>>& out) const\` | 候选对追加到 \`out\` |

### 观察

| 接口 | 说明 |
|------|------|
| \`size()\` | 已插入实体数 |
| \`empty()\` | 是否为空 |
| \`cell_count()\` | 当前占用单元数 |
| \`cell_size()\` | 单元边长（构造兜底后的实际值） |
| \`contains(entity e) const\` | 是否已插入；纯查询，不上报错误 |
| \`position_of(entity e) const\` | 返回 \`const position_type*\`；无效或未插入返回 \`nullptr\`，不上报错误 |
| \`message()\` / \`message() const\` | 当前错误上报对象（注入的外部对象或内部对象） |

### 错误上报

失败经 \`message()\` 返回的 operating_message 上报（warn 级，首个失败粘滞，\`reset()\` 后可继续）：

| 错误码 | 触发条件 |
|--------|---------|
| \`om_err_invalid_entity\` | insert/update/remove/for_each_neighbor 传入无效实体 |
| \`om_err_invalid_argument\` | 位置/半径非有限、半径为负、cell_size 非正或非有限 |
| \`om_err_already_exists\` | insert 重复插入同一实体 |
| \`om_err_not_found\` | update/remove/for_each_neighbor 的实体未插入 |
| \`om_err_capacity_exceeded\` | insert/update 容量超限 |

### 使用

\`\`\`cpp
using ecs::spatial_hash;
using ecs::entity;
using pos2 = std::array<float, 2>;

spatial_hash<float, 2> grid(10.0f);    // 单元边长 10
grid.reserve(1024);

entity a(1, 1), b(2, 1), c(3, 1);      // 实体通常来自 manager::create_entity()
grid.insert(a, pos2{0.0f, 0.0f});
grid.insert(b, pos2{5.0f, 5.0f});
grid.insert(c, pos2{100.0f, 100.0f});

// 移动后更新
grid.update(a, pos2{4.0f, 4.0f});

// AABB 查询（回调版，含边界）
size_t hits = grid.query_aabb(pos2{0.0f, 0.0f}, pos2{10.0f, 10.0f},
    [](entity e) { /* 命中 a、b */ });

// 半径查询（std::vector 输出版，追加不清空）
std::vector<entity> near;
grid.query_radius(pos2{4.0f, 4.0f}, 3.0f, near);   // a、b

// 邻居查询（排除自身）
size_t n = grid.for_each_neighbor(a, 3.0f, [](entity other) { /* b */ });

// broadphase 候选对
grid.query_pairs([](entity x, entity y) { /* narrowphase 精确检测 */ });
std::vector<std::pair<entity, entity>> pairs;
grid.query_pairs(pairs);

// 观察
bool has = grid.contains(a);
const pos2* p = grid.position_of(a);   // 指向内部位置，update/remove/clear 后失效
size_t cells = grid.cell_count();

// 错误检查
grid.insert(a, pos2{0.0f, 0.0f});      // false，重复插入
if (!grid.message())
{
    // grid.message().code() == om_err_already_exists.code
    grid.message().reset();
}

// 非法 cell_size 兜底
operating_message om;
spatial_hash<float, 2> fallback(0.0f, om);   // 上报 invalid_argument
fallback.cell_size();                        // 1（兜底值）

// 三维 / 双精度
spatial_hash<double, 3> volume(2.0);
volume.insert(a, std::array<double, 3>{1.0, 2.0, 3.0});

grid.remove(a);
grid.clear();
\`\`\`

### 不要做什么

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 对已插入实体再次 \`insert\` 移动位置 | 返回 false（\`already_exists\`），位置不变 | 用 \`update\` |
| 对未插入实体 \`update\` | 返回 false（\`not_found\`） | 先 \`insert\`，或 \`contains\` 判断 |
| 缓存 \`position_of\` 指针跨越 update/remove/clear | 指针失效 | 每次使用前重新获取 |
| 期望 \`query_pairs\` 报告所有实体对 | 只报告同单元或相邻单元的候选对 | 需要全对时自行枚举，或增大 \`cell_size\` |
| 期望 vector 输出版清空容器 | 结果追加不清空 | 复用前自行 \`out.clear()\` |
| 传入 NaN / 无穷位置或负半径 | 上报 \`invalid_argument\`，查询返回 0 | 调用前校验数值有限 |
| 用 \`query_aabb\` 时 min > max | 静默返回 0，不上报 | 保证 min 各分量 ≤ max |
| 多线程同时操作同一 spatial_hash | 单线程组件，无内部同步 | 每线程一个实例，或经 thread 模块串行化 |
| 查询回调内修改本索引 | 遍历状态被破坏 | 先收集结果，查询结束后再修改 |

---
`
};