// test_module_void_any.cpp - 模块功能测试: void_any
#include "test_common.hpp"
#include "include/part/type/void_any.hpp"
#include "include/part/type/type_id.hpp"
#include <string>
#include <cstring>
#include <cstdlib>
#include <new>
#if defined(_WIN32)
#include <malloc.h>
#endif

// ASan/TSan 运行时已强定义全局 operator new, 测试再定义会重复定义链接冲突 → sanitizer 下跳过 nothrow 注入
#if defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#    define LCF_TEST_SANITIZER_NEW 1
#  endif
#elif defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#  define LCF_TEST_SANITIZER_NEW 1
#endif

// 注入堆分配失败: 替换全局 nothrow new (含对齐版, 分层分配器底层用对齐版)
// 释放仍走默认 delete (MinGW 默认 aligned delete 即 _aligned_free, 兼容)
[[maybe_unused]] static bool g_fail_nothrow = false;

#if !defined(LCF_TEST_SANITIZER_NEW)
void* operator new(std::size_t n, const std::nothrow_t&) noexcept
{
    if (g_fail_nothrow) { return nullptr; }
    return std::malloc(n ? n : 1);
}

void* operator new(std::size_t n, std::align_val_t al, const std::nothrow_t&) noexcept
{
    if (g_fail_nothrow) { return nullptr; }
#if defined(_WIN32)
    return _aligned_malloc(n ? n : 1, static_cast<std::size_t>(al));
#else
    const std::size_t a = static_cast<std::size_t>(al);
    std::size_t sz = n ? n : 1;
    sz = ((sz + a - 1) / a) * a;   // aligned_alloc 要求尺寸为对齐倍数
    return aligned_alloc(a, sz);
#endif
}
#endif

struct widget
{
    int a;
    double b;
};

struct big_payload
{
    char data[128];
};

// SSO 各尺寸探针 (trivially copyable, 对齐 1)
struct sso_b1  { unsigned char b[1]; };
struct sso_b8  { unsigned char b[8]; };
struct sso_b16 { unsigned char b[16]; };
struct sso_b17 { unsigned char b[17]; };
struct sso_b24 { unsigned char b[24]; };
struct sso_b32 { unsigned char b[32]; };
struct sso_b56 { unsigned char b[56]; };
static_assert(sizeof(sso_b17) == 17 && sizeof(sso_b24) == 24 && sizeof(sso_b56) == 56);

template <typename T>
static void fill_pattern(T& v, unsigned seed)
{
    unsigned char* raw = reinterpret_cast<unsigned char*>(&v);
    for (size_t i = 0; i < sizeof(T); ++i)
    {
        raw[i] = static_cast<unsigned char>((i * 31u + seed) & 0xFFu);
    }
}

// 构造/拷贝/移动三程字节级往返
template <typename T>
static bool sso_roundtrip()
{
    T src{};
    fill_pattern(src, 7u);
    void_any a(src);
    const T* pa = a.get_ptr<T>();
    if (!pa || std::memcmp(pa, &src, sizeof(T)) != 0) { return false; }
    void_any b = a;
    const T* pb = b.get_ptr<T>();
    if (!pb || std::memcmp(pb, &src, sizeof(T)) != 0) { return false; }
    void_any c = std::move(b);
    const T* pc = c.get_ptr<T>();
    return pc && std::memcmp(pc, &src, sizeof(T)) == 0;
}

