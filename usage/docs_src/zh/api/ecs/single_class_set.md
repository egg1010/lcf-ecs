---
id: single_class_set
title: "ecs::single_class_set — 单组件集合"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 4
icon: S
header: "ecs/storage/single_class_set.hpp"
---
管理单一类型组件的存储。稀疏表为扁平 `sparse_entry` 数组（8B/条目：dense 索引 + version），`dense_invalid` 兼作墓碑标记，单次内存访问完成判活与取值。

## sparse 访问

| 接口 | 说明 |
|------|------|
| `sparse_dense_at(uint32_t idx)` | 获取稀疏条目的 dense 索引，不存在返回 `dense_invalid` (0xFFFFFFFF) |
| `sparse_version_at(uint32_t idx)` | 获取稀疏条目的 version，不存在返回 0 |
| `dense_invalid` | 无效 dense 索引常量（0xFFFFFFFF） |
| `get_sparse_size()` | 稀疏表已使用的最大索引+1 |
| `clear_hot_set()` | 清空热集缓存（调试用，正常使用无需手动调用） |
| `bump_pool_version()` | 递增池版本号，使所有热集缓存自动失效 |

## 构造与赋值

| 接口 | 说明 |
|------|------|
| `single_class_set()` | 默认构造 |
| `single_class_set(size_t capacity)` | 预留容量构造 |
| `single_class_set(entity e, T&& object)` | 实体+对象构造 |
| `single_class_set(single_class_set&&)` | 移动构造 |
| `operator=(single_class_set&&)` | 移动赋值 |

> 注：`single_class_set` 禁止拷贝。

## 添加组件

| 接口 | 说明 |
|------|------|
| `add(entity, T)` | 添加/覆盖组件（已存在则替换） |
| `add_batch(span<const entity>, span<const T>)` | 批量添加（span 版本） |
| `add_batch(const class_pool<entity>&, const class_pool<T>&)` | 批量添加（左值引用） |
| `add_batch(class_pool<entity>&&, class_pool<T>&&)` | 批量添加（右值引用，移动语义） |

## 运行期 def 组件（type_id::register_type_def 注册的类型）

| 接口 | 说明 |
|------|------|
| `add_def(entity, def_id, const type_def&, const void* data)` | 添加 def 组件（平凡类型按字节复制；非平凡类型调用注册的 `copy_construct`；首次调用惰性初始化 def 池） |
| `get_def_ptr(entity)` | 获取 def 组件指针（hot set 快速路径） |
| `get_def_ptr(entity) const` | const 版本 |
| `get_def_element(dense_index)` | 按 dense 索引直接访问（遍历用） |
| `get_def_element(dense_index) const` | const 版本 |

## 获取组件

| 接口 | 说明 |
|------|------|
| `get_ptr<T>(entity)` | 获取组件指针（带有效性、type_id、版本号检查） |
| `get_ptr<T>(entity) const` | const 版本 |
| `get_ptr_fast<T>(entity)` | 快速获取（跳过 type_id 检查，经缓存指针寻址） |
| `get_ptr_fast<T>(entity) const` | const 版本 |
| `get_ptr_raw<T>(entity)` | 零检查获取（调用者保证 entity 有效） |
| `get_ptr_raw<T>(entity) const` | const 版本 |
| `get_version(uint32_t entity_index)` | 获取实体版本号 |
| `get_version_unchecked(uint32_t entity_index)` | 无检查获取版本号 |
| `prefetch_ptr_batch(const entity*, size_t)` | 批量预取 sparse 条目 |
| `prefetch_ptr_data<T>(entity)` | 预取组件数据（按 entity，需先加载 sparse 条目） |
| `get_ptr_batch(const entity*, T**, size_t)` | 批量查询组件指针（裸指针 + 长度） |

> 查询接口（`get_ptr` / `get_ptr_fast` / `get_ptr_batch`）查不到时返回 `nullptr`：实体句柄无效、实体不含该组件（含软删除与版本号不匹配）、`T` 与集合类型不一致。不触发编译期断言，也不产生运行期报错。

> `select_primary_set(sets, count, out_index = nullptr)` 为静态辅助：在候选集合列表中选出 `size()` 最小者作为遍历主集，返回该集合指针，`out_index` 可选回填命中下标；空指针项被跳过，全空时返回 `nullptr`（下标回填 0）。

