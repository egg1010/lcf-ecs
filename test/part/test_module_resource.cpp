// test_module_resource.cpp - 模块功能测试: 句柄式资源缓存 resource_cache
#include "test_common.hpp"
#include "include/part/resource/resource_cache.hpp"

#include <cstdint>
#include <cstring>
#include <cstdio>
#if defined(_WIN32)
#include <process.h>
#endif

namespace
{
// 毒化探针类型: 头尾金丝雀 + 全局存活计数, 验证无越界写/无泄漏/无双重析构
struct tracked
{
	static constexpr uint64_t head_magic = 0xA5A5A5A5A5A5A5A5ull;
	static constexpr uint64_t tail_magic = 0x5A5A5A5A5A5A5A5Aull;
	static inline int live = 0;

	uint64_t head{head_magic};
	int value{0};
	uint64_t tail{tail_magic};

	explicit tracked(int v) noexcept : value(v) { ++live; }
	tracked(const tracked& other) noexcept
		: head(other.head), value(other.value), tail(other.tail) { ++live; }
	tracked(tracked&& other) noexcept
		: head(other.head), value(other.value), tail(other.tail) { ++live; }
	tracked& operator=(const tracked&) noexcept = delete;
	tracked& operator=(tracked&&) noexcept = delete;
	~tracked() noexcept { --live; }

	[[nodiscard]] bool intact() const noexcept
	{
		return head == head_magic && tail == tail_magic;
	}
};

// 子进程毒化压力: 混合 acquire/get/release, 全程校验金丝雀与存活计数
int run_poison_stress() noexcept
{
	resource_cache<tracked> cache;
	cache.reserve(256);
	resource_handle handles[256];
	for (size_t i = 0; i < 256; ++i)
	{
		handles[i] = invalid_resource_handle;
	}
	uint32_t rng = 12345u;
	for (int step = 0; step < 200000; ++step)
	{
		rng = rng * 1664525u + 1013904223u;
		const size_t slot = (rng >> 8) % 256u;
		if (handles[slot].valid())
		{
			if ((rng & 1u) != 0u)
			{
				tracked* p = cache.get(handles[slot]);
				if (p == nullptr || !p->intact() || p->value != static_cast<int>(slot))
				{
					return 2;
				}
				p->value = static_cast<int>(slot);
			}
			else
			{
				if (!cache.release(handles[slot])) { return 3; }
				if (cache.get(handles[slot]) != nullptr) { return 4; }
				handles[slot] = invalid_resource_handle;
			}
		}
		else
		{
			handles[slot] = cache.acquire(static_cast<int>(slot));
			if (!handles[slot].valid()) { return 5; }
		}
	}
	cache.clear();
	if (tracked::live != 0) { return 6; }
	return 0;
}
} // namespace

