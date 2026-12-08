// test_perf_spatial.cpp - 性能测试: ecs::spatial_hash (空间索引 / broadphase)
// 规模 1e5 实体；按模块分类输出；单位 Mops/s + ns/op
#include "test_common.hpp"
#include "include/ecs/spatial/spatial_hash.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace
{
using grid2 = ecs::spatial_hash<float, 2>;
using pos2 = std::array<float, 2>;

volatile double g_sink = 0.0;

uint64_t rng_state = 0x243f6a8885a308d3ULL;
uint64_t rnd() noexcept
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

pos2 rnd_pos(float lo, float hi) noexcept
{
    pos2 p{};
    for (std::size_t d = 0; d < 2; ++d)
    {
        const double u = static_cast<double>(rnd() >> 11) / 9007199254740992.0;
        p[d] = static_cast<float>(static_cast<double>(lo) +
                                  u * (static_cast<double>(hi) - static_cast<double>(lo)));
    }
    return p;
}

constexpr uint64_t N = 100000;
constexpr float HALF = 500.0f; // 世界 [-500,500]^2, cell_size=4 → 250x250 cell

std::vector<pos2> g_pa;      // 初始位置
std::vector<pos2> g_pb;      // 跨 cell 目标位置
std::vector<pos2> g_pc;      // 同 cell 微扰位置
std::vector<pos2> g_centers; // 查询中心
std::vector<ecs::entity> g_ents;
std::vector<uint32_t> g_order; // 乱序插入下标
grid2 g_grid(4.0f);

void build_fixtures()
{
    g_pa.reserve(N);
    g_pb.reserve(N);
    g_pc.reserve(N);
    g_ents.reserve(N);
    g_order.reserve(N);
    for (uint64_t i = 0; i < N; ++i)
    {
        const pos2 p = rnd_pos(-HALF, HALF);
        g_pa.push_back(p);
        g_pb.push_back(rnd_pos(-HALF, HALF));
        g_pc.push_back(pos2{p[0] + 0.001f, p[1] + 0.001f});
        g_ents.emplace_back(static_cast<uint32_t>(i + 1), 1);
        g_order.push_back(static_cast<uint32_t>(i));
    }
    for (uint64_t i = N - 1; i > 0; --i)
    {
        const uint64_t j = rnd() % (i + 1);
        const uint32_t tmp = g_order[i];
        g_order[i] = g_order[j];
        g_order[j] = tmp;
    }
    g_centers.reserve(4096);
    for (int i = 0; i < 4096; ++i)
    {
        g_centers.push_back(rnd_pos(-HALF, HALF));
    }
}

void fill_grid()
{
    g_grid.clear();
    g_grid.reserve(N);
    for (uint64_t i = 0; i < N; ++i)
    {
        g_grid.insert(g_ents[i], g_pa[i]);
    }
}
} // namespace

