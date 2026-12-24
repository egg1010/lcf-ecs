---
id: analysis
title: "analyzer — 微架构分析"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon: A
header: "part/analysis.hpp"
---
全局命名空间。`noexcept`。

微架构分析器：内存屏障、缓存控制、序列化周期测量、地址生成、缓存命中测量、自适应层级检测。x86/x64 全套支持，其他平台屏障为编译器屏障，缓存测量回退到周期计数。

## 配置与报告类型

| 类型 | 说明 |
|------|------|
| `analyzer::config` | 缓存层级阈值配置（`l1_max`/`l2_max`/`l3_max`/`l4_max`/`cache_levels`，默认 3 级） |
| `analyzer::cache_report` | 命中测量报告（各级命中率 + 百分位周期） |
| `analyzer::batch_result` | 批量测量结果（含基线扣除） |
| `analyzer::address_view` | 地址视图 POD（持有指针 + 数量） |

```cpp
analyzer::config c;            // 默认 3 级阈值
c.cache_levels = 4;            // 切换为 4 级 (含 L4/DRAM)
c.l4_max = 150.0;

analyzer::config auto_c = analyzer::detect_config();  // 自适应检测
```

## 构造与配置

| 接口 | 说明 |
|------|------|
| `analyzer()` | 默认构造（3 级阈值） |
| `analyzer(config)` | 用指定配置构造 |
| `get_config()` / `set_config(c)` | 读取 / 修改配置 |

```cpp
analyzer a;                    // 默认 3 级
analyzer a_auto(auto_c);       // 自适应配置
a.set_config(c);               // 运行时切换配置
```

## 内存屏障原语（静态）

| 接口 | 说明 |
|------|------|
| `analyzer::mfence()` | 全屏障（Store + Load 序列化） |
| `analyzer::lfence()` | Load 屏障 |
| `analyzer::sfence()` | Store 屏障 |

```cpp
store_data();
analyzer::sfence();
load_result();
```

## 缓存控制（静态）

| 接口 | 说明 |
|------|------|
| `analyzer::cache_flush(p)` | 刷新单条缓存行 |
| `analyzer::cache_flush_range(p, bytes)` | 刷新字节范围（逐行 + 尾部 mfence） |

```cpp
analyzer::cache_flush_range(&data, sizeof(data));
```

## 周期测量（静态）

| 接口 | 说明 |
|------|------|
| `analyzer::now_cycles_fenced()` | 全屏障周期读取（lfence; rdtsc; lfence） |
| `analyzer::measure_cycles_fenced(fn)` | 全屏障配对计时（短代码段精确测量） |
| `analyzer::measure_loop_cycles(fn)` | 单次 rdtscp 包裹（返回循环总周期） |

```cpp
uint64_t cyc = analyzer::measure_cycles_fenced([]() { /* 短代码 */ });

uint64_t total = analyzer::measure_loop_cycles([]() {
    for (int i = 0; i < 1000; ++i) { work(i); }
});
```

## 地址生成（静态）

| 接口 | 说明 |
|------|------|
| `analyzer::make_sequential_addresses(base, count, stride)` | 顺序地址序列 |
| `analyzer::make_random_addresses(base, count, stride, seed)` | 随机地址序列（确定性可复现） |

```cpp
int buf[4096];
auto seq = analyzer::make_sequential_addresses(buf, 4096, sizeof(int));
auto rnd = analyzer::make_random_addresses(buf, 4096, sizeof(int), 42);

analyzer::address_view av{seq.data(), seq.size()};
for (size_t i = 0; i < av.size(); ++i) {
    volatile int v = *static_cast<const volatile int*>(av[i]);
    (void)v;
}
```

## 缓存命中测量（实例方法）

| 接口 | 说明 |
|------|------|
| `a.measure_hits(base, count, stride)` | 一站式：生成地址、测量并分类 |
| `a.measure_hits(address_view)` | 用预生成地址测量，返回 `cache_report` |
| `a.measure_batch(address_view, repeats=10)` | 批量取最优 + 扣除基线，返回 `batch_result` |

```cpp
analyzer a;

// 一站式测量
auto r = a.measure_hits(buf, 4096, sizeof(int));
// r.l1_hit_rate / r.l2_hit_rate / r.l3_hit_rate / r.miss_rate
// r.avg_cycles / r.p50_cycles / r.p95_cycles / r.p99_cycles

// 预生成地址复用
auto seq = analyzer::make_sequential_addresses(buf, 4096, sizeof(int));
analyzer::address_view av{seq.data(), seq.size()};
auto r2 = a.measure_hits(av);

// 批量精确测量
auto b = a.measure_batch(av, 10);
// b.net_cycles_per_access: 净每次访问周期

// 自适应配置
analyzer a_auto(analyzer::detect_config());
auto r3 = a_auto.measure_hits(av);
```

## 自适应检测与报告打印（静态）

| 接口 | 说明 |
|------|------|
| `analyzer::detect_config()` | 扫描 1KB→16MB 工作集检测缓存层级与阈值 |
| `analyzer::print_report(label, r)` | 打印 `cache_report` 到 stdout |
| `analyzer::print_batch(label, r)` | 打印 `batch_result` 到 stdout |
| `analyzer::print_config(label, c)` | 打印 `config` 到 stdout |

```cpp
analyzer::config c = analyzer::detect_config();
analyzer::print_config("检测结果", c);

auto r = a.measure_hits(av);
analyzer::print_report("顺序访问", r);
// 输出: 顺序访问 | L1: 98.9%  L2:  1.1%  L3:  0.0%  Miss:  0.0% | avg=  2.7  p50=  2.0  ...

auto b = a.measure_batch(av, 10);
analyzer::print_batch("批量测量", b);
```
