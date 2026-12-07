// test_module_thread_race.cpp - 回归: 应用骨架生命周期加压 (构造/注册/提交/停止)
// 守卫 thread 模块在 -O2 -mavx2 下的对齐崩溃修复:
//   manager::configure_impl 及任务声明/绑定内部链改为 const& 传递, 消除 GCC 按值
//   临时对象在 16 对齐栈槽上的 vmovdqa (#GP -> 0xC0000005) 非确定性崩溃。
// 本测试反复构造/析构 app 并并发提交/帧驱动/停止, 在修复前会概率性崩溃。
#include "test_common.hpp"
#include "include/thread/manager.hpp"

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace
{
std::atomic<std::uint64_t> g_hits{0};
std::atomic<std::uint64_t> g_posted{0};

void hit(thread::task_context&) noexcept
{
    g_hits.fetch_add(1, std::memory_order_relaxed);
}

thread::app_config make_config(std::uint32_t workers)
{
    thread::app_config config;
    config.frame_rate = 0;
    config.manager.worker_count = workers;
    return config;
}
} // namespace

int main()
{
    t_begin("test_module_thread_race — 回归: 应用骨架生命周期加压 (构造/注册/提交/停止)");

    t_section(1, "构造/析构 churn (configure 路径)");
    {
        bool all_valid = true;
        for (std::uint32_t i = 0; i < 200u; ++i)
        {
            thread::app application{make_config(static_cast<std::uint32_t>(i % 4u + 1u))};
            const thread::task_handle id = application.every_frame("race.hit", hit);
            if (!id.valid())
            {
                all_valid = false;
            }
            for (int k = 0; k < 50; ++k)
            {
                (void)application.tick();
            }
            application.stop();
        }
        t_check("200 次构造/注册/帧驱动/停止 全部有效", all_valid);
        t_check("帧驱动命中计数 > 0", g_hits.load() > 0);
    }

    t_section(2, "并发提交 + 帧驱动 + 停止");
    {
        thread::app application{make_config(4)};
        application.every_frame("race.hit", hit);
        constexpr std::uint64_t per_thread = 500;
        constexpr std::uint32_t posters = 4;
        std::vector<std::thread> threads;
        threads.reserve(posters);
        for (std::uint32_t t = 0; t < posters; ++t)
        {
            threads.emplace_back([&application]()
            {
                for (std::uint64_t i = 0; i < per_thread; ++i)
                {
                    // 容量不足时退避重试, 保证提交计数确定 (有界, 避免悬挂)
                    for (int attempt = 0; attempt < 1000000; ++attempt)
                    {
                        if (application.post([]() noexcept
                            {
                                g_posted.fetch_add(1, std::memory_order_relaxed);
                            }))
                        {
                            break;
                        }
                        std::this_thread::yield();
                    }
                }
            });
        }
        for (int k = 0; k < 2000; ++k)
        {
            (void)application.tick();
        }
        for (auto& th : threads)
        {
            th.join();
        }
        application.kernel().drain();
        application.stop();
        t_check_eq("并发提交全部执行", g_posted.load(), per_thread * posters);
    }

    t_section(3, "匿名注册 churn");
    {
        thread::app registration{make_config(4)};
        constexpr std::uint64_t count = 500;
        std::uint64_t made = 0;
        for (std::uint64_t i = 0; i < count; ++i)
        {
            if (registration.every_frame(nullptr, hit).valid())
            {
                ++made;
            }
        }
        t_check_eq("匿名 every_frame 注册全部有效", made, count);
        registration.stop();
    }

    return t_end("test_module_thread_race");
}