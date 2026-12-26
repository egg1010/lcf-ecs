// test_perf_thread.cpp - 性能测试: thread 模块（新核心类组合与顺序表接口）
#include "test_common.hpp"
#include "include/thread/manager.hpp"

#include <atomic>
#include <cstdint>

namespace
{
std::atomic<std::uint64_t> g_sink{0};

void empty_task() noexcept
{
    g_sink.fetch_add(1, std::memory_order_relaxed);
}

void range_sum(std::uint64_t begin, std::uint64_t end) noexcept
{
    std::uint64_t sum = 0;
    for (std::uint64_t i = begin; i < end; ++i)
    {
        sum += i;
    }
    g_sink.fetch_add(sum, std::memory_order_relaxed);
}
} // namespace

int main()
{
    t_begin("test_perf_thread — 性能测试: thread 模块 (百万为单位)");

    constexpr std::uint64_t N = 20000;

    t_section(1, "任务槽创建、软删除与原位覆盖");
    {
        double ms_create = t_bench_best_ms([&]() { thread::manager m; },
                                           [&]() {
            thread::manager m;
            for (std::uint64_t i = 0; i < N; ++i)
            {
                (void)m.create_task<&empty_task>();
            }
        }, 3);
        (void)ms_create;

        thread::manager m;
        for (std::uint64_t i = 0; i < N; ++i)
        {
            (void)m.create_task<&empty_task>();
        }
        // 分批覆盖 soft_delete / overwrite 以便计时
        thread::task_handle batch[2000];
        for (int i = 0; i < 2000; ++i)
        {
            batch[i] = m.create_task<&empty_task>();
        }
        timer t0;
        for (int i = 0; i < 2000; ++i)
        {
            (void)m.soft_delete_task(batch[i]);
        }
        t_perf("soft_delete_task 软删除 2e3 任务槽", 2000, t0.elapsed_milliseconds());
        timer t1;
        std::uint64_t reused = 0;
        for (int i = 0; i < 2000; ++i)
        {
            if (m.overwrite_task<&empty_task>(batch[i]).valid())
            {
                ++reused;
            }
        }
        t_perf("overwrite_task 原位覆盖 2e3 任务槽", 2000, t1.elapsed_milliseconds());
        t_check("软删除覆盖全部成功且代际递增", reused == 2000 && m.memory_usage().task_slots_used >= N);
    }

    t_section(2, "顺序表绑定与解绑");
    {
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        constexpr std::uint64_t B = 2000;
        thread::task_handle hs[2000];
        for (std::uint64_t i = 0; i < B; ++i)
        {
            hs[i] = m.create_task<&empty_task>();
        }
        timer t0;
        std::uint64_t bound_ok = 0;
        for (std::uint64_t i = 0; i < B; ++i)
        {
            thread::entry_create_result er = m.bind_to_sequence(t, hs[i], 0, 1);
            if (er.ok())
            {
                ++bound_ok;
            }
        }
        double ms_b = t0.elapsed_milliseconds();
        t_perf("bind_to_sequence 顺序绑定 2e3 映射", B, ms_b);
        t_check("全部映射绑定成功", bound_ok == B);

        timer t1;
        for (std::uint64_t i = 0; i < B; ++i)
        {
            (void)m.remove_from_sequence(t, hs[i]);
        }
        double ms_u = t1.elapsed_milliseconds();
        t_perf("remove_from_sequence 解绑 2e3 映射", B, ms_u);
        t_check("解绑后顺序表空闲", m.run_sequence_until_idle(t).ok());
    }

    t_section(3, "run_sequence_until_idle \u987a\u5e8f\u8868\u8c03\u5ea6");
    {
        constexpr std::uint64_t R = 4000;
        double ms_real = 0.0;
        bool all_ok = true;
        for (int rep = 0; rep < 3; ++rep)
        {
            thread::manager mm;
            thread::table_handle tt = mm.create_sequence_table();
            for (std::uint64_t i = 0; i < R; ++i)
            {
                thread::task_handle th = mm.create_task<&empty_task>();
                mm.bind_to_sequence(tt, th, 0, 1);
            }
            timer tr;
            operating_message om = mm.run_sequence_until_idle(tt, std::chrono::seconds(10));
            double cost = tr.elapsed_milliseconds();
            if (!om.ok())
            {
                all_ok = false;
                break;
            }
            if (rep == 0 || cost < ms_real)
            {
                ms_real = cost;
            }
            all_ok = all_ok && (mm.pending_count(tt) == 0);
        }
        t_perf("run_until_idle 4e3 \u4efb\u52a1\u624b\u52a8\u9a71\u52a8", R, ms_real);
        t_check("run_until_idle \u5168\u90e8\u6267\u884c\u5b8c\u6210", all_ok);
    }

    t_section(4, "多线程顺序表并行调度");
    {
        constexpr std::uint64_t R = 20000;
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.name = "pool";
        cfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(cfg);
        thread::basic_thread w0 = m.create_worker("w0");
        thread::basic_thread w1 = m.create_worker("w1");
        thread::basic_thread w2 = m.create_worker("w2");
        thread::basic_thread w3 = m.create_worker("w3");
        (void)m.subscribe_worker(w0, t);
        (void)m.subscribe_worker(w1, t);
        (void)m.subscribe_worker(w2, t);
        (void)m.subscribe_worker(w3, t);

        const std::uint64_t before = g_sink.load();
        thread::task_handle th2 = m.create_task<&empty_task>();
        m.set_task_execution_limit(th2, R);
        timer t0;
        thread::entry_create_result er2 = m.bind_persistent_to_sequence(t, th2);
        operating_message wait_om = m.wait_sequence_idle(t, std::chrono::seconds(10));
        double ms = t0.elapsed_milliseconds();
        t_perf("4 线程顺序表调度 2e4 任务", R, ms);
        t_check("多线程并行调度完成且限次准确", er2.ok() && wait_om.ok() && (g_sink.load() - before) == R);
    }

    t_section(5, "parallel_for 区间并行");
    {
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        constexpr std::uint64_t M = 1000000;
        bool ok = false;
        double ms = t_bench_best_ms([&]() { g_sink.store(0); },
                                    [&]() { ok = m.parallel_for(t, 0, M, 1000, &range_sum); }, 3);
        t_perf("parallel_for 1e6 元素", M, ms);
        t_check("parallel_for 成功且结果完整", ok && g_sink.load() == (M * (M - 1)) / 2);
    }

    t_section(6, "映射跨表移动");
    {
        constexpr int K = 2048;
        thread::manager m;
        thread::table_handle src = m.create_sequence_table();
        thread::table_handle dst_a = m.create_sequence_table();
        thread::table_handle dst_b = m.create_sequence_table();
        thread::task_handle hs[K];
        thread::entry_handle es[K];
        for (int i = 0; i < K; ++i)
        {
            hs[i] = m.create_task<&empty_task>();
            es[i] = m.bind_to_sequence(src, hs[i], 0, 1).entry;
        }
        timer t0;
        for (int i = 0; i < K; ++i)
        {
            (void)m.move_to_sequence(es[i], (i % 2 == 0) ? dst_a : dst_b, 0);
        }
        double ms_mv = t0.elapsed_milliseconds();
        t_perf("move_to_sequence 跨表移动 2e3 映射", K, ms_mv);
        t_check("移动后源表清空、目标表各半", m.pending_count(src) == 0 && m.pending_count(dst_a) == K / 2 && m.pending_count(dst_b) == K / 2);
    }

    return t_end("test_perf_thread");
}
