---
id: entity
title: "ecs::entity — Entity"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon:
header: "ecs/entity/entity.hpp"
---
An entity is a lightweight handle composed of a 32-bit index and a 32-bit version number, stored directly as two public members `index_` (slot) and `version_` (generation); `handle()` packs both into a 64-bit key on demand.

## Interface

| Interface | Description |
|------|------|
| `entity()` | Default constructor, `index_=0` and `version_=0`, invalid entity |
| `entity(uint32_t idx, uint32_t ver)` | Construct with an explicit index and version |
| `index_` / `version_` | Public members: 32-bit index / 32-bit version number |
| `index()` / `version()` | Read the index / version number |
| `handle()` | Pack both into a 64-bit key on demand (index in the low 32 bits, version in the high 32 bits) |
| `is_valid()` | Whether the entity is valid (invalid only when `index_` and `version_` are both 0) |
| `operator==` / `operator!=` | Equality comparison (compares both `index_` and `version_`) |
| `std::hash<entity>` | Hash specialization (hashes `handle()`), usable with `std::unordered_map` |

`sizeof(entity) == 8`.

## Usage

```cpp
entity e1;                    // default construction, invalid entity
entity e2(3, 1);              // index=3, version=1
e2.is_valid();                // true
e2.index_;                    // 3
e2.version_;                  // 1
e2.index();                   // 3
e2.handle();                  // 0x0000000100000003 (version in the high 32 bits)

std::unordered_map<entity, int> map;
map[e2] = 42;                 // usable as a hash key
```

## Restrictions

| Anti-pattern | Problem | Correct approach |
|---------|------|---------|
| Manually assembling index_ and version_ as an entity identity | A mismatched version makes the ECS manager treat the entity as invalid | Always create entities through `manager::create_entity()` |
| Reusing the handle of a deleted entity | The version has already been incremented, so the old handle is invalid | Discard the handle after deletion and create a new one |
| Treating `index_` / `version_` as ordinary integers in business logic | They are part of the entity identity; mutating them desynchronizes the entity from the manager | Query identity through `index()` / `version()` / `handle()`; read, do not write |
