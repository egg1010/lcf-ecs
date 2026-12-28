// tid_slot_aux_tu.cpp - type_id 跨 TU 启动期静态初始化抢跑伴随翻译单元 (由 CMake 显式编入 test_module_type_id_slot)
#include <atomic>
#include "include/part/type/type_id.hpp"
#include "tid_slot_aux_types.hpp"

namespace tid_slot_probe
{
// 定义于本 TU 的非 static 全局数组, 主测试 TU 通过 extern 读取
int earliest_ids[3] = {0, 0, 0};
int default_ctor_ids[3] = {0, 0, 0};
bool earliest_ran = false;

#if defined(__GNUC__) || defined(__clang__)
// MSVC 无 constructor 属性, 整段不编译以免 C4505 未引用告警
static void record_earliest() noexcept
{
    if (tid_slot_probe::earliest_ran) { return; }
    tid_slot_probe::earliest_ran = true;
    tid_slot_probe::earliest_ids[0] = type_id::get_type_id<tid_slot_test_types::alpha_type>();
    tid_slot_probe::earliest_ids[1] = type_id::get_type_id<tid_slot_test_types::beta_type>();
    tid_slot_probe::earliest_ids[2] = type_id::get_type_id<tid_slot_test_types::gamma_type>();
}
#endif

struct default_global_obj
{
    default_global_obj() noexcept
    {
        default_ctor_ids[0] = type_id::get_type_id<tid_slot_test_types::alpha_type>();
        default_ctor_ids[1] = type_id::get_type_id<tid_slot_test_types::beta_type>();
        default_ctor_ids[2] = type_id::get_type_id<tid_slot_test_types::gamma_type>();
    }
};

#if defined(__GNUC__) || defined(__clang__)
// init_array 高优先级 (101 < 65535), 抢在所有默认优先级全局构造函数之前执行
__attribute__((constructor(101))) static void run_earliest_hook() noexcept { record_earliest(); }
#endif

static default_global_obj g_default_global_obj{};
} // namespace tid_slot_probe