int main()
{
    t_begin("test_module_void_any — 模块功能测试: void_any");

    t_section(1, "基本存取");
    {
        void_any a(widget{7, 1.5});
        t_check("has_value", a.has_value());
        widget* w = a.get_ptr<widget>();
        t_check("get_ptr 命中", w != nullptr && w->a == 7);
        void_any a2(widget{8, 2.5});
        void_any a3(int(3));
        t_check("同类型 type_id 一致", a.type_id() == a2.type_id());
        t_check("不同类型 type_id 不同", a.type_id() != a3.type_id());

        void_any e;
        t_check("默认空 has_value false", !e.has_value());
        t_check("空 get_ptr null", e.get_ptr<widget>() == nullptr);
    }

    t_section(2, "小对象与内联型");
    {
        void_any small(int(42));
        int* pi = small.get_ptr<int>();
        t_check("int 存取", pi != nullptr && *pi == 42);
        t_check("has_value 为真", small.has_value());

        void_any big(big_payload{});
        big_payload* bp = big.get_ptr<big_payload>();
        t_check("大对象存取", bp != nullptr && big.has_value());
        t_check("大对象 type_id 匹配", big.type_id() == type_id::get_type_id<big_payload>());
    }

    t_section(3, "非平凡类型");
    {
        void_any a(std::string("hello"));
        std::string* s = a.get_ptr<std::string>();
        t_check("string 存取", s != nullptr && *s == "hello");

        void_any b = a;
        std::string* sb = b.get_ptr<std::string>();
        t_check("拷贝独立", sb != nullptr && *sb == "hello" && sb != s);

        void_any c = std::move(a);
        std::string* sc = c.get_ptr<std::string>();
        t_check("移动接管", sc != nullptr && *sc == "hello");
    }

    t_section(4, "类型校验");
    {
        void_any a(widget{1, 0.0});
        t_check("类型不匹配返回 null", a.get_ptr<std::string>() == nullptr);
        t_check("has_value 仍为真", a.has_value());
    }

    t_section(5, "SSO 各尺寸字节级往返（1/8/16/17/24/32/56）");
    {
        t_check("SSO 1 字节往返", sso_roundtrip<sso_b1>());
        t_check("SSO 8 字节往返", sso_roundtrip<sso_b8>());
        t_check("SSO 16 字节往返", sso_roundtrip<sso_b16>());
        t_check("SSO 17 字节往返", sso_roundtrip<sso_b17>());
        t_check("SSO 24 字节往返", sso_roundtrip<sso_b24>());
        t_check("SSO 32 字节往返", sso_roundtrip<sso_b32>());
        t_check("SSO 56 字节往返", sso_roundtrip<sso_b56>());

        // 同布局不同尺寸 SSO 交换 (memcpy 搬运路径)
        sso_b17 x{};
        sso_b24 y{};
        fill_pattern(x, 11u);
        fill_pattern(y, 23u);
        void_any a(x);
        void_any b(y);
        a.swap(b);
        const sso_b24* pa = a.get_ptr<sso_b24>();
        const sso_b17* pb = b.get_ptr<sso_b17>();
        t_check("SSO 异尺寸交换", pa && pb
            && std::memcmp(pa, &y, sizeof(y)) == 0
            && std::memcmp(pb, &x, sizeof(x)) == 0);
    }

#if !defined(LCF_TEST_SANITIZER_NEW)
    t_section(6, "堆分配失败不 abort（nothrow 注入）");
    {
        // 注册 oom 钩子: 可恢复路径失败返回 nullptr 而非 abort
        memory::set_oom_hook([](size_t, const char*) noexcept {});

        // 直接堆构造失败 → 空态 (先清池缓存, 迫使走 new)
        void_any_pool_.release_all();
        g_fail_nothrow = true;
        void_any big(big_payload{});
        g_fail_nothrow = false;
        t_check("堆构造失败为空态", !big.has_value());

        // 跨布局交换 any_heap 路径: SSO 侧转堆失败 → 变空, 堆侧接管
        using small_any = define_void_any<8, 8>;
        {
            void_any_pool_.release_all();
            void_any h(big_payload{});
            sso_b8 sv{};
            fill_pattern(sv, 5u);
            small_any s(sv);
            g_fail_nothrow = true;
            h.cross_layout_swap(s);
            g_fail_nothrow = false;
            t_check("any_heap 失败不 abort", true);
            t_check("失败后堆侧变空", !h.has_value());
            t_check("失败后 SSO 侧接管堆值", s.has_value()
                && s.get_ptr<big_payload>() != nullptr);
        }

        // 双 SSO 容量互不满足路径: 双方转堆失败 → 双双变空
        {
            void_any_pool_.release_all();
            sso_b56 xv{};
            sso_b8 yv{};
            fill_pattern(xv, 3u);
            fill_pattern(yv, 9u);
            void_any a(xv);
            small_any b(yv);
            g_fail_nothrow = true;
            a.cross_layout_swap(b);
            g_fail_nothrow = false;
            t_check("双 SSO 失败不 abort", true);
            t_check("双 SSO 失败后皆空", !a.has_value() && !b.has_value());
        }

        // 对照: 无失败时同路径交换成功
        {
            void_any_pool_.release_all();
            sso_b56 xv{};
            sso_b8 yv{};
            fill_pattern(xv, 3u);
            fill_pattern(yv, 9u);
            void_any a(xv);
            small_any b(yv);
            a.cross_layout_swap(b);
            const sso_b8* pa = a.get_ptr<sso_b8>();
            const sso_b56* pb = b.get_ptr<sso_b56>();
            t_check("无失败跨布局交换成功", pa && pb
                && std::memcmp(pa, &yv, sizeof(yv)) == 0
                && std::memcmp(pb, &xv, sizeof(xv)) == 0);
        }

        // 失败窗口结束后功能恢复
        void_any ok(int(123));
        t_check("失败注入后功能恢复", ok.has_value()
            && ok.get_ptr<int>() && *ok.get_ptr<int>() == 123);

        memory::set_oom_hook(nullptr);
    }
#else
    t_section(6, "堆分配失败不 abort（nothrow 注入）");
    t_check("sanitizer 下跳过 nothrow 注入 (运行时接管 operator new)", true);
#endif

    return t_end("void_any ");
}
