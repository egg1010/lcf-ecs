#pragma once

// force_inline.hpp - 跨平台编译器属性宏集中定义
// 所有平台分支 (#if defined(__GNUC__)/__clang__/_MSC_VER) 集中在此,
// 各模块只 #include 本头文件使用宏, 不再内联 #if 条件编译块.
// 支持: GCC / Clang / MSVC (x86/x64/ARM64)

// 内联控制
#ifndef LCF_FORCE_INLINE
#if defined(_MSC_VER)
#define LCF_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define LCF_FORCE_INLINE inline __attribute__((always_inline))
#else
#define LCF_FORCE_INLINE inline
#endif
#endif

#ifndef LCF_NOINLINE
#if defined(_MSC_VER)
#define LCF_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define LCF_NOINLINE __attribute__((noinline))
#else
#define LCF_NOINLINE
#endif
#endif

// 函数属性
// pure: 无副作用, 结果仅依赖参数 (MSVC 无等价, 空)
#if defined(__GNUC__) || defined(__clang__)
#define LCF_PURE [[gnu::pure]]
#else
#define LCF_PURE
#endif

// flatten: 内联被调用函数 (MSVC 无等价, 空)
#ifndef LCF_FLATTEN
#if defined(__GNUC__) || defined(__clang__)
#define LCF_FLATTEN [[gnu::flatten]]
#else
#define LCF_FLATTEN
#endif
#endif

// restrict 限定符: __restrict 在 MSVC/GCC/Clang 均被识别 (C++ 扩展)
#define LCF_RESTRICT __restrict

// 不可达路径: MSVC 用 __assume(0), GCC/Clang 用 __builtin_unreachable()
#if defined(_MSC_VER) && !defined(__clang__)
#define LCF_UNREACHABLE() __assume(0)
#else
#define LCF_UNREACHABLE() __builtin_unreachable()
#endif

// 确定性终止: 防御性检查用; LCF_UNREACHABLE 仅优化提示, 不产生实际终止代码
#if defined(_MSC_VER) && !defined(__clang__)
#define LCF_TRAP() __debugbreak()
#else
#define LCF_TRAP() __builtin_trap()
#endif

// 函数级 AVX2 定向: GCC/Clang 用 gnu::target 激活定向函数;
// MSVC 忽略 (intrinsics 不受 /arch 限制, 由运行时检测守卫调用)
#if defined(_MSC_VER) && !defined(__clang__)
#define LCF_TARGET_AVX2
#else
#define LCF_TARGET_AVX2 [[gnu::target("avx2")]]
#endif

// 预取指令
#if defined(__GNUC__) || defined(__clang__)
#define LCF_PREFETCH_R(ptr) __builtin_prefetch(ptr, 0, 3)   // 读, L1 (高局部性)
#define LCF_PREFETCH_NTA(ptr) __builtin_prefetch(ptr, 0, 0)  // 读, 非临时 (不污染缓存)
#elif defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
#define LCF_PREFETCH_R(ptr) _mm_prefetch(reinterpret_cast<const char*>(ptr), _MM_HINT_T0)
#define LCF_PREFETCH_NTA(ptr) _mm_prefetch(reinterpret_cast<const char*>(ptr), _MM_HINT_NTA)
#elif defined(_MSC_VER)
#include <intrin.h>
#define LCF_PREFETCH_R(ptr) __prefetch(ptr)
#define LCF_PREFETCH_NTA(ptr) __prefetch(ptr)
#else
#define LCF_PREFETCH_R(ptr) ((void)0)
#define LCF_PREFETCH_NTA(ptr) ((void)0)
#endif


// x86/x64 架构判定: SIMD intrinsic 只在 x86 族可用, arm64 上整段不参与编译
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#define LCF_HAS_X86_SIMD 1
#else
#define LCF_HAS_X86_SIMD 0
#endif

// 编译器假设: 告知优化器条件恒真, 用于边界检查之后消去冗余分支
#if defined(_MSC_VER) && !defined(__clang__)
#define LCF_ASSUME(cond) __assume(cond)
#elif defined(__clang__)
#define LCF_ASSUME(cond) __builtin_assume(cond)
#elif defined(__GNUC__)
#define LCF_ASSUME(cond) do { if (!(cond)) { __builtin_unreachable(); } } while (false)
#else
#define LCF_ASSUME(cond) ((void)0)
#endif

