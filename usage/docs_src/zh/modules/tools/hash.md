---
id: hash
title: "fnv1a / crc32c — 哈希与校验"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: H
header: "part/fnv1a.hpp part/crc32c.hpp"
---
全局命名空间。

## fnv1a — 字符串哈希

| 接口 | 说明 |
|------|------|
| `FNV_OFFSET_BASIS_64` / `FNV_PRIME_64` | 64 位 FNV-1a 常量 |
| `fnv1a_consteval(s)` | 编译期计算，参数为以空字符结尾的字符串 |
| `fnv1a_runtime(s)` | 运行期计算（以空字符结尾） |
| `fnv1a_runtime(s, len)` | 运行期计算（指定长度） |

## crc32c — CRC32C 校验

| 接口 | 说明 |
|------|------|
| `compute_crc32c(data, len)` | 返回 `uint32_t` 校验值 |

## 示例

```cpp
constexpr uint64_t id = fnv1a_consteval("entity");
const uint64_t runtime = fnv1a_runtime("entity");
const uint32_t crc = compute_crc32c(data.data(), data.size());
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 把 crc32c 当加密哈希 | 它只用于完整性校验 | 安全场景使用专用加密算法 |
| 对含空字符的缓冲区用 `fnv1a_runtime(s)` | 只计算到首个空字符 | 改用带 `len` 的重载 |
