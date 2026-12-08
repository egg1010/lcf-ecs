// test_module_spatial.cpp - 模块功能测试: ecs::spatial_hash (空间索引 / broadphase)
// 正确性对拍暴力枚举；错误路径验证 operating_message；子进程探针验证无越界崩溃
#include "test_common.hpp"
#include "include/ecs/spatial/spatial_hash.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

#if defined(_WIN32)
namespace
{
// 派生子进程运行指定探针, 返回退出码; 超时强杀返回 -1 (避免 WER 挂起)
int run_probe(const char* mode) noexcept
{
    char self[MAX_PATH] = {0};
    (void)GetModuleFileNameA(nullptr, self, MAX_PATH);
    char cmd[MAX_PATH + 64] = {0};
    const int len = std::snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, mode);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(cmd)) { return -1; }
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
    {
        return -1;
    }
    (void)WaitForSingleObject(pi.hProcess, 8000);
    DWORD code = 0;
    (void)GetExitCodeProcess(pi.hProcess, &code);
    if (code == STILL_ACTIVE)
    {
        (void)TerminateProcess(pi.hProcess, 1);
        (void)WaitForSingleObject(pi.hProcess, 2000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return -1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}
} // namespace
#endif

namespace
{
using grid2 = ecs::spatial_hash<float, 2>;
using pos2 = std::array<float, 2>;

// 确定性随机 (xorshift64)
uint64_t rng_state = 0x9e3779b97f4a7c15ULL;
uint64_t rnd() noexcept
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

template <typename Coord, std::size_t Dim>
std::array<Coord, Dim> rnd_pos(Coord lo, Coord hi) noexcept
{
    std::array<Coord, Dim> p{};
    for (std::size_t d = 0; d < Dim; ++d)
    {
        const double u = static_cast<double>(rnd() >> 11) / 9007199254740992.0;
        p[d] = static_cast<Coord>(static_cast<double>(lo) +
                                  u * (static_cast<double>(hi) - static_cast<double>(lo)));
    }
    return p;
}

// ---- 暴力参考模型 (语义与实现一致: cell = floor(p * (1/cs)) 钳制; 半径用 long double 距离平方) ----

template <typename Coord, std::size_t Dim>
struct ref_grid
{
    using pos_type = std::array<Coord, Dim>;
    using cell_type = std::array<int64_t, Dim>;

    Coord cs{1};
    std::vector<std::pair<ecs::entity, pos_type>> pts{};

    cell_type cell_of(const pos_type& p) const
    {
        cell_type c{};
        const long double inv = 1.0L / static_cast<long double>(cs);
        for (std::size_t d = 0; d < Dim; ++d)
        {
            const long double q = static_cast<long double>(p[d]) * inv;
            if (q >= 9223372036854775808.0L)
            {
                c[d] = INT64_MAX;
            }
            else if (q < -9223372036854775807.0L)
            {
                c[d] = INT64_MIN + 1;
            }
            else
            {
                c[d] = static_cast<int64_t>(std::floor(q));
            }
        }
        return c;
    }

