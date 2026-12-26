---
id: force_inline
title: "force_inline — 跨平台编译器属性宏"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon: F
header: "part/force_inline.hpp"
---
头文件：`part/force_inline.hpp`。本头文件集中定义跨编译器（MSVC / GCC / Clang）的属性与指令宏，用户可直接在自定义类型或函数上使用，无需关心平台差异。

## 内联与函数属性宏

| 宏 | 说明 |
|------|------|
| `LCF_FORCE_INLINE` | 强制内联修饰（MSVC `__forceinline`；GCC/Clang `inline __attribute__((always_inline))`） |
| `LCF_NOINLINE` | 禁止内联修饰 |
| `LCF_PURE` | 标记函数结果仅依赖参数且无副作用（MSVC 下为空） |
| `LCF_FLATTEN` | 提示内联被调用函数（MSVC 下为空） |
| `LCF_RESTRICT` | 指针限定符 `__restrict` |
| `LCF_NO_UNIQUE_ADDRESS` | 空基类/空成员不占独立地址的属性修饰 |

## 分支假设与终止宏

| 宏 | 说明 |
|------|------|
| `LCF_ASSUME(cond)` | 向编译器声明 `cond` 在此路径恒成立 |
| `LCF_UNREACHABLE()` | 标记当前路径不可到达（仅编译器提示） |
| `LCF_TRAP()` | 兼容保留的空操作宏（展开为 `((void)0)`，**不触发调试中断、不产生陷阱指令、不终止程序**）；全库错误统一走 `report_error` / `operating_message` 上报与安全兜底 |

> 全库不 `abort`、不执行陷阱指令、不直接终止进程：`LCF_TRAP()` 仅为源码兼容保留的空宏。`LCF_UNREACHABLE()` 是编译器不可达路径优化提示（库内部未在任何路径调用它），仅可在编译期保证绝不会执行到的分支使用，不可用于运行时错误分支。

## 架构、SIMD 与预取宏

| 宏 | 说明 |
|------|------|
| `LCF_HAS_X86_SIMD` | 编译期常量：`1` 表示 x86/x64 目标，`0` 表示其他架构 |
| `LCF_TARGET_AVX2` | 函数级 AVX2 target 属性（MSVC 下为空，需全局 `/arch:AVX2`） |
| `LCF_TARGET_SSE42` | 函数级 SSE4.2 target 属性（MSVC / 非 x86 下为空） |
| `LCF_CPU_HAS_AVX2()` | 运行期检测当前 CPU 是否支持 AVX2（MSVC 未开 `/arch:AVX2` 时返回 `false`） |
| `LCF_CPU_HAS_SSE42()` | 运行期检测当前 CPU 是否支持 SSE4.2 |
| `LCF_PREFETCH_R(ptr)` / `LCF_PREFETCH_NTA(ptr)` | 预取内存地址供后续读取（不可移植目标上为空操作） |

## 内存栅栏宏

| 宏 | 说明 |
|------|------|
| `LCF_COMPILER_FENCE()` | 编译器内存屏障 |
| `LCF_MEMORY_FENCE()` | 全内存屏障（非 x86 GCC/Clang 退化为编译器屏障） |
| `LCF_LOAD_FENCE()` / `LCF_STORE_FENCE()` | 读屏障 / 写屏障 |

## 使用示例

```cpp
#include "part/force_inline.hpp"

struct point { float x, y, z; };

LCF_FORCE_INLINE float dot(const point& a, const point& b) noexcept
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

LCF_NOINLINE int slow_path(int v) noexcept
{
    LCF_ASSUME(v >= 0);
    return v * 2;
}
```
