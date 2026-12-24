---
id: manager
title: "ecs::manager — ECS 管理器"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 1
icon: M
header: "ecs/manager.hpp"
---
ECS 核心管理类，管理实体和所有组件集合。

> 注：`manager` 可移动，禁止拷贝。
>
> 本章示例中的 `error` 均为同一作用域内复用的 `operating_message` 对象：`operating_message error;`。失败时库写码、级别与站点，成功时不读写该对象。

## 最小使用

```cpp
struct Position { float x, y; };
struct Velocity { float dx, dy; };

ecs::manager mgr;
mgr.preallocate_entities(1024);

ecs::entity e = mgr.create_entity();
mgr.add(e, Position{1.0f, 2.0f});
mgr.add(e, Velocity{3.0f, 4.0f});

Position* p = mgr.get_ptr<Position>(e);      // 实体无效或未挂载时为 nullptr
if (p) { p->x += 1.0f; }

mgr.view<Position, Velocity>().for_each([](Position& pos, Velocity& vel) {
    pos.x += vel.dx;
    pos.y += vel.dy;
});

(void)mgr.delete_entity(e);
```

## 按任务查接口

| 我想… | 去看 |
|------|------|
| 启动阶段预留容量 | [预分配接口](#预分配接口) |
| 创建或删除实体 | [实体管理](#实体管理) |
| 添加组件、批量添加 | [添加组件](#添加组件) |
| 取组件指针、批量查询 | [获取组件](#获取组件) |
| 判断组件是否存在 | [组件存在性查询](#组件存在性查询) |
| 遍历实体与组件 | [View系统](#view-系统) |
| 分组并连续排布 | [Group系统](#group-系统) |
| 运行期组合查询 | [runtime_view](#runtime_view) |
| 监听增删事件 | [生命周期信号](#生命周期信号) |

跨帧延迟增删实体或组件见 [command_buffer](command_buffer)。

## 预分配接口

所有高层预分配接口统一以 `preallocate_` 前缀命名，在启动阶段一次性预留容量，避免运行期扩容。各项互相独立，按需调用。

| 接口 | 说明 |
|------|------|
| `preallocate_entities(count)` | 预分配实体到池中（同时抬升各组件集合容量） |
| `preallocate_components<T>(capacity)` | 预留组件 T 的集合容量 |
| `preallocate_mask_blocks(num_blocks)` | 预分配每实体掩码块数（每块 64 种组件，注册组件前调用） |

```cpp
ecs::manager mgr;
mgr.preallocate_entities(100000);
mgr.preallocate_components<Position>(100000);
mgr.preallocate_components<Velocity>(50000);
mgr.preallocate_mask_blocks(2);
```

## 实体管理

| 接口 | 说明 |
|------|------|
| `create_entity()` | 创建实体（优先使用预分配池） |
| `is_entity_valid(entity)` | 检查实体有效性（版本号匹配） |
| `delete_entity(entity)` | 删除实体及其全部组件（释放 ID，递增版本号），返回 `operating_message` |
| `delete_entity_batch(entities, size_t& deleted_count)` | 批量删除实体，跳过无效句柄并上报错误，返回 `operating_message` |
| `clear_entity(entity)` | 清除实体全部组件，实体本身保留，返回 `operating_message` |
| `alive_count()` | 当前存活实体数量 |
| `empty()` | 是否没有存活实体 |

```cpp
ecs::entity e = mgr.create_entity();
if (!mgr.delete_entity(e))
{
    // 句柄无效或已删除
}

size_t removed = 0;
std::span<const ecs::entity> targets(entities.data(), entities.size());
mgr.delete_entity_batch(targets, removed);
```

## 添加组件

| 接口 | 说明 |
|------|------|
| `add<T>(entity, T)` | 添加组件，返回 `operating_message`（实体在前） |
| `add<T>(T, entity)` | 添加组件，返回 `operating_message`（组件在前，参数顺序可互换） |
| `add_batch<T>(span<const entity>, span<const T>)` | 批量添加（span 版本） |
| `add_batch<T>(const class_pool<entity>&, const class_pool<T>&)` | 批量添加（左值引用） |
| `add_batch<T>(class_pool<entity>&&, class_pool<T>&&)` | 批量添加（右值引用） |
| `add_batch<T>(const std::vector<entity>&, const std::vector<T>&)` | 批量添加（vector 入参） |
| `add_batch<T>(const std::array<entity, N>&, const std::array<T, N>&)` | 批量添加（array 入参，编译期固定长度） |
| `add_batch<T>(const entity*, const T*, size_t)` | 批量添加（裸指针 + 长度） |
| `create_with<Ts...>(entity& out, Ts&&...)` | 创建实体并附加组件，失败回滚，返回 `operating_message` |
| `clone(entity source, entity& out)` | 复制源实体的全部组件与用户状态，失败回滚，返回 `operating_message` |

```cpp
ecs::entity e{};
if (!mgr.create_with(e, Position{1.0f, 2.0f}, Velocity{3.0f, 4.0f}))
{
    // 创建失败，e 保持无效
}

ecs::entity copy{};
if (!mgr.clone(e, copy))
{
    // 存在不可复制组件或容量不足，copy 保持无效
}
```

> `clone` 复制全部模板组件、运行期 def 组件、`tag` / `layer` / `group`，以及 `active` / `disabled` / `static_entity` 标志；不复制实体 index/version、组件槽位、`pending_destroy`、信号队列、迭代状态和变更日志。任一组件不可复制时返回 `om_err_unsupported_operation`，容量不足时返回 `om_err_capacity_exceeded`。

## 运行期 def 组件

配合 `type_id::register_type_def` 注册的类型使用（`type_def` 见 type_id 页）。平凡类型按字节复制；非平凡类型必须提供 `copy_construct` 与 `destruct`。def 组件与模板组件共用掩码/视图/信号机制。

| 接口 | 说明 |
|------|------|
| `add_def(entity, def_id, const void* data)` | 按 ID 添加 def 组件（data 长度为注册时的 `type_def::size`） |
| `add_def(entity, name, const void* data)` | 按名字添加（按名字查找） |
| `get_def_ptr(entity, def_id)` | 按 ID 获取 def 组件指针 |
| `get_def_ptr(entity, def_id) const` | const 版本 |
| `get_def_ptr(entity, name)` | 按名字获取 |
| `get_def_ptr(entity, name) const` | const 版本 |
| `hard_remove_def(entity, def_id)` | 按 ID 硬删除 |
| `hard_remove_def(entity, name)` | 按名字硬删除 |
| `soft_remove_def(entity, def_id)` | 按 ID 软删除 |
| `soft_remove_def(entity, name)` | 按名字软删除 |
| `get_single_class_set_by_id(type_id)` | 按 ID 获取组件集合（def/模板通用） |

## 获取组件

| 接口 | 说明 |
|------|------|
| `get_ptr<T>(entity)` | 获取组件指针（带检查） |
| `get_ptr<T>(entity) const` | const 版本 |
| `get_ptr_fast<T>(entity)` | 快速获取（跳过 type_id 检查） |
| `get_ptr_fast<T>(entity) const` | const 版本 |
| `get_ptr_batch<T>(entities, results, count)` | 批量查询组件指针（裸指针 + 长度） |
| `get_ptr_batch<T>(span<const entity>, span<T*>)` | 批量查询（span 入参，长度需一致） |
| `get_ptr_batch<T>(const vector<entity>&, vector<T*>&)` | 批量查询（vector 入参） |
| `get_ptr_batch<T>(const array<entity, N>&, array<T*, N>&)` | 批量查询（array 入参） |
| `prefetch_ptr<T>(entity)` | 预取实体 sparse 条目 |
| `prefetch_ptr_batch<T>(entities, count)` | 批量预取（裸指针 + 长度） |
| `prefetch_ptr_batch<T>(span<const entity>)` | 批量预取（span 入参） |
| `prefetch_ptr_batch<T>(const vector<entity>&)` | 批量预取（vector 入参） |
| `prefetch_ptr_batch<T>(const array<entity, N>&)` | 批量预取（array 入参） |
| `prefetch_ptr_data<T>(entity)` | 预取组件数据（需先加载 sparse 条目获取 dense 索引） |
| `get_ptr_fast_cached<T>(set, entity)` | 用缓存的 set 指针快速查询（避免重复 get_single_class_set） |
| `prefetch_ptr_cached<T>(set, entity)` | 用缓存的 set 指针预取 sparse 条目 |
| `prefetch_ptr_data_cached<T>(set, entity)` | 用缓存的 set 指针预取组件数据 |

> 查询接口（`get_ptr` / `get_ptr_fast` / `get_ptr_batch`）查不到时统一返回 `nullptr`：实体句柄无效、实体未挂载该组件、`T` 与该组件类型不一致、该组件类型从未注册，四种情形都得到 `nullptr`。不触发编译期断言，也不产生运行期报错或提示，需由调用方判空。

> `get_ptr` 与 `get_ptr_fast` 均可直接使用，无需额外预热或缓存。

## 组件存在性查询

| 接口 | 说明 |
|------|------|
| `has_component<T>(entity)` | 实体是否挂载组件（实体无效时为 `false`） |
| `has_all_components<Ts...>(entity)` | 实体是否挂载全部指定组件 |
| `has_any_component<Ts...>(entity)` | 实体是否挂载任一指定组件 |
| `has_component_batch<T>(span<const entity>, span<uint8_t>)` | 批量查询，结果缓冲不足返回错误 |
| `component_count<T>()` | 该组件类型的存活实例数 |
| `component_count_by_id(int)` | 按 type_id 统计存活实例数 |

```cpp
if (mgr.has_all_components<Position, Velocity>(e))
{
    // 两个组件都在
}

const size_t positions = mgr.component_count<Position>();
```

## query_context 查询上下文

| 接口 | 说明 |
|------|------|
| `query_context<T>(manager&)` | 构造查询上下文，缓存 set/sparse/pool 指针 |
| `get_ptr(entity)` | 内联快速查询组件指针，返回 `T*` |
| `get_ptr(entity) const` | const 版本，返回 `const T*` |
| `prefetch_sparse(entity) const` | 预取 sparse 条目 |
| `prefetch_data(entity) const` | 预取组件数据 |
| `valid() const` | 上下文是否有效（组件类型是否已注册） |

> `valid()` 为 false（组件类型未注册）时 `get_ptr` 恒返回 `nullptr`；实体未挂载该组件时同样返回 `nullptr`。不触发编译期断言，也不产生运行期报错。

## 删除组件

| 接口 | 说明 |
|------|------|
| `soft_remove<T>(entity)` | 软删除组件，返回 `operating_message`（仅清除 sparse，留下空洞） |
| `hard_remove<T>(entity)` | 硬删除组件，返回 `operating_message` |
| `soft_remove_batch<T>(span<const entity>, size_t& removed_count)` | 批量软删除，返回 `operating_message` |
| `hard_remove_batch<T>(span<const entity>, size_t& removed_count)` | 批量硬删除，返回 `operating_message` |
| `clear_component_type<T>()` | 清空整个类型容器（含掩码位与实体状态），返回 `operating_message` |

> `hard_remove` 和 `swap_dense_and_pool` 对 `std::is_trivially_copyable` 类型使用 `typed_pool_data_` + `memcpy` 直接操作，跳过函数指针间接调用。非 trivial 类型回退到 `ops_.swap_pop` / `ops_.swap_pool` 函数指针路径。

## 容器访问

| 接口 | 说明 |
|------|------|
| `get_single_class_set<T>()` | 获取单组件集合指针 |
| `get_single_class_set<T>() const` | const 版本 |
| `get_component_container<T>()` | 获取类型化组件池指针 |
| `is_component_type_registered<T>()` | 查询组件类型是否已在管理器中注册（存在组件集合，不关心是否已有实例） |
| `add/add_batch/hard_remove/soft_remove` | 返回 `operating_message`，成功时该对象为空 |
| `get_component_meta(int type_id)` | 获取组件元数据（含组件大小） |
| `get_single_class_set_by_id(int type_id)` | 通过 type_id 获取组件集合（运行时视图用） |
| `get_entity_manager()` | 获取 `entity_manager&` 引用（暴露掩码 / 状态 / 标志接口） |
| `get_entity_manager() const` | const 版本 |

## 存储维护

| 接口 | 说明 |
|------|------|
| `compact<T>()` / `compact_all()` | 回收软删除后的空闲槽位，返回 `operating_message` |
| `tombstone_count<T>()` / `has_tombstones<T>()` | 查询未回收槽位数量与是否存在 |
| `contains_entity<T>(entity)` | 存储级成员判断 |
| `get_entity_indices<T>()` / `get_entity_versions<T>()` | 返回组件对应实体索引与版本的容器指针；未注册类型返回 `nullptr`，不隐式注册类型 |
| `get_pool_version<T>()` / `get_version<T>(entity_index)` | 版本查询 |
| `set_hot_set_capacity<T>(entries)` / `hot_set_capacity<T>()` / `clear_hot_set<T>()` | 查询缓存容量配置 |
| `get_raw_pool_data<T>()` / `get_type_id<T>()` | 运行时类型擦除访问 |
| `capacity<T>()` / `reserved_entities()` / `memory_usage()` | 容量与内存统计 |
| `for_each_alive_entity(func)` | 遍历全部存活实体 |
| `reset()` | 清空实体与组件数据并重置实体分配状态 |

## 扩展接口

| 接口 | 说明 |
|------|------|
| `create_entities(count, out)` | 批量创建实体并追加到 `out` |
| `clone_batch(sources, out)` / `clone_into(dst, source)` | 批量克隆保留成功副本；克隆到已有实体失败时可能留下部分结果 |
| `get_or_add(entity, component, out)` / `emplace<T>(entity, out, args...)` | 获取或添加组件 |
| `replace<T>(entity, component)` | 覆盖已存在组件，缺失时返回错误 |
| `add_batch(component, entities)` | 同一组件值批量添加，允许部分成功 |
| `has_all_components_batch<Ts...>(...)` / `has_any_components_batch<Ts...>(...)` | 多类型批量存在性判断 |
| `soft_remove_batch/hard_remove_batch` 的 dense / 容器 / 裸指针重载 | 批量移除的其他入参形式 |
| `add_def_batch` / `hard_remove_def_batch` / `soft_remove_def_batch` | def 组件批量操作，允许部分成功 |
| `has_def(entity, def_id/name)` / `has_def_batch(...)` | def 组件存在性判断 |
| `set_entity_state(entity, state)` | 整体写入实体状态 |
| `set_tag_by_index` / `set_layer_by_index` / `set_group_by_index` | 按索引写 tag / layer / group |
| `add_entity_listener(event, fn, user_data, out_id)` / `remove_entity_listener(id)` | 实体事件监听器注册与移除 |
| `set_on_add_def` / `set_on_remove_def` / `set_on_modify_def` | def 类型回调 |
| `remove_system(index)` / `query_systems(phase, out)` / `run_systems(phase)` | 系统移除、筛选与执行 |
| `swap(other)` / `merge(other)` | 交换管理器状态 / 按实体部分合并，成功实体从源管理器删除 |
| `view<T>() const` / const 版 `group` 工厂 | const 约束下的视图与分组 |

> 批量操作允许部分成功：成功项保留，返回首个错误，成功数量通过出参返回；整批参数错误时不修改数据。

## single_class_set 稀疏表接口

稀疏表使用 `class_pool<sparse_entry>` 存储 `entity_index → {dense_index, version}` 映射。`sparse_entry` 合并存储 dense 索引与 version。

| 接口 | 说明 |
|------|------|
| `sparse_dense_at(uint32_t idx) const` | 读取稀疏条目的 dense 索引，不存在返回 `dense_invalid` |
| `sparse_version_at(uint32_t idx) const` | 读取稀疏条目的 version，不存在返回 0 |
| `sparse_find(uint32_t idx, uint32_t& out_version) const` | 合并查询：单次加载 sparse_entry，返回 dense 索引并输出 version |
| `dense_invalid` | 无效 dense 索引常量（`0xFFFFFFFFu`），public 静态成员 |
| `get_sparse_size() const` | 稀疏表已覆盖的最大索引+1 |
| `prefetch_sparse_entry(uint32_t idx) const` | 预取 sparse 条目 |
| `clear_hot_set()` | 清空热集缓存（调试用，正常使用无需手动调用） |
| `bump_pool_version()` | 递增池版本号，使所有热集缓存自动失效 |

```cpp
auto* set = mgr.get_single_class_set<Position>();

// 查询实体的 dense 索引和 version
uint32_t ver = 0;
uint32_t dense = set->sparse_find(entity_index, ver);

if (dense == single_class_set::dense_invalid)
{
    // 实体未注册该组件
}

// 清空热集缓存
set->clear_hot_set();
```

## 信号与追踪开关

| 接口 | 说明 |
|------|------|
| `disable_comp_signals()` | 禁用组件延迟信号入队 |
| `enable_comp_signals()` | 启用组件延迟信号入队 |
| `disable_entity_signals()` | 禁用实体延迟信号入队 |
| `enable_entity_signals()` | 启用实体延迟信号入队 |
| `disable_track_changes()` | 禁用版本追踪 |
| `enable_track_changes()` | 启用版本追踪 |

## View 系统

| 接口 | 说明 |
|------|------|
| `view<T>()` | 单组件视图 |
| `view<T>().for_each(func)` | 单组件视图 + 遍历 |
| `view<First, Second, Rest...>()` | 多组件视图 |
| `view<T>(without<Types...>)` | 排除视图 |
| `view<T>(with<Types...>)` | 获取视图 |
| `view_or<A, B>()` | OR视图 |
| `view_filtered<T>(Pred)` | 谓词过滤视图 |
| `view<T>().page(offset, limit)` | 分页视图（链式） |
| `view<T>().sorted_by_component<T>(cmp)` | 排序视图（链式） |
| `view<T>().sorted_by_component_value(keyFn)` | 分组视图（链式） |
| `view<T>().track_changes()` | 变更检测视图（链式） |
| `view<T>().filter_changed()` | 逐实体变更检测（链式） |
| `view<T>().filter_added()` | 逐实体添加检测（链式） |
| `view_any_of<Types...>()` | N元OR视图（任意组件匹配） |
| `view<T>().exactly_one()` | 精确获取单个实体组件 |
| `view<First, Rest...>().exactly_one()` | 精确获取单个实体多组件 |
| `view<First, Rest...>().find_one(entity)` | 查询指定实体多组件 |
| `view<First, Rest...>().iter_over_entities(entities)` | 批量指定实体查询 |

## 分级排序

位于 `detail` 命名空间。

| 接口 | 说明 |
|------|------|
| `tiered_sort<T>(data, n, cmp)` | 分级排序值数组 |
| `tiered_sort_indices<T>(indices, values, n)` | 索引排序，按 values[indices[i]] 升序排列 indices |

**约束**：

- `tiered_sort` 要求 `T` 满足 `std::is_trivially_copyable_v`
- `tiered_sort_indices` 用于索引数组，按 `values[indices[i]]` 升序排列
- 两者均为 `noexcept`

```cpp

// 值排序
int data[] = {5, 3, 1, 4, 2};
tiered_sort(data, 5, std::less<int>{});

// 索引排序
size_t indices[] = {0, 1, 2, 3, 4};
float values[] = {5.0f, 3.0f, 1.0f, 4.0f, 2.0f};
tiered_sort_indices(indices, values, 5);
// indices: {2, 1, 4, 3, 0}
```

## Group 系统

| 接口 | 说明 |
|------|------|
| `group<First, Rest...>()` | Non-OwningGroup（缓存匹配索引） |
| `group<First, Rest...>(owned<First>)` | OwningGroup（重排主集，线性扫描） |
| `group<First, Rest...>(reorder<First>)` | ReorderGroup（重排主集，允许共享重排状态） |

## runtime_view

| 接口 | 说明 |
|------|------|
| `runtime_view_create(class_pool<int>, class_pool<int> = {})` | 运行时视图（class_pool 入参，位掩码匹配） |
| `runtime_view_create(span<const int>, span<const int> = {})` | 运行时视图（span 入参） |
| `runtime_view_create(const vector<int>&, const vector<int>& = {})` | 运行时视图（vector 入参） |
| `runtime_view_create(const array<int, N>&)` | 运行时视图（array 入参，仅 required） |
| `runtime_view_create(const array<int, N>&, const array<int, M>&)` | 运行时视图（array 入参，required + excluded） |
| `runtime_view_create(const int*, size_t, const int* = nullptr, size_t = 0)` | 运行时视图（裸指针 + 长度） |
| `runtime_view_create_from_terms(class_pool<runtime_term>)` | term 查询（支持 OR/OPTIONAL/NOT） |
| `runtime_view_create_from_terms(span<const runtime_term>)` | term 查询（span 入参） |
| `runtime_view_create_from_terms(const vector<runtime_term>&)` | term 查询（vector 入参） |
| `runtime_view_create_from_terms(const array<runtime_term, N>&)` | term 查询（array 入参） |
| `runtime_view_create_from_terms(const runtime_term*, size_t)` | term 查询（裸指针 + 长度） |
| `get_component_mask(entity)` | 获取实体组件位掩码 |
| `get_component_bit<T>()` | 获取类型的位掩码位 |

> 批量入参重载说明：`add_batch` / `get_ptr_batch` / `prefetch_ptr_batch` / `runtime_view_create` / `runtime_view_create_from_terms` 均支持 `std::vector` / `std::array` / 裸指针 + 长度 / `std::span` 入参，不持有外部容器。

## 生命周期信号

| 接口 | 说明 |
|------|------|
| `set_on_entity_created(fn, data)` | 绑定实体创建即时回调 |
| `set_on_entity_destroyed(fn, data)` | 绑定实体销毁即时回调 |
| `set_on_add<T>(fn, data)` | 绑定组件 T 添加即时回调 |
| `set_on_remove<T>(fn, data)` | 绑定组件 T 移除即时回调 |
| `set_on_modify<T>(fn, data)` | 绑定组件 T 覆盖写即时回调 |
| `flush_entity_signals(handler)` | 批量处理实体延迟信号 |
| `has_pending_entity_signals()` | 是否有待处理实体信号 |
| `flush_component_signals(handler)` | 批量处理组件延迟信号 |
| `has_pending_component_signals()` | 是否有待处理组件信号 |

## 使用

```cpp
ecs::manager mgr;
mgr.preallocate_entities(1000);

entity e1 = mgr.create_entity();
entity e2 = mgr.create_entity();

// 添加组件
mgr.add(e1, Position{1, 2});
mgr.add(Velocity{10, 20}, e1);  // 参数顺序可互换

// 同一组件添加到多个实体
mgr.add(Position{7, 8}, e1);
mgr.add(Position{7, 8}, e2);
mgr.add(Position{7, 8}, e3);

// 多个组件添加到同一实体
mgr.add(e1, Position{1, 2});
mgr.add(e1, Velocity{3, 4, 5});
mgr.add(e1, Health{100, 200});

// 获取组件
Position* p = mgr.get_ptr<Position>(e1);

// 运行期 def 组件: 注册类型 (一次性, 冷路径) 后按名/ID 存取
type_def def;
def.size = 12; def.alignment = 4; def.trivially_copyable = true;
int did = type_id::register_type_def("VelocityDef", def);
float vel[3] = {1.0f, 2.0f, 3.0f};
mgr.add_def(e1, did, vel);                  // 按 ID 添加
mgr.add_def(e2, "VelocityDef", vel);         // 按名字添加
float* v = static_cast<float*>(mgr.get_def_ptr(e1, did));   // v[0]==1.0f
mgr.hard_remove_def(e1, did);                // 硬删除
mgr.soft_remove_def(e2, "VelocityDef");      // 按名软删除

// 批量查询组件
class_pool<Position*> results;
results.increase_capacity(entities.size());
mgr.get_ptr_batch<Position>(entities.data(), results.data(), entities.size());

// 预取组件指针
mgr.prefetch_ptr<Position>(e1);
mgr.prefetch_ptr_batch<Position>(entities.data(), entities.size());

// 先预取 sparse 条目，再预取组件数据
mgr.prefetch_ptr<Position>(e1);
mgr.prefetch_ptr_data<Position>(e1);

// cached: 复用 set 指针，适合批量循环查询
auto* set = mgr.get_single_class_set<Position>();
mgr.prefetch_ptr_cached<Position>(set, e1);
mgr.prefetch_ptr_data_cached<Position>(set, e1);
auto* p = mgr.get_ptr_fast_cached<Position>(set, e1);

// query_context: 一次获取，后续查询复用
ecs::query_context<Position> ctx(mgr);
ctx.prefetch_sparse(e1);
ctx.prefetch_data(e1);
auto* p5 = ctx.get_ptr(e1);

// 批量添加
class_pool<entity> ents = {e1, e2};
class_pool<Health> comps = {Health{100,100}, Health{80,100}};
mgr.add_batch(ents, comps);

// 删除
mgr.soft_remove<Health>(e1);
mgr.hard_remove<Velocity>(e2);

// 多实体删除
mgr.soft_remove<Name>(e1);
mgr.soft_remove<Name>(e2);
mgr.hard_remove<Position>(e1);
mgr.hard_remove<Position>(e2);
mgr.hard_remove<Velocity>(e1);
mgr.hard_remove<Velocity>(e2);

// 删除实体
mgr.delete_entity(e2);
```

## 实体状态池

| 接口 | 说明 |
|------|------|
| `entity_flag` | 实体状态标志枚举：`active`, `disabled`, `pending_destroy`, `static_entity` |
| `get_entity_state(entity, entity_state&)` | 按实体句柄读取状态，失败返回 `operating_message` |
| `get_entity_state_by_index(entity_index)` | 按索引获取状态引用（`entity_state&`，不做有效性校验） |
| `set_entity_flag(entity, flag)` | 按句柄设置状态标志，返回 `operating_message` |
| `clear_entity_flag(entity, flag)` | 按句柄清除状态标志，返回 `operating_message` |
| `has_entity_flag(entity, flag)` | 按句柄检查状态标志（实体无效时为 `false`） |
| `set_tag(entity, uint32_t)` / `get_tag(entity, uint32_t&)` | 按句柄读写自定义标签，返回 `operating_message` |
| `set_layer(entity, uint32_t)` / `get_layer(entity, uint32_t&)` | 按句柄读写渲染层，返回 `operating_message` |
| `set_group(entity, uint32_t)` / `get_group(entity, uint32_t&)` | 按句柄读写分组，返回 `operating_message` |
| `set_entity_flag_by_index(entity_index, flag)` | 按索引设置标志（不做有效性校验） |
| `clear_entity_flag_by_index(entity_index, flag)` | 按索引清除标志（不做有效性校验） |
| `has_entity_flag_by_index(entity_index, flag)` | 按索引检查标志（不做有效性校验） |

```cpp
if (!mgr.set_entity_flag(e, ecs::entity_flag::disabled))
{
    // 句柄无效
}

if (mgr.has_entity_flag(e, ecs::entity_flag::active))
{
    // 实体处于活跃状态
}

ecs::entity_state state{};
if (mgr.get_entity_state(e, state))
{
    // 读取成功
}

mgr.set_tag(e, 1);    // 自定义标签
mgr.set_layer(e, 3);  // 渲染层
```

> 句柄重载先校验实体是否存活，失败返回 `om_err_invalid_entity`；`*_by_index` 版本直接按索引读写，供已确认索引有效的批处理路径使用。

## 变更日志池

每次 `add`/`remove` 操作自动记录变更，帧末可消费。

| 接口 | 说明 |
|------|------|
| `enable_change_log()` | 启用变更日志记录 |
| `disable_change_log()` | 禁用变更日志记录 |
| `flush_change_log(handler)` | 消费所有待处理的变更记录 |
| `end_frame()` | 帧结束，递增帧计数器 |
| `has_pending_change_records()` | 是否有待处理的变更记录 |

```cpp
mgr.enable_change_log();
// ... 增删组件操作 ...
mgr.end_frame();
mgr.flush_change_log([](const ecs::change_record& r) {
    // r.entity_index, r.type_id, r.op (0=add,1=remove,2=modify)
    // r.frame, r.dense_index
});
```

## 系统上下文池

注册系统执行上下文，管理执行顺序。

| 接口 | 说明 |
|------|------|
| `system_context` | 系统上下文结构体：`required_mask`, `excluded_mask`, `order`, `phase`, `dependencies` |
| `register_system(ctx)` | 注册系统上下文 |
| `get_system_contexts()` | 获取所有系统上下文（`const class_pool<system_context>&`） |

```cpp
mgr.register_system(ecs::system_context{
    .required_mask = 0x3,  // 需要 Position + Velocity
    .phase = 1,            // update 阶段
    .order = 100,          // 执行顺序
});
```

## 实体掩码（无上限）

基于 `multi_block_bitmask` 的动态位掩码存储，无组件类型上限。掩码位置（块索引/块内偏移）由 `type_id::mask_block_of(tid)` / `type_id::mask_offset_of(tid)` 计算。通过 `reserve_blocks(n)` 预分配掩码块数。

### `component_meta` 结构体

每个已注册组件类型对应一份元数据。

| 字段 | 类型 | 说明 |
|------|------|------|
| `size` | `size_t` | 组件类型大小（字节） |

### manager 接口

| 接口 | 说明 |
|------|------|
| `get_component_mask(entity)` | 获取实体块 0 掩码（`uint64_t`，type_id 1-64；等价于 `get_component_mask_block(e, 0)`） |
| `get_component_mask_block(entity, uint32_t block_idx)` | 获取实体指定块的掩码（`uint64_t`，block_idx 块对应 type_id `block_idx*64+1` 到 `block_idx*64+64`） |
| `get_component_mask_block_by_index(uint32_t entity_index, uint32_t block_idx)` | 同上，接受 entity_index 而非 entity 句柄 |
| `get_component_bit<T>()` | 获取组件 T 的掩码位（块 0 类型返回 `1ULL<<offset`，其余返回 0） |
| `get_component_meta(int type_id)` | 获取 `component_meta*`（含组件大小，type_id 越界返回 nullptr） |
| `preallocate_mask_blocks(uint32_t num_blocks)` | 预分配每实体掩码块数（每块 64 种组件；注册组件前调用；`register_component_meta` 在 type_id 超出时自动扩容） |
| `num_mask_blocks() const` | 当前每实体掩码块数 |
| `get_entity_manager()` | 获取 `entity_manager&`，可继续调用 `set_mask_bit` / `clear_mask_bit` / `get_mask` / `get_block` / `set_entity_flag` 等 |

```cpp
uint64_t mask = mgr.get_component_mask(e);
uint64_t pos_bit = mgr.get_component_bit<Position>();
if ((mask & pos_bit) != 0)
{
    // 实体拥有 Position 组件
}

// 任意 type_id 的掩码位 (块 0 类型)
int vel_id = type_id::get_type_id<Velocity>();
if (type_id::mask_block_of(vel_id) == 0)
{
    uint64_t vel_bit = 1ULL << type_id::mask_offset_of(vel_id);
    bool has_vel = (mgr.get_component_mask(e) & vel_bit) != 0;
}

// 启动时预分配 2 块掩码（支持 128 种组件）
mgr.preallocate_mask_blocks(2);
```

> 默认块数为 1（支持 64 种组件）。组件注册时 `register_component_meta` 自动扩容掩码块数，无需手动调用 `preallocate_mask_blocks`。多块掩码查询通过 `get_component_mask_block(e, block_idx)` 或 `get_component_mask_block_by_index(idx, block_idx)` 访问任意块。详见 [multi_block_bitmask](multi_block_bitmask)。

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 拷贝 `manager` | 禁止拷贝，内部资源所有权混乱 | 使用移动语义或引用传递 |
| 在 `for_each` 回调中增删组件 | 安全：结构变更延迟到本次迭代结束后统一应用，遍历稳定 | 直接在回调内增删；迭代中批量删除或跨 view/跨帧变更推荐用 `command_buffer` 延迟提交，保证迭代性能 |
| 删除实体后继续使用其句柄 | 句柄版本号失效，`is_entity_valid` 返回 false | 删除后丢弃句柄，或重新创建 |
| 忘记 `preallocate_entities` | 每个实体创建都可能触发扩容 | 启动时预估实体数量并预分配 |
| 在 `soft_remove` 后假设 `size()` 减少 | 软删除不减少 `size()` | 用 `live_count()` 获取存活数，或通过 View 遍历（遍历自动过滤软删除） |
| 使用 `get_ptr_fast` 跨越不同类型集合 | 跳过 type_id 检查，可能返回错误类型指针 | 同一类型集合内使用 `get_ptr_fast`，跨类型用 `get_ptr` |
| 把 `get_ptr<T>` 的返回值当作“类型已注册 + 实体有效 + 组件存在”的完整判断 | 实体句柄失效、实体未挂载该组件、类型未注册都返回 `nullptr`，无编译期断言也无运行期提示（类型名拼写错误同样静默返回 `nullptr`） | 判活用 `is_entity_valid(entity)`；类型是否已注册可用 `get_single_class_set<T>() != nullptr` 确认；组件查询结果一律判空 |
