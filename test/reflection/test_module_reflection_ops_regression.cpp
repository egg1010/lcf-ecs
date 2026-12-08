// test_module_reflection_ops_regression.cpp - 反射 ops 层确认缺陷回归 (RO-01..RO-12 + 规范)
// 覆盖: aggregate.hpp / invoke.hpp / type_ops.hpp / views.hpp 的加法守卫与修复。
// 崩溃类 (RO-08 abort / RO-11 环状继承) 用自 spawn 子进程探针 + 超时 kill 验证。
// RO-04 引用返回为编译期诊断守卫, 由独立编译失败探针验证 (见回报), 本文件不含其触发实例。
#include "test_common.hpp"
#include "include/reflection/manager.hpp"
#include "include/reflection/ops/views.hpp"
#include "include/reflection/base/aggregate.hpp"
#include "include/reflection/base/invoke.hpp"
#include "include/reflection/base/type_ops.hpp"
#include "include/part/dense.hpp"
#include <memory>
#include <string>
#include <array>
#include <cstdio>
#include <cstring>
#include <atomic>

// ==== 测试类型 ====
struct ro_agg3
{
    int a;
    double b;
    char c;
};

struct ro_agg1
{
    int only;
};

struct ro_nested
{
    ro_agg1 inner;
    float f;
};

struct ro_arr4
{
    int arr[4];
};

struct ro_arrmid
{
    int a;
    int arr[3];
    float f;
};

struct ro_bf
{
    int x : 3;
    int y : 5;
};

struct ro_empty
{
};

struct ro_arrlast
{
    int a;
    double b;
    int arr[2];
};

struct ro_arr_in_nested_inner
{
    int arr[2];
};

struct ro_arr_in_nested
{
    ro_arr_in_nested_inner inner;
    int x;
};

struct ro_derived_members_only : ro_agg1
{
};

struct ro_tracked
{
    int v;
    static int copies;
    static int moves;
    explicit ro_tracked(int x) : v(x) {}
    ro_tracked(const ro_tracked& o) : v(o.v) { ++copies; }
    ro_tracked(ro_tracked&& o) noexcept : v(o.v) { o.v = -1; ++moves; }
};
int ro_tracked::copies = 0;
int ro_tracked::moves = 0;

struct ro_box
{
    int val = 0;
    int take_rvalue(ro_tracked&& t) { ro_tracked local = std::move(t); return local.v; }
    int take_moveonly(std::unique_ptr<int> p) { return p ? *p : -1; }
    int take_copy(ro_tracked t) { return t.v; }
    void set(int x) { val = x; }
    int get() const { return val; }
    static int smul(int x, int y) { return x * y; }
};

// 自赋值兜底分支: const 成员使 copy_assign 删除, 非平凡 -> 析构+重建路径
struct ro_selfassign
{
    std::string name;
    const int id;
};

// compare_view 自赋值 (非平凡可拷贝赋值)
struct ro_cmp
{
    std::string s;
    int x;
};

// attribute_view 空 key/name 守卫
struct ro_attr
{
    int x;
};

// RO-11 环状继承探针类型
struct ro_cyc
{
    int x;
};

// ==== 子进程探针: 崩溃类行为 ====
// RO-08: 非平凡字段缺失 ops 时 destroy_fields 应 abort (而非静默跳过致泄漏)
static int probe_ro08()
{
    reflect::type_meta m{};
    m.name = "ro08_manual";
    m.type_id = 999998;
    m.size = 8;
    m.align = 8;
    if (!m.fields.ensure(1))
    {
        return 90;
    }
    reflect::field_meta& fm = m.fields[0];
    fm.name = "x";
    fm.offset = 0;
    fm.type_id = 999999;          // 未注册 -> global_ops().get 返回 null
    fm.trivially_copyable = false;
    fm.array_rank = 0;
    fm.total_elements = 1;
    fm.element_stride = 8;
    m.field_count = 1;
    alignas(8) char obj[8] = {};
    reflect::compare_view cv(&m);
    cv.destroy_fields(obj);       // 期望 abort
    return 0;                     // 修复生效时不可达
}

