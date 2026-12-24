// test_module_list_memory_pool_fuzz.cpp - 随机 fuzz: list_memory_pool 可变大小块分配器
#include "test_common.hpp"
#include "include/part/memory/list_memory_pool.hpp"

#include <cstdint>

using memory::list_memory_pool;

namespace {

std::uint64_t g_rng = 0x9E3779B97F4A7C15ull;

std::uint64_t next_random() noexcept
{
    g_rng ^= g_rng << 7;
    g_rng ^= g_rng >> 9;
    g_rng ^= g_rng << 8;
    return g_rng;
}

} // namespace

int main()
{
    t_begin("test_module_list_memory_pool_fuzz — 随机 fuzz: list_memory_pool");

    constexpr std::size_t SLOT_COUNT = 4096;
    static void* slots[SLOT_COUNT] = {};
    list_memory_pool pool;
    bool ok = true;

    for (std::size_t i = 0; i < 1'000'000; ++i)
    {
        const std::size_t k = static_cast<std::size_t>(next_random() % SLOT_COUNT);
        if (slots[k] != nullptr)
        {
            const bool deleted = (next_random() & 1u) != 0 ? pool.soft_delete(slots[k])
                                                            : pool.hard_delete(slots[k]);
            if (!deleted)
            {
                t_check("删除失败", false);
                std::printf("  DEBUG: delete failed at i=%zu k=%zu\n", i, k);
                break;
            }
            slots[k] = nullptr;
        }
        else
        {
            const std::uint64_t r = next_random();
            std::size_t size = static_cast<std::size_t>(r % 4096u) + 1u;
            if ((r % 4096u) == 0u)
                size = 600000u;
            slots[k] = pool.acquire(size);
        }
        if ((i & 0xFFFFu) == 0u)
        {
            if (!pool.debug_validate())
            {
                std::printf("  DEBUG: debug_validate failed at i=%zu\n", i);
                ok = false;
                break;
            }
        }
    }

    const auto before = pool.stats();
    const double fragmentation = before.live_bytes != 0
                                     ? static_cast<double>(before.reserved_bytes) /
                                           static_cast<double>(before.live_bytes)
                                     : 0.0;
    t_section(1, "碎片比 benchmark");
    t_check("碎片比 reserved/live <= 1.5", fragmentation <= 1.5);
    std::printf("  reserved=%zu live=%zu ratio=%.3f\n", before.reserved_bytes,
                before.live_bytes, fragmentation);

    for (std::size_t i = 0; i < SLOT_COUNT; ++i)
    {
        if (slots[i] != nullptr)
            ok = pool.hard_delete(slots[i]) && ok;
    }

    t_section(2, "随机 fuzz (1e6 次操作，固定种子)");
    t_check("全程操作成功且 debug_validate 通过", ok);
    t_check("释放后 live_bytes == 0", pool.stats().live_bytes == 0);
    t_check("最终 debug_validate 通过", pool.debug_validate());

    return t_end("list_memory_pool fuzz ");
}