int main()
{
    t_console_utf8();
    t_begin("spatial_hash 性能测试 (N=100000, 世界 1000x1000, cell=4)");
    build_fixtures();

    t_section(1, "spatial/insert");
    {
        double ms = t_bench_best_ms([]()
        {
            grid2 g(4.0f);
            g.reserve(N);
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                ok += g.insert(g_ents[i], g_pa[i]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 5);
        t_perf("insert/预留容量顺序", N, ms);

        ms = t_bench_best_ms([]()
        {
            grid2 g(4.0f);
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                ok += g.insert(g_ents[i], g_pa[i]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 5);
        t_perf("insert/无预留顺序", N, ms);

        ms = t_bench_best_ms([]()
        {
            grid2 g(4.0f);
            g.reserve(N);
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const uint32_t k = g_order[i];
                ok += g.insert(g_ents[k], g_pa[k]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 5);
        t_perf("insert/乱序", N, ms);
    }

    t_section(2, "spatial/update");
    {
        double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                ok += g_grid.update(g_ents[i], g_pb[i]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 3);
        t_perf("update/跨 cell", N, ms);

        ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                ok += g_grid.update(g_ents[i], g_pc[i]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 3);
        t_perf("update/同 cell 微扰", N, ms);
    }

    t_section(3, "spatial/remove");
    {
        const double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t ok = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                ok += g_grid.remove(g_ents[i]) ? 1u : 0u;
            }
            g_sink += static_cast<double>(ok);
        }, 3);
        t_perf("remove/全量", N, ms);
    }

    t_section(4, "spatial/query_aabb");
    {
        constexpr uint64_t Q_SMALL = 2000;
        double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_SMALL; ++q)
            {
                const pos2& c = g_centers[q];
                hits += g_grid.query_aabb({c[0] - 5.0f, c[1] - 5.0f},
                                          {c[0] + 5.0f, c[1] + 5.0f},
 [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_aabb/小窗 10x10 (每查询)", Q_SMALL, ms);

        constexpr uint64_t Q_MID = 500;
        ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_MID; ++q)
            {
                const pos2& c = g_centers[q];
                hits += g_grid.query_aabb({c[0] - 50.0f, c[1] - 50.0f},
                                          {c[0] + 50.0f, c[1] + 50.0f},
                                          [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_aabb/中窗 100x100 (每查询)", Q_MID, ms);

        constexpr uint64_t Q_FULL = 20;
        uint64_t full_hits = 0;
        ms = t_bench_best_ms([]() { fill_grid(); }, [&]()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_FULL; ++q)
            {
                hits += g_grid.query_aabb({-HALF, -HALF}, {HALF, HALF}, [](ecs::entity) {});
            }
            full_hits = hits;
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_aabb/全域 (每命中)", full_hits, ms);
    }

    t_section(5, "spatial/query_radius");
    {
        constexpr uint64_t Q_R5 = 2000;
        double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_R5; ++q)
            {
                hits += g_grid.query_radius(g_centers[q], 5.0f, [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_radius/r=5 (每查询)", Q_R5, ms);

        constexpr uint64_t Q_R50 = 500;
        ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_R50; ++q)
            {
                hits += g_grid.query_radius(g_centers[q], 50.0f, [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_radius/r=50 (每查询)", Q_R50, ms);

        constexpr uint64_t Q_R500 = 20;
        ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_R500; ++q)
            {
                hits += g_grid.query_radius(g_centers[q], 500.0f, [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("query_radius/r=500 (每查询)", Q_R500, ms);
    }

    t_section(6, "spatial/query_pairs (broadphase)");
    {
        uint64_t pair_total = 0;
        const double ms = t_bench_best_ms([]() { fill_grid(); }, [&]()
        {
            uint64_t pairs = 0;
            for (int pass = 0; pass < 3; ++pass)
            {
                pairs += g_grid.query_pairs([](ecs::entity, ecs::entity) {});
            }
            pair_total = pairs;
            g_sink += static_cast<double>(pairs);
        }, 3);
        t_perf("query_pairs/全域候选对 (每对)", pair_total, ms);
        t_perf("query_pairs/全域遍历 (每实体)", N * 3, ms);
    }

    t_section(7, "spatial/for_each_neighbor");
    {
        constexpr uint64_t Q_NB = 20000;
        const double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            uint64_t hits = 0;
            for (uint64_t q = 0; q < Q_NB; ++q)
            {
                const uint32_t k = g_order[q % N];
                hits += g_grid.for_each_neighbor(g_ents[k], 10.0f, [](ecs::entity) {});
            }
            g_sink += static_cast<double>(hits);
        }, 3);
        t_perf("for_each_neighbor/r=10 (每查询)", Q_NB, ms);
    }

    t_section(8, "spatial/混合 churn");
    {
        constexpr uint64_t STEPS = 100000;
        const double ms = t_bench_best_ms([]() { fill_grid(); }, []()
        {
            std::vector<ecs::entity> live;
            live.reserve(N + STEPS);
            for (uint64_t i = 0; i < N; ++i)
            {
                live.push_back(g_ents[i]);
            }
            uint64_t acc = 0;
            uint32_t next_id = static_cast<uint32_t>(N) + 1;
            for (uint64_t s = 0; s < STEPS; ++s)
            {
                const uint64_t op = rnd() % 4;
                if (op == 0)
                {
                    const ecs::entity e(next_id++, 1);
                    if (g_grid.insert(e, rnd_pos(-HALF, HALF)))
                    {
                        live.push_back(e);
                    }
                }
                else if (op == 1)
                {
                    const size_t k = static_cast<size_t>(rnd() % live.size());
                    acc += g_grid.update(live[k], rnd_pos(-HALF, HALF)) ? 1u : 0u;
                }
                else if (op == 2)
                {
                    const size_t k = static_cast<size_t>(rnd() % live.size());
                    acc += g_grid.remove(live[k]) ? 1u : 0u;
                    live[k] = live.back();
                    live.pop_back();
                }
                else
                {
                    acc += g_grid.query_radius(rnd_pos(-HALF, HALF), 8.0f, [](ecs::entity) {});
                }
            }
            g_sink += static_cast<double>(acc);
        }, 3);
        t_perf("混合 insert/update/remove/query", STEPS, ms);
    }

    return t_end("spatial_hash 性能");
}