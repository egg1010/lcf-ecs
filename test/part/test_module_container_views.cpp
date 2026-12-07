// test_module_container_views.cpp - 模块功能测试: container_views 步进视图
#include "test_common.hpp"
#include "include/part/dense.hpp"
#include "include/part/class_pool.hpp"
#include "include/part/container_views.hpp"
#include <iterator>
#include <span>

// 索引式迭代器仍须满足 forward_iterator
static_assert(std::forward_iterator<container_strided_span<dense<int>>::iterator>);
static_assert(std::forward_iterator<container_strided_span<class_pool<int>>::iterator>);

// 守卫页测试用最小容器: 数据可指向任意缓冲 (含页边缘)
struct raw_buf
{
    using value_type = int;
    int* p{nullptr};
    size_t n{0};

    int* data() noexcept { return p; }
    const int* data() const noexcept { return p; }
    size_t size() const noexcept { return n; }
    size_t count() const noexcept { return n; }
    bool is_dense() const noexcept { return true; }
    bool is_constructed_at(size_t i) const noexcept { return i < n; }
    int& operator[](size_t i) noexcept { return p[i]; }
    const int& operator[](size_t i) const noexcept { return p[i]; }
    std::span<int> span() noexcept { return std::span<int>(p, n); }
    std::span<const int> span() const noexcept { return std::span<const int>(p, n); }
    int* begin() noexcept { return p; }
    int* end() noexcept { return p + n; }
    const int* begin() const noexcept { return p; }
    const int* end() const noexcept { return p + n; }
    std::reverse_iterator<int*> rbegin() noexcept { return std::reverse_iterator<int*>(end()); }
    std::reverse_iterator<int*> rend() noexcept { return std::reverse_iterator<int*>(begin()); }
    std::reverse_iterator<const int*> rbegin() const noexcept { return std::reverse_iterator<const int*>(end()); }
    std::reverse_iterator<const int*> rend() const noexcept { return std::reverse_iterator<const int*>(begin()); }
    std::reverse_iterator<const int*> crbegin() const noexcept { return rbegin(); }
    std::reverse_iterator<const int*> crend() const noexcept { return rend(); }
};