// 空成员优化: MSVC 需显式命名空间属性, 标准写法会被静默忽略
#if defined(_MSC_VER) && !defined(__clang__)
#define LCF_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#define LCF_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

// 内存栅栏: MSVC 用 intrin, GCC/Clang 用内联汇编 (仅 x86)
// 非 x86 的 GCC/Clang: mfence/lfence/sfence 是 x86 指令, 退化为编译器栅栏
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
#define LCF_COMPILER_FENCE() _ReadWriteBarrier()
#define LCF_MEMORY_FENCE() _mm_mfence()
#define LCF_LOAD_FENCE() _mm_lfence()
#define LCF_STORE_FENCE() _mm_sfence()
#elif (defined(__GNUC__) || defined(__clang__)) && LCF_HAS_X86_SIMD
#define LCF_COMPILER_FENCE() __asm__ __volatile__("" ::: "memory")
#define LCF_MEMORY_FENCE() __asm__ __volatile__("mfence" ::: "memory")
#define LCF_LOAD_FENCE() __asm__ __volatile__("lfence" ::: "memory")
#define LCF_STORE_FENCE() __asm__ __volatile__("sfence" ::: "memory")
#elif defined(__GNUC__) || defined(__clang__)
#define LCF_COMPILER_FENCE() __asm__ __volatile__("" ::: "memory")
#define LCF_MEMORY_FENCE() LCF_COMPILER_FENCE()
#define LCF_LOAD_FENCE() LCF_COMPILER_FENCE()
#define LCF_STORE_FENCE() LCF_COMPILER_FENCE()
#else
#define LCF_COMPILER_FENCE() ((void)0)
#define LCF_MEMORY_FENCE() ((void)0)
#define LCF_LOAD_FENCE() ((void)0)
#define LCF_STORE_FENCE() ((void)0)
#endif

// 运行时 AVX2 检测
//   MSVC 没有函数级 target 属性, AVX2 intrinsic 需要全局 /arch:AVX2 才安全;
//   在未启用该选项的构建上会生成非法指令 (0xC000001D), 因此 MSVC 一律走标量路径。
//   GCC/Clang 用 gnu::target 做函数级隔离, 运行时检测后才进入。
//   clang-cl 虽定义 __clang__ 但同时定义 _MSC_VER, 其链接器不提供 __cpu_model/__cpu_indicator_init,
//   故 CPU 检测排除 _MSC_VER, 让 clang-cl 走下方 MSVC 的 __cpuid 路径 (target 属性仍保留)。
#if (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER) && LCF_HAS_X86_SIMD
#define LCF_CPU_HAS_AVX2() (__builtin_cpu_supports("avx2") != 0)
#else
#define LCF_CPU_HAS_AVX2() false
#endif

// 函数级 SSE4.2 定向 (CRC32C 硬件指令)
// MSVC 的 crc32 intrinsic 不受 /arch 限制, 留空; 非 x86 留空
#if (defined(__GNUC__) || defined(__clang__)) && LCF_HAS_X86_SIMD
#define LCF_TARGET_SSE42 [[gnu::target("sse4.2")]]
#else
#define LCF_TARGET_SSE42
#endif

// 运行时 SSE4.2 检测 (CRC32C 派发用, 进入硬件路径前必须先检测)
#if (defined(__GNUC__) || defined(__clang__)) && !defined(_MSC_VER) && LCF_HAS_X86_SIMD
#define LCF_CPU_HAS_SSE42() (__builtin_cpu_init(), __builtin_cpu_supports("sse4.2") != 0)
#elif defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
[[nodiscard]] inline bool lcf_cpu_has_sse42() noexcept
{
    int info[4];
    __cpuid(info, 1);
    return (info[2] & (1 << 20)) != 0;
}
#define LCF_CPU_HAS_SSE42() lcf_cpu_has_sse42()
#else
#define LCF_CPU_HAS_SSE42() false
#endif
