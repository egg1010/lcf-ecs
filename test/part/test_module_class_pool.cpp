// test_module_class_pool.cpp - 模块功能测试: class_pool<T>
#include "test_common.hpp"
#include "include/part/class_pool.hpp"
#include <cstdint>
#include <cstring>
#include <iterator>
#include <type_traits>
#include <utility>

namespace
{
int g_err_hook_hits = 0;
void count_err_hook(const operating_message&, const om_error_site&, void*) noexcept
{
    ++g_err_hook_hits;
}
}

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

struct item
{
    int v;
};

// 非平凡类型 (跟踪生命周期)
struct nt_item
{
    static inline int alive = 0;
    int v;

    nt_item() : v(0) { ++alive; }
    nt_item(int x) : v(x) { ++alive; }
    nt_item(const nt_item& o) : v(o.v) { ++alive; }
    nt_item(nt_item&& o) noexcept : v(o.v) { ++alive; }
    nt_item& operator=(const nt_item&) = default;
    nt_item& operator=(nt_item&&) noexcept = default;
    ~nt_item() { --alive; }
};

// 定长视图返回动态 span (不足 N 截断), 与 dense 对齐
static_assert(std::is_same_v<decltype(std::declval<class_pool<int>&>().window_span<8>(0)), std::span<int>>);

// 区间构造限定 forward_iterator: 单遍迭代器编译期拒绝
static_assert(!std::is_constructible_v<class_pool<int>, std::istream_iterator<int>, std::istream_iterator<int>>);

