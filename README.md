# lcf-ecs

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](https://isocpp.org/)
[![Version](https://img.shields.io/badge/version-1.0.9--beta-brightgreen.svg)](VERSION.md)

一个 C++20 的 header-only 库，包含 ECS、反射、序列化与多线程任务四个模块，以及它们共用的基础组件。代码以头文件形式提供，不依赖第三方库。

A C++20 header-only library offering four modules — ECS, reflection, serialization and sequence-driven multithreaded tasks — plus the primitives they share. Everything ships as headers, with no third-party dependencies.

## 模块 / Modules

| 模块 / Module | 内容 / Contents | 入口 / Entry |
|---|---|---|
| ECS | 实体、组件存储、视图、分组 / entities, component storage, views, groups | `include/ecs/manager.hpp` |
| 反射 / Reflection | 类型与字段注册、查询视图 / type and field registration, query views | `include/reflection/manager.hpp` |
| 序列化 / Serialization | 对象与整存档读写，四种编码格式 / object and full-archive I/O in four formats | `include/serialization/manager.hpp` |
| 多线程任务 / Multithreaded tasks | 顺序表、任务槽、软删除与覆盖、区间并行、异步结果与协程等待 / sequence tables, task slots, soft/hard removal and overwrite, range parallelism, async results, coroutine waiting | `include/thread/manager.hpp` |

## 使用 / Usage

```cpp
#include "ecs/manager.hpp"

struct position { float x, y, z; };
struct velocity { float x, y, z; };

int main()
{
    ecs::manager mgr;

    auto e = mgr.create_entity();
    mgr.add(e, position{1.0f, 2.0f, 3.0f});
    mgr.add(e, velocity{0.5f, 0.0f, 0.0f});

    mgr.view<position, velocity>().for_each([](position& p, velocity& v) {
        p.x += v.x;
    });

    mgr.delete_entity(e);
}
```

## 接入 / Integration

本库为纯头文件库。将 `include/` 加入编译器头文件搜索路径即可使用，无第三方依赖、无需链接库、无需额外编译选项。使用 thread 模块时需要平台的线程支持可用（GCC 与 Clang 在 Linux 上通常加 `-pthread`）。

This is a header-only library. Add `include/` to the compiler header search path; no third-party dependency, library linking or extra compiler option is required. The thread module needs the platform's thread support to be available (GCC and Clang on Linux usually require `-pthread`).

## 环境 / Requirements

最低支持版本 / Minimum supported versions:

| 编译器 / Compiler | 最低版本 / Minimum |
|---|---|
| GCC | 14 |
| Clang（libstdc++ / with libstdc++） | 14 |
| Clang（libc++ / with libc++） | 19 |
| MSVC | 19.30（VS 2022 17.0） |

注：libc++ 自 19 起提供 `std::atomic_ref`（本库 index_pool 依赖）；`std::jthread`/`std::stop_token`/`std::format` 在 libc++ 20 之前属实验性，需加 `-fexperimental-library`；浮点 `std::from_chars` 直到 20.1 才提供，本库 JSON 浮点解析在 libc++ 下自动改用 `strtof`/`strtod`。
Note: libc++ provides `std::atomic_ref` since 19 (required by index_pool); `std::jthread`/`std::stop_token`/`std::format` are experimental before libc++ 20 and require `-fexperimental-library`; floating-point `std::from_chars` is only available since 20.1, so JSON float parsing falls back to `strtof`/`strtod` under libc++.

## 范围 / Scope

- 三个主模块（ECS、反射、多线程任务）互不依赖；序列化依赖 ECS 与反射。
- thread 模块以顺序表映射任务：顺序表决定执行顺序与并发方式，执行由 `run_sequence_one` / `run_sequence_until_idle` 或订阅工作线程驱动；任务与映射支持软删除、硬删除与新值覆盖，协程等待在编译器支持 C++20 协程时自动启用。入口 `include/thread/manager.hpp` 汇总 `thread/base`、`thread/catalog`、`thread/task`、`thread/sequence`、`thread/stream`、`thread/runtime`、`thread/core`、`thread/ops` 各组头文件。
- 类型 id 与稳定类型名保存在进程级注册表中，跨动态库使用时需自行管理生命周期。
- `part/` 包含容器、内存分配器、编解码、算法与 Unicode 处理等基础组件，部分与 ECS 无直接关系，可按需使用。
- 根目录 `AI_CODE_INDEX.json` 是给 AI 看的代码索引：按系列列出仓库全部代码文件的名字与大概作用，便于快速定位文件。
- 文档只描述接口调用方式，不展开实现细节。

- The three core modules (ECS, reflection, multithreaded tasks) do not depend on each other; serialization depends on ECS and reflection.
- The thread module maps tasks through sequence tables: a sequence table decides execution order and concurrency, and execution is driven by `run_sequence_one` / `run_sequence_until_idle` or subscribed worker threads; tasks and mappings support soft removal, hard removal and new-value overwrite, and coroutine waiting is enabled automatically when the compiler supports C++20 coroutines. The entry header `include/thread/manager.hpp` aggregates the `thread/base`, `thread/catalog`, `thread/task`, `thread/sequence`, `thread/stream`, `thread/runtime`, `thread/core` and `thread/ops` headers.
- Type ids and stable type names live in process-wide registries; manage their lifetime yourself when crossing shared library boundaries.
- `part/` holds containers, allocators, codecs, algorithms and Unicode helpers. Some of it is unrelated to ECS and can be used on its own.
- `AI_CODE_INDEX.json` in the repository root is a code index for AI tooling: it lists every code file in the repository grouped by series with a short description of what each one does, so files can be located quickly.
- The documentation describes how to call the interfaces, not how they are implemented.

## 文档 / Documentation

浏览器打开 [usage/index.html](usage/index.html)，离线可用。接口按模块分章。

Open [usage/index.html](usage/index.html) in a browser; it works offline and documents interfaces per module.

## License

MIT License. See [LICENSE](LICENSE).