int main(int argc, char** argv)
{
#if defined(_WIN32)
	if (argc > 1 && std::strcmp(argv[1], "poison-stress") == 0)
	{
		return run_poison_stress();
	}
#else
	(void)argc;
	(void)argv;
#endif
	t_begin("test_module_resource — 模块功能测试: resource_cache");

	t_section(1, "acquire/get/release 往返");
	{
		resource_cache<int> cache;
		t_check("初始为空", cache.empty() && cache.size() == 0);
		const resource_handle h = cache.acquire(42);
		t_check("acquire 返回有效句柄", h.valid());
		t_check("size 为 1", cache.size() == 1);
		const int* p = cache.get(h);
		t_check("get 取回构造值", p != nullptr && *p == 42);
		t_check("contains 为真", cache.contains(h));
		*cache.get(h) = 7;
		t_check("经指针可修改", *cache.get(h) == 7);
		t_check("release 成功", cache.release(h));
		t_check("release 后为空", cache.empty());
		t_check("release 后 get 为空", cache.get(h) == nullptr);
		t_check("release 后 contains 假", !cache.contains(h));
	}

	t_section(2, "陈旧句柄拒绝 (代际安全核心)");
	{
		operating_message om;
		resource_cache<int> cache(om);
		const resource_handle old = cache.acquire(1);
		(void)cache.release(old);
		t_check("释放后旧句柄 get 拒绝", cache.get(old) == nullptr);
		om.reset();
		(void)cache.get(old);
		t_check("陈旧句柄报 version_mismatch", om.is_code(om_err_version_mismatch.code));
		const resource_handle fresh = cache.acquire(2);
		t_check("复用同一槽位", fresh.index == old.index);
		t_check("复用代际递增", fresh.generation == old.generation + 1u);
		t_check("旧句柄仍被拒绝", cache.get(old) == nullptr && !cache.contains(old));
		t_check("新句柄可用", cache.get(fresh) != nullptr && *cache.get(fresh) == 2);
		t_check("旧句柄 release 拒绝", !cache.release(old));
		t_check("误 release 不伤新资源", cache.contains(fresh) && *cache.get(fresh) == 2);
	}

	t_section(3, "双重 release 与无效句柄");
	{
		operating_message om;
		resource_cache<int> cache(om);
		const resource_handle h = cache.acquire(9);
		t_check("首次 release 成功", cache.release(h));
		t_check("二次 release 拒绝", !cache.release(h));
		t_check("size 不下溢", cache.size() == 0);
		t_check("无效句柄 get 拒绝", cache.get(invalid_resource_handle) == nullptr);
		om.reset();
		(void)cache.get(invalid_resource_handle);
		t_check("无效句柄报 invalid_argument", om.is_code(om_err_invalid_argument.code));
		t_check("无效句柄 release 拒绝", !cache.release(invalid_resource_handle));
		t_check("无效句柄 contains 假", !cache.contains(invalid_resource_handle));
		const resource_handle far_handle{99999u, 1u};
		t_check("越界索引 get 拒绝", cache.get(far_handle) == nullptr);
		om.reset();
		(void)cache.get(far_handle);
		t_check("越界索引报 out_of_range", om.is_code(om_err_out_of_range.code));
		const resource_handle forged{h.index, 999u};
		t_check("伪造代际拒绝", cache.get(forged) == nullptr && !cache.contains(forged));
		const resource_handle zero{0u, 0u};
		t_check("零代际句柄拒绝", cache.get(zero) == nullptr);
	}

	t_section(4, "容量增长");
	{
		resource_cache<int> cache;
		constexpr size_t count = 10000;
		resource_handle first = invalid_resource_handle;
		bool all_valid = true;
		for (size_t i = 0; i < count; ++i)
		{
			const resource_handle h = cache.acquire(static_cast<int>(i));
			if (!h.valid()) { all_valid = false; }
			if (i == 0) { first = h; }
		}
		t_check("无预留万次 acquire 全有效", all_valid);
		t_check("size 正确", cache.size() == count);
		t_check("容量已增长", cache.capacity() >= count);
		t_check("首句柄跨增长仍可用", cache.get(first) != nullptr && *cache.get(first) == 0);
		bool values_ok = true;
		cache.for_each_with_handle([&values_ok, &cache](resource_handle h, int& v) noexcept
		{
			if (cache.get(h) != &v) { values_ok = false; }
		});
		t_check("句柄与遍历元素一致", values_ok);
	}

	t_section(5, "槽复用代际严格递增");
	{
		resource_cache<int> cache;
		uint32_t last_gen = 0;
		bool increasing = true;
		bool same_slot = true;
		uint32_t first_index = 0;
		for (int i = 0; i < 100; ++i)
		{
			const resource_handle h = cache.acquire(i);
			if (i == 0) { first_index = h.index; }
			if (h.index != first_index) { same_slot = false; }
			if (h.generation <= last_gen) { increasing = false; }
			last_gen = h.generation;
			(void)cache.release(h);
		}
		t_check("百次复用同一槽", same_slot);
		t_check("代际严格递增", increasing);
		t_check("槽高水位为 1", cache.slot_count() == 1);
	}

	t_section(6, "for_each 与 const 遍历");
	{
		resource_cache<int> cache;
		const resource_handle a = cache.acquire(1);
		(void)cache.acquire(2);
		const resource_handle c = cache.acquire(3);
		(void)cache.release(a);
		int sum = 0;
		size_t visited = 0;
		cache.for_each([&sum, &visited](int v) noexcept { sum += v; ++visited; });
		t_check("for_each 跳过空洞", visited == 2 && sum == 5);
		const auto& const_cache = cache;
		int csum = 0;
		const_cache.for_each([&csum](int v) noexcept { csum += v; });
		t_check("const for_each", csum == 5);
		uint64_t handle_sum = 0;
		bool handle_match = true;
		const_cache.for_each_with_handle([&handle_sum, &handle_match, &const_cache](resource_handle h, const int& v) noexcept
		{
			handle_sum += h.generation + static_cast<uint32_t>(v);
			if (const_cache.get(h) != &v) { handle_match = false; }
		});
		t_check("const 带句柄遍历", handle_sum == 2u + 2u + 3u);
		t_check("空洞下句柄与元素地址一致", handle_match);
		t_check("const get 可用", const_cache.get(c) != nullptr && *const_cache.get(c) == 3);
		t_check("const get 拒绝陈旧", const_cache.get(a) == nullptr);
	}

	t_section(7, "空缓存边界");
	{
		resource_cache<int> cache;
		t_check("空缓存 get 拒绝", cache.get(resource_handle{0u, 1u}) == nullptr);
		t_check("空缓存 release 拒绝", !cache.release(resource_handle{0u, 1u}));
		size_t visited = 0;
		cache.for_each([&visited](int) noexcept { ++visited; });
		t_check("空缓存遍历零次", visited == 0);
		cache.clear();
		t_check("空缓存 clear 安全", cache.empty());
		const resource_handle h = cache.acquire(5);
		t_check("clear 后可 acquire", h.valid() && *cache.get(h) == 5);
	}

	t_section(8, "clear 代际安全");
	{
		resource_cache<int> cache;
		const resource_handle a = cache.acquire(1);
		const resource_handle b = cache.acquire(2);
		const size_t cap = cache.capacity();
		cache.clear();
		t_check("clear 后为空", cache.empty() && cache.size() == 0);
		t_check("clear 保留容量", cache.capacity() == cap);
		t_check("clear 后旧句柄拒绝", cache.get(a) == nullptr && !cache.contains(b));
		const resource_handle c = cache.acquire(3);
		t_check("clear 后复用槽位", c.valid());
		t_check("clear 后代际已递增", c.generation > a.generation || c.index != a.index);
		t_check("旧句柄不复认", cache.get(a) == nullptr && cache.get(b) == nullptr);
		t_check("新句柄可用", *cache.get(c) == 3);
	}
	{
		// 空洞下 clear: 代际必须按真实槽位递增 (回归: 枚举序号≠槽位索引)
		resource_cache<int> cache;
		const resource_handle h0 = cache.acquire(10);
		const resource_handle h1 = cache.acquire(11);
		const resource_handle h2 = cache.acquire(12);
		(void)cache.release(h0);
		cache.clear();
		const resource_handle n1 = cache.acquire(21);
		const resource_handle n2 = cache.acquire(22);
		t_check("空洞 clear 后旧句柄全拒绝",
			cache.get(h0) == nullptr && cache.get(h1) == nullptr && cache.get(h2) == nullptr);
		t_check("空洞 clear 后新句柄可用", *cache.get(n1) == 21 && *cache.get(n2) == 22);
		bool match = true;
		cache.for_each_with_handle([&match, &cache](resource_handle h, int& v) noexcept
		{
			if (cache.get(h) != &v) { match = false; }
		});
		t_check("空洞 clear 后遍历句柄一致", match);
	}

	t_section(9, "槽位上限与资源不足");
	{
		operating_message om;
		resource_cache<int> cache(om);
		cache.set_slot_limit(4);
		t_check("上限可读", cache.slot_limit() == 4);
		resource_handle hs[4];
		bool ok = true;
		for (size_t i = 0; i < 4; ++i)
		{
			hs[i] = cache.acquire(static_cast<int>(i));
			if (!hs[i].valid()) { ok = false; }
		}
		t_check("上限内 acquire 成功", ok);
		const resource_handle over = cache.acquire(99);
		t_check("超限 acquire 返回无效", !over.valid());
		t_check("超限报 capacity_exceeded", om.is_code(om_err_capacity_exceeded.code));
		t_check("超限不增 size", cache.size() == 4);
		(void)cache.release(hs[2]);
		om.reset();
		const resource_handle reuse = cache.acquire(22);
		t_check("释放后可再 acquire", reuse.valid() && *cache.get(reuse) == 22);
		t_check("复用不报错", om.ok());
	}

	t_section(10, "非平凡类型生命周期 (无泄漏/无双重析构)");
	{
		const int base = tracked::live;
		{
			resource_cache<tracked> cache;
			resource_handle hs[64];
			for (size_t i = 0; i < 64; ++i)
			{
				hs[i] = cache.acquire(static_cast<int>(i));
			}
			t_check("构造计数正确", tracked::live - base == 64);
			for (size_t i = 0; i < 64; i += 2)
			{
				(void)cache.release(hs[i]);
			}
			t_check("析构计数正确", tracked::live - base == 32);
			bool canaries = true;
			cache.for_each([&canaries](tracked& t) noexcept
			{
				if (!t.intact()) { canaries = false; }
			});
			t_check("金丝雀完好 (无越界写)", canaries);
			for (size_t i = 0; i < 64; ++i)
			{
				hs[i] = cache.acquire(static_cast<int>(i));
			}
			t_check("扩容/复用后计数正确", tracked::live - base == 96);
			cache.clear();
			t_check("clear 析构全部", tracked::live == base);
		}
		t_check("析构器兜底无泄漏", tracked::live == base);
	}

	t_section(11, "大量 acquire/release 循环极限");
	{
		resource_cache<int> cache;
		cache.reserve(1024);
		resource_handle window[1024];
		for (size_t i = 0; i < 1024; ++i)
		{
			window[i] = cache.acquire(static_cast<int>(i));
		}
		bool ok = true;
		for (int round = 0; round < 200; ++round)
		{
			for (size_t i = 0; i < 1024; ++i)
			{
				const int expect = static_cast<int>(i);
				const int* p = cache.get(window[i]);
				if (p == nullptr || *p != expect) { ok = false; }
				if (!cache.release(window[i])) { ok = false; }
				window[i] = cache.acquire(expect);
				if (!window[i].valid()) { ok = false; }
			}
		}
		t_check("20 万次循环全部一致", ok);
		t_check("槽高水位不膨胀", cache.slot_count() == 1024);
		t_check("size 稳定", cache.size() == 1024);
	}

	t_section(12, "错误注入与内部兜底");
	{
		operating_message om;
		resource_cache<int> injected(om);
		(void)injected.get(invalid_resource_handle);
		t_check("注入对象收到错误", !om.ok());
		t_check("message() 即注入对象", &injected.message() == &om);
		om.reset();
		t_check("reset 后恢复 ok", injected.message().ok());
		resource_cache<int> standalone;
		(void)standalone.get(invalid_resource_handle);
		t_check("内部兜底收到错误", !standalone.message().ok());
		standalone.message().reset();
		t_check("内部兜底可复位", standalone.message().ok());
		const resource_handle h = standalone.acquire(1);
		t_check("成功路径不写错误", standalone.message().ok() && h.valid());
	}

	t_section(13, "句柄类型 traits");
	{
		t_check("句柄 8 字节", sizeof(resource_handle) == 8);
		t_check("句柄可平凡复制", std::is_trivially_copyable_v<resource_handle>);
		t_check("相等比较", (resource_handle{1u, 2u} == resource_handle{1u, 2u}));
		t_check("不等比较", (resource_handle{1u, 2u} != resource_handle{1u, 3u}));
		t_check("无效句柄常量", !invalid_resource_handle.valid());
	}

	t_section(14, "子进程毒化压力 (禁 sanitizer)");
	{
#if defined(_WIN32)
		char self[MAX_PATH] = {0};
		(void)GetModuleFileNameA(nullptr, self, MAX_PATH);
		const std::intptr_t rc = _spawnl(_P_WAIT, self, self, "poison-stress", nullptr);
		t_check("子进程 20 万步混合压力退出码 0", rc == 0);
#else
		t_check("非 Windows 本进程毒化压力", run_poison_stress() == 0);
#endif
		t_check("主进程金丝雀计数归零", tracked::live == 0);
	}

	return t_end("test_module_resource");
}
