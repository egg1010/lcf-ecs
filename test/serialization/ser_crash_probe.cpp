// 崩溃路径子进程探针: 验证 R1/R2/SA-04 修复后不崩且返回正确错误码
// 用法: ser_crash_probe.exe <r1|r2|sa04>; 正确返回 0, 否则非 0; 崩溃则为 NTSTATUS 负码
#include "include/serialization/manager.hpp"
#include "include/reflection/manager.hpp"
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
struct probe_comp
{
    int v;
};

void register_probe()
{
    reflect::global().register_type_only<probe_comp>("probe_comp");
    reflect::global().register_member_runtime<probe_comp>("probe_comp", "v", &probe_comp::v);
}
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        return 99;
    }
    register_probe();
    const char* mode = argv[1];

    if (std::strcmp(mode, "r1") == 0)
    {
        // R1: set_world_metadata(nullptr,...) 原 std::string(nullptr) noexcept terminate
        ecs::manager world;
        serialize::manager m(world);
        const operating_message r = m.set_world_metadata(nullptr, "v");
        std::printf("r1 code=%u expected=%u\n", r.code(), om_err_null_pointer.code);
        return (!r && r.is_code(om_err_null_pointer)) ? 0 : 1;
    }
    if (std::strcmp(mode, "r2") == 0)
    {
        // R2: register_type_name<T>(nullptr) 原 string_view strlen(nullptr) 段错误
        serialize::register_type_name<probe_comp>(nullptr);
        const operating_message r = serialize::register_type_name_checked<probe_comp>(nullptr);
        std::printf("r2 code=%u expected=%u\n", r.code(), om_err_null_pointer.code);
        return (!r && r.is_code(om_err_null_pointer)) ? 0 : 1;
    }
    if (std::strcmp(mode, "sa04") == 0)
    {
        // SA-04: 超尺寸载荷在构造 std::string 前被容量门拒绝
        ecs::manager world;
        serialize::full_archive fa(world);
        fa.register_components<probe_comp>();
        fa.limits().max_file_size = 8;
        const std::string big(1000, 'x');
        const operating_message r = fa.load_from_string(big);
        std::printf("sa04 code=%u expected=%u\n", r.code(), om_err_capacity_exceeded.code);
        return (!r && r.is_code(om_err_capacity_exceeded)) ? 0 : 1;
    }
    return 99;
}
