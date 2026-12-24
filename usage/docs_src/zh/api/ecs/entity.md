---
id: entity
title: "ecs::entity — 实体"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: E
header: "ecs/entity/entity.hpp"
---
实体是轻量级句柄，由 32 位索引和 32 位版本号组成，直接存储为两个公开成员 `index_`（槽位）与 `version_`（代际）；`handle()` 按需把它们打包成 64 位键。

## 接口

| 接口 | 说明 |
|------|------|
| `entity()` | 默认构造，`index_=0`、`version_=0`，无效实体 |
| `entity(uint32_t idx, uint32_t ver)` | 指定索引和版本号构造 |
| `index_` / `version_` | 公开成员：32 位索引 / 32 位版本号 |
| `index()` / `version()` | 读取索引 / 版本号 |
| `handle()` | 按需打包成 64 位键（index 在低 32 位、version 在高 32 位） |
| `is_valid()` | 是否有效（`index_` 与 `version_` 全为 0 时无效） |
| `operator==` / `operator!=` | 相等性比较（同时比较 `index_` 与 `version_`） |
| `std::hash<entity>` | 哈希特化（对 `handle()` 取哈希），可用于 `std::unordered_map` |

`sizeof(entity) == 8`。

## 使用

```cpp
entity e1;                    // 默认构造，无效实体
entity e2(3, 1);              // index=3, version=1
e2.is_valid();                // true
e2.index_;                    // 3
e2.version_;                  // 1
e2.index();                   // 3
e2.handle();                  // 0x0000000100000003（version 在高 32 位）

std::unordered_map<entity, int> map;
map[e2] = 42;                 // 可用作哈希键
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 手动拼装 index_ 与 version_ 作为实体身份 | 版本号不匹配会让管理器判定实体无效 | 始终通过 `manager::create_entity()` 创建实体 |
| 复用已删除实体的句柄 | 删除后版本号已递增，旧句柄失效 | 删除后丢弃句柄，重新创建 |
| 把 `index_` / `version_` 当作普通整数参与业务运算 | 两者是实体身份的一部分，直接篡改会使实体与管理器状态失配 | 身份查询用 `index()` / `version()` / `handle()`，只读不改 |