// RO-11: 自指环 + 不可达目标 -> 深度上限终止 (而非栈溢出)
static int probe_ro11()
{
    reflect::global().register_type_only<ro_cyc>("ro_cyc");
    const int tid = type_id::get_type_id<ro_cyc>();
    auto* m = const_cast<reflect::type_meta*>(reflect::global().get_type(tid));
    if (m == nullptr)
    {
        return 91;
    }
    // 直接注入自指基类边, 绕过注册期环检测, 模拟环状元数据
    m->base_offsets.emplace_back(reflect::base_offset_entry{tid, 0, nullptr});
    reflect::inheritance_view iv(m);
    const bool derived = iv.is_derived_from(999999);   // 不可达 -> 无守卫则无限递归
    ro_cyc obj{};
    void* up = iv.upcast(&obj, 999999);                // 同样递归
    std::printf("RO11 derived=%d up=%p\n", static_cast<int>(derived), up);
    return (derived == false && up == nullptr) ? 0 : 92;
}

#if defined(_WIN32)
// 自 spawn 子进程, 超时 kill, 返回退出码 (超时=999, 启动失败<0)
static long spawn_probe(const char* name, unsigned timeout_ms)
{
    char exe[MAX_PATH];
    const DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
    {
        return -1;
    }
    char cmd[MAX_PATH * 2];
    std::snprintf(cmd, sizeof(cmd), "\"%s\" --probe %s", exe, name);
    STARTUPINFOA si{};
    si.cb = static_cast<DWORD>(sizeof(si));
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi))
    {
        return -2;
    }
    CloseHandle(pi.hThread);
    const DWORD w = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(timeout_ms));
    DWORD code = 0;
    if (w == WAIT_TIMEOUT)
    {
        TerminateProcess(pi.hProcess, 999);
        WaitForSingleObject(pi.hProcess, 2000);
        code = 999;
    }
    else
    {
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hProcess);
    return static_cast<long>(code);
}
#endif

// 直接调用成员 invoker 的便捷封装
template<typename Fn, Fn F>
static int call_member(ro_box* b, const void* const* args)
{
    int result = 0;
    reflect::detail::mfn_invoker_t<F, Fn>::invoke(b, args, &result, nullptr);
    return result;
}

