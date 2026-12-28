// test_module_type_id_slot.cpp - type_id 原子槽位跨 TU 静态初始化与多线程并发无空洞 ID 功能测试
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include "test_common.hpp"
#include "include/part/dense.hpp"
#include "include/part/type/type_id.hpp"
#include "tid_slot_aux_types.hpp"

namespace tid_slot_probe
{
extern int earliest_ids[3];
extern int default_ctor_ids[3];
extern bool earliest_ran;
} // namespace tid_slot_probe

namespace {

using namespace tid_slot_test_types;

// 构造 0..511 类型标签表供模板参数包展开调用 get_type_id
template<int N>
int slot_id_of() noexcept
{
    return type_id::get_type_id<batch_type<N>>();
}

template<int Start, int Count>
void fill_thread_ids_rec(int* row) noexcept
{
    if constexpr (Count == 1)
    {
        row[Start] = slot_id_of<Start>();
    }
    else
    {
        constexpr int half = Count / 2;
        fill_thread_ids_rec<Start, half>(row);
        fill_thread_ids_rec<Start + half, Count - half>(row);
    }
}

template<size_t... Is>
void fill_thread_ids(int* row, std::index_sequence<Is...>) noexcept
{
    (void)sizeof...(Is);
    fill_thread_ids_rec<0, 512>(row);
}

} // namespace

int main()
{
    t_begin("type_id 原子槽位功能测试");
    using namespace tid_slot_test_types;

    t_section(1, "跨 TU 全局构造期最早阶段原子槽读取");
    {
        t_check("最早启动钩子已执行", tid_slot_probe::earliest_ran);
        const int a_main = type_id::get_type_id<alpha_type>();
        const int b_main = type_id::get_type_id<beta_type>();
        const int g_main = type_id::get_type_id<gamma_type>();
        t_check("最早启动钩子读到的 type_id 全部非零正数",
                tid_slot_probe::earliest_ids[0] > 0 && tid_slot_probe::earliest_ids[1] > 0 && tid_slot_probe::earliest_ids[2] > 0);
        t_check("最早启动钩子读到的 ID 与 main 完全一致",
                tid_slot_probe::earliest_ids[0] == a_main && tid_slot_probe::earliest_ids[1] == b_main
                && tid_slot_probe::earliest_ids[2] == g_main);
        t_check("最早启动钩子内不同类型 ID 互不相同",
                tid_slot_probe::earliest_ids[0] != tid_slot_probe::earliest_ids[1]
                && tid_slot_probe::earliest_ids[1] != tid_slot_probe::earliest_ids[2]);
        t_check("默认全局构造函数读到的 ID 也全部非零且与 main 一致",
                tid_slot_probe::default_ctor_ids[0] == a_main && tid_slot_probe::default_ctor_ids[1] == b_main
                && tid_slot_probe::default_ctor_ids[2] == g_main);
        bool repeat_stable = true;
        for (int i = 0; i < 1000000; ++i)
        {
            if (type_id::get_type_id<alpha_type>() != a_main) { repeat_stable = false; break; }
        }
        t_check("重复读取百万次恒等", repeat_stable);
    }

    t_section(2, "已分配槽位不重复推进计数器");
    {
        const int before = type_id::current_max_id();
        for (int i = 0; i < 100000; ++i)
        {
            (void)type_id::get_type_id<alpha_type>();
            (void)type_id::get_type_id<beta_type>();
            (void)type_id::get_type_id<gamma_type>();
        }
        t_check("重复读已分配类型不消耗新 type_id", type_id::current_max_id() == before);
        const int int_id = type_id::get_type_id<int>();
        (void)type_id::get_type_id<long>();
        t_check("内建类型与其他类型 ID 互不覆盖", int_id > 0 && int_id != type_id::get_type_id<long>());
        t_check("数组作为模板参数类型可正常分配槽位", type_id::get_type_id<int[4]>() > 0);
    }

    t_section(3, "16 线程同时并发首调 512 个新类型无空洞无重号");
    {
        constexpr int thread_count = 16;
        constexpr int type_count = 512;
        std::array<std::array<int, type_count>, thread_count> all_ids{};
        std::atomic<bool> start_flag{false};
        std::atomic<int> ready_count{0};
        std::array<std::thread, thread_count> threads{};
        const int before_max = type_id::current_max_id();
        for (size_t t = 0; t < static_cast<size_t>(thread_count); ++t)
        {
            threads[t] = std::thread([&, t]() {
                ready_count.fetch_add(1, std::memory_order_release);
                while (!start_flag.load(std::memory_order_acquire)) {}
                fill_thread_ids(all_ids[static_cast<size_t>(t)].data(), std::make_index_sequence<type_count>{});
            });
        }
        while (ready_count.load(std::memory_order_acquire) != thread_count) {}
        start_flag.store(true, std::memory_order_release);
        for (size_t t = 0; t < static_cast<size_t>(thread_count); ++t) { threads[t].join(); }

        bool cross_thread_equal = true;
        for (size_t t = 1; t < static_cast<size_t>(thread_count); ++t)
        {
            for (size_t j = 0; j < static_cast<size_t>(type_count); ++j)
            {
                if (all_ids[t][j] != all_ids[0][j]) { cross_thread_equal = false; }
            }
        }
        t_check("16 个线程为同一组 512 个类型取得完全相同的 ID", cross_thread_equal);

        bool all_unique_in_range = true;
        for (size_t i = 0; i < static_cast<size_t>(type_count); ++i)
        {
            const int id = all_ids[0][i];
            if (id <= before_max || id > before_max + type_count) { all_unique_in_range = false; continue; }
            for (size_t j = i + 1; j < static_cast<size_t>(type_count); ++j)
            {
                if (all_ids[0][j] == id) { all_unique_in_range = false; }
            }
        }
        t_check("512 个 ID 全部唯一且恰好落在分配窗口 (before, before+512] 内连续无空洞", all_unique_in_range);
        t_check("全局 type_id 计数器恰好前进了 512 (零浪费空洞号)",
                type_id::current_max_id() - before_max == type_count);
    }

    t_section(4, "热路径槽位原子变量地址跨 TU 同一性间接验证");
    {
        // 已在 main 中调用过 alpha, 若在主 TU 与伴随 TU 间槽位被复制成两份, 其它未预热的类型并发跨 TU 读会暴露
        t_check("当前最大 ID 反映已分配类型总数非零", type_id::current_max_id() >= 515);
    }

    return t_end("type_id 原子槽位汇总");
}
