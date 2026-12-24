---
id: operating_message
title: "operating_message — 错误对象"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon: O
header: "part/operating_message.hpp"
---
一次调用一个对象，只描述最近一次失败。

- 2 字节，可平凡复制，失败路径不分配
- 错误码 14 位，`code()` 返回，0 表示成功
- 级别 2 位，`level()` 返回 debug / info / warn / error

## msg_level

```cpp
enum class msg_level : uint8_t {
    debug = 0,
    info  = 1,
    warn  = 2,
    error = 3
};
```

## 接口

| 接口 | 说明 |
|------|------|
| `ok()` / `operator bool()` | 是否成功 |
| `code()` | 错误码，成功为 0 |
| `is_code(c)` | 判断错误码 |
| `level()` | 本次失败级别 |
| `write_failure(code, level)` | 写入失败，保留首个失败 |
| `write(false, code, level)` | 带标签写入失败 |
| `check(cond, ...)` | 条件不成立时写入并返回 false |
| `operator+=(other)` | 合并，保留首个失败 |
| `reset()` | 恢复成功 |

## 使用

```cpp
const operating_message result = manager.add(e, position{1.0f, 2.0f, 3.0f});
if (!result)
{
    std::string_view name = om_error_name(result.code());
    std::fprintf(stderr, "add failed: %.*s level=%d\n",
                 static_cast<int>(name.size()), name.data(),
                 static_cast<int>(result.level()));
}
```

## 错误码

| 常量 | 含义 |
|------|------|
| `om_err_type_mismatch` | 类型不匹配 |
| `om_err_invalid_entity` | 实体无效 |
| `om_err_version_mismatch` | 版本不匹配 |
| `om_err_out_of_range` | 索引越界 |
| `om_err_null_pointer` | 空指针 |
| `om_err_capacity_exceeded` | 容量超限 |
| `om_err_not_found` | 未找到 |
| `om_err_already_exists` | 已存在 |
| `om_err_out_of_memory` | 内存分配失败 |
| `om_err_invalid_argument` | 参数非法 |
| `om_err_unsupported_operation` | 当前模式不支持 |
| `om_err_cancelled` | 已取消 |
| `om_err_timeout` | 等待超时 |
| `om_err_not_running` | 目标未启动 |
| `om_err_shutting_down` | 正在关闭 |
| `om_err_queue_full` | 队列已满 |
| `om_err_decode_failed` | 解码失败 |
| `om_err_io_failed` | IO 失败 |
| `om_err_checksum_failed` | 校验失败 |
| `om_err_spawn_failed` | 执行体创建失败 |
| `om_err_internal_invariant` | 内部不变量破坏 |
| `om_err_task_body_faulted` | 任务体执行异常 |

自定义错误码用 `om_user_error_code("my_error")` 生成，名称由调用方自己保存。库错误码与自定义错误码分属两个池，互不相同；`om_pool_of(code)` 返回 `0` 为库码、`1` 为自定义码。

## 首错工具

链式与管道一次执行共用一个错误对象，只保留首个失败：

```cpp
operating_message error;
if (!stage1(in, mid))
{
    return false;
}
if (!stage2(mid, out))
{
    return false;
}
```

| 接口 | 说明 |
|------|------|
| `om_write_first_failure(dst, failed, level, code, site)` | 目标成功时写入首错并返回 true；失败或空目标返回 false |
| `om_merge_first_failure(dst, src)` | 目标成功时复制 src 的首错；目标已失败不覆盖 |

## 名称查询

| 接口 | 说明 |
|------|------|
| `om_error_name(code)` | 编译期目录查名称；自定义池的码返回 `"user_error"`，其余未收录返回 `"unknown"` |
| `om_error_desc(code)` | 编译期目录查描述；自定义池的码返回“用户自定义错误” |

## 使用注意

| 注意点 | 说明 |
|--------|------|
| 同一对象不并发写 | 一个对象只在一个线程内使用 |
| 无位置信息 | 排障依赖错误码名称与调用栈 |
| 失败路径不分配 | 全程无堆分配 |
| 无全局状态 | 统计、去重、恢复策略由调用方自建容器实现 |