int main(int argc, char** argv)
{
    // 子进程探针分发
    if (argc >= 3 && std::strcmp(argv[1], "--probe") == 0)
    {
        if (std::strcmp(argv[2], "ro08") == 0)
        {
            return probe_ro08();
        }
        if (std::strcmp(argv[2], "ro11") == 0)
        {
            return probe_ro11();
        }
        return 99;
    }

    t_begin("test_module_reflection_ops_regression — 反射 ops 层缺陷回归");

    // 注册所需类型
    reflect::global().register_type_only<ro_cmp>("ro_cmp");
    reflect::global().register_member_runtime<ro_cmp>("ro_cmp", "s", &ro_cmp::s);
    reflect::global().register_member_runtime<ro_cmp>("ro_cmp", "x", &ro_cmp::x);
    reflect::global().register_type_only<ro_attr>("ro_attr");
    reflect::global().register_member_runtime<ro_attr>("ro_attr", "x", &ro_attr::x);
    reflect::detail::global_ops().register_sequential<dense<int>>();

    t_section(1, "RO-01/RO-02 聚合守卫探测器 (裸数组/位域)");
    {
        t_check("ro_agg3 无裸数组", !reflect::detail::has_raw_array_member_v<ro_agg3>);
        t_check("ro_agg3 无位域", !reflect::detail::has_bitfield_v<ro_agg3>);
        t_check("ro_nested 嵌套不膨胀", !reflect::detail::has_raw_array_member_v<ro_nested>);
        t_check("ro_arr4 检出裸数组 (探测可靠的编译器)", reflect::detail::has_raw_array_member_v<ro_arr4>
                                                     == reflect::detail::paren_init_supported_v);
        t_check("ro_arrmid 检出裸数组 (探测可靠的编译器)", reflect::detail::has_raw_array_member_v<ro_arrmid>
                                                       == reflect::detail::paren_init_supported_v);
        t_check("ro_bf 检出位域", reflect::detail::has_bitfield_v<ro_bf>);
        t_check("ro_empty 不误报", !reflect::detail::has_raw_array_member_v<ro_empty>
                                   && !reflect::detail::has_bitfield_v<ro_empty>);
        t_check("field_count ro_agg3==3", reflect::detail::field_count_v<ro_agg3> == 3);
        t_check("field_count ro_nested==2", reflect::detail::field_count_v<ro_nested> == 2);
        ro_agg3 a3{1, 2.0, 'c'};
        size_t cnt = 0;
        reflect::detail::for_each_member(a3, [&cnt](auto&, size_t) { ++cnt; });
        t_check("for_each_member ro_agg3 遍历3", cnt == 3);
        ro_nested nn{{7}, 1.5f};
        size_t cnt2 = 0;
        reflect::detail::for_each_member(nn, [&cnt2](auto&, size_t) { ++cnt2; });
        t_check("for_each_member ro_nested 遍历2", cnt2 == 2);
    }

    t_section(2, "RO-03 移动语义 (右值引用/仅移动按值/可拷贝按值)");
    {
        ro_tracked::copies = 0;
        ro_tracked::moves = 0;
        ro_tracked t{42};
        const void* args[1] = {&t};
        ro_box b;
        const int r = call_member<decltype(&ro_box::take_rvalue), &ro_box::take_rvalue>(&b, args);
        t_check("右值引用形参可调用 r==42", r == 42);
        t_check("右值引用形参移动 moves>=1", ro_tracked::moves >= 1);
        t_check("右值引用形参零拷贝", ro_tracked::copies == 0);
        t_check("调用方实参被移动 t.v==-1", t.v == -1);

        std::unique_ptr<int> p = std::make_unique<int>(7);
        const void* args2[1] = {&p};
        const int r2 = call_member<decltype(&ro_box::take_moveonly), &ro_box::take_moveonly>(&b, args2);
        t_check("仅移动按值形参可调用 r2==7", r2 == 7);
        t_check("仅移动按值形参实参被移空", p == nullptr);

        ro_tracked::copies = 0;
        ro_tracked::moves = 0;
        ro_tracked t2{42};
        const void* args3[1] = {&t2};
        const int r3 = call_member<decltype(&ro_box::take_copy), &ro_box::take_copy>(&b, args3);
        t_check("可拷贝按值形参保留拷贝 r3==42", r3 == 42 && ro_tracked::copies >= 1);
    }

    t_section(3, "RO-05 空对象守卫 + 静态方法不受影响");
    {
        int x = 5;
        const void* args[1] = {&x};
        int result = 123;
        reflect::detail::mfn_invoker_t<&ro_box::set, decltype(&ro_box::set)>::invoke(
            nullptr, args, &result, nullptr);
        t_check("成员空对象早退不崩溃", true);

        ro_box b;
        b.val = 9;
        int rget = 0;
        reflect::detail::mfn_invoker_t<&ro_box::get, decltype(&ro_box::get)>::invoke(
            &b, nullptr, &rget, nullptr);
        t_check("const 成员 invoke 仍正确", rget == 9);

        int a = 3;
        int c = 4;
        const void* sargs[2] = {&a, &c};
        int rs = 0;
        reflect::detail::sfn_invoker_t<&ro_box::smul, decltype(&ro_box::smul)>::invoke(
            nullptr, sargs, &rs, nullptr);
        t_check("静态方法空对象仍调用 rs==12", rs == 12);
    }

    t_section(4, "RO-06 自赋值守卫 (type_ops 兜底 + compare_view)");
    {
        ro_selfassign s{"hello", 7};
        reflect::detail::type_ops<ro_selfassign>::copy_assign(&s, &s);
        t_check("type_ops 兜底自赋值不损坏 name", s.name == "hello");
        t_check("type_ops 兜底自赋值不损坏 id", s.id == 7);

        ro_cmp o{"world", 3};
        reflect::get_compare<ro_cmp>().copy_assign(&o, &o);
        t_check("compare_view 自赋值不损坏 s", o.s == "world");
        t_check("compare_view 自赋值不损坏 x", o.x == 3);
    }

    t_section(5, "RO-07 空 key/name 守卫 (attribute_view)");
    {
        reflect::attribute_view av = reflect::get_attributes<ro_attr>();
        t_check("has_attr(idx,nullptr)==false", av.has_attr(static_cast<size_t>(0), nullptr) == false);
        t_check("has_attr(name,nullptr)==false", av.has_attr("x", nullptr) == false);
        t_check("has_attr(nullptr,key)==false", av.has_attr(nullptr, "k") == false);
        t_check("get_attr(idx,nullptr)==null", av.get_attr(static_cast<size_t>(0), nullptr) == nullptr);
        t_check("get_attr(name,nullptr)==null", av.get_attr("x", nullptr) == nullptr);
        t_check("get_attr(nullptr,key)==null", av.get_attr(nullptr, "k") == nullptr);
        t_check("get_attr_as(idx,nullptr)==null", av.get_attr_as<int>(static_cast<size_t>(0), nullptr) == nullptr);
        t_check("get_attr_as(name,nullptr)==null", av.get_attr_as<int>("x", nullptr) == nullptr);
        t_check("has_attr 有效key无属性==false", av.has_attr(static_cast<size_t>(0), "k") == false);
        size_t visited = 0;
        av.for_each_attr(static_cast<size_t>(0), [&visited](uint64_t, const void_any&) { ++visited; });
        t_check("for_each_attr 正常不崩溃", visited == 0);
    }

    t_section(6, "RO-09/RO-10 容器 push_back 指针重载 + get_as 类型守卫");
    {
        dense<int> d;
        reflect::container_view cv = reflect::as_container(&d, type_id::get_type_id<dense<int>>());
        t_check("容器视图有效", cv.valid());
        int v = 42;
        cv.push_back(&v);                 // int* -> 走 const void* 重载, 推入值 42
        t_check("RO-09 push_back(&v) 推入值42", d.size() == 1 && d[0] == 42);
        cv.push_back(7);                  // int -> 模板值语义
        t_check("RO-09 push_back(7) 值语义保留", d.size() == 2 && d[1] == 7);
        t_check("RO-10 get_as<double> 跨类型==null", cv.get_as<double>(0) == nullptr);
        const int* gi = cv.get_as<int>(0);
        t_check("RO-10 get_as<int> 同类型有效", gi != nullptr && *gi == 42);
    }

    t_section(7, "RO-12 逐元素指针算术 size_t 提升 (数组字段功能等价)");
    {
        reflect::type_meta m{};
        m.name = "ro12_manual";
        m.type_id = 999997;
        m.size = 16;
        m.align = 4;
        if (m.fields.ensure(1))
        {
            reflect::field_meta& fm = m.fields[0];
            fm.name = "data";
            fm.offset = 0;
            fm.type_id = type_id::get_type_id<int>();
            fm.trivially_copyable = true;
            fm.array_rank = 1;
            fm.total_elements = 4;
            fm.element_stride = static_cast<uint32_t>(sizeof(int));
            fm.extents[0] = 4;
            m.field_count = 1;
        }
        int a[4] = {1, 2, 3, 4};
        int b[4] = {1, 2, 3, 4};
        int c[4] = {0, 0, 0, 0};
        reflect::compare_view cv(&m);
        t_check("RO-12 数组 equal 相等", cv.equal(a, b));
        b[3] = 5;
        t_check("RO-12 数组 equal 不等", !cv.equal(a, b));
        cv.clone(a, c);
        t_check("RO-12 数组 clone 逐元素正确", c[0] == 1 && c[1] == 2 && c[2] == 3 && c[3] == 4);
        reflect::hash_view hv(&m);
        int e[4] = {1, 2, 3, 4};
        t_check("RO-12 数组 hash 相等一致", hv.hash(a) == hv.hash(e));
    }

    t_section(8, "RO-08 非平凡字段缺 ops -> destroy_fields abort (子进程)");
    {
#if defined(_WIN32)
        const long code = spawn_probe("ro08", 15000);
        t_check("RO-08 子进程 abort (退出码非0)", code != 0 && code != 999);
#else
        t_check("RO-08 子进程探针 (非Windows跳过)", true);
#endif
    }

    t_section(9, "RO-11 环状继承深度上限终止 (子进程)");
    {
#if defined(_WIN32)
        const long code = spawn_probe("ro11", 15000);
        t_check("RO-11 子进程正常终止 (退出码0)", code == 0);
#else
        t_check("RO-11 子进程探针 (非Windows跳过)", true);
#endif
    }

    t_section(10, "规范: register_type_ops 经 operating_message 上报");
    {
        const operating_message ok = reflect::detail::global_ops().register_type_ops<int>();
        t_check("register_type_ops 成功返回 ok", ok.ok());
        t_check("register_type_ops 返回类型可检查", ok.code() == 0);
    }

    t_section(11, "RO-01 圆括号计数探测: 探测可靠的编译器精确判定, 不可靠的编译器停用判定");
    {
        // MSVC 的圆括号聚合初始化不接受需要用户定义转换的聚合元素 (不符合 P0960), 计数少计, 判定停用
        constexpr bool supported = reflect::detail::paren_init_supported_v;
        t_check("paren_count 非聚合==0", reflect::detail::paren_field_count_v<int> == 0);
        t_check("paren_count 纯标量聚合 ro_agg3==3 (一次探测命中)", reflect::detail::paren_field_count_v<ro_agg3> == 3
                                                                  && reflect::detail::field_count_v<ro_agg3> == 3);
        t_check("paren_count ro_agg1==1", reflect::detail::paren_field_count_v<ro_agg1> == 1);
        t_check("paren_count ro_empty==0", reflect::detail::paren_field_count_v<ro_empty> == 0);
        t_check("paren_count ro_arr4==1 (花括号4/圆括号1)", reflect::detail::paren_field_count_v<ro_arr4> == 1
                                                           && reflect::detail::field_count_v<ro_arr4> == 4);
        t_check("paren_count ro_arrmid==1 (花括号5/圆括号1)", reflect::detail::paren_field_count_v<ro_arrmid> == 1
                                                             && reflect::detail::field_count_v<ro_arrmid> == 5);
        if constexpr (supported)
        {
            t_check("paren_count ro_nested==2 (聚合元素可转换)", reflect::detail::paren_field_count_v<ro_nested> == 2);
            t_check("paren_count ro_arrlast==2 (末位裸数组)", reflect::detail::paren_field_count_v<ro_arrlast> == 2);
            t_check("paren_count ro_arr_in_nested==2", reflect::detail::paren_field_count_v<ro_arr_in_nested> == 2);
        }
        else
        {
            t_check("探测不可靠: 判定停用, 不误报合法聚合", !reflect::detail::has_raw_array_member_v<ro_nested>
                                                          && !reflect::detail::has_raw_array_member_v<ro_agg3>
                                                          && !reflect::detail::has_raw_array_member_v<ro_derived_members_only>);
        }
        t_check("ro_arrlast 检出与否取决于探测可靠性", reflect::detail::has_raw_array_member_v<ro_arrlast> == supported
                                                      && reflect::detail::field_count_v<ro_arrlast> == 4);
        t_check("ro_arr_in_nested 成员聚合内裸数组不膨胀", !reflect::detail::has_raw_array_member_v<ro_arr_in_nested>
                                                          && reflect::detail::field_count_v<ro_arr_in_nested> == 2);
        ro_arr_in_nested nested_raw{};
        size_t cnt_nested = 0;
        reflect::detail::for_each_member(nested_raw, [&cnt_nested](auto&, size_t) { ++cnt_nested; });
        t_check("for_each_member ro_arr_in_nested 遍历2", cnt_nested == 2);
        t_check("非聚合不误报", !reflect::detail::has_raw_array_member_v<std::string>
                                  && !reflect::detail::has_bitfield_v<std::string>);
        ro_derived_members_only d{};
        size_t cnt = 0;
        reflect::detail::for_each_member(d, [&cnt](auto&, size_t) { ++cnt; });
        t_check("仅基类含成员的派生聚合可遍历1", cnt == 1 && !reflect::detail::has_bitfield_v<ro_derived_members_only>);
    }

    return t_end("ops_regression ");
}
