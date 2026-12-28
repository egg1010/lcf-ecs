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

static void record_earliest() noexcept
{
    if (tid_slot_probe::earliest_ran) { return; }
    tid_slot_probe::earliest_ran = true;
    tid_slot_probe::earliest_ids[0] = type_id::get_type_id<tid_slot_test_types::alpha_type>();
    tid_slot_probe::earliest_ids[1] = type_id::get_type_id<tid_slot_test_types::beta_type>();
    tid_slot_probe::earliest_ids[2] = type_id::get_type_id<tid_slot_test_types::gamma_type>();
}

struct default_global_obj
{
    default_global_obj() noexcept
    {
        default_ctor_ids[0] = type_id::get_type_id<tid_slot_test_types::alpha_type>();
        default_ctor_ids[1] = type_id::get_type_id<tid_slot_test_types::beta_type>();
        default_ctor_ids[2] = type_id::get_type_id<tid_slot_test_types::gamma_type>();
    }
};

static default_global_obj g_default_global_obj{};

#if defined(__GNUC__) || defined(__clang__)
// init_array 高优先级 (101 < 65535), 抢在所有默认优先级全局构造函数之前执行
__attribute__((constructor(101))) static void run_earliest_hook() noexcept { record_earliest(); }
#elif defined(_MSC_VER)
// MSVC 无 constructor 属性: 函数指针放入 .CRT$XCT 段, CRT 按字母序遍历 .CRT$XC* 段内指针,
// XCT 排在用户全局构造函数所在的 XCU 之前, 同样抢在所有默认全局构造函数之前执行。
// 指针本身无代码引用, 仅靠段位置被 CRT 枚举; LTO (/GL + /LTCG) 下链接器视为未引用数据丢弃,
// 故 extern "C" 固定符号名并用 /include 强制保留 (x86 符号名带前导下划线)
static void run_earliest_hook() noexcept { record_earliest(); }
extern "C" {
#pragma section(".CRT$XCT", long, read)
__declspec(allocate(".CRT$XCT")) void (*g_run_earliest_hook)() noexcept = &run_earliest_hook;
#if defined(_M_IX86)
#pragma comment(linker, "/include:_g_run_earliest_hook")
#else
#pragma comment(linker, "/include:g_run_earliest_hook")
#endif
}
#endif
} // namespace tid_slot_probe