## 删除与清空

| 接口 | 说明 |
|------|------|
| `hard_remove(entity)` | 硬删除（交换删除；def 池与模板池通用） |
| `soft_remove(entity)` | 软删除（仅清除 sparse 条目，不移动组件；死槽登记后可被 `add` 复用；墓碑数超阈值时自动回收） |
| `compact()` | 密度回收：活条目前压、墓碑物理移除并补发 `on_remove` 回调（迭代期禁止调用） |
| `clear()` | 清空所有数据 |

> `soft_remove` 墓碑的物理移除延迟到 `compact`（手动或阈值自动触发，阈值为 `max(n/4, 64)`）；`remove→add` 循环通过死槽复用保持物理槽位有界。

## 容量与查询

| 接口 | 说明 |
|------|------|
| `size()` | 物理槽位数（含软删除墓碑） |
| `live_count()` | 活条目数（O(1)，随添加/删除维护） |
| `tombstone_count()` | 软删除墓碑数（O(1)） |
| `has_tombstones()` | 是否存在软删除死槽（O(1)，视图分派用） |
| `empty()` | 是否为空 |
| `increase_capacity(capacity)` | 预留容量 |
| `set_hot_set_capacity(entries)` | 设置热集容量（2 的幂，非 2 的幂被拒绝；调整后热集清空） |
| `hot_set_capacity()` | 获取当前热集容量 |
| `get_type_id_value()` | 获取类型 ID 值 |
| `get_typed_pool_ptr<T>()` | 获取类型化组件池指针（带 type_id 检查） |
| `get_typed_pool_ptr<T>() const` | const 版本 |
| `add/remove` 系列接口返回值 | `operating_message`，失败时带错误码与级别 |
| `get_entity_indices()` | 获取实体索引数组（dense 数组） |
| `get_entity_indices() const` | const 版本 |
| `get_entity_versions()` | 获取实体版本号数组 |
| `get_entity_versions() const` | const 版本 |
| `get_pool_version()` | 获取组件池版本号（持久化视图自动同步用） |

## 使用

```cpp
single_class_set set;
entity e1(1, 1);
set.add(e1, Position{10, 20});

Position* p = set.get_ptr<Position>(e1);
Position* pf = set.get_ptr_fast<Position>(e1);  // 快速
set.soft_remove(e1);  // 软删除（O(1)，墓碑延迟回收，add 自动复用死槽）
set.compact();        // 密度回收（活条目前压，墓碑物理移除；超阈值时 soft_remove 自动触发）
set.hard_remove(e1);  // 硬删除（swap-pop，立即移除）
set.set_hot_set_capacity(4096);  // 调整热集容量（2 的幂）

// 批量添加
class_pool<entity> ents = {entity(2,1), entity(3,1)};
class_pool<Position> comps = {Position{1,2}, Position{3,4}};
set.add_batch(ents, comps);
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| `soft_remove` 后依赖 `size()` 统计存活数 | `size()` 为物理槽位数（含墓碑） | 用 `live_count()` 获取存活数，`tombstone_count()` 获取墓碑数 |
| 迭代中调用 `compact()` | 会破坏迭代器位置 | 手动 `compact()` 在迭代外调用；自动回收在迭代期自动延后 |
| 在需要频繁增删时只用 `hard_remove` | 每次交换删除 但破坏顺序 | 可接受顺序变化时用 `hard_remove`，需保持顺序时用 `soft_remove`（自动回收保持密度） |
| 拷贝 `single_class_set` | 禁止拷贝 | 使用移动语义 |
| 批量增删后手动调用 `clear_hot_set` | 不必要，pool_version 自动递增已使缓存失效 | 正常使用无需手动调用；调试场景可用 `clear_hot_set()` 强制清空 |
| 依赖 `sparse_dense_at` 返回值判断条目是否存在 | 需检查返回值是否等于 `dense_invalid` | 检查 `sparse_dense_at(idx) != dense_invalid`，或使用 `get_ptr` 系列接口 |
| 用 `get_ptr<T>` 的返回值区分“实体无效”与“组件不存在” | 实体句柄失效、实体未挂载该组件都返回 `nullptr` | 判活由 `manager::is_entity_valid` 负责，组件查询用 `get_ptr` 系列 |