    std::vector<uint64_t> aabb(const pos_type& lo, const pos_type& hi) const
    {
        std::vector<uint64_t> out;
        for (const auto& rp : pts)
        {
            bool inside = true;
            for (std::size_t d = 0; d < Dim; ++d)
            {
                if (rp.second[d] < lo[d] || rp.second[d] > hi[d])
                {
                    inside = false;
                    break;
                }
            }
            if (inside)
            {
                out.push_back(rp.first.handle());
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    std::vector<uint64_t> radius(const pos_type& c, Coord r) const
    {
        std::vector<uint64_t> out;
        const long double r2 = static_cast<long double>(r) * static_cast<long double>(r);
        for (const auto& rp : pts)
        {
            long double dist2 = 0.0L;
            for (std::size_t d = 0; d < Dim; ++d)
            {
                const long double diff =
                    static_cast<long double>(rp.second[d]) - static_cast<long double>(c[d]);
                dist2 += diff * diff;
            }
            if (dist2 <= r2)
            {
                out.push_back(rp.first.handle());
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    std::vector<std::pair<uint64_t, uint64_t>> pairs() const
    {
        std::vector<cell_type> cells;
        cells.reserve(pts.size());
        for (const auto& rp : pts)
        {
            cells.push_back(cell_of(rp.second));
        }
        std::vector<std::pair<uint64_t, uint64_t>> out;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            for (size_t j = i + 1; j < pts.size(); ++j)
            {
                bool adjacent = true;
                for (std::size_t d = 0; d < Dim; ++d)
                {
                    const uint64_t diff =
                        cells[i][d] >= cells[j][d]
                            ? static_cast<uint64_t>(cells[i][d]) - static_cast<uint64_t>(cells[j][d])
                            : static_cast<uint64_t>(cells[j][d]) - static_cast<uint64_t>(cells[i][d]);
                    if (diff > 1)
                    {
                        adjacent = false;
                        break;
                    }
                }
                if (adjacent)
                {
                    const uint64_t a = pts[i].first.handle();
                    const uint64_t b = pts[j].first.handle();
                    out.emplace_back(a < b ? a : b, a < b ? b : a);
                }
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }
};

// ---- 实现侧收集器 ----

template <typename Grid>
std::vector<uint64_t> got_aabb(const Grid& g, const typename Grid::position_type& lo,
                               const typename Grid::position_type& hi)
{
    std::vector<uint64_t> out;
    g.query_aabb(lo, hi, [&out](ecs::entity e) { out.push_back(e.handle()); });
    std::sort(out.begin(), out.end());
    return out;
}

template <typename Grid>
std::vector<uint64_t> got_radius(const Grid& g, const typename Grid::position_type& c,
                                 typename Grid::position_type::value_type r)
{
    std::vector<uint64_t> out;
    g.query_radius(c, r, [&out](ecs::entity e) { out.push_back(e.handle()); });
    std::sort(out.begin(), out.end());
    return out;
}

template <typename Grid>
std::vector<std::pair<uint64_t, uint64_t>> got_pairs(const Grid& g)
{
    std::vector<std::pair<uint64_t, uint64_t>> out;
    g.query_pairs([&out](ecs::entity a, ecs::entity b)
    {
        const uint64_t x = a.handle();
        const uint64_t y = b.handle();
        out.emplace_back(x < y ? x : y, x < y ? y : x);
    });
    std::sort(out.begin(), out.end());
    return out;
}

template <typename Grid, typename Ref>
void sync_grid(Grid& g, const Ref& ref)
{
    g.clear();
    for (const auto& rp : ref.pts)
    {
        g.insert(rp.first, rp.second);
    }
}

// ---- 子进程探针体 (预期退出码 0 = 无崩溃无越界) ----

[[maybe_unused]] int probe_invalid() noexcept
{
    operating_message om;
    grid2 g(2.0f, om);
    const pos2 p{1.0f, 2.0f};
    if (g.insert(ecs::entity{}, p)) { return 1; }
    if (g.insert(ecs::entity(1, 1), {std::numeric_limits<float>::quiet_NaN(), 0.0f})) { return 1; }
    if (g.insert(ecs::entity(1, 1), {std::numeric_limits<float>::infinity(), 0.0f})) { return 1; }
    if (!g.insert(ecs::entity(1, 1), p)) { return 1; }
    if (g.insert(ecs::entity(1, 1), p)) { return 1; }
    if (g.update(ecs::entity(99, 1), p)) { return 1; }
    if (g.remove(ecs::entity(99, 1))) { return 1; }
    if (g.update(ecs::entity{}, p)) { return 1; }
    if (g.remove(ecs::entity{})) { return 1; }
    volatile size_t n = g.query_radius(p, -1.0f, [](ecs::entity) {});
    if (n != 0) { return 1; }
    n = g.query_aabb({2.0f, 2.0f}, {1.0f, 1.0f}, [](ecs::entity) {});
    if (n != 0) { return 1; }
    n = g.for_each_neighbor(ecs::entity(99, 1), 1.0f, [](ecs::entity) {});
    if (n != 0) { return 1; }
    if (g.size() != 1) { return 1; }
    return 0;
}

[[maybe_unused]] int probe_extreme() noexcept
{
    grid2 g(1.0f);
    const float big = 3.0e38f;
    const float maxf = 3.402823466e38f;
    g.insert(ecs::entity(1, 1), {big, big});
    g.insert(ecs::entity(2, 1), {maxf, maxf});
    g.insert(ecs::entity(3, 1), {-big, -big});
    g.insert(ecs::entity(4, 1), {-maxf, -maxf});
    g.insert(ecs::entity(5, 1), {0.0f, 0.0f});
    volatile size_t n1 = g.query_aabb({-maxf, -maxf}, {maxf, maxf}, [](ecs::entity) {});
    volatile size_t n2 = g.query_radius({0.0f, 0.0f}, 1.0e38f, [](ecs::entity) {});
    volatile size_t n3 = g.query_pairs([](ecs::entity, ecs::entity) {});
    if (n1 != 5 || n2 != 1 || n3 != 2) { return 1; }
    grid2 tiny(1.0e-30f);
    tiny.insert(ecs::entity(1, 1), {1.0f, -1.0f});
    tiny.insert(ecs::entity(2, 1), {1.0000001f, -1.0f});
    volatile size_t n4 = tiny.query_pairs([](ecs::entity, ecs::entity) {});
    grid2 huge_cell(1.0e38f);
    huge_cell.insert(ecs::entity(1, 1), {5.0e37f, 5.0e37f});
    huge_cell.insert(ecs::entity(2, 1), {-5.0e37f, -5.0e37f});
    volatile size_t n5 = huge_cell.query_pairs([](ecs::entity, ecs::entity) {});
    if (n4 != 1 || n5 != 1) { return 1; }
    return 0;
}

[[maybe_unused]] int probe_churn() noexcept
{
    grid2 g(4.0f);
    std::vector<ecs::entity> live;
    size_t expected = 0;
    for (int step = 0; step < 200000; ++step)
    {
        const uint64_t op = rnd() % 4;
        if (op == 0 || live.empty())
        {
            const ecs::entity e(static_cast<uint32_t>(rnd() % 100000), 1);
            const pos2 p = rnd_pos<float, 2>(-2000.0f, 2000.0f);
            if (g.insert(e, p))
            {
                live.push_back(e);
                ++expected;
            }
        }
        else if (op == 1)
        {
            const size_t k = static_cast<size_t>(rnd() % live.size());
            const pos2 p = rnd_pos<float, 2>(-2000.0f, 2000.0f);
            if (!g.update(live[k], p)) { return 1; }
        }
        else if (op == 2)
        {
            const size_t k = static_cast<size_t>(rnd() % live.size());
            if (!g.remove(live[k])) { return 1; }
            live[k] = live.back();
            live.pop_back();
            --expected;
        }
        else
        {
            const pos2 c = rnd_pos<float, 2>(-2000.0f, 2000.0f);
            volatile size_t hits = g.query_radius(c, 25.0f, [](ecs::entity) {});
            (void)hits;
        }
        if (g.size() != expected) { return 1; }
    }
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
#if defined(_WIN32)
    if (argc > 1)
    {
        if (std::strcmp(argv[1], "probe_invalid") == 0) { return probe_invalid(); }
        if (std::strcmp(argv[1], "probe_extreme") == 0) { return probe_extreme(); }
        if (std::strcmp(argv[1], "probe_churn") == 0) { return probe_churn(); }
        return 2;
    }
#else
    (void)argc;
    (void)argv;
#endif

    t_console_utf8();
    t_begin("spatial_hash 模块功能测试");

    t_section(1, "构造与 cell_size");
    {
        grid2 g;
        t_check("默认构造为空", g.empty() && g.size() == 0 && g.cell_count() == 0);
        t_check_eq("默认 cell_size=1", g.cell_size(), 1.0f);
        grid2 g2(2.5f);
        t_check_eq("cell_size 读取", g2.cell_size(), 2.5f);
        grid2 bad0(0.0f);
        t_check_eq("cell_size=0 兜底 1", bad0.cell_size(), 1.0f);
        t_check("cell_size=0 上报", bad0.message().is_code(om_err_invalid_argument.code));
        grid2 badn(-3.0f);
        t_check("负 cell_size 兜底", badn.cell_size() == 1.0f && !badn.message().ok());
        grid2 badnan(std::numeric_limits<float>::quiet_NaN());
        t_check_eq("NaN cell_size 兜底", badnan.cell_size(), 1.0f);
        grid2 badinf(std::numeric_limits<float>::infinity());
        t_check_eq("inf cell_size 兜底", badinf.cell_size(), 1.0f);
        operating_message om;
        grid2 ext(2.0f, om);
        ext.insert(ecs::entity{}, pos2{0.0f, 0.0f});
        t_check("外部 om 接线(指针)", om.is_code(om_err_invalid_entity.code));
        operating_message om2;
        grid2 extref(2.0f, om2);
        extref.remove(ecs::entity(5, 1));
        t_check("外部 om 接线(引用)", om2.is_code(om_err_not_found.code));
    }

    t_section(2, "insert / 重复 / 非法输入");
    {
        operating_message om;
        grid2 g(2.0f, om);
        const ecs::entity e1(1, 1);
        const ecs::entity e2(2, 1);
        const ecs::entity e3(1000000, 7); // 稀疏大 index
        t_check("insert 成功", g.insert(e1, {0.5f, 0.5f}));
        t_check_eq("size=1", g.size(), size_t(1));
        t_check("contains", g.contains(e1) && !g.contains(e2));
        const pos2* pp = g.position_of(e1);
        t_check("position_of", pp != nullptr && (*pp)[0] == 0.5f && (*pp)[1] == 0.5f);
        t_check("position_of 缺失=nullptr", g.position_of(e2) == nullptr);
        om.reset();
        t_check("重复 insert 拒绝", !g.insert(e1, {9.0f, 9.0f}));
        t_check("重复上报 already_exists", om.is_code(om_err_already_exists.code));
        om.reset();
        t_check("非法 entity 拒绝", !g.insert(ecs::entity{}, {0.0f, 0.0f}));
        t_check("非法 entity 上报", om.is_code(om_err_invalid_entity.code));
        om.reset();
        t_check("NaN 坐标拒绝", !g.insert(e2, {std::numeric_limits<float>::quiet_NaN(), 0.0f}));
        t_check("NaN 上报 invalid_argument", om.is_code(om_err_invalid_argument.code));
        om.reset();
        t_check("inf 坐标拒绝", !g.insert(e2, {0.0f, std::numeric_limits<float>::infinity()}));
        om.reset();
        t_check("稀疏大 index 可插入", g.insert(e3, {0.25f, 0.75f}));
        t_check("负坐标可插入", g.insert(e2, {-3.5f, -1.25f}));
        t_check_eq("size=3", g.size(), size_t(3));
        t_check_eq("cell_count=2 (e1/e3 同 cell)", g.cell_count(), size_t(2));
        t_check("om 无错", om.ok());
    }

    t_section(3, "query_aabb 对拍暴力");
    {
        grid2 g(3.0f);
        ref_grid<float, 2> ref;
        ref.cs = 3.0f;
        for (uint32_t i = 0; i < 300; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-60.0f, 60.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int q = 0; q < 40; ++q)
        {
            const pos2 lo = rnd_pos<float, 2>(-70.0f, 70.0f);
            pos2 hi{};
            for (std::size_t d = 0; d < 2; ++d)
            {
                hi[d] = lo[d] + rnd_pos<float, 1>(0.0f, 25.0f)[0];
            }
            if (got_aabb(g, lo, hi) == ref.aabb(lo, hi)) { ++matched; }
        }
        t_check_eq("40 随机 AABB 全对拍", matched, size_t(40));
        // 边界含等号
        g.insert(ecs::entity(1001, 1), {10.0f, 10.0f});
        ref.pts.emplace_back(ecs::entity(1001, 1), pos2{10.0f, 10.0f});
        g.insert(ecs::entity(1002, 1), {20.0f, 20.0f});
        ref.pts.emplace_back(ecs::entity(1002, 1), pos2{20.0f, 20.0f});
        t_check("AABB 边界点包含",
                got_aabb(g, {10.0f, 10.0f}, {20.0f, 20.0f}) ==
                    ref.aabb({10.0f, 10.0f}, {20.0f, 20.0f}));
        t_check("AABB 边界外排除",
                got_aabb(g, {10.0001f, 10.0001f}, {19.9999f, 19.9999f}) ==
                    ref.aabb({10.0001f, 10.0001f}, {19.9999f, 19.9999f}));
        t_check_eq("min>max 静默 0", g.query_aabb({5.0f, 5.0f}, {1.0f, 1.0f}, [](ecs::entity) {}),
                   size_t(0));
        t_check_eq("空区域 0", g.query_aabb({1000.0f, 1000.0f}, {1001.0f, 1001.0f}, [](ecs::entity) {}),
                   size_t(0));
        t_check_eq("全域=全部", g.query_aabb({-1.0e30f, -1.0e30f}, {1.0e30f, 1.0e30f}, [](ecs::entity) {}),
                   ref.pts.size());
        t_check("非法 AABB 上报",
                g.query_aabb({std::numeric_limits<float>::quiet_NaN(), 0.0f}, {1.0f, 1.0f},
                             [](ecs::entity) {}) == 0 &&
                    !g.message().ok());
    }

    t_section(4, "query_radius 对拍暴力");
    {
        grid2 g(3.0f);
        ref_grid<float, 2> ref;
        ref.cs = 3.0f;
        for (uint32_t i = 0; i < 300; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-60.0f, 60.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int q = 0; q < 40; ++q)
        {
            const pos2 c = rnd_pos<float, 2>(-60.0f, 60.0f);
            const float r = rnd_pos<float, 1>(0.5f, 30.0f)[0];
            if (got_radius(g, c, r) == ref.radius(c, r)) { ++matched; }
        }
        t_check_eq("40 随机半径全对拍", matched, size_t(40));
        // 精确边界: 距离恰为 r
        g.insert(ecs::entity(2001, 1), {5.0f, 0.0f});
        ref.pts.emplace_back(ecs::entity(2001, 1), pos2{5.0f, 0.0f});
        g.insert(ecs::entity(2002, 1), {5.0001f, 0.0f});
        ref.pts.emplace_back(ecs::entity(2002, 1), pos2{5.0001f, 0.0f});
        t_check("半径边界包含", got_radius(g, {0.0f, 0.0f}, 5.0f) == ref.radius({0.0f, 0.0f}, 5.0f));
        t_check("r=0 只中重合点", got_radius(g, {5.0f, 0.0f}, 0.0f) == ref.radius({5.0f, 0.0f}, 0.0f));
        operating_message om;
        grid2 g2(2.0f, om);
        g2.insert(ecs::entity(1, 1), {0.0f, 0.0f});
        t_check_eq("负 r 返回 0", g2.query_radius({0.0f, 0.0f}, -1.0f, [](ecs::entity) {}), size_t(0));
        t_check("负 r 上报", om.is_code(om_err_invalid_argument.code));
        om.reset();
        t_check_eq("NaN r 返回 0",
                   g2.query_radius({0.0f, 0.0f}, std::numeric_limits<float>::quiet_NaN(),
                                   [](ecs::entity) {}),
                   size_t(0));
        t_check_eq("空网格半径 0", grid2(2.0f).query_radius({0.0f, 0.0f}, 10.0f, [](ecs::entity) {}),
                   size_t(0));
    }

    t_section(5, "update 对拍暴力");
    {
        grid2 g(3.0f);
        ref_grid<float, 2> ref;
        ref.cs = 3.0f;
        for (uint32_t i = 0; i < 200; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-50.0f, 50.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int round = 0; round < 200; ++round)
        {
            const size_t k = static_cast<size_t>(rnd() % ref.pts.size());
            const pos2 np = rnd_pos<float, 2>(-50.0f, 50.0f);
            if (!g.update(ref.pts[k].first, np)) { break; }
            ref.pts[k].second = np;
            const pos2 lo = rnd_pos<float, 2>(-60.0f, 40.0f);
            const pos2 hi{lo[0] + 20.0f, lo[1] + 20.0f};
            const pos2 c = rnd_pos<float, 2>(-50.0f, 50.0f);
            if (got_aabb(g, lo, hi) == ref.aabb(lo, hi) &&
                got_radius(g, c, 12.0f) == ref.radius(c, 12.0f))
            {
                ++matched;
            }
        }
        t_check_eq("200 轮 update 后查询全对拍", matched, size_t(200));
        // 同 cell 更新
        const ecs::entity e1 = ref.pts[0].first;
        const pos2 oldp = ref.pts[0].second;
        const pos2 nearp{oldp[0] + 0.001f, oldp[1] + 0.001f};
        t_check("同 cell update 成功", g.update(e1, nearp));
        const pos2* pp = g.position_of(e1);
        t_check("同 cell 位置已更新", pp != nullptr && (*pp)[0] == nearp[0] && (*pp)[1] == nearp[1]);
        operating_message om;
        grid2 g2(2.0f, om);
        t_check("update 缺失拒绝", !g2.update(ecs::entity(9, 1), {0.0f, 0.0f}));
        t_check("update 缺失上报 not_found", om.is_code(om_err_not_found.code));
        om.reset();
        t_check("update 非法 entity 拒绝", !g2.update(ecs::entity{}, {0.0f, 0.0f}));
        t_check("update 非法 entity 上报", om.is_code(om_err_invalid_entity.code));
        om.reset();
        g2.insert(ecs::entity(1, 1), {0.0f, 0.0f});
        t_check("update NaN 拒绝",
                !g2.update(ecs::entity(1, 1), {std::numeric_limits<float>::quiet_NaN(), 0.0f}));
        t_check("update NaN 上报", om.is_code(om_err_invalid_argument.code));
    }

    t_section(6, "remove 对拍暴力");
    {
        grid2 g(3.0f);
        ref_grid<float, 2> ref;
        ref.cs = 3.0f;
        for (uint32_t i = 0; i < 300; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-50.0f, 50.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int batch = 0; batch < 6; ++batch)
        {
            for (int k = 0; k < 25; ++k)
            {
                const size_t idx = static_cast<size_t>(rnd() % ref.pts.size());
                g.remove(ref.pts[idx].first);
                ref.pts[idx] = ref.pts.back();
                ref.pts.pop_back();
            }
            const pos2 lo = rnd_pos<float, 2>(-60.0f, 40.0f);
            const pos2 hi{lo[0] + 30.0f, lo[1] + 30.0f};
            const pos2 c = rnd_pos<float, 2>(-50.0f, 50.0f);
            if (got_aabb(g, lo, hi) == ref.aabb(lo, hi) &&
                got_radius(g, c, 15.0f) == ref.radius(c, 15.0f) && got_pairs(g) == ref.pairs())
            {
                ++matched;
            }
        }
        t_check_eq("6 批 remove 后查询全对拍", matched, size_t(6));
        t_check_eq("remove 后 size", g.size(), ref.pts.size());
        operating_message om;
        grid2 g2(2.0f, om);
        t_check("remove 缺失拒绝", !g2.remove(ecs::entity(9, 1)));
        t_check("remove 缺失上报", om.is_code(om_err_not_found.code));
        om.reset();
        t_check("remove 非法 entity 拒绝", !g2.remove(ecs::entity{}));
        t_check("remove 非法 entity 上报", om.is_code(om_err_invalid_entity.code));
        // 删除后重插 (节点复用)
        const ecs::entity er(77, 3);
        g2.insert(er, {1.0f, 1.0f});
        g2.remove(er);
        t_check("删除后重插成功", g2.insert(er, {-2.0f, -2.0f}));
        t_check("重插位置正确", g2.contains(er) && (*g2.position_of(er))[0] == -2.0f);
        while (!ref.pts.empty())
        {
            g.remove(ref.pts.back().first);
            ref.pts.pop_back();
        }
        t_check("删空 size=0", g.size() == 0 && g.cell_count() == 0);
        t_check_eq("删空后查询 0", g.query_aabb({-100.0f, -100.0f}, {100.0f, 100.0f}, [](ecs::entity) {}),
                   size_t(0));
    }

    t_section(7, "for_each_neighbor 对拍暴力");
    {
        grid2 g(3.0f);
        ref_grid<float, 2> ref;
        ref.cs = 3.0f;
        for (uint32_t i = 0; i < 150; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-40.0f, 40.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int q = 0; q < 30; ++q)
        {
            const size_t k = static_cast<size_t>(rnd() % ref.pts.size());
            const ecs::entity e = ref.pts[k].first;
            const pos2 c = ref.pts[k].second;
            const float r = rnd_pos<float, 1>(1.0f, 20.0f)[0];
            std::vector<uint64_t> got;
            const size_t n = g.for_each_neighbor(e, r, [&got](ecs::entity o) { got.push_back(o.handle()); });
            std::sort(got.begin(), got.end());
            std::vector<uint64_t> expect = ref.radius(c, r);
            expect.erase(std::remove(expect.begin(), expect.end(), e.handle()), expect.end());
            if (n == expect.size() && got == expect) { ++matched; }
        }
        t_check_eq("30 邻居查询全对拍", matched, size_t(30));
        operating_message om;
        grid2 g2(2.0f, om);
        g2.insert(ecs::entity(1, 1), {0.0f, 0.0f});
        t_check_eq("无邻居 r=0 返回 0", g2.for_each_neighbor(ecs::entity(1, 1), 0.0f, [](ecs::entity) {}),
                   size_t(0));
        om.reset();
        t_check_eq("缺失 entity 邻居 0", g2.for_each_neighbor(ecs::entity(9, 1), 5.0f, [](ecs::entity) {}),
                   size_t(0));
        t_check("缺失邻居上报", om.is_code(om_err_not_found.code));
        om.reset();
        t_check_eq("非法 entity 邻居 0", g2.for_each_neighbor(ecs::entity{}, 5.0f, [](ecs::entity) {}),
                   size_t(0));
        t_check("非法邻居上报", om.is_code(om_err_invalid_entity.code));
        om.reset();
        t_check_eq("负 r 邻居 0", g2.for_each_neighbor(ecs::entity(1, 1), -2.0f, [](ecs::entity) {}),
                   size_t(0));
        t_check("负 r 邻居上报", om.is_code(om_err_invalid_argument.code));
    }

    t_section(8, "query_pairs 对拍暴力");
    {
        grid2 g(4.0f);
        ref_grid<float, 2> ref;
        ref.cs = 4.0f;
        for (uint32_t i = 0; i < 250; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-40.0f, 40.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        const auto got = got_pairs(g);
        const auto expect = ref.pairs();
        t_check("250 点 pairs 对拍", got == expect);
        bool unique = true;
        for (size_t i = 1; i < got.size(); ++i)
        {
            if (got[i] == got[i - 1]) { unique = false; break; }
        }
        t_check("pairs 无重复", unique);
        // 聚簇: 同 cell 60 + 邻 cell 60 → C(60,2)*2 + 60*60
        grid2 gc(4.0f);
        ref_grid<float, 2> refc;
        refc.cs = 4.0f;
        for (uint32_t i = 0; i < 60; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(0.0f, 0.5f);
            gc.insert(e, p);
            refc.pts.emplace_back(e, p);
        }
        for (uint32_t i = 0; i < 60; ++i)
        {
            const ecs::entity e(i + 101, 1);
            const pos2 p = rnd_pos<float, 2>(4.0f, 4.5f);
            gc.insert(e, p);
            refc.pts.emplace_back(e, p);
        }
        t_check("聚簇 pairs 对拍", got_pairs(gc) == refc.pairs());
        t_check_eq("聚簇 pairs 数", gc.query_pairs([](ecs::entity, ecs::entity) {}), size_t(7140));
        // 远隔两簇无跨对
        grid2 gf(4.0f);
        gf.insert(ecs::entity(1, 1), {0.0f, 0.0f});
        gf.insert(ecs::entity(2, 1), {0.5f, 0.5f});
        gf.insert(ecs::entity(3, 1), {100.0f, 100.0f});
        gf.insert(ecs::entity(4, 1), {100.5f, 100.5f});
        t_check_eq("远隔簇 pairs=2", gf.query_pairs([](ecs::entity, ecs::entity) {}), size_t(2));
        grid2 g1(4.0f);
        g1.insert(ecs::entity(1, 1), {0.0f, 0.0f});
        t_check_eq("单实体 pairs=0", g1.query_pairs([](ecs::entity, ecs::entity) {}), size_t(0));
        t_check_eq("空网格 pairs=0", grid2(4.0f).query_pairs([](ecs::entity, ecs::entity) {}), size_t(0));
    }

    t_section(9, "空网格与 clear");
    {
        grid2 g(2.0f);
        t_check_eq("空 aabb", g.query_aabb({-10.0f, -10.0f}, {10.0f, 10.0f}, [](ecs::entity) {}), size_t(0));
        t_check_eq("空 radius", g.query_radius({0.0f, 0.0f}, 10.0f, [](ecs::entity) {}), size_t(0));
        t_check_eq("空 pairs", g.query_pairs([](ecs::entity, ecs::entity) {}), size_t(0));
        t_check("空查询无错误", g.message().ok());
        for (uint32_t i = 0; i < 50; ++i)
        {
            g.insert(ecs::entity(i + 1, 1), rnd_pos<float, 2>(-20.0f, 20.0f));
        }
        g.clear();
        t_check("clear 清空", g.empty() && g.size() == 0 && g.cell_count() == 0);
        t_check_eq("clear 后查询 0", g.query_aabb({-100.0f, -100.0f}, {100.0f, 100.0f}, [](ecs::entity) {}),
                   size_t(0));
        t_check("clear 后可复用", g.insert(ecs::entity(1, 1), {0.0f, 0.0f}) && g.size() == 1);
    }

    t_section(10, "负坐标 / 极大坐标 / 极端 cell_size");
    {
        // 极大坐标钳制共享 cell
        grid2 g(1.0f);
        ref_grid<float, 2> ref;
        ref.cs = 1.0f;
        const float big = 3.0e38f;
        const float maxf = 3.402823466e38f;
        const pos2 extremes[6] = {{big, big}, {maxf, maxf}, {-big, -big},
                                  {-maxf, -maxf}, {0.0f, 0.0f}, {1.0e30f, -1.0e30f}};
        for (uint32_t i = 0; i < 6; ++i)
        {
            const ecs::entity e(i + 1, 1);
            t_check("极大坐标插入", g.insert(e, extremes[i]));
            ref.pts.emplace_back(e, extremes[i]);
        }
        t_check_eq("全域 aabb=6", g.query_aabb({-maxf, -maxf}, {maxf, maxf}, [](ecs::entity) {}), size_t(6));
        t_check("极大坐标 pairs 对拍", got_pairs(g) == ref.pairs());
        t_check("极大半径对拍", got_radius(g, {0.0f, 0.0f}, maxf) == ref.radius({0.0f, 0.0f}, maxf));
        // 极小 cell_size
        grid2 gt(1.0e-3f);
        ref_grid<float, 2> reft;
        reft.cs = 1.0e-3f;
        const pos2 tp[4] = {{1.0f, -1.0f}, {1.0005f, -1.0f}, {0.0f, 0.0f}, {-1.0e30f, 1.0e30f}};
        for (uint32_t i = 0; i < 4; ++i)
        {
            const ecs::entity e(i + 1, 1);
            gt.insert(e, tp[i]);
            reft.pts.emplace_back(e, tp[i]);
        }
        t_check("极小 cell pairs 对拍", got_pairs(gt) == reft.pairs());
        t_check("极小 cell aabb 对拍",
                got_aabb(gt, {0.999f, -1.001f}, {1.001f, -0.999f}) ==
                    reft.aabb({0.999f, -1.001f}, {1.001f, -0.999f}));
        // 极大 cell_size
        grid2 gh(1.0e6f);
        ref_grid<float, 2> refh;
        refh.cs = 1.0e6f;
        const pos2 hp[3] = {{1.0e30f, 1.0e30f}, {-1.0e30f, -1.0e30f}, {5.0f, 5.0f}};
        for (uint32_t i = 0; i < 3; ++i)
        {
            const ecs::entity e(i + 1, 1);
            gh.insert(e, hp[i]);
            refh.pts.emplace_back(e, hp[i]);
        }
        t_check("极大 cell pairs 对拍", got_pairs(gh) == refh.pairs());
        // 负坐标常规对拍
        grid2 gn(7.0f);
        ref_grid<float, 2> refn;
        refn.cs = 7.0f;
        for (uint32_t i = 0; i < 200; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-500.0f, 500.0f);
            gn.insert(e, p);
            refn.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int q = 0; q < 10; ++q)
        {
            const pos2 lo = rnd_pos<float, 2>(-500.0f, 300.0f);
            const pos2 hi{lo[0] + 200.0f, lo[1] + 200.0f};
            const pos2 c = rnd_pos<float, 2>(-500.0f, 500.0f);
            if (got_aabb(gn, lo, hi) == refn.aabb(lo, hi) &&
                got_radius(gn, c, 60.0f) == refn.radius(c, 60.0f))
            {
                ++matched;
            }
        }
        t_check_eq("负坐标 10 查询对拍", matched, size_t(10));
        t_check("负坐标 pairs 对拍", got_pairs(gn) == refn.pairs());
    }

    t_section(11, "大规模 (20000 实体)");
    {
        constexpr size_t BIG = 20000;
        grid2 g(10.0f);
        g.reserve(BIG);
        ref_grid<float, 2> ref;
        ref.cs = 10.0f;
        for (uint32_t i = 0; i < BIG; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-5000.0f, 5000.0f);
            g.insert(e, p);
            ref.pts.emplace_back(e, p);
        }
        t_check_eq("20000 插入 size", g.size(), BIG);
        t_check_eq("全域查询=20000",
                   g.query_aabb({-5000.0f, -5000.0f}, {5000.0f, 5000.0f}, [](ecs::entity) {}), BIG);
        size_t matched = 0;
        for (int q = 0; q < 5; ++q)
        {
            const pos2 lo = rnd_pos<float, 2>(-5000.0f, 4900.0f);
            const pos2 hi{lo[0] + 100.0f, lo[1] + 100.0f};
            if (got_aabb(g, lo, hi) == ref.aabb(lo, hi)) { ++matched; }
        }
        t_check_eq("小窗口 5 查询对拍", matched, size_t(5));
        const pos2 c = rnd_pos<float, 2>(-4000.0f, 4000.0f);
        t_check("大半径对拍", got_radius(g, c, 500.0f) == ref.radius(c, 500.0f));
        // 混合 update / remove
        for (int k = 0; k < 2000; ++k)
        {
            const size_t idx = static_cast<size_t>(rnd() % ref.pts.size());
            const pos2 np = rnd_pos<float, 2>(-5000.0f, 5000.0f);
            g.update(ref.pts[idx].first, np);
            ref.pts[idx].second = np;
        }
        for (int k = 0; k < 2000; ++k)
        {
            const size_t idx = static_cast<size_t>(rnd() % ref.pts.size());
            g.remove(ref.pts[idx].first);
            ref.pts[idx] = ref.pts.back();
            ref.pts.pop_back();
        }
        t_check_eq("混合操作后 size", g.size(), ref.pts.size());
        const pos2 lo2 = rnd_pos<float, 2>(-5000.0f, 4800.0f);
        const pos2 hi2{lo2[0] + 200.0f, lo2[1] + 200.0f};
        t_check("混合操作后 aabb 对拍", got_aabb(g, lo2, hi2) == ref.aabb(lo2, hi2));
        t_check("混合操作后 radius 对拍", got_radius(g, c, 300.0f) == ref.radius(c, 300.0f));
        // pairs 对拍 (3000 点, 暴力 4.5M 对)
        grid2 gp(25.0f);
        ref_grid<float, 2> refp;
        refp.cs = 25.0f;
        for (uint32_t i = 0; i < 3000; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-500.0f, 500.0f);
            gp.insert(e, p);
            refp.pts.emplace_back(e, p);
        }
        t_check("3000 点 pairs 对拍", got_pairs(gp) == refp.pairs());
    }

    t_section(12, "churn 复用与桶回收");
    {
        grid2 g(4.0f);
        for (int round = 0; round < 5000; ++round)
        {
            const ecs::entity e(static_cast<uint32_t>(round % 256) + 1, 1);
            const pos2 p = rnd_pos<float, 2>(-100.0f, 100.0f);
            if (!g.insert(e, p)) { t_check("churn 插入失败", false); break; }
            if (!g.remove(e)) { t_check("churn 删除失败", false); break; }
        }
        t_check("5000 轮 churn 后清空", g.size() == 0 && g.cell_count() == 0);
        for (uint32_t i = 0; i < 1000; ++i)
        {
            g.insert(ecs::entity(i + 1, 1), rnd_pos<float, 2>(-100.0f, 100.0f));
        }
        t_check_eq("churn 后再插入", g.size(), size_t(1000));
        t_check_eq("churn 后全域查询",
                   g.query_aabb({-100.0f, -100.0f}, {100.0f, 100.0f}, [](ecs::entity) {}), size_t(1000));
    }

    t_section(13, "维度与坐标类型 (1D float / 3D double)");
    {
        ecs::spatial_hash<float, 1> g1(2.0f);
        ref_grid<float, 1> r1;
        r1.cs = 2.0f;
        for (uint32_t i = 0; i < 100; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const std::array<float, 1> p = rnd_pos<float, 1>(-50.0f, 50.0f);
            g1.insert(e, p);
            r1.pts.emplace_back(e, p);
        }
        t_check("1D aabb 对拍", got_aabb(g1, {-10.0f}, {10.0f}) == r1.aabb({-10.0f}, {10.0f}));
        t_check("1D radius 对拍", got_radius(g1, {0.0f}, 15.0f) == r1.radius({0.0f}, 15.0f));
        t_check("1D pairs 对拍", got_pairs(g1) == r1.pairs());

        ecs::spatial_hash<double, 3> g3(1.5);
        ref_grid<double, 3> r3;
        r3.cs = 1.5;
        for (uint32_t i = 0; i < 120; ++i)
        {
            const ecs::entity e(i + 1, 1);
            const std::array<double, 3> p = rnd_pos<double, 3>(-20.0, 20.0);
            g3.insert(e, p);
            r3.pts.emplace_back(e, p);
        }
        size_t matched = 0;
        for (int q = 0; q < 8; ++q)
        {
            const std::array<double, 3> lo = rnd_pos<double, 3>(-20.0, 15.0);
            std::array<double, 3> hi{};
            for (std::size_t d = 0; d < 3; ++d)
            {
                hi[d] = lo[d] + 5.0;
            }
            const std::array<double, 3> c = rnd_pos<double, 3>(-20.0, 20.0);
            if (got_aabb(g3, lo, hi) == r3.aabb(lo, hi) &&
                got_radius(g3, c, 4.0) == r3.radius(c, 4.0))
            {
                ++matched;
            }
        }
        t_check_eq("3D double 8 查询对拍", matched, size_t(8));
        t_check("3D pairs 对拍", got_pairs(g3) == r3.pairs());
    }

    t_section(14, "std::vector 输出重载");
    {
        grid2 g(3.0f);
        for (uint32_t i = 0; i < 100; ++i)
        {
            g.insert(ecs::entity(i + 1, 1), rnd_pos<float, 2>(-30.0f, 30.0f));
        }
        const pos2 lo{-10.0f, -10.0f};
        const pos2 hi{10.0f, 10.0f};
        std::vector<ecs::entity> out;
        const size_t n = g.query_aabb(lo, hi, out);
        t_check_eq("vector aabb 计数一致", n, out.size());
        t_check("vector aabb 内容一致", got_aabb(g, lo, hi) == [&out]()
        {
            std::vector<uint64_t> v;
            for (const auto& e : out) { v.push_back(e.handle()); }
            std::sort(v.begin(), v.end());
            return v;
        }());
        const size_t n2 = g.query_aabb(lo, hi, out);
        t_check_eq("vector 追加语义", out.size(), n + n2);
        std::vector<ecs::entity> outr;
        const size_t nr = g.query_radius({0.0f, 0.0f}, 12.0f, outr);
        t_check_eq("vector radius 计数一致", nr, outr.size());
        std::vector<std::pair<ecs::entity, ecs::entity>> outp;
        const size_t np = g.query_pairs(outp);
        t_check_eq("vector pairs 计数一致", np, outp.size());
        t_check_eq("vector pairs 与回调一致", np, g.query_pairs([](ecs::entity, ecs::entity) {}));
    }

    t_section(15, "拷贝 / 移动语义");
    {
        grid2 g(2.0f);
        for (uint32_t i = 0; i < 50; ++i)
        {
            g.insert(ecs::entity(i + 1, 1), rnd_pos<float, 2>(-20.0f, 20.0f));
        }
        grid2 copy(g);
        t_check("拷贝后查询一致",
                got_aabb(copy, {-20.0f, -20.0f}, {20.0f, 20.0f}) ==
                    got_aabb(g, {-20.0f, -20.0f}, {20.0f, 20.0f}));
        copy.insert(ecs::entity(999, 1), {0.0f, 0.0f});
        t_check("拷贝独立", !g.contains(ecs::entity(999, 1)) && copy.contains(ecs::entity(999, 1)));
        grid2 moved(std::move(g));
        t_check_eq("移动后 size", moved.size(), size_t(50));
        t_check_eq("移动后全域查询",
                   moved.query_aabb({-20.0f, -20.0f}, {20.0f, 20.0f}, [](ecs::entity) {}), size_t(50));
        // 拷贝后错误兜底指向自身
        grid2 copy2(copy);
        copy2.remove(ecs::entity(12345, 1));
        t_check("拷贝体错误自兜底", !copy2.message().ok() && copy.message().ok());
    }

#if defined(_WIN32)
    t_section(16, "子进程探针 (无越界 / 无崩溃)");
    t_check_eq("probe_invalid 退出码", run_probe("probe_invalid"), 0);
    t_check_eq("probe_extreme 退出码", run_probe("probe_extreme"), 0);
    t_check_eq("probe_churn 退出码", run_probe("probe_churn"), 0);
#else
    t_section(16, "子进程探针 (非 Windows 跳过)");
#endif

    return t_end("spatial_hash");
}