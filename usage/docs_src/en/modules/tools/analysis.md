---
id: analysis
title: "analyzer — Microarchitecture analysis"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon:
header: "part/analysis.hpp"
---
Global namespace. `noexcept`.

Microarchitecture analyzer: memory barriers, cache control, serialized cycle measurement, address generation, cache hit measurement, adaptive hierarchy detection. Full x86/x64 support; on other platforms the barriers are compiler barriers and cache measurement falls back to cycle counting.

## Configuration and report types

| Type | Description |
|------|------|
| `analyzer::config` | Cache level threshold configuration (`l1_max`/`l2_max`/`l3_max`/`l4_max`/`cache_levels`, 3 levels by default) |
| `analyzer::cache_report` | Hit measurement report (hit rate per level + percentile cycles) |
| `analyzer::batch_result` | Batch measurement result (with baseline subtraction) |
| `analyzer::address_view` | Address view POD (holds a pointer + count) |

```cpp
analyzer::config c;            // default 3-level thresholds
c.cache_levels = 4;            // switch to 4 levels (including L4/DRAM)
c.l4_max = 150.0;

analyzer::config auto_c = analyzer::detect_config();  // adaptive detection
```

## Construction and configuration

| Interface | Description |
|------|------|
| `analyzer()` | Default construction (3-level thresholds) |
| `analyzer(config)` | Construct with the given configuration |
| `get_config()` / `set_config(c)` | Read / modify the configuration |

```cpp
analyzer a;                    // default 3 levels
analyzer a_auto(auto_c);       // adaptive configuration
a.set_config(c);               // switch configuration at runtime
```

## Memory barrier primitives (static)

| Interface | Description |
|------|------|
| `analyzer::mfence()` | Full barrier (Store + Load serialization) |
| `analyzer::lfence()` | Load barrier |
| `analyzer::sfence()` | Store barrier |

```cpp
store_data();
analyzer::sfence();
load_result();
```

## Cache control (static)

| Interface | Description |
|------|------|
| `analyzer::cache_flush(p)` | Flush a single cache line |
| `analyzer::cache_flush_range(p, bytes)` | Flush a byte range (line by line + trailing mfence) |

```cpp
analyzer::cache_flush_range(&data, sizeof(data));
```

## Cycle measurement (static)

| Interface | Description |
|------|------|
| `analyzer::now_cycles_fenced()` | Fenced cycle read (lfence; rdtsc; lfence) |
| `analyzer::measure_cycles_fenced(fn)` | Fenced paired timing (precise measurement of short code segments) |
| `analyzer::measure_loop_cycles(fn)` | Single rdtscp wrap (returns the total loop cycles) |

```cpp
uint64_t cyc = analyzer::measure_cycles_fenced([]() { /* short code */ });

uint64_t total = analyzer::measure_loop_cycles([]() {
    for (int i = 0; i < 1000; ++i) { work(i); }
});
```

## Address generation (static)

| Interface | Description |
|------|------|
| `analyzer::make_sequential_addresses(base, count, stride)` | Sequential address sequence |
| `analyzer::make_random_addresses(base, count, stride, seed)` | Random address sequence (deterministic and reproducible) |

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

## Cache hit measurement (instance methods)

| Interface | Description |
|------|------|
| `a.measure_hits(base, count, stride)` | One-stop: generate addresses, measure and classify |
| `a.measure_hits(address_view)` | Measure with pre-generated addresses, returns `cache_report` |
| `a.measure_batch(address_view, repeats=10)` | Take the best of several runs + subtract the baseline, returns `batch_result` |

```cpp
analyzer a;

// One-stop measurement
auto r = a.measure_hits(buf, 4096, sizeof(int));
// r.l1_hit_rate / r.l2_hit_rate / r.l3_hit_rate / r.miss_rate
// r.avg_cycles / r.p50_cycles / r.p95_cycles / r.p99_cycles

// Reuse pre-generated addresses
auto seq = analyzer::make_sequential_addresses(buf, 4096, sizeof(int));
analyzer::address_view av{seq.data(), seq.size()};
auto r2 = a.measure_hits(av);

// Precise batch measurement
auto b = a.measure_batch(av, 10);
// b.net_cycles_per_access: net cycles per access

// Adaptive configuration
analyzer a_auto(analyzer::detect_config());
auto r3 = a_auto.measure_hits(av);
```

## Adaptive detection and report printing (static)

| Interface | Description |
|------|------|
| `analyzer::detect_config()` | Scan 1KB→16MB working sets to detect cache levels and thresholds |
| `analyzer::print_report(label, r)` | Print `cache_report` to stdout |
| `analyzer::print_batch(label, r)` | Print `batch_result` to stdout |
| `analyzer::print_config(label, c)` | Print `config` to stdout |

```cpp
analyzer::config c = analyzer::detect_config();
analyzer::print_config("detected", c);

auto r = a.measure_hits(av);
analyzer::print_report("sequential", r);
// Output: sequential | L1: 98.9%  L2:  1.1%  L3:  0.0%  Miss:  0.0% | avg=  2.7  p50=  2.0  ...

auto b = a.measure_batch(av, 10);
analyzer::print_batch("batch", b);
```
