// test_perf_log.cpp - 性能测试: log (百万为单位)
#include "test_common.hpp"
#include "include/part/log/logger.hpp"

#include <atomic>
#include <string>

static volatile uint64_t g_sink = 0;

#define BENCH_FENCE(acc) std::atomic_signal_fence(std::memory_order_seq_cst)

// 计数 sink: 无 IO, 只累加消息长度 (防优化消除)
static void counting_sink(const log_record& rec, void* p) noexcept
{
    auto* acc = static_cast<uint64_t*>(p);
    *acc += rec.message_length;
}

int main()
{
    t_begin("test_perf_log — 性能测试: log (百万为单位)");

    constexpr uint64_t N = 1'000'000;
    constexpr size_t CAP_N = 4096;

    t_section(1, "级别过滤路径 (低于阈值, 不入缓冲)");
    {
        logger<CAP_N> lg;
        lg.set_level(log_level::off);
        double ms = t_bench_best_ms([&]() {
            uint64_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info("filtered") ? 1 : 0;
                BENCH_FENCE(acc);
            }
            g_sink += acc;
        }, 5);
        t_perf("record 过滤拒绝", N, ms);
    }

    t_section(2, "record + flush 交替 (队列近空)");
    {
        uint64_t acc = 0;
        logger<CAP_N> lg;
        lg.set_sink(&counting_sink, &acc);
        double ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info("hot") ? 1 : 0;
                acc += lg.flush();
                BENCH_FENCE(acc);
            }
            g_sink += acc;
        }, 5);
        t_perf("record + flush 交替", N, ms);
    }

    t_section(3, "批量 record + 满容量 flush (drop_new)");
    {
        uint64_t acc = 0;
        logger<CAP_N> lg;
        lg.set_sink(&counting_sink, &acc);
        double ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info("batch") ? 1 : 0;
                if (lg.pending_count() == CAP_N)
                {
                    acc += lg.flush();
                }
                BENCH_FENCE(acc);
            }
            acc += lg.flush();
            g_sink += acc;
        }, 5);
        t_perf("record + 满批 flush", N, ms);
    }

    t_section(4, "flush 排空吞吐 (预填满, 计时只覆盖 flush)");
    {
        constexpr size_t BIG = 65536;
        uint64_t acc = 0;
        logger<BIG> lg;
        lg.set_sink(&counting_sink, &acc);
        double ms = t_bench_best_ms(
            [&]() {
                for (size_t i = 0; i < BIG; ++i)
                {
                    (void)lg.info("drain");
                }
            },
            [&]() {
                acc += lg.flush();
                BENCH_FENCE(acc);
            }, 5);
        g_sink += acc;
        t_perf("flush 排空 (64K 条)", BIG, ms);
    }

    t_section(5, "满缓冲 overwrite_oldest record");
    {
        uint64_t acc = 0;
        logger<CAP_N> lg;
        lg.set_sink(&counting_sink, &acc);
        lg.set_overflow_policy(log_overflow_policy::overwrite_oldest);
        double ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info("overwrite") ? 1 : 0;
                BENCH_FENCE(acc);
            }
            acc += lg.flush();
            g_sink += acc;
        }, 5);
        t_perf("record 覆盖最旧 (常满)", N, ms);
    }

    t_section(6, "满缓冲 drop_new record (拒绝路径)");
    {
        uint64_t acc = 0;
        logger<CAP_N> lg;
        lg.set_sink(&counting_sink, &acc);
        double ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info("dropped") ? 1 : 0;
                BENCH_FENCE(acc);
            }
            acc += lg.flush();
            g_sink += acc;
        }, 5);
        t_perf("record 满拒绝 (常满)", N, ms);
    }

    t_section(7, "长消息 record (255B 截断) + 满批 flush");
    {
        uint64_t acc = 0;
        logger<CAP_N> lg;
        lg.set_sink(&counting_sink, &acc);
        std::string big(1024, 'x');
        const char* msg = big.c_str();
        double ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += lg.info(msg) ? 1 : 0;
                if (lg.pending_count() == CAP_N)
                {
                    acc += lg.flush();
                }
                BENCH_FENCE(acc);
            }
            acc += lg.flush();
            g_sink += acc;
        }, 5);
        t_perf("record 长消息 + 满批 flush", N, ms);
    }

    t_section(8, "默认 sink fprintf 到临时文件 (真实 IO)");
    {
        constexpr uint64_t NIO = 100'000;
        // Windows CRT tmpfile 在无管理员权限时失败, 改用命名临时文件
        std::FILE* f = std::fopen("test_perf_log_io.tmp", "w+b");
        if (f)
        {
            logger<CAP_N> lg;
            lg.set_sink(&default_log_sink, f);
            double ms = t_bench_best_ms([&]() {
                for (uint64_t i = 0; i < NIO; ++i)
                {
                    (void)lg.info("io bench");
                    if (lg.pending_count() == CAP_N)
                    {
                        (void)lg.flush();
                    }
                }
                (void)lg.flush();
            }, 3);
            t_perf("record + fprintf 落盘", NIO, ms);
            std::fclose(f);
            (void)std::remove("test_perf_log_io.tmp");
        }
        else
        {
            std::printf("    临时文件不可用, 跳过真实 IO 项\n");
        }
    }

    return t_end("log 性能 ");
}
