---
id: hash
title: "fnv1a / crc32c — Hashing and checksums"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/fnv1a.hpp part/crc32c.hpp"
---
Global namespace.

## fnv1a — String hashing

| Interface | Description |
|------|------|
| `FNV_OFFSET_BASIS_64` / `FNV_PRIME_64` | 64-bit FNV-1a constants |
| `fnv1a_consteval(s)` | Compile-time computation, the argument is a null-terminated string |
| `fnv1a_runtime(s)` | Runtime computation (null-terminated) |
| `fnv1a_runtime(s, len)` | Runtime computation (explicit length) |

## crc32c — CRC32C checksum

| Interface | Description |
|------|------|
| `compute_crc32c(data, len)` | Returns a `uint32_t` checksum value |

## Example

```cpp
constexpr uint64_t id = fnv1a_consteval("entity");
const uint64_t runtime = fnv1a_runtime("entity");
const uint32_t crc = compute_crc32c(data.data(), data.size());
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Treating crc32c as a cryptographic hash | It is only for integrity checks | Use dedicated cryptographic algorithms for security scenarios |
| Using `fnv1a_runtime(s)` on a buffer containing null characters | Only computes up to the first null character | Use the overload that takes `len` |