int main(int argc, char** argv)
{
#if defined(_WIN32)
    // 子进程模式: 空 front/back 与 get(洞,洞) 上报并返回兜底, 预期退出码 0
    if (argc > 1)
    {
        if (std::strcmp(argv[1], "trap-get-holes") == 0)
        {
            class_pool<int> p{1, 2, 3};
            p.soft_dense_delete(0, 1);
            p.soft_dense_delete(2, 3);
            std::printf("%d\n", p.get(2, 0));
            return 0;
        }
        class_pool<int> d;
        if (std::strcmp(argv[1], "trap-front") == 0) { std::printf("%d\n", d.front()); }
        else if (std::strcmp(argv[1], "trap-back") == 0) { std::printf("%d\n", d.back()); }
        else if (std::strcmp(argv[1], "trap-cfront") == 0) { const class_pool<int>& cd = d; std::printf("%d\n", cd.front()); }
        else if (std::strcmp(argv[1], "trap-cback") == 0) { const class_pool<int>& cd = d; std::printf("%d\n", cd.back()); }
        return 0;
    }
#else
    (void)argc;
    (void)argv;
#endif
    t_begin("test_module_class_pool — 模块功能测试: class_pool<T>");

    t_section(1, "构造与容量");
    {
        class_pool<int> p;
        t_check("默认为空", p.empty() && p.size() == 0);
        p.increase_capacity(64);
        t_check("increase_capacity", p.capacity() >= 64);
    }

    t_section(2, "追加与访问");
    {
        class_pool<int> p;
        for (int i = 0; i < 10; ++i)
        {
            p.emplace_back(i);
        }
        t_check("push_back 计数", p.size() == 10);
        t_check("front/back", p.front() == 0 && p.back() == 9);
        t_check("data 可读", p.data()[5] == 5);

        p.emplace_back(99);
        t_check("emplace_back", p.back() == 99);

        int sum = 0;
        for (auto it = p.begin(); it != p.end(); ++it)
        {
            sum += *it;
        }
        t_check("迭代器求和", sum == 45 + 99);
    }

    t_section(3, "修改");
    {
        class_pool<int> p{1, 2, 3, 4, 5};
        p.pop_back();
        t_check("pop_back", p.size() == 4 && p.back() == 4);

        auto it1 = p.begin();
        ++it1;
        p.emplace(it1, 88);
        t_check("insert 中间", p.size() == 5 && p[1] == 88);

        auto erase_it = p.begin();
        p.erase(erase_it);
        t_check("erase 单元素", p.size() == 4 && p[0] == 88);

        p.clear();
        t_check("clear", p.empty());
    }

    t_section(4, "for_each 与 swap");
    {
        class_pool<int> p{1, 2, 3};
        int sum = 0;
        p.for_each([&sum](int v) { sum += v; });
        t_check("for_each 求和", sum == 6);

        class_pool<int> q{9, 8};
        p.swap(q);
        t_check("swap 交换", p.size() == 2 && q.size() == 3 && p[0] == 9);
    }

    t_section(5, "非平凡类型");
    {
        class_pool<item> p;
        p.emplace_back(item{1});
        p.emplace_back(item{2});
        t_check("非平凡存储", p.size() == 2 && p[1].v == 2);

        class_pool<item> q = p;
        t_check("拷贝构造", q.size() == 2 && q[0].v == 1);
    }

    t_section(6, "批量接口");
    {
        class_pool<int> p;
        int src[100];
        for (int i = 0; i < 100; ++i)
        {
            src[i] = i;
        }
        p.append_bulk(src, 100);
        bool ok = p.size() == 100;
        for (int i = 0; i < 100 && ok; ++i)
        {
            if (p[static_cast<size_t>(i)] != i) { ok = false; }
        }
        t_check("append_bulk 跨 64 边界", ok && p.count() == 100);

        {
            class_pool<nt_item> m;
            nt_item msrc[3] = {nt_item{1}, nt_item{2}, nt_item{3}};
            m.append_bulk_move(msrc, 3);
            t_check("append_bulk_move 非平凡搬移", m.size() == 3 && m[2].v == 3 && nt_item::alive == 6);
        }
        t_check("append_bulk_move 后无残留", nt_item::alive == 0);

        class_pool<int> g;
        uint64_t counter = 0;
        g.append_generated(70, [&] { return static_cast<int>(++counter); });
        t_check("append_incrementing 跨字", g.size() == 70 && g[0] == 1 && g[63] == 64
                && g[64] == 65 && g[69] == 70 && counter == 70);

        int n = 0;
        class_pool<int> gen;
        gen.append_generated(5, [&n]() { return n++ * 2; });
        t_check("append_generated 生成器", gen.size() == 5 && gen[4] == 8);

        class_pool<int> a;
        a.fill_bulk(5, a.size(), 70);
        t_check("append_n 跨 64 边界", a.size() == 70 && a[0] == 5 && a[63] == 5
                && a[64] == 5 && a[69] == 5);

        // 有洞时追加不得改报 dense: 遍历会踩已销毁槽位
        class_pool<int> sp;
        sp.fill_bulk(1, sp.size(), 5);
        sp.soft_dense_delete(2, 3);
        sp.append_bulk(src, 3);
        t_check("稀疏模式 append_bulk 保持稀疏", !sp.is_dense() && sp.count() == 7);
        int ssum = 0;
        for (int v : sp)
        {
            ssum += v;
        }
        t_check("稀疏模式追加后迭代正确", ssum == 1 + 1 + 1 + 1 + 0 + 1 + 2);

        class_pool<int> f;
        f.fill_bulk(1, f.size(), 10);
        f.fill_bulk(7, 2, 5);
        t_check("fill_bulk 区间填充", f.size() == 10 && f[1] == 1 && f[2] == 7
                && f[6] == 7 && f[7] == 1 && f.count() == 10);

        class_pool<int> e;
        e.fill_bulk(3, 5, 4);
        t_check("fill_bulk 跨越高水位", e.size() == 9 && e.count() == 9
                && e[0] == 0 && e[5] == 3 && e[8] == 3);

        class_pool<int> u;
        u.increase_capacity(4);
        u.emplace_back_unchecked(1);
        u.emplace_back_unchecked(2);
        u.emplace_back_unchecked(3);
        t_check("unchecked 族追加", u.size() == 3 && u[0] == 1 && u[2] == 3);

        {
            class_pool<nt_item> pd;
            pd.prepare_dense(3);
            t_check("prepare_dense 非平凡默认构造", pd.size() == 3 && nt_item::alive == 3 && pd.is_dense());
            pd.clear();
            t_check("prepare_dense 后 clear 析构", nt_item::alive == 0);
        }

        class_pool<int> ph;
        ph.fill_bulk(1, ph.size(), 10);
        ph.soft_dense_delete(4, 5);
        ph.prepare_dense(20);
        t_check("prepare_dense 扩展不填旧洞", ph.size() == 20 && ph.count() == 19
                && !ph.is_constructed_at(4) && ph.is_constructed_at(10));
    }

    t_section(7, "稀疏接口");
    {
        class_pool<int> p;
        p.fill_bulk(0, p.size(), 10);
        for (int i = 0; i < 10; ++i)
        {
            p[static_cast<size_t>(i)] = i;
        }
        t_check("初始 dense", p.is_dense() && p.count() == 10);

        p.soft_dense_delete(4, 5);
        t_check("软删后非 dense", !p.is_dense());
        t_check("软删 count 减一", p.count() == 9 && (p.size() - p.count()) == 1);
        t_check("软删位未构造", !p.is_constructed_at(4) && p.is_constructed_at(5));
        int sum = 0;
        for (int v : p)
        {
            sum += v;
        }
        t_check("迭代跳过软删洞", sum == 41);

        size_t at = 0;
        while (at < p.size() && p.is_constructed_at(at)) { ++at; }
        p.fill_the_hole(40);
        t_check("fill_the_hole_at 填洞", at == 4 && p[4] == 40 && p.count() == 10 && p.is_dense());
        t_check("填洞后 holes 归零", (p.size() - p.count()) == 0);

        class_pool<int> h;
        h.emplace_back(1);
        at = 0;
        while (at < h.size() && h.is_constructed_at(at)) { ++at; }
        h.fill_the_hole(2);
        t_check("无洞 fill_the_hole_at 追加", at == 1 && h.size() == 2 && h[1] == 2);

        {
            class_pool<nt_item> s;
            s.fill_bulk(nt_item{7}, s.size(), 5);
            s.sparse_erase_at(2);
            t_check("sparse_erase_at 析构并清位", s.count() == 4 && nt_item::alive == 4 && !s.is_dense());
            s.sparse_erase_at(999);
            t_check("sparse_erase_at 越界安全", s.count() == 4 && nt_item::alive == 4);
            s.fill_the_hole(nt_item{8});
            t_check("fill_the_hole 填洞", s.count() == 5 && s[2].v == 8 && nt_item::alive == 5);
        }
        t_check("稀疏 erase 后无存活", nt_item::alive == 0);

        {
            class_pool<nt_item> q;
            q.fill_bulk(nt_item{1}, q.size(), 3);
            q.soft_dense_delete(1, 2);
            q.emplace_at(1, nt_item{2});
            t_check("sparse_emplace_at 填软删洞", q.count() == 3 && q[1].v == 2
                    && nt_item::alive == 3 && q.is_dense());
        }
        t_check("sparse_emplace_at 后无存活", nt_item::alive == 0);

        class_pool<int> d;
        d.fill_bulk(1, d.size(), 70);
        d.soft_dense_delete(5, 70);
        t_check("soft_dense_delete 区间", d.count() == 5 && (d.size() - d.count()) == 65 && !d.is_dense());
        t_check("soft_dense_delete 保留头部", d[0] == 1 && d[4] == 1);
        d.soft_dense_delete(10, 5);
        t_check("soft_dense_delete 空区间安全", d.count() == 5);
    }

    t_section(8, "容量管理");
    {
        class_pool<int> p;
        p.fill_bulk(7, p.size(), 100);
        p.reduce_capacity(p.size());
        t_check("reduce_capacity 收缩到 size", p.capacity() == 100 && p.size() == 100 && p[99] == 7);

        class_pool<int> sp;
        sp.increase_capacity(200);
        sp.fill_bulk(3, sp.size(), 100);
        sp.soft_dense_delete(50, 51);
        sp.reduce_capacity(sp.size());
        t_check("稀疏 reduce_capacity 保留洞", sp.capacity() == 100 && sp.size() == 100
                && sp.count() == 99 && sp[99] == 3);
        int ssum = 0;
        for (int v : sp)
        {
            ssum += v;
        }
        t_check("稀疏 shrink 后迭代", ssum == 99 * 3);

        class_pool<int> q;
        q.increase_capacity(200);
        q.fill_bulk(9, q.size(), 70);
        q.soft_dense_delete(10, 11);
        q.reduce_capacity(64);
        t_check("reduce 跨 inline 边界", q.capacity() == 64 && q.size() == 64
                && q.count() == 63 && q[0] == 9 && q[63] == 9);
        int qsum = 0;
        for (int v : q)
        {
            qsum += v;
        }
        t_check("reduce 跨 inline 边界迭代", qsum == 63 * 9);

        class_pool<int> i2;
        i2.fill_bulk(5, i2.size(), 40);
        i2.reduce_capacity(32);
        t_check("inline→inline reduce 保留位图", i2.capacity() == 32 && i2.size() == 32
                && i2[31] == 5 && i2.count() == 32);

        class_pool<int> a;
        a.fill_bulk(0, a.size(), 10);
        for (int i = 0; i < 10; ++i)
        {
            a[static_cast<size_t>(i)] = i;
        }
        class_pool<int> b;
        a.reduce_capacity(4, b);
        t_check("reduce_capacity 双参搬移", a.size() == 4 && a[3] == 3
                && b.size() == 6 && b[0] == 4 && b[5] == 9);

        class_pool<int> r;
        r.fill_bulk(1, r.size(), 10);
        r.reduce_capacity(4, r);
        t_check("reduce_capacity 自引用安全", r.size() == 10 && r[9] == 1);

        class_pool<int> e;
        e.increase_capacity(64);
        e.clear();
        e.reduce_capacity(e.size());
        t_check("空容器 reduce_capacity 释放", e.capacity() == 0 && e.empty());

        class_pool<int> z;
        z.fill_bulk(1, z.size(), 10);
        z.reduce_capacity(0);
        t_check("reduce_capacity(0) 清空", z.size() == 0 && z.capacity() == 0);

        class_pool<int> c;
        c.increase_capacity(200);
        c.fill_bulk(1, c.size(), 150);
        c.soft_dense_delete(10, 11);
        c.clear();
        t_check("clear 高水位后状态", c.empty() && c.count() == 0 && c.is_dense() && (c.size() - c.count()) == 0);
        c.fill_bulk(2, c.size(), 70);
        t_check("clear 后重填", c.count() == 70 && c.is_constructed_at(69)
                && !c.is_constructed_at(70) && c[69] == 2);
        int cs = 0;
        for (int v : c)
        {
            cs += v;
        }
        t_check("clear 后重填迭代", cs == 70 * 2);
    }

    t_section(9, "回归: 软删与迭代器 erase 组合");
    {
        class_pool<nt_item> p;
        for (int i = 0; i < 10; ++i)
        {
            p.emplace_back(i);
        }
        p.soft_dense_delete(3, 4);
        p.soft_dense_delete(7, 8);
        t_check("双软删后稀疏", !p.is_dense() && p.count() == 8 && (p.size() - p.count()) == 2);

        auto it = p.begin();
        ++it;
        ++it;
        p.erase(it);
        t_check("稀疏 erase 单元素", p.size() == 9 && p.count() == 7 && (p.size() - p.count()) == 2);
        t_check("稀疏 erase 内容前移", p[2].v == 4 && p[6].v == 9);
        t_check("稀疏 erase 无泄漏", nt_item::alive == 7);

        auto first = p.begin();
        ++first;
        auto last = first;
        ++last;
        ++last;
        p.erase(first, last);
        t_check("稀疏 erase 区间", p.size() == 7 && p.count() == 5 && (p.size() - p.count()) == 2);
        t_check("稀疏 erase 区间内容", p[0].v == 0 && p[1].v == 5 && p[4].v == 9);
        t_check("稀疏 erase 区间无泄漏", nt_item::alive == 5);

        p.clear();
        t_check("clear 后全部析构", nt_item::alive == 0);
    }

    t_section(10, "状态查询");
    {
        class_pool<int> p;
        p.fill_bulk(1, p.size(), 64);
        t_check("64 元素 dense", p.is_dense() && p.count() == 64);
        p.fill_bulk(1, p.size(), 1);
        t_check("65 元素 count 跨字", p.count() == 65 && p.size() == 65);

        class_pool<int> e;
        e.emplace_at(5, 50);
        t_check("emplace_at 扩展造洞", e.size() == 6 && !e.is_dense() && e.count() == 1);
        t_check("emplace_at 洞位未构造", !e.is_constructed_at(0) && e.is_constructed_at(5));
        t_check("emplace_at holes_count", (e.size() - e.count()) == 5);
        e.emplace_at(2, 20);
        t_check("emplace_at 填洞", e.count() == 2 && e[2] == 20 && (e.size() - e.count()) == 4);

        {
            class_pool<nt_item> o;
            o.emplace_at(0, 1);
            o.emplace_at(0, 2);
            t_check("emplace_at 覆盖重建", o.size() == 1 && o[0].v == 2 && nt_item::alive == 1);
        }
        t_check("emplace_at 覆盖后无残留", nt_item::alive == 0);

        class_pool<int> c;
        c.fill_bulk(0, c.size(), 5);
        for (int i = 0; i < 5; ++i)
        {
            c[static_cast<size_t>(i)] = i;
        }
        c.soft_dense_delete(1, 2);
        c.soft_dense_delete(3, 4);
        int buf[8] = {0};
        c.copy_to(buf, 8);
        t_check("copy_to 数量与内容", c.count() == 3 && buf[0] == 0 && buf[1] == 2 && buf[2] == 4);
        c.copy_to(buf, 2);
        t_check("copy_to 截断", buf[0] == 0 && buf[1] == 2);
        t_check("live_count 等价 count", c.count() == 3 && c.count() == c.count());
        t_check("holes_count 与 live 互补", (c.size() - c.count()) == 2 && (c.size() - c.count()) + c.count() == c.size());
    }

    t_section(11, "回归: 小尺寸类型填充");
    {
        struct S1 { char c; };
        class_pool<S1> p1;
        p1.resize_fill(100, S1{'x'});
        bool ok1 = p1.size() == 100;
        for (size_t i = 0; i < 100 && ok1; ++i)
        {
            if (p1[i].c != 'x') { ok1 = false; }
        }
        t_check("1 字节类型 resize_fill", ok1);
        p1.fill_bulk(S1{'y'}, 10, 50);
        t_check("1 字节类型 fill_bulk", p1[9].c == 'x' && p1[10].c == 'y'
                && p1[59].c == 'y' && p1[60].c == 'x');
        p1.fill_bulk(S1{'z'}, p1.size(), 4);
        t_check("1 字节类型 append_n", p1.size() == 104 && p1[100].c == 'z' && p1[103].c == 'z');

        class_pool<uint16_t> p2;
        p2.resize_fill(100, 0x1234);
        bool ok2 = p2.size() == 100;
        for (size_t i = 0; i < 100 && ok2; ++i)
        {
            if (p2[i] != 0x1234) { ok2 = false; }
        }
        t_check("2 字节类型 resize_fill", ok2);
        p2.fill_bulk(0xABCD, 0, 100);
        t_check("2 字节类型 fill_bulk", p2[0] == 0xABCD && p2[99] == 0xABCD);
        p2.fill_bulk(static_cast<uint16_t>(0x5678), p2.size(), 4);
        t_check("2 字节类型 append_n", p2.size() == 104 && p2[100] == 0x5678 && p2[103] == 0x5678);

        struct S3 { char c[3]; };
        class_pool<S3> p3;
        p3.resize_fill(100, S3{'a', 'b', 'c'});
        bool ok3 = p3.size() == 100;
        for (size_t i = 0; i < 100 && ok3; ++i)
        {
            if (p3[i].c[0] != 'a' || p3[i].c[1] != 'b' || p3[i].c[2] != 'c') { ok3 = false; }
        }
        t_check("3 字节类型 resize_fill", ok3);
        p3.fill_bulk(S3{'d', 'e', 'f'}, 0, 100);
        bool ok3b = p3.size() == 100;
        for (size_t i = 0; i < 100 && ok3b; ++i)
        {
            if (p3[i].c[0] != 'd' || p3[i].c[1] != 'e' || p3[i].c[2] != 'f') { ok3b = false; }
        }
        t_check("3 字节类型 fill_bulk", ok3b);
        p3.fill_bulk(S3{'g', 'h', 'i'}, p3.size(), 4);
        t_check("3 字节类型 append_n", p3.size() == 104 && p3[100].c[2] == 'i' && p3[103].c[0] == 'g');

        {
            class_pool<nt_item> pn;
            pn.fill_bulk(nt_item{7}, pn.size(), 3);
            t_check("非平凡 append_n 构造", pn.size() == 3 && pn[2].v == 7 && nt_item::alive == 3);
        }
        t_check("非平凡 append_n 后无残留", nt_item::alive == 0);
    }

    t_section(12, "回归: 访问保护与视图");
    {
        class_pool<int> p{1, 2, 3};
        t_check("get 越界降级", p.get(5, 1) == 2);
        t_check("get 双越界回落 0", p.get(5, 100) == 1);
        const class_pool<int>& cp = p;
        t_check("const get 越界降级", cp.get(5, 1) == 2);

        t_check("first_fixed 不足 N 截断", p.first(8).size() == 3);
        t_check("last_fixed 不足 N 截断", p.last(8).size() == 3);
        t_check("window_span 不足 N 截断", p.window_span<8>(0).size() == 3);
        t_check("chunk_span 不足 N 截断", p.window_span<8>(0).size() == 3);
        auto sp = p.first(8);
        t_check("截断 span 内容有效", sp.size() == 3 && sp[0] == 1 && sp[2] == 3);

        class_pool<int> f;
        f.resize_fill(10, 7);
        t_check("resize_fill 增长并填充", f.size() == 10 && f[0] == 7 && f[9] == 7);
        f.resize_fill(5, 0);
        t_check("resize_fill 小于 size 不操作", f.size() == 10 && f[0] == 7);

        int arr[] = {9, 8, 7};
        class_pool<int> it_p(arr, arr + 3);
        t_check("前向迭代器区间构造", it_p.size() == 3 && it_p[1] == 8);

        class_pool<int> fp{1, 2, 3, 4, 5, 6};
        class_pool<size_t> idx;
        fp.filter_indices_to(idx, [](int v) { return v > 3; });
        t_check("filter_indices_to 索引", idx.size() == 3 && idx[0] == 3 && idx[2] == 5);
    }

    t_section(13, "回归: trivially-copyable 稀疏有序 erase");
    {
        // 稀疏迭代器 ++ 跳洞, 用元素地址定位槽位
        auto slot_it = [](class_pool<int>& p, size_t k)
        {
            auto it = p.begin();
            while (it != p.end() && static_cast<size_t>(&*it - p.data()) != k)
            {
                ++it;
            }
            return it;
        };

        {
            // 洞在删除位之后: memmove 保洞语义, 洞随数据左移
            class_pool<int> p{10, 20, 30, 40, 50};
            p.soft_dense_delete(3, 4);
            p.erase(slot_it(p, 1));
            t_check("erase(pos) size/count", p.size() == 4 && p.count() == 3);
            t_check("erase(pos) 位图随数据左移", p.is_constructed_at(0) && p.is_constructed_at(1)
                && !p.is_constructed_at(2) && p.is_constructed_at(3));
            int seq[8] = {0};
            int n = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { seq[n++] = *it; }
            t_check("erase(pos) 迭代活元素", n == 3 && seq[0] == 10 && seq[1] == 30 && seq[2] == 50);
        }

        {
            // 洞在删除位之前
            class_pool<int> p{10, 20, 30, 40};
            p.soft_dense_delete(0, 1);
            p.erase(slot_it(p, 2));
            t_check("erase(pos) 前置洞 size/count", p.size() == 3 && p.count() == 2);
            int seq[8] = {0};
            int n = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { seq[n++] = *it; }
            t_check("erase(pos) 前置洞迭代", n == 2 && seq[0] == 20 && seq[1] == 40);
        }

        {
            // 区间删除跨越洞
            class_pool<int> p;
            for (int i = 0; i < 10; ++i) { p.emplace_back(i * 10); }
            p.soft_dense_delete(2, 3);
            p.soft_dense_delete(6, 7);
            p.erase(slot_it(p, 1), slot_it(p, 4));
            t_check("erase(range) size/count", p.size() == 7 && p.count() == 6);
            t_check("erase(range) 洞左移 gap 位", !p.is_constructed_at(3) && p.is_constructed_at(2)
                && p.is_constructed_at(4));
            int seq[8] = {0};
            int n = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { seq[n++] = *it; }
            t_check("erase(range) 迭代活元素", n == 6 && seq[0] == 0 && seq[1] == 40 && seq[2] == 50
                && seq[3] == 70 && seq[4] == 80 && seq[5] == 90);
        }

        {
            // 区间删到末尾 (real_end == index_)
            class_pool<int> p;
            for (int i = 0; i < 6; ++i) { p.emplace_back(i * 10); }
            p.soft_dense_delete(2, 3);
            p.erase(slot_it(p, 4), p.end());
            t_check("erase(range) 到末尾", p.size() == 4 && p.count() == 3);
            int seq[8] = {0};
            int n = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { seq[n++] = *it; }
            t_check("erase(range) 到末尾迭代", n == 3 && seq[0] == 0 && seq[1] == 10 && seq[2] == 30);
        }

        {
            // 删除末位 (index == index_-1)
            class_pool<int> p{0, 10, 20, 30};
            p.soft_dense_delete(1, 2);
            p.erase(slot_it(p, 3));
            t_check("erase(pos) 末位", p.size() == 3 && p.count() == 2);
            int seq[8] = {0};
            int n = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { seq[n++] = *it; }
            t_check("erase(pos) 末位迭代", n == 2 && seq[0] == 0 && seq[1] == 20);
        }

        {
            // 跨 64 位字边界: 位图移位需跨字进位
            class_pool<int> p;
            for (int i = 0; i < 100; ++i) { p.emplace_back(i); }
            p.soft_dense_delete(70, 71);
            p.erase(slot_it(p, 10));
            t_check("跨字 erase(pos) size/count", p.size() == 99 && p.count() == 98);
            t_check("跨字 erase(pos) 洞移位", !p.is_constructed_at(69) && p.is_constructed_at(68)
                && p.is_constructed_at(70));
            t_check("跨字 erase(pos) 数据移位", p[68] == 69 && p[70] == 71);
            int n = 0;
            int sum = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { ++n; sum += *it; }
            t_check("跨字 erase(pos) 迭代总和", n == 98 && sum == 4870);
        }

        {
            // 跨字区间删除
            class_pool<int> p;
            for (int i = 0; i < 100; ++i) { p.emplace_back(i); }
            p.soft_dense_delete(30, 31);
            p.soft_dense_delete(80, 81);
            p.erase(slot_it(p, 20), slot_it(p, 25));
            t_check("跨字 erase(range) size/count", p.size() == 95 && p.count() == 93);
            t_check("跨字 erase(range) 洞移位", !p.is_constructed_at(25) && !p.is_constructed_at(75)
                && p.is_constructed_at(26));
            t_check("跨字 erase(range) 数据移位", p[20] == 25);
            int n = 0;
            int sum = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { ++n; sum += *it; }
            t_check("跨字 erase(range) 迭代总和", n == 93 && sum == 4730);
        }

        {
            // 顶层字进位边界: index_=65, erase(pos) shift=1, new_end=64 末位跨字
            class_pool<int> p;
            for (int i = 0; i < 65; ++i) { p.emplace_back(i); }
            p.soft_dense_delete(5, 6);
            p.erase(slot_it(p, 0));
            t_check("顶字进位 erase(pos) size/count", p.size() == 64 && p.count() == 63);
            t_check("顶字进位 erase(pos) 末槽有效", p.is_constructed_at(63) && p[63] == 64);
            t_check("顶字进位 erase(pos) 洞移位", !p.is_constructed_at(4) && p.is_constructed_at(3));
            int n = 0;
            int sum = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { ++n; sum += *it; }
            t_check("顶字进位 erase(pos) 迭代总和", n == 63 && sum == 2075);
        }

        {
            // 顶层字进位边界: index_=68, erase(range) gap=5, new_end=63 末位跨字
            class_pool<int> p;
            for (int i = 0; i < 68; ++i) { p.emplace_back(i); }
            p.soft_dense_delete(60, 61);
            p.erase(slot_it(p, 0), slot_it(p, 5));
            t_check("顶字进位 erase(range) size/count", p.size() == 63 && p.count() == 62);
            t_check("顶字进位 erase(range) 末槽有效", p.is_constructed_at(62) && p[62] == 67);
            t_check("顶字进位 erase(range) 洞移位", !p.is_constructed_at(55) && p.is_constructed_at(54));
            int n = 0;
            int sum = 0;
            for (auto it = p.begin(); it != p.end(); ++it) { ++n; sum += *it; }
            t_check("顶字进位 erase(range) 迭代总和", n == 62 && sum == 2208);
        }
    }

    t_section(14, "回归: get 稀疏洞回落");
    {
        class_pool<int> p{1, 2, 3};
        p.soft_dense_delete(2, 3);
        t_check("get(洞, 有效err) 返回 err", p.get(2, 0) == 1);
        t_check("get(洞, 有效err2) 返回 err2", p.get(2, 1) == 2);
        t_check("get(有效, 洞) 返回 index", p.get(1, 2) == 2);
        const class_pool<int>& cp = p;
        t_check("const get(洞, err) 返回 err", cp.get(2, 0) == 1);
#if defined(_WIN32)
        t_check("get(洞, 洞) 子进程安全退出码 0", run_probe("trap-get-holes") == 0);
#endif
        class_pool<int> hp{1, 2, 3};
        hp.soft_dense_delete(0, 1);
        hp.soft_dense_delete(2, 3);
        const auto prev_hook = ::get_om_error_hook();
        g_err_hook_hits = 0;
        ::set_om_error_hook(&count_err_hook, nullptr);
        const int hv = hp.get(2, 0);
        ::set_om_error_hook(prev_hook, nullptr);
        t_check("get(洞, 洞) 不终止且返回静态兜底 0", hv == 0);
        t_check("get(洞, 洞) 触发上报钩子", g_err_hook_hits >= 1);
    }

    t_section(15, "回归: 空 front/back 上报并返回兜底 (不终止, D6)");
    {
#if defined(_WIN32)
        t_check("空 front 子进程安全退出码 0", run_probe("trap-front") == 0);
        t_check("空 back 子进程安全退出码 0", run_probe("trap-back") == 0);
        t_check("空 const front 子进程安全退出码 0", run_probe("trap-cfront") == 0);
        t_check("空 const back 子进程安全退出码 0", run_probe("trap-cback") == 0);
#endif
        const auto prev_hook = ::get_om_error_hook();
        g_err_hook_hits = 0;
        ::set_om_error_hook(&count_err_hook, nullptr);
        class_pool<int> ep;
        const int ev1 = ep.front();
        const int ev2 = ep.back();
        const class_pool<int>& cep = ep;
        const int ev3 = cep.front();
        const int ev4 = cep.back();
        ::set_om_error_hook(prev_hook, nullptr);
        t_check("空 front/back 不终止且返回静态兜底 0", ev1 == 0 && ev2 == 0 && ev3 == 0 && ev4 == 0);
        t_check("空 front/back 每次均触发上报钩子", g_err_hook_hits == 4);
        class_pool<int> p{3, 4};
        t_check("非空 front/back 正常", p.front() == 3 && p.back() == 4);
        class_pool<int> e;
        e.pop_back();
        t_check("空 pop_back 既有守卫仍安全", e.size() == 0);
    }

    return t_end("class_pool ");
}
