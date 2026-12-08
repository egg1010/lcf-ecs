window.DOCS_DATA = window.DOCS_DATA || {};

window.DOCS_DATA['resource_cache'] = {
  id: 'resource_cache',
  title: "resource_cache\\<T> — 句柄资源缓存",
  category: 'containers',
  icon: 'H',
  order: 25,
  content: `## resource_cache\\<T> — 句柄资源缓存

无命名空间。所有接口 \`noexcept\`。句柄式通用资源缓存：\`acquire\` 构造资源并返回代际句柄，\`get\` 凭句柄访问，\`release\` 析构并回收槽位。独立于 ECS，可用于纹理、音频、脚本等任意资源类型。单线程组件。

**代际安全**：每个槽位带代际号，\`release\`/\`clear\` 后代际递增，旧句柄立即失效——\`get\` 返回 \`nullptr\`，不会访问到复用同一槽位的新资源；双重 \`release\` 安全拒绝（返回 false）。

> 注：底层存储分配/扩容失败时输出 OOM 诊断（错误码 \`out_of_memory\`）、通知已注册的 OOM 钩子后终止程序。

### resource_handle — 资源句柄

可平凡复制的聚合类型，可按值存放与比较。

| 接口 | 说明 |
|------|------|
| \`uint32_t index\` | 槽位索引 |
| \`uint32_t generation\` | 代际号，区分槽位的历次占用 |
| \`static constexpr uint32_t invalid_index\` | 无效索引哨兵（\`UINT32_MAX\`） |
| \`valid()\` | 仅检查 \`index != invalid_index\`；句柄是否仍指向存活资源由 \`resource_cache::contains\` 判定 |
| \`operator==\` / \`operator!=\` | 比较 index 与 generation 两个字段 |
| \`invalid_resource_handle\` | 全局无效句柄常量 \`{invalid_index, 0}\` |

### resource_cache 接口

#### 构造与配置

| 接口 | 说明 |
|------|------|
| \`resource_cache()\` | 默认构造（空） |
| \`explicit resource_cache(operating_message& message)\` | 注入外部错误上报对象；不注入则写入内部对象，经 \`message()\` 读取 |
| \`reserve(size_t slot_count)\` | 预留槽位容量（不改变存活数） |
| \`set_slot_limit(size_t limit)\` | 槽位总数上限（含空闲槽）；超过 \`invalid_index\` 的值收敛到 \`invalid_index\`；上限只限制新槽开辟，不影响已有句柄 |
| \`slot_limit()\` | 当前槽位上限 |

#### 资源管理

| 接口 | 说明 |
|------|------|
| \`acquire(Args&&... args)\` | 在空闲槽或新槽原地构造 \`T\`，返回代际句柄；达到上限且无空闲槽时返回 \`invalid_resource_handle\` 并上报 |
| \`get(resource_handle)\` | 返回 \`T*\`（const 重载返回 \`const T*\`）；句柄无效/越界/代际不符/槽未构造返回 \`nullptr\` 并上报 |
| \`contains(resource_handle) const\` | 存活判定（含代际校验）；查询接口不上报错误 |
| \`release(resource_handle)\` | 析构资源并回收槽位，代际递增使旧句柄立即失效；无效/陈旧/重复释放返回 false 并上报 |
| \`clear()\` | 析构全部存活资源；保留槽位容量与代际历史，旧句柄全部失效 |

#### 状态与遍历

| 接口 | 说明 |
|------|------|
| \`size()\` | 存活资源数 |
| \`empty()\` | 是否无存活资源 |
| \`capacity()\` | 存储容量 |
| \`slot_count()\` | 已开辟槽位高水位（含空闲槽） |
| \`for_each(F&& f)\` / \`for_each(F&& f) const\` | 遍历存活资源，调用 \`f(T&)\`（const 版 \`f(const T&)\`） |
| \`for_each_with_handle(F&& f)\` / const 重载 | 带句柄遍历，调用 \`f(resource_handle, T&)\`，按真实槽位索引、跳过空洞 |
| \`message()\` / \`message() const\` | 当前错误上报对象（注入的外部对象或内部对象） |

类型别名：\`value_type = T\`、\`handle_type = resource_handle\`。

### 错误上报

失败经 \`message()\` 返回的 operating_message 上报（error 级，首个失败粘滞，\`reset()\` 后可继续）；成功路径零写入：

| 错误码 | 触发条件 |
|--------|---------|
| \`om_err_capacity_exceeded\` | \`acquire\` 达到槽位上限且无空闲槽 |
| \`om_err_invalid_argument\` | \`get\`/\`release\` 传入无效句柄（index 为哨兵） |
| \`om_err_out_of_range\` | 句柄 index 超出已开辟槽位 |
| \`om_err_version_mismatch\` | 代际不符（资源已释放或槽位已被新资源复用） |
| \`om_err_not_found\` | 代际匹配但槽位未构造 |

\`contains\` 与 \`resource_handle::valid\` 为纯查询，不上报错误。

### 使用

\`\`\`cpp
struct texture { int w; int h; };

resource_cache<texture> cache;
cache.reserve(64);                     // 预留槽位
cache.set_slot_limit(1024);            // 最多 1024 个槽位

// 获取资源
resource_handle h = cache.acquire(texture{256, 256});
if (h.valid())
{
    texture* t = cache.get(h);
    t->w = 512;
}

// 存活判定（不上报错误）
bool alive = cache.contains(h);

// 释放：旧句柄立即失效
cache.release(h);
cache.get(h);                          // nullptr（代际不符）
cache.release(h);                      // false，双重释放安全拒绝

// 槽位复用不影响旧句柄
resource_handle h2 = cache.acquire(texture{64, 64});
cache.get(h);                          // 仍为 nullptr，不会访问到 h2 的资源
cache.contains(h2);                    // true

// 遍历
cache.for_each([](texture& t) { t.w *= 2; });
cache.for_each_with_handle([](resource_handle rh, texture& t) {
    // rh 为当前存活资源的真实句柄
});

// 注入外部错误对象
operating_message om;
resource_cache<texture> shared_cache(om);
resource_handle bad = shared_cache.acquire(texture{1, 1});
shared_cache.release(bad);
shared_cache.get(bad);                 // nullptr
if (!om) { /* om.code() == om_err_version_mismatch.code */ om.reset(); }

// 状态
size_t n = cache.size();               // 存活数
size_t slots = cache.slot_count();     // 已开辟槽位（含空闲）
cache.clear();                         // 全部旧句柄失效
\`\`\`

### 不要做什么

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 用 \`handle.valid()\` 判断资源存活 | 只检查哨兵索引，不校验代际 | 用 \`cache.contains(handle)\` |
| \`release\` 后继续用旧句柄访问 | 代际已递增，\`get\` 返回 nullptr | 释放后丢弃句柄或置 \`invalid_resource_handle\` |
| 缓存 \`get\` 返回的指针跨越 \`release\`/\`clear\` | 资源已析构，指针悬空 | 每次使用前重新 \`get\`，或保证生命周期内不释放 |
| 依赖重复 \`release\` 崩溃或抛异常 | 安全拒绝，返回 false 并上报 | 检查返回值，或先 \`contains\` |
| 查询失败后不 \`reset()\` 错误对象继续判错 | 首个失败粘滞，后续错误码不更新 | 处理完错误后 \`message().reset()\` |
| 期望 \`set_slot_limit\` 淘汰已有资源 | 上限只限制新槽开辟 | 主动 \`release\`/\`clear\` |
| 多线程同时操作同一 cache | 单线程组件，无内部同步 | 每线程一个 cache，或经 thread 模块串行化 |
| 遍历回调内 \`acquire\`/\`release\` 本 cache | 槽位状态在遍历中变化 | 先收集句柄，遍历结束后再修改 |

---
`
};