int main()
{
    t_begin("test_module_container_views — 模块功能测试: 步进视图");

    t_section(1, "回归: strided_for_each step==0 no-op (D7)");
    {
        dense<int> d{0, 1, 2, 3, 4, 5};
        int calls = 0;
        ::strided_for_each(d, 0, 0, [&calls](int) { ++calls; });
        t_check("dense step0 不崩且零调用", calls == 0);
        const dense<int>& cd = d;
        ::strided_for_each(cd, 0, 0, [&calls](int) { ++calls; });
        t_check("const dense step0 零调用", calls == 0);
        d.strided_for_each(0, 0, [&calls](int) { ++calls; });
        t_check("成员 strided_for_each step0 零调用", calls == 0);

        class_pool<int> p;
        for (int i = 0; i < 6; ++i) { p.emplace_back(i); }
        p.soft_dense_delete(2, 3);
        ::strided_for_each(p, 0, 0, [&calls](int) { ++calls; });
        t_check("sparse step0 零调用", calls == 0);
        const class_pool<int>& cp = p;
        ::strided_for_each(cp, 0, 0, [&calls](int) { ++calls; });
        t_check("const sparse step0 零调用", calls == 0);
    }

    t_section(2, "回归: start>=size no-op (D9)");
    {
        dense<int> d{0, 1, 2, 3};
        int calls = 0;
        ::strided_for_each(d, 100, 2, [&calls](int) { ++calls; });
        t_check("dense start>size 零调用", calls == 0);
        ::strided_for_each(d, 4, 1, [&calls](int) { ++calls; });
        t_check("dense start==size 零调用", calls == 0);
        const dense<int>& cd = d;
        ::strided_for_each(cd, 100, 2, [&calls](int) { ++calls; });
        t_check("const dense start>size 零调用", calls == 0);
        dense<int> e;
        ::strided_for_each(e, 0, 1, [&calls](int) { ++calls; });
        t_check("空 dense 零调用", calls == 0);

        class_pool<int> p;
        for (int i = 0; i < 4; ++i) { p.emplace_back(i); }
        p.soft_dense_delete(1, 2);
        ::strided_for_each(p, 100, 2, [&calls](int) { ++calls; });
        t_check("sparse start>size 零调用", calls == 0);
    }

    t_section(3, "dense 步进遍历正确");
    {
        dense<int> d{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        int seq[8] = {0};
        int n = 0;
        ::strided_for_each(d, 1, 3, [&seq, &n](int v) { seq[n++] = v; });
        t_check("dense start1 step3 序列", n == 3 && seq[0] == 1 && seq[1] == 4 && seq[2] == 7);
        n = 0;
        const dense<int>& cd = d;
        ::strided_for_each(cd, 0, 4, [&seq, &n](int v) { seq[n++] = v; });
        t_check("const dense start0 step4 序列", n == 3 && seq[0] == 0 && seq[1] == 4 && seq[2] == 8);
        int sum = 0;
        d.strided_for_each(0, 2, [&sum](int v) { sum += v; });
        t_check("成员步进求和", sum == 0 + 2 + 4 + 6 + 8);
    }

    t_section(4, "sparse 步进遍历跳洞");
    {
        class_pool<int> p;
        for (int i = 0; i < 10; ++i) { p.emplace_back(i * 10); }
        p.soft_dense_delete(4, 5);
        int seq[8] = {0};
        int n = 0;
        ::strided_for_each(p, 0, 2, [&seq, &n](int v) { seq[n++] = v; });
        // 槽 0,2,4,6,8 中 4 为洞 → 0,20,60,80
        t_check("sparse 步进跳洞序列", n == 4 && seq[0] == 0 && seq[1] == 20 && seq[2] == 60 && seq[3] == 80);
        n = 0;
        const class_pool<int>& cp = p;
        ::strided_for_each(cp, 1, 3, [&seq, &n](int v) { seq[n++] = v; });
        // 槽 1,4,7 中 4 为洞 → 10,70
        t_check("const sparse 步进跳洞", n == 2 && seq[0] == 10 && seq[1] == 70);
    }

    t_section(5, "strided_span 迭代与索引哨兵 (D8)");
    {
        dense<int> d{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        auto sp = strided_span_view(d, 0, 4, 3);
        t_check("span size/step", sp.size() == 3 && sp.step() == 4);
        int seq[8] = {0};
        int n = 0;
        for (auto it = sp.begin(); it != sp.end(); ++it) { seq[n++] = *it; }
        t_check("span begin/end 迭代", n == 3 && seq[0] == 0 && seq[1] == 4 && seq[2] == 8);
        t_check("span operator[]", sp[0] == 0 && sp[1] == 4 && sp[2] == 8);
        n = 0;
        sp.for_each([&seq, &n](int v) { seq[n++] = v; });
        t_check("span for_each", n == 3 && seq[2] == 8);

        const dense<int>& cd = d;
        auto csp = strided_span_view(cd, 2, 3, 3);
        n = 0;
        for (auto it = csp.begin(); it != csp.end(); ++it) { seq[n++] = *it; }
        t_check("const span 迭代", n == 3 && seq[0] == 2 && seq[1] == 5 && seq[2] == 8);

        auto empty_sp = strided_span_view(d, 0, 1, 0);
        t_check("count0 begin==end", empty_sp.begin() == empty_sp.end() && empty_sp.empty());
        auto clamp_sp = strided_span_view(d, 100, 1, 5);
        t_check("start>size 钳制为空", clamp_sp.size() == 0 && clamp_sp.begin() == clamp_sp.end());

        // 稀疏 span: for_each 委托 strided_for_each 跳洞
        class_pool<int> p;
        for (int i = 0; i < 10; ++i) { p.emplace_back(i * 10); }
        p.soft_dense_delete(4, 5);
        auto psp = strided_span_view(p, 0, 2, 5);
        n = 0;
        psp.for_each([&seq, &n](int v) { seq[n++] = v; });
        t_check("稀疏 span for_each 跳洞", n == 4 && seq[0] == 0 && seq[1] == 20 && seq[2] == 60 && seq[3] == 80);
    }

    t_section(6, "回归: strided_span end() 不越守卫页 (D8)");
    {
#if defined(_WIN32)
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        const size_t page = si.dwPageSize;
        // 两页: 第一页可读写, 第二页不可访问
        char* region = static_cast<char*>(VirtualAlloc(nullptr, page * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (region != nullptr)
        {
            DWORD old = 0;
            (void)VirtualProtect(region + page, page, PAGE_NOACCESS, &old);
            // 10 个 int 紧贴第一页末尾: 旧 end()=base+12 会形成落入守卫页的指针
            int* base = reinterpret_cast<int*>(region + page - 10 * sizeof(int));
            for (int i = 0; i < 10; ++i) { base[i] = i; }
            raw_buf buf{base, 10};
            container_strided_span<raw_buf> sp(&buf, 0, 4, 3);   // 元素 0,4,8
            int seq[4] = {0};
            int n = 0;
            for (auto it = sp.begin(); it != sp.end(); ++it) { seq[n++] = *it; }
            t_check("守卫页旁迭代不 fault", n == 3 && seq[0] == 0 && seq[1] == 4 && seq[2] == 8);
            t_check("守卫页旁 begin!=end", sp.begin() != sp.end());
            (void)VirtualFree(region, 0, MEM_RELEASE);
        }
        else
        {
            t_check("VirtualAlloc 失败跳过", true);
        }
#else
        t_check("非 Windows 跳过守卫页测试", true);
#endif
    }

    t_section(7, "回归: 步进循环尾钳制不越守卫页 (D8 同类)");
    {
#if defined(_WIN32)
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        const size_t page = si.dwPageSize;
        char* region = static_cast<char*>(VirtualAlloc(nullptr, page * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (region != nullptr)
        {
            DWORD old = 0;
            (void)VirtualProtect(region + page, page, PAGE_NOACCESS, &old);
            // 10 个 int 紧贴第一页末尾: 末次 p+=step 旧代码会形成 base+12 落入守卫页
            int* base = reinterpret_cast<int*>(region + page - 10 * sizeof(int));
            for (int i = 0; i < 10; ++i) { base[i] = i; }
            raw_buf buf{base, 10};

            // 全局 strided_for_each dense 路径: step4 访问 0,4,8, 末次钳制不步进到 12
            int seq[4] = {0};
            int n = 0;
            ::strided_for_each(buf, 0, 4, [&seq, &n](int v) { seq[n++] = v; });
            t_check("dense for_each 循环尾守卫页不 fault", n == 3 && seq[0] == 0 && seq[1] == 4 && seq[2] == 8);

            // const dense 路径
            const raw_buf& cbuf = buf;
            n = 0;
            ::strided_for_each(cbuf, 0, 3, [&seq, &n](int v) { seq[n++] = v; });
            t_check("const dense for_each 循环尾守卫页", n == 4 && seq[0] == 0 && seq[1] == 3 && seq[2] == 6 && seq[3] == 9);

            // span::for_each always_dense 裸循环: step3 count4 访问 0,3,6,9, 末次不步进到 12
            container_strided_span<raw_buf> sp(&buf, 0, 3, 4);
            n = 0;
            sp.for_each([&seq, &n](int v) { seq[n++] = v; });
            t_check("span for_each 循环尾守卫页不 fault", n == 4 && seq[0] == 0 && seq[1] == 3 && seq[2] == 6 && seq[3] == 9);

            // step4 count3 裸循环末次钳制
            container_strided_span<raw_buf> sp2(&buf, 0, 4, 3);
            n = 0;
            sp2.for_each([&seq, &n](int v) { seq[n++] = v; });
            t_check("span for_each step4 循环尾守卫页", n == 3 && seq[2] == 8);
            (void)VirtualFree(region, 0, MEM_RELEASE);
        }
        else
        {
            t_check("VirtualAlloc 失败跳过", true);
        }
#else
        t_check("非 Windows 跳过守卫页测试", true);
#endif
    }

    return t_end("container_views ");
}