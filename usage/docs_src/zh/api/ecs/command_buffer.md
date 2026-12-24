---
id: command_buffer
title: "command_buffer — 延迟结构变更"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 7
icon: C
header: "ecs/command/command_buffer.hpp"
---
将组件添加、移除、实体销毁等结构变更操作暂存，在 `flush` 时一次性应用到 manager。适用于帧末批量提交、主循环延迟执行等场景。

> 单个 `view` 内的迭代期删除可直接使用 `for_each`（原生支持迭代期增删组件与销毁实体，变更在迭代结束后应用），无需 `command_buffer`。迭代中如需批量删除或跨 view 变更，推荐用 `command_buffer` 延迟提交，以保证迭代性能；跨帧的延迟批量操作同样适用。

## 使用

```cpp
ecs::manager mgr;
auto a = mgr.create_entity();
auto b = mgr.create_entity();
auto c = mgr.create_entity();
mgr.add(a, Position{1, 0, 0});

// 创建 command_buffer
auto cb = mgr.create_command_buffer();

// 录制命令(不立即执行)
cb.add_component<Position>(b, Position{2, 0, 0});
cb.add_component<Velocity>(a, Velocity{10, 0, 0});
cb.remove_component<Position>(a);
cb.delete_entity(c);

// flush 前状态不变
// mgr.get_ptr<Position>(b) == nullptr
// mgr.get_ptr<Position>(a) != nullptr

// 一次性应用
cb.flush();

// flush 后
// mgr.get_ptr<Position>(b) != nullptr, x == 2.0f
// mgr.get_ptr<Velocity>(a) != nullptr
// mgr.get_ptr<Position>(a) == nullptr
// !mgr.is_entity_valid(c)
```

**接口：**

| 接口 | 说明 |
|------|------|
| `create_command_buffer()` | manager 工厂方法，返回绑定到该 manager 的 command_buffer |
| `deferred_entity create_entity()` | 录制创建实体命令，返回占位实体 id |
| `entity resolve(deferred_entity)` | 查询占位实体对应的真实实体；未回放、创建失败或实体已删除时返回无效实体 |
| `add_component<T>(entity/deferred_entity, T&&)` | 录制添加组件命令 |
| `add_component_batch<T>(entities, components)` | 录制批量添加组件命令 |
| `remove_component<T>(entity/deferred_entity)` | 录制移除组件命令（soft_remove 语义） |
| `remove_component_batch<T>(entities)` | 录制批量移除组件命令 |
| `add_def_component(entity/deferred_entity, def_id/name, data)` | 录制添加 def 组件命令 |
| `delete_entity(entity/deferred_entity)` | 录制删除实体命令 |
| `preallocate(n)` | 预留命令缓冲容量，避免录制过程中扩容 |
| `capacity()` | 当前命令缓冲容量 |
| `operating_message flush()` | 按录入顺序应用所有命令，应用后清空命令；成功命令保留，失败返回首个错误 |
| `clear()` | 清空所有未应用命令与占位映射，旧 `deferred_entity` 失效 |
| `size()` | 未应用命令数 |
| `empty()` | 是否为空 |

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| `flush` 后用 `entity.is_valid()` 判断实体是否被销毁 | `delete_entity` 按值传入，修改的是副本 | 用 `mgr.is_entity_valid(entity)` 检查 |
| `flush` 后继续使用已销毁实体的句柄 | version 已过期，操作无效 | `flush` 后重新获取有效实体 |
| 跨 manager 使用 command_buffer | apply 函数绑定到创建时的 manager | 每个 manager 独立创建 command_buffer |
| 在 `flush` 过程中向同一 command_buffer 录入新命令 | `flush` 结束时清空缓冲区，新命令丢失 | `flush` 完成后再录入新命令 |
