// test_module_type_id.cpp - 模块功能测试: type_id
#include "test_common.hpp"
#include "include/part/type/type_id.hpp"
#include "include/ecs/manager.hpp"
#include <string_view>
#include <span>

struct ta
{
    int x;
};

struct tb
{
    double y;
};

int main()
{
    t_begin("test_module_type_id — 模块功能测试: type_id");

    t_section(1, "类型 id 分配");
    {
        int ida = type_id::get_type_id<ta>();
        int idb = type_id::get_type_id<tb>();
        t_check("非负 id", ida >= 0 && idb >= 0);
        t_check("不同类型 id 不同", ida != idb);
        t_check("同一类型 id 稳定", type_id::get_type_id<ta>() == ida);
    }

    t_section(2, "掩码位映射自洽");
    {
        int ida = type_id::get_type_id<ta>();
        uint32_t blk = type_id::mask_block_of(ida);
        uint32_t off = type_id::mask_offset_of(ida);
        t_check("mask_type_of 反算一致", type_id::mask_type_of(blk, off) == ida);
    }

    t_section(3, "稳定名绑定与反查");
    {
        int ida = type_id::get_type_id<ta>();
        bool ok = type_id::bind_def_name("TestTa", ida);
        t_check("bind_def_name 成功", ok);
        t_check("get_def_type_id 反查", type_id::get_def_type_id("TestTa") == ida);
        t_check("get_def_type_name 正查", type_id::get_def_type_name(ida) == "TestTa");
        t_check("未绑定名返回 -1", type_id::get_def_type_id("NoSuchName") < 0);
    }

    t_section(4, "type_def 查询");
    {
        // 未注册 type_def 的 id 返回 nullptr 属预期; 无效 id 必须为 null
        t_check("无效 id get_type_def 返回 null", type_id::get_type_def(-1) == nullptr);
    }

    t_section(5, "current_max_id");
    {
        int m0 = type_id::current_max_id();
        t_check("max_id 非负", m0 >= 0);
        (void)type_id::get_type_id<ta>();
        int m1 = type_id::current_max_id();
        t_check("max_id 单调不减", m1 >= m0);
    }

    t_section(6, "runtime_view 非法 type_id 过滤（tid<=0 不触发巨量掩码分配）");
    {
        ecs::manager mgr;
        auto e = mgr.create_entity();
        mgr.add(e, ta{7});
        int good = type_id::get_type_id<ta>();

        // required 混入非法 id: 过滤后仍命中合法组件
        const int req[] = {good, 0, -1, -12345};
        auto v = mgr.runtime_view_create(std::span<const int>(req, 4));
        t_check("非法 required 过滤后计数", v.count() == 1);

        // excluded 混入非法 id
        const int exc[] = {0, -7};
        auto v2 = mgr.runtime_view_create(std::span<const int>(&good, 1),
                                          std::span<const int>(exc, 2));
        t_check("非法 excluded 过滤后计数", v2.count() == 1);

        // 全非法: 空结果而非崩溃/巨量分配
        const int bad[] = {0, -1, -999999};
        auto v3 = mgr.runtime_view_create(std::span<const int>(bad, 3));
        t_check("全非法 required 空结果", v3.count() == 0);

        // terms 路径同样过滤
        ecs::runtime_term terms[] = {
            {good, 0, ecs::access_mode::read_write},
            {-5, 0, ecs::access_mode::read_write},
            {0, 2, ecs::access_mode::read_write},
        };
        auto v4 = mgr.runtime_view_create_from_terms(
            std::span<const ecs::runtime_term>(terms, 3));
        t_check("terms 非法项过滤后计数", v4.count() == 1);
    }

    t_section(7, "register_type_def 重复注册语义校验");
    {
        type_def d1;
        d1.size = 8;
        d1.alignment = 8;
        d1.trivially_copyable = true;
        int id1 = type_id::register_type_def("Fix2DupDef", d1);
        t_check("首次注册成功", id1 > 0);
        int id2 = type_id::register_type_def("Fix2DupDef", d1);
        t_check("同名同语义幂等", id2 == id1);
        type_def d3 = d1;
        d3.size = 16;
        int id3 = type_id::register_type_def("Fix2DupDef", d3);
        t_check("同名异语义返回 -1", id3 == -1);
    }

    return t_end("type_id ");
}
