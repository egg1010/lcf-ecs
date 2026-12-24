---
id: stl_allocator
title: "stl_allocator — STL 适配器"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon: S
header: "part/memory/stl_allocator.hpp"
---
命名空间 `memory`。

将项目内存池适配为 C++ STL Allocator，可用于 `std::vector` / `std::list` 等标准容器。

> 线程契约：单线程使用，不跨线程共享容器。

## 接口

| 接口 | 说明 |
|------|------|
| `stl_allocator()` | 默认构造，未绑定池；分配会触发 `handle_oom` |
| `explicit stl_allocator(Pool& pool)` | 绑定到指定内存池 |
| `stl_allocator(const stl_allocator<U, Pool>& other)` | 转换构造（跨类型 U → T） |
| `allocate(size_t n)` | 分配 n 个 T 的内存并满足 alignof(T)；n 为 0 返回 nullptr，其余失败调用 `handle_oom` |
| `deallocate(T* p, size_t n)` | 软删除 n 个 T 的内存（n 不参与回收） |
| `pool()` | 获取绑定的内存池指针 |
| `rebind<U>::other` | 重绑定类型 U 的 allocator 类型 |
| `address(T& x)` / `address(const T& x)` | 取对象地址 |
| `max_size()` | 最大可分配元素数 |
| `construct<U>(U* p, Args&&... args)` | 在 p 处构造 U 对象 |
| `destroy<U>(U* p)` | 析构 p 指向的对象 |
| `operator==` / `operator!=` | 比较两个分配器是否等价 |

> 注：同一内存池上的 `stl_allocator` 实例互相等价；不同内存池上的实例不等价。容器生命周期不得超过绑定的内存池。

## 使用

```cpp
using namespace memory;

layered_allocator pool;

// 用于 std::vector
using vec_alloc = stl_allocator<int, layered_allocator>;
std::vector<int, vec_alloc> v{vec_alloc(pool)};
v.push_back(1);
v.push_back(2);
v.push_back(3);

// 用于 std::list
using list_alloc = stl_allocator<int, layered_allocator>;
std::list<int, list_alloc> l{list_alloc(pool)};
l.push_back(10);
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 使用默认构造的 `stl_allocator` 分配 | 未绑定池，触发 `handle_oom` | 用 `stl_allocator(pool)` 绑定池 |
| 容器比绑定的内存池存活更久 | 池析构后容器仍持有其内存 | 先销毁容器，再销毁池 |
| 手动调用 `deallocate` 释放非该容器分配的内存 | 生命周期管理错误 | 交给容器管理分配与释放 |
