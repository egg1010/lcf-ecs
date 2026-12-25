// test_module_bitmap.cpp - 模块功能测试: bitmap 通用位图
#include "test_common.hpp"
#include "include/part/bitmap.hpp"

#include <cstddef>

namespace
{
struct checked_bitmap_config
{
    using word_type = std::uint64_t;
    static constexpr std::size_t inline_words = 1;
    static constexpr bool bounds_check = true;
    [[maybe_unused]] static constexpr bool use_avx2_scan = false;
};
} // namespace

int main()
{
    t_begin("test_module_bitmap — 模块功能测试: bitmap");

    t_section(1, "默认构造与容量");
    {
        bitmap empty;
        t_check("default bit_count == 0", empty.bit_count() == 0);
        t_check("default word_count == 0", empty.word_count() == 0);
        t_check("default empty", empty.empty());
        t_check("default count == 0", empty.count() == 0);
        t_check("default none", empty.none());

        bitmap b(130);
        t_check("130 bit_count", b.bit_count() == 130);
        t_check("130 word_count == 3", b.word_count() == 3);
        t_check("130 count == 0", b.count() == 0);
        b.set(129);
        t_check("set 129", b.test(129));
        t_check("count == 1", b.count() == 1);
    }

    t_section(2, "单比特操作");
    {
        bitmap b(130);
        b.set(0);
        b.set(63);
        b.set(64);
        b.set(129);
        t_check("set 后 count == 4", b.count() == 4);
        t_check("test 0/63/64/129", b.test(0) && b.test(63) && b.test(64) && b.test(129));
        t_check("test 1 == false", !b.test(1));
        b.reset(64);
        t_check("reset 64", !b.test(64));
        b.flip(0);
        t_check("flip 0", !b.test(0));
        b.set(5, true);
        t_check("set(i, true)", b.test(5));
        b.set(5, false);
        t_check("set(i, false)", !b.test(5));
    }

    t_section(3, "区间操作");
    {
        bitmap b(130);
        b.set_range(7, 70);
        t_check("set_range count == 63", b.count() == 63);
        t_check("any_range(7,70)", b.any_range(7, 70));
        t_check("all_range(7,70)", b.all_range(7, 70));
        t_check("none_range(0,7)", b.none_range(0, 7));
        t_check("count_range(0,70) == 63", b.count_range(0, 70) == 63);
        b.flip_range(60, 80);
        t_check("flip_range 后 count == 63", b.count() == 63);
        b.reset_range(0, 130);
        t_check("reset_range 全清", b.count() == 0);
        b.set_range(5, 999);
        t_check("set_range 越界截断", b.count() == 125);
    }

    t_section(4, "统计与查找");
    {
        bitmap b(200);
        b.set(10);
        b.set(64);
        b.set(130);
        t_check("find_first == 10", b.find_first() == 10);
        t_check("find_next(10) == 10", b.find_next(10) == 10);
        t_check("find_next(11) == 64", b.find_next(11) == 64);
        t_check("find_next(65) == 130", b.find_next(65) == 130);
        t_check("find_next(131) == npos", b.find_next(131) == bitmap_npos);
        t_check("find_first_zero == 0", b.find_first_zero() == 0);
        std::size_t total = 0;
        b.for_each_set_bit([&total](std::size_t i) { total += i; });
        t_check("for_each_set_bit 求和 == 204", total == 204);

        bitmap full(200);
        full.set_range(0, 200);
        t_check("全置位 all", full.all());
        t_check("全置位 find_first_zero npos", full.find_first_zero() == bitmap_npos);
        t_check("全置位 find_next_zero npos", full.find_next_zero(10) == bitmap_npos);
    }

    t_section(5, "fixed_bitmap 与视图");
    {
        fixed_bitmap<70> f;
        static_assert(fixed_bitmap<70>::bit_count() == 70);
        static_assert(fixed_bitmap<70>::word_count() == 2);
        f.set(5);
        f.set(69);
        t_check("fixed set/test", f.test(5) && f.test(69));
        t_check("fixed count == 2", f.count() == 2);
        t_check("fixed find_first == 5", f.find_first() == 5);

        bitmap b(130);
        b.set(3);
        auto v = b.view();
        v.set(40);
        t_check("view 写入回原 bitmap", b.test(40));
        t_check("view count == 2", v.count() == 2);
        const_bitmap_view<bitmap_default_config> cv = b.const_view();
        t_check("const_view test 3", cv.test(3));
        t_check("const_view count == 2", cv.count() == 2);
        auto sub = b.subview(30, 50);
        t_check("subview bit_count == 20", sub.bit_count() == 20);
        t_check("subview count == 1", sub.count() == 1 && sub.test(10));
    }

    t_section(6, "位运算与比较");
    {
        bitmap a(100);
        bitmap c(100);
        a.set(1);
        a.set(2);
        c.set(1);
        c.set(3);
        bitmap a1 = a;
        a1.and_with(c);
        t_check("and_with -> bit1 only", a1.count() == 1 && a1.test(1));
        bitmap a2 = a;
        a2.or_with(c);
        t_check("or_with count == 3", a2.count() == 3);
        bitmap a3 = a;
        a3.xor_with(c);
        t_check("xor_with count == 2", a3.count() == 2 && a3.test(2) && a3.test(3));
        bitmap a4 = a;
        a4.and_not_with(c);
        t_check("and_not_with -> bit2 only", a4.count() == 1 && a4.test(2));
        t_check("equals copy", a.equals(a));
        t_check("equals diff", !a.equals(c));
        t_check("intersects", a.intersects(c));
    }

    t_section(7, "自定义配置 bounds_check");
    {
        basic_bitmap<checked_bitmap_config> b(10);
        b.set(100);
        t_check("越界 set 被忽略", b.count() == 0);
        t_check("越界 test 返回 false", !b.test(100));
    }

    t_section(8, "拷贝移动与扩容");
    {
        bitmap b(10);
        b.set(9);
        bitmap copy = b;
        t_check("拷贝后原样", copy.test(9) && copy.count() == 1);
        bitmap moved = std::move(copy);
        t_check("移动后有效", moved.test(9));
        moved.resize(200);
        t_check("resize 保留旧位", moved.test(9) && moved.bit_count() == 200);
        moved.set(199);
        t_check("resize 后可写新位", moved.test(199) && moved.count() == 2);
    }

    return t_end("test_module_bitmap");
}
