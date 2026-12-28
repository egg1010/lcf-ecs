// test_module_reflection_cold_meta.cpp - field_meta 56B 冷数据外置维度/属性/访问器与生命周期功能测试
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <type_traits>
#include "test_common.hpp"
#include "include/reflection/manager.hpp"
#include "include/reflection/ops/views.hpp"

namespace {

struct cold_arr_holder
{
    int scalar_a = 11;
    int c1[5] = {1, 2, 3, 4, 5};
    int c4[2][3][2][2] = {};
    int c7[2][3][2][2][2][2][2] = {}; // 2*3*2^5 = 192
    std::array<int, 7> sa7{};
};

struct cold_mix
{
    int a = 1;
    int arr[2][3][4] = {};
    int b = 2;
    int c = 3;
    int e = 4;
    int f = 5;
    int tail = 6;
};

struct cold_acc_holder
{
    int bits{0};
    int normal{123};
    int second{77};
};

static void read_low4(const void* obj, void* out) noexcept
{
    const auto* h = static_cast<const cold_acc_holder*>(obj);
    *static_cast<int*>(out) = h->bits & 0xF;
}

static void write_low4(void* obj, const void* in) noexcept
{
    auto* h = static_cast<cold_acc_holder*>(obj);
    h->bits = (h->bits & ~0xF) | (*static_cast<const int*>(in) & 0xF);
}

static void read_half(const void* obj, void* out) noexcept
{
    const auto* h = static_cast<const cold_acc_holder*>(obj);
    *static_cast<int*>(out) = h->second >> 1;
}

static void read_mix_e(const void* obj, void* out) noexcept
{
    *static_cast<int*>(out) = static_cast<const cold_mix*>(obj)->e;
}

static void write_mix_e(void* obj, const void* in) noexcept
{
    static_cast<cold_mix*>(obj)->e = *static_cast<const int*>(in);
}

static void read_mix_e_half(const void* obj, void* out) noexcept
{
    *static_cast<int*>(out) = static_cast<const cold_mix*>(obj)->e / 2;
}

} // namespace

