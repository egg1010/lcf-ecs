---
id: ring_buffer
title: "ring_buffer — 环形缓冲区"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon: Q
header: "part/ring_buffer.hpp"
---
全局命名空间。`noexcept`。

模板参数 `T`（元素类型）与 `N`（容量，向上取整为 2 的幂即真实容量）。固定容量，满时行为由写入接口决定：`try_*` 族拒绝，`*_overwrite` 族覆盖最旧。不可拷贝，可移动（移动后源为空）。

## 接口

| 接口 | 说明 |
|------|------|
| `ring_buffer()` | 默认构造；分配失败不终止程序，统一上报 `om_err_out_of_memory` 并通知已注册的钩子，构造出空的不可用缓冲 |
| `explicit ring_buffer(operating_message& error, std::source_location site = std::source_location::current())` | 可恢复构造：已注册 OOM 钩子时，分配失败写入 `om_err_out_of_memory`（error 级）并保持空缓冲；未注册钩子时分配失败与默认构造一样终止 |
| `ring_buffer(ring_buffer&&)` / `operator=(ring_buffer&&)` | 移动构造/赋值，移动后源对象为空 |
| `try_push(const T&)` / `try_push(T&&)` | 入队，满则拒绝（返回 false，队列不变） |
| `try_emplace(args...)` | 原地构造入队，满则拒绝（返回 nullptr） |
| `push_overwrite(const T&)` / `push_overwrite(T&&)` | 入队，满则覆盖最旧；返回本次覆盖条数（0 或 1） |
| `emplace_overwrite(args...)` | 原地构造入队，满则覆盖最旧；返回新槽指针，空缓冲返回 nullptr |
| `front()` | 查看队首，空返回 nullptr（`const` 重载返回 `const T*`） |
| `pop()` | 弹出并析构队首，空返回 false |
| `try_pop(T& out)` | 弹出队首并移出赋值给 `out`，空返回 false |
| `drain(handler)` | 逐个消费排空，回调签名 `void(T&)`，返回消费数 |
| `drain_with_budget(budget, handler)` | 最多消费 `budget` 个，未尽部分保留，返回消费数 |
| `visit(handler) const` | 只读遍历（不消费），回调签名 `void(const T&)`，返回遍历数 |
| `front_run(T*& out_ptr, size_t& out_len)` | 返回队首处连续段（从读位置到段尾），供批量处理；空返回 0 |
| `pop_run(size_t n)` | 批量弹出前 `n` 个并析构，返回实际弹出数（超出部分截断） |
| `size()` / `empty()` | 元素数 / 是否为空 |
| `capacity()` | 真实容量（static constexpr） |
| `dropped_count()` | 累计被覆盖淘汰条数 |
| `clear()` | 清空并析构全部元素（保留缓冲） |

> 空缓冲契约：可恢复构造分配失败后（或移动后的源对象）为空缓冲，对象仍可安全使用——所有写入接口（`try_push`/`try_emplace`/`push_overwrite`/`emplace_overwrite`）返回失败哨兵（false/0/nullptr）不写入，读取接口返回空。

## 使用

```cpp

struct event { int type; int data; };
ring_buffer<event, 1024> buf;

// 满则拒绝
if (!buf.try_push({1, 100})) { /* 队列已满 */ }

// 满则覆盖最旧（保留最近 N 条语义）
buf.push_overwrite({2, 200});
event* slot = buf.emplace_overwrite();
slot->type = 3;

// 消费
event out;
if (buf.try_pop(out)) { /* out 为队首 */ }

size_t n = buf.drain([](event& e) {
    std::cout << "type=" << e.type << " data=" << e.data << "\n";
});

// 只读查看（不消费）
buf.visit([](const event& e) { std::cout << e.type << "\n"; });

// 批量段处理
event* run = nullptr;
size_t len = 0;
while (buf.front_run(run, len) > 0)
{
    for (size_t i = 0; i < len; ++i) { /* 批量处理 run[i] */ }
    buf.pop_run(len);
}

// 移动语义
ring_buffer<event, 1024> buf2(std::move(buf));
// buf 现在 empty

// 可恢复构造（需已注册 OOM 钩子）：失败写 om 并保持空缓冲
operating_message om;
ring_buffer<event, 1024> safe_buf(om);
if (!om) { /* 分配失败，safe_buf 为空缓冲 */ }

// 容量与统计
size_t cap = ring_buffer<event, 1024>::capacity();  // 1024
uint64_t dropped = buf2.dropped_count();
```

## 注意事项

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 用 `push_overwrite` 后期待"满了就失败" | 满时会淘汰最旧元素 | 需要满则失败用 `try_push`/`try_emplace` |
| `drain` 的 handler 内调 `*_overwrite` 入队本队列 | 覆盖会淘汰尚未消费的最旧元素 | handler 内只用 `try_push`/`try_emplace`，或先 `pop()` 手动控制 |
| `visit` 的 handler 内修改本队列 | 遍历状态被破坏 | 查看与修改分开，先 `visit` 再修改 |
| 依赖 `front()` 指针在 `pop` 后有效 | `pop` 推进读位置，指针失效 | 先拷贝或用 `try_pop` 移出 |
| 拷贝构造 `ring_buffer` | 不可拷贝 | 用移动或重新填充 |
| 想显式拿到分配失败结果 | 默认构造在分配失败时返回空缓冲 | 用 `ring_buffer(om)` 构造并检查 `om`（失败写入 `om_err_out_of_memory`，不依赖是否注册钩子） |
