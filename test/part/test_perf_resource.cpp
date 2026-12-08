// test_perf_resource.cpp - 性能测试: resource_cache<T> (百万为单位)
#include "test_common.hpp"
#include "include/part/resource/resource_cache.hpp"

#include <vector>

static volatile uint64_t g_sink = 0;

int main()
{
	t_begin("test_perf_resource — 性能测试: resource_cache<T> (百万为单位)");

	constexpr uint64_t N = 1'000'000;

	t_section(1, "acquire 吞吐");
	{
		resource_cache<int> cache;
		cache.reserve(static_cast<size_t>(N));
		double ms = t_bench_best_ms([&]() {
			cache.clear();
			for (uint64_t i = 0; i < N; ++i)
			{
				g_sink += cache.acquire(static_cast<int>(i)).generation;
			}
		}, 5);
		t_perf("acquire (预留空闲槽复用)", N, ms);
	}
	{
		double ms = t_bench_best_ms([&]() {
			resource_cache<int> cache;
			for (uint64_t i = 0; i < N; ++i)
			{
				g_sink += cache.acquire(static_cast<int>(i)).generation;
			}
		}, 5);
		t_perf("acquire (冷启动含增长)", N, ms);
	}

	t_section(2, "get 吞吐");
	{
		resource_cache<int> cache;
		cache.reserve(static_cast<size_t>(N));
		std::vector<resource_handle> handles;
		handles.reserve(static_cast<size_t>(N));
		for (uint64_t i = 0; i < N; ++i)
		{
			handles.push_back(cache.acquire(static_cast<int>(i)));
		}
		double ms = t_bench_best_ms([&]() {
			int s = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				s += *cache.get(handles[static_cast<size_t>(i)]);
			}
			g_sink += static_cast<uint64_t>(s);
		}, 5);
		t_perf("get 顺序读 (代际校验)", N, ms);

		std::vector<uint32_t> order;
		order.reserve(static_cast<size_t>(N));
		uint32_t rng = 12345u;
		for (uint64_t i = 0; i < N; ++i)
		{
			rng = rng * 1664525u + 1013904223u;
			order.push_back(rng % static_cast<uint32_t>(N));
		}
		ms = t_bench_best_ms([&]() {
			int s = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				s += *cache.get(handles[order[static_cast<size_t>(i)]]);
			}
			g_sink += static_cast<uint64_t>(s);
		}, 5);
		t_perf("get 随机读 (代际校验)", N, ms);

		ms = t_bench_best_ms([&]() {
			uint64_t hit = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				hit += cache.contains(handles[static_cast<size_t>(i)]) ? 1u : 0u;
			}
			g_sink += hit;
		}, 5);
		t_perf("contains 顺序查询", N, ms);
	}

	t_section(3, "release 吞吐");
	{
		resource_cache<int> cache;
		cache.reserve(static_cast<size_t>(N));
		std::vector<resource_handle> handles;
		handles.reserve(static_cast<size_t>(N));
		double ms = t_bench_best_ms(
			[&]() {
				cache.clear();
				handles.clear();
				for (uint64_t i = 0; i < N; ++i)
				{
					handles.push_back(cache.acquire(static_cast<int>(i)));
				}
			},
			[&]() {
				for (uint64_t i = 0; i < N; ++i)
				{
					g_sink += cache.release(handles[static_cast<size_t>(i)]) ? 1u : 0u;
				}
			}, 5);
		t_perf("release (析构+代际+回收)", N, ms);
	}

	t_section(4, "往返与稳态");
	{
		resource_cache<int> cache;
		cache.reserve(1);
		double ms = t_bench_best_ms([&]() {
			int s = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				const resource_handle h = cache.acquire(static_cast<int>(i));
				s += *cache.get(h);
				(void)cache.release(h);
			}
			g_sink += static_cast<uint64_t>(s);
		}, 5);
		t_perf("acquire+get+release 单槽往返", 3 * N, ms);
	}
	{
		constexpr uint64_t window = 1024;
		resource_cache<int> cache;
		cache.reserve(static_cast<size_t>(window));
		resource_handle hs[window];
		for (uint64_t i = 0; i < window; ++i)
		{
			hs[i] = cache.acquire(static_cast<int>(i));
		}
		double ms = t_bench_best_ms([&]() {
			uint64_t s = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				const size_t slot = static_cast<size_t>(i % window);
				s += static_cast<uint64_t>(*cache.get(hs[slot]));
				(void)cache.release(hs[slot]);
				hs[slot] = cache.acquire(static_cast<int>(slot));
			}
			g_sink += s;
		}, 5);
		t_perf("稳态窗口 get+release+acquire (1024 槽)", 3 * N, ms);
	}

	t_section(5, "遍历");
	{
		resource_cache<int> cache;
		cache.reserve(static_cast<size_t>(N));
		for (uint64_t i = 0; i < N; ++i)
		{
			(void)cache.acquire(static_cast<int>(i));
		}
		double ms = t_bench_best_ms([&]() {
			int s = 0;
			cache.for_each([&s](int v) noexcept { s += v; });
			g_sink += static_cast<uint64_t>(s);
		}, 5);
		t_perf("for_each", N, ms);

		ms = t_bench_best_ms([&]() {
			uint64_t s = 0;
			cache.for_each_with_handle([&s](resource_handle h, int v) noexcept
			{
				s += h.generation + static_cast<uint32_t>(v);
			});
			g_sink += s;
		}, 5);
		t_perf("for_each_with_handle", N, ms);
	}

	t_section(6, "拒绝路径");
	{
		resource_cache<int> cache;
		const resource_handle h = cache.acquire(1);
		(void)cache.release(h);
		double ms = t_bench_best_ms([&]() {
			uint64_t miss = 0;
			for (uint64_t i = 0; i < N; ++i)
			{
				miss += cache.get(h) == nullptr ? 1u : 0u;
			}
			g_sink += miss;
		}, 5);
		t_perf("get 陈旧句柄拒绝 (含 om 上报)", N, ms);
	}

	return t_end("resource_cache 性能");
}