int main()
{
    t_begin("field_meta 56B 冷数据外置功能测试");
    using namespace reflect;

    t_section(1, "尺寸与平凡可复制 POD 契约");
    {
        t_check("field_meta 尺寸为 56 字节", sizeof(field_meta) == 56);
        t_check("field_meta 满足平凡可复制", std::is_trivially_copyable_v<field_meta>);
        t_check("field_meta 满足平凡可拷贝赋值", std::is_trivially_copy_assignable_v<field_meta>);
        t_check("field_flag_accessor 位标志与只读/私有位独立",
                (field_flag_accessor & (field_flag_const | field_flag_private)) == 0);
    }

    t_section(2, "标量零冷块与任意维数组维度");
    {
        manager m;
        t_check("注册数组测试类型", m.add_type<cold_arr_holder>().ok());
        t_check("手工注册普通标量字段", m.add_field<cold_arr_holder>("scalar_a", &cold_arr_holder::scalar_a).ok());
        const field_meta* fs = m.get<cold_arr_holder>().field_by_name("scalar_a");
        t_check("普通标量字段 cold 为空指针不分配冷块", fs != nullptr && fs->cold == nullptr);
        t_check("标量字段 extent_at 返回 0 且 attrs 为空", fs != nullptr && fs->extent_at(0) == 0 && fs->attrs().size() == 0);

        t_check("模板 add_field 注册一维/四维/七维 C 数组与 std::array",
                m.add_field<cold_arr_holder>("c1", &cold_arr_holder::c1).ok()
                && m.add_field<cold_arr_holder>("c4", &cold_arr_holder::c4).ok()
                && m.add_field<cold_arr_holder>("c7", &cold_arr_holder::c7).ok()
                && m.add_field<cold_arr_holder>("sa7", &cold_arr_holder::sa7).ok());

        query_view q = m.get<cold_arr_holder>();
        const field_meta* f7 = q.field_by_name("c7");
        t_check("七维数组 array_rank=7 总元素 192", f7 != nullptr && f7->array_rank == 7 && f7->total_elements == 192);
        const size_t expect7[7] = {2, 3, 2, 2, 2, 2, 2};
        bool dims_ok = true;
        for (size_t d = 0; d < 7; ++d)
        {
            if (f7 == nullptr || f7->extent_at(d) != expect7[d] || q.array_extent_by_name("c7", d) != expect7[d]) { dims_ok = false; }
        }
        t_check("七维数组 extent_at(0..6) 与 array_extent_by_name 全部精确", dims_ok);
        t_check("越界维度 extent_at(7)/(99) 返回 0", f7 != nullptr && f7->extent_at(7) == 0 && f7->extent_at(99) == 0);

        cold_arr_holder obj{};
        obj.c1[3] = 42;
        t_check("一维 C 数组 extent_at(0)==5 总元素 5 元素读取正确",
                q.field_by_name("c1")->extent_at(0) == 5 && q.array_get_by_name<int>(&obj, "c1", 3) == 42);
        t_check("一维 C 数组可经 array_element_ptr_by_name 精确寻址且越界返回 nullptr",
                q.array_element_ptr_by_name(&obj, "c1", 3) == &obj.c1[3]
                && q.array_element_ptr_by_name(&obj, "c1", 5) == nullptr);
        t_check("七维数组末元素扁平地址精确且总边界返回 nullptr",
                q.array_element_ptr_by_name(&obj, "c7", 191) == static_cast<const int*>(q.array_element_ptr_by_name(&obj, "c7", 0)) + 191
                && q.array_element_ptr_by_name(&obj, "c7", 192) == nullptr);
        t_check("四个模板数组字段各有一个冷块, 标量不占冷池 (cold_fields.size()==4)",
                q.meta()->cold_fields.size() == 4);
        t_check("四维与 std::array 维度长度精确",
                q.field_by_name("c4")->extent_at(0) == 2 && q.field_by_name("c4")->extent_at(3) == 2
                && q.field_by_name("sa7")->extent_at(0) == 7);

        size_t ext9[9] = {2, 2, 3, 2, 2, 2, 3, 2, 2};
        size_t total9 = 1;
        for (size_t i = 0; i < 9; ++i) { total9 *= ext9[i]; }
        t_check("元素类型未登记且 stride 为 0 时返回 invalid_argument", m.add_array_field<cold_arr_holder>(
            "bad_stride", offsetof(cold_arr_holder, c1), type_id::get_type_id<long>(), std::span<const size_t>(ext9, 9), 0).code()
            == om_err_invalid_argument.code);
        t_check("注册 int 元素类型后自动查得 stride 并注册 9 维字段成功", m.add_type<int>().ok() && m.add_array_field<cold_arr_holder>(
            "span9", offsetof(cold_arr_holder, c1), type_id::get_type_id<int>(), std::span<const size_t>(ext9, 9)).ok());
        const field_meta* f9 = q.field_by_name("span9");
        bool dims9_ok = f9 != nullptr && f9->array_rank == 9 && f9->total_elements == total9 && f9->element_stride == sizeof(int);
        for (size_t d = 0; d < 9 && f9 != nullptr; ++d) { if (f9->extent_at(d) != ext9[d]) { dims9_ok = false; } }
        t_check("9 维 span 数组维度与总数精确", dims9_ok);
    }

    t_section(3, "删除字段移位后冷块指针与属性不串号");
    {
        manager m;
        m.add_type<cold_mix>();
        m.add_field<cold_mix>("f_a", &cold_mix::a);
        m.add_field<cold_mix>("f_b_attr", &cold_mix::b);
        m.add_field_accessor<cold_mix>("f_acc", type_id::get_type_id<int>(), &read_mix_e, &write_mix_e);
        m.add_field<cold_mix>("f_arr", &cold_mix::arr);
        m.add_field<cold_mix>("f_c", &cold_mix::c);
        m.add_field_accessor<cold_mix>("f_acc_ro", type_id::get_type_id<int>(), &read_mix_e_half, nullptr);
        m.add_field<cold_mix>("f_tail", &cold_mix::f);

        m.set_field_attr<cold_mix>("f_b_attr", "prio", 7);
        m.set_field_attr<cold_mix>("f_arr", "prio", 99);
        m.set_field_attr<cold_mix>("f_arr", "dim_label", 34);
        m.set_field_attr<cold_mix>("f_acc_ro", "tag_int", 555);

        t_check("删除 f_b_attr 与 f_a 后剩余 5 个字段", m.remove_field<cold_mix>("f_b_attr").ok()
                && m.remove_field<cold_mix>("f_a").ok() && m.get<cold_mix>().field_count() == 5);

        query_view q = m.get<cold_mix>();
        const field_meta* f_arr = q.field_by_name("f_arr");
        t_check("移位后数组字段维度 2x3x4 与偏移精确", f_arr != nullptr && f_arr->array_rank == 3
                && f_arr->extent_at(0) == 2 && f_arr->extent_at(1) == 3 && f_arr->extent_at(2) == 4
                && f_arr->extent_at(3) == 0 && f_arr->offset == static_cast<ptrdiff_t>(offsetof(cold_mix, arr)));
        t_check("f_arr 自身的两个属性完整保留 (prio=99, dim_label=34)",
                m.get_attributes<cold_mix>().get_attr_as<int>("f_arr", "prio") != nullptr
                && *m.get_attributes<cold_mix>().get_attr_as<int>("f_arr", "prio") == 99
                && *m.get_attributes<cold_mix>().get_attr_as<int>("f_arr", "dim_label") == 34);
        t_check("普通标量 f_c/f_tail 无属性且未串到 f_arr 属性",
                q.field_by_name("f_c")->attrs().size() == 0 && q.field_by_name("f_tail")->attrs().size() == 0
                && m.get_attributes<cold_mix>().get_attr_as<int>("f_c", "prio") == nullptr
                && m.get_attributes<cold_mix>().get_attr_as<int>("f_b_attr", "prio") == nullptr);
        t_check("只读访问器移位后属性 tag_int=555 与访问器标志保留",
                q.field_by_name("f_acc_ro")->has_accessor() && q.field_by_name("f_acc_ro")->attrs().size() == 1
                && *m.get_attributes<cold_mix>().get_attr_as<int>("f_acc_ro", "tag_int") == 555);

        cold_mix obj{};
        obj.e = 50;
        int v1 = 0, v2 = 0;
        t_check("移位后两个访问器各自读写正确不串函数指针",
                q.read_field<int>(&obj, "f_acc", v1).ok() && v1 == 50
                && q.read_field<int>(&obj, "f_acc_ro", v2).ok() && v2 == 25);
        obj.c = 41;
        t_check("移位后标量字段地址寻址指向真实 c 成员",
                m.get<cold_mix>().get_ptr(&obj, "f_c") == &obj.c && *m.get<cold_mix>().try_get_by_name<int>(&obj, "f_c") == 41);
    }

    t_section(4, "attribute_view 全部入口与属性覆盖");
    {
        manager m;
        m.add_type<cold_mix>();
        m.add_field<cold_mix>("x", &cold_mix::a);
        m.set_field_attr<cold_mix>("x", "k1", 10);
        m.set_field_attr<cold_mix>("x", "k2", 20.5);
        m.set_field_attr<cold_mix>("x", "k3", 30);
        attribute_view av = m.get_attributes<cold_mix>();
        t_check("has_attr 按下标和按名均命中", av.has_attr(size_t{0}, "k2") && av.has_attr("x", "k2") && !av.has_attr("x", "nope"));
        t_check("get_attr_as 按类型取回 int 与 double 正确",
                av.get_attr_as<int>("x", "k1") != nullptr && *av.get_attr_as<int>("x", "k1") == 10
                && av.get_attr_as<double>("x", "k2") != nullptr && *av.get_attr_as<double>("x", "k2") == 20.5);
        t_check("类型不符 get_attr_as 返回 nullptr", av.get_attr_as<double>("x", "k1") == nullptr);
        t_check("不存在字段 get_attr 返回 nullptr", av.get_attr(size_t{1}, "k1") == nullptr);

        int visited = 0;
        av.for_each_attr(size_t{0}, [&](uint64_t, const void_any&) { ++visited; });
        t_check("for_each_attr 遍历出全部 3 个属性", visited == 3);
        m.set_field_attr<cold_mix>("x", "k2", 88.5);
        t_check("同 key 覆盖更新不追加且值已更新",
                m.get<cold_mix>().field_by_name("x")->attrs().size() == 3
                && *av.get_attr_as<double>("x", "k2") == 88.5);
    }

    t_section(5, "访问器冷块读写, set_field_flags 保护位与 rebind 行为");
    {
        manager m;
        m.add_type<cold_acc_holder>();
        m.add_field_accessor<cold_acc_holder>("acc_lo", type_id::get_type_id<int>(), &read_low4, &write_low4);
        m.add_field_accessor<cold_acc_holder>("acc_ro", type_id::get_type_id<int>(), &read_half, nullptr);
        m.add_field_accessor<cold_acc_holder>("acc_tmp", type_id::get_type_id<int>(), &read_low4, &write_low4);

        cold_acc_holder h{};
        h.bits = 0xA0;
        query_view q = m.get<cold_acc_holder>();
        int v = 0;
        t_check("访问器读低 4 位精确", q.read_field<int>(&h, "acc_lo", v).ok() && v == 0);
        t_check("访问器写低 4 位不破坏高 4 位", q.write_field<int>(&h, "acc_lo", 5).ok() && h.bits == 0xA5);
        t_check("访问器字段 get_ptr 与 try_get_by_name 返回 nullptr",
                q.get_ptr(&h, "acc_lo") == nullptr && q.try_get_by_name<int>(&h, "acc_lo") == nullptr);
        t_check("try_get_value / try_set_value 对访问器字段生效",
                q.try_get_value<int>(&h, "acc_lo", v) && v == 5 && q.try_set_value<int>(&h, "acc_lo", 9) && (h.bits & 0xF) == 9);

        h.second = 42;
        t_check("只读访问器可读出 half=21", q.read_field<int>(&h, "acc_ro", v).ok() && v == 21);
        t_check("只读访问器 write_field 返回 unsupported_operation 不改原值",
                q.write_field<int>(&h, "acc_ro", 10).code() == om_err_unsupported_operation.code && h.second == 42);

        m.set_field_attr<cold_acc_holder>("acc_tmp", "keep_me", 42);
        t_check("set_field_flags 不会意外清掉访问器标志位",
                m.set_field_flags<cold_acc_holder>("acc_tmp", field_flag_const).ok()
                && q.field_by_name("acc_tmp")->has_accessor() && q.field_by_name("acc_tmp")->is_const());
        t_check("set_field_flags 清零 flags 仍保留访问器标志",
                m.set_field_flags<cold_acc_holder>("acc_tmp", 0).ok() && q.field_by_name("acc_tmp")->has_accessor());

        t_check("访问器字段 rebind 到普通标量成员后 has_accessor 关闭且 get_ptr 恢复",
                m.rebind_field<cold_acc_holder>("acc_tmp", &cold_acc_holder::normal).ok()
                && !q.field_by_name("acc_tmp")->has_accessor() && q.get_ptr(&h, "acc_tmp") == &h.normal
                && *q.try_get_by_name<int>(&h, "acc_tmp") == 123);
        t_check("rebind 后该字段原有属性 keep_me=42 仍完整保留",
                m.get_attributes<cold_acc_holder>().get_attr_as<int>("acc_tmp", "keep_me") != nullptr
                && *m.get_attributes<cold_acc_holder>().get_attr_as<int>("acc_tmp", "keep_me") == 42);

        size_t dims2[2] = {3, 4};
        m.add_type<int>();
        m.add_array_field<cold_acc_holder>("dyn_arr", offsetof(cold_acc_holder, normal),
                                          type_id::get_type_id<int>(), std::span<const size_t>(dims2, 2));
        m.set_field_attr<cold_acc_holder>("dyn_arr", "keep_arr_attr", 7);
        t_check("数组字段 rebind 到标量后维度清零且 attrs 保留",
                m.rebind_field<cold_acc_holder>("dyn_arr", &cold_acc_holder::normal).ok()
                && q.field_by_name("dyn_arr")->array_rank == 0 && q.field_by_name("dyn_arr")->extent_at(0) == 0
                && m.get_attributes<cold_acc_holder>().get_attr_as<int>("dyn_arr", "keep_arr_attr") != nullptr);
    }

    t_section(6, "冷块池反复构造/删除/purge 生命周期与改名属性保持");
    {
        bool round_ok = true;
        bool rename_attr_ok = true;
        for (int round = 0; round < 300; ++round)
        {
            manager m;
            m.add_type<cold_arr_holder>();
            m.add_type<int>();
            for (int i = 0; i < 12; ++i)
            {
                const size_t d6[6] = {2, 3, 2, 3, 2, 2};
                char nm[16];
                (void)std::snprintf(nm, sizeof(nm), "arr_%d", i);
                m.add_array_field<cold_arr_holder>(nm, offsetof(cold_arr_holder, c1),
                                                  type_id::get_type_id<int>(), std::span<const size_t>(d6, 6));
                m.set_field_attr<cold_arr_holder>(nm, "idx", i);
            }
            m.rename_field<cold_arr_holder>("arr_3", "arr_renamed");
            const int* p_idx = m.get_attributes<cold_arr_holder>().get_attr_as<int>("arr_renamed", "idx");
            if (p_idx == nullptr || *p_idx != 3) { rename_attr_ok = false; }
            m.remove_field<cold_arr_holder>("arr_5");
            m.remove_field<cold_arr_holder>("arr_renamed");
            if (m.get<cold_arr_holder>().field_count() != 10) { round_ok = false; }
            if (round % 2 == 0)
            {
                if (!m.retire_type<cold_arr_holder>().ok() || !m.purge_type<cold_arr_holder>().ok() || m.has<cold_arr_holder>())
                {
                    round_ok = false;
                }
            }
        }
        t_check("循环内每次删除与改名后剩余字段数 10", round_ok);
        t_check("改名后冷块属性随字段保持 (arr_renamed 的 idx==3)", rename_attr_ok);
        t_check("冷块池 300 轮生命周期无异常完成", true);
    }

    return t_end("field_meta 冷数据外置汇总");
}
