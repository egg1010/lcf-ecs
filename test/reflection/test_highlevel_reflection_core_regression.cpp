#include <limits>
// test_highlevel_reflection_core_regression.cpp - 核心层修复回归
// 崩溃类修复用子进程探针验证: 期望非致命兜底退出码0 (退出码 3 / 0xC0000409), 拒绝访问违例/栈溢出
#include "test_common.hpp"
#include "include/reflection/manager.hpp"

#include <array>
#include <cstring>
#include <new>
#include <optional>
#include <string>
#include <type_traits>

namespace {

// ==== 测试类型 ====
struct rc_point
{
    int x;
    int y;
};

struct rc_arr4
{
    int m[2][2][2][2];
};

struct rc_arr5
{
    int m[2][2][2][2][2];
};

struct rc_calc
{
    int base;
    int add(int a, int b) { return base + a + b; }
    int scale(int k) { return base * k; }
    void bump() { ++base; }
    static int s_static(int v) { return v * 2; }
};

struct rc_base
{
    int b;
};

struct rc_derived : rc_base
{
    int d;
};

struct rc_nc
{
    rc_nc(int v) : x(v) {}
    int x;
};

struct rc_ref
{
    int& r;
};

class rc_private_dtor
{
public:
    int x;
    static void* create(void* buf) noexcept
    {
        if (buf != nullptr)
        {
            return new (buf) rc_private_dtor();
        }
        return new rc_private_dtor();
    }
    static void destroy(void* p) noexcept
    {
        delete static_cast<rc_private_dtor*>(p);
    }
private:
    ~rc_private_dtor() {}
};

struct rc_self
{
    int x;
};

struct rc_inner
{
    int v;
};

struct rc_outer
{
    rc_inner inner;
};

struct rc_nt
{
    std::string v;
};

struct rc_holder
{
    rc_nt item;
};

struct rc_cyc_a
{
    int a;
};

struct rc_cyc_b
{
    int b;
};

struct rc_frozen
{
    int f;
};

struct rc_rename
{
    int r;
};

struct rc_ret
{
    int t;
};

struct rc_never
{
    int n;
};

struct rc_rereg
{
    int g;
};

struct rc_na
{
    int a;
};

struct rc_nb
{
    int b;
};

enum class rc_color
{
    red,
    green
};

// 256 个无名 int 参数 (无名避免 -Wunused-parameter)
#define RC_U16 int, int, int, int, int, int, int, int, int, int, int, int, int, int, int, int
#define RC_U16C RC_U16,

struct rc_big
{
    int m256(RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C
             RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16)
    {
        return 0;
    }
    static int s256(RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C
                    RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16C RC_U16)
    {
        return 0;
    }
};

void* rc_adjust(void* p) noexcept
{
    return p;
}

// ==== 子进程探针 ====
int run_probe(const char* name)
{
    if (std::strcmp(name, "fv_empty") == 0)
    {
        reflect::field_view fv;
        const reflect::field_meta& f = fv[0];
        (void)f;
        return 0;
    }
    if (std::strcmp(name, "fv_oob") == 0)
    {
        reflect::manager m;
        (void)m.add_type_as<rc_point>("rc_point");
        (void)m.add_field<rc_point>("x", &rc_point::x);
        reflect::field_view fv(m.get<rc_point>().meta());
        const reflect::field_meta& f = fv[5];
        (void)f;
        return 0;
    }
    if (std::strcmp(name, "mv_empty") == 0)
    {
        reflect::method_view mv;
        const reflect::method_meta& mm = mv[0];
        (void)mm;
        return 0;
    }
    if (std::strcmp(name, "invoke_null_obj") == 0)
    {
        reflect::manager m;
        (void)m.add_type_as<rc_calc>("rc_calc");
        (void)m.add_method<&rc_calc::add>("add");
        reflect::query_view q = m.get<rc_calc>();
        (void)q.invoke<int>(nullptr, "add", 1, 2);
        return 0;
    }
    if (std::strcmp(name, "path_cycle") == 0)
    {
        reflect::manager m;
        (void)m.add_type_as<rc_self>("rc_self");
        const int tid = m.get<rc_self>().type_id_value();
        (void)m.add_field_raw<rc_self>("self", 0, tid, static_cast<uint32_t>(sizeof(rc_self)), true);
        rc_self obj{};
        std::string path;
        for (int i = 0; i < 300000; ++i)
        {
            path += "self.";
        }
        path += "self";
        void* p = m.get<rc_self>().get_by_path(&obj, path.c_str());
        return p == nullptr ? 0 : 1;
    }
    if (std::strcmp(name, "enum_null_value") == 0)
    {
        reflect::storage s;
        s.register_enum<rc_color>("rc_color", {{rc_color::red, nullptr}});
        return 0;
    }
    if (std::strcmp(name, "name_conflict") == 0)
    {
        reflect::storage s;
        s.register_type_only<rc_na>("same");
        s.register_type_only<rc_nb>("same");
        return 0;
    }
    if (std::strcmp(name, "retired_append") == 0)
    {
        reflect::manager m;
        (void)m.add_type_as<rc_base>("rc_base");
        (void)m.add_type_as<rc_derived>("rc_derived");
        (void)m.retire_type<rc_derived>();
        m.store().register_base<rc_derived, rc_base>();
        return 0;
    }
    return 90;
}

#if defined(_WIN32)
// 子进程崩溃探针仅 Windows (CreateProcessW); 其余平台跳过, 与本套件其它测试一致
struct probe_result
{
    DWORD code;
    bool timed_out;
    bool launched;
};

probe_result launch_probe(const wchar_t* exe, const char* name)
{
    std::wstring wname;
    for (size_t i = 0; name[i] != '\0'; ++i)
    {
        wname += static_cast<wchar_t>(static_cast<unsigned char>(name[i]));
    }
    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --probe " + wname;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                                   0, nullptr, nullptr, &si, &pi);
    if (!ok)
    {
        return probe_result{0xFFFFFFFFu, false, false};
    }
    const DWORD w = WaitForSingleObject(pi.hProcess, 20000);
    probe_result r{0, false, true};
    if (w == WAIT_TIMEOUT)
    {
        TerminateProcess(pi.hProcess, 99u);
        WaitForSingleObject(pi.hProcess, 5000);
        r.timed_out = true;
    }
    GetExitCodeProcess(pi.hProcess, &r.code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return r;
}

#endif

} // namespace

int main(int argc, char** argv)
{
    if (argc >= 3 && std::strcmp(argv[1], "--probe") == 0)
    {
        return run_probe(argv[2]);
    }

    t_begin("反射核心层修复回归");

#if defined(_WIN32)
    wchar_t exe[MAX_PATH]{};
    const DWORD exe_len = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const bool have_exe = (exe_len != 0 && exe_len < MAX_PATH);
#endif

    // ==== [1] 任意维数组守卫 (rank 1..N 正式数组路径) ====
    t_section(1, "任意维数组注册与 rank 元数据守卫");
    static_assert(reflect::detail::array_field_type<int[2][2][2][2]>);
    static_assert(reflect::detail::array_field_type<int[2][2][2][2][2]>);
    {
        reflect::manager m;
        t_check("rank4 注册", m.add_type_as<rc_arr4>("rc_arr4").ok());
        t_check("rank4 字段注册", m.add_field<rc_arr4>("m", &rc_arr4::m).ok());
        reflect::query_view q = m.get<rc_arr4>();
        t_check("rank4 is_array", q.is_array(0));
        t_check_eq("rank4 rank", size_t(q.array_rank(0)), size_t(4));
        t_check_eq("rank4 total", q.array_total_elements(0), size_t(16));
        reflect::manager m5;
        t_check("rank5 注册", m5.add_type_as<rc_arr5>("rc_arr5").ok());
        t_check("rank5 按任意维数组注册", m5.add_field<rc_arr5>("m", &rc_arr5::m).ok());
        reflect::query_view q5 = m5.get<rc_arr5>();
        t_check("rank5 is_array 且参数精确", q5.is_array(0) && q5.array_rank(0) == 5
                && q5.array_total_elements(0) == 32 && q5.array_extent(0, 4) == 2);
        t_check("rank5 字段存在", q5.field_by_name("m") != nullptr);
    }

    // ==== [2] 数组查询越界守卫 ====
    t_section(2, "数组查询 i>=field_count 守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_arr4>("rc_arr4");
        (void)m.add_field<rc_arr4>("m", &rc_arr4::m);
        reflect::query_view q = m.get<rc_arr4>();
        t_check("is_array(100000)=false", !q.is_array(100000));
        t_check_eq("array_rank(100000)=0", size_t(q.array_rank(100000)), size_t(0));
        t_check_eq("array_total_elements(100000)=0", q.array_total_elements(100000), uint32_t(0));
        t_check_eq("array_element_stride(100000)=0", q.array_element_stride(100000), uint32_t(0));
        t_check_eq("array_extent(100000,0)=0", q.array_extent(100000, 0), uint32_t(0));
        t_check_eq("array_extent(0,4)=0", q.array_extent(0, 4), uint32_t(0));
        t_check_eq("合法 extent(0,0)=2", q.array_extent(0, 0), uint32_t(2));
    }

    // ==== [3] by_name/路径空对象守卫 ====
    t_section(3, "空对象守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_arr4>("rc_arr4");
        (void)m.add_field<rc_arr4>("m", &rc_arr4::m);
        reflect::query_view q = m.get<rc_arr4>();
        void* null_obj = nullptr;
        t_check("get_ptr(null)=nullptr", q.get_ptr(null_obj, "m") == nullptr);
        t_check("array_element_ptr_by_name(null)=nullptr",
                q.array_element_ptr_by_name(null_obj, "m", 0) == nullptr);
        size_t count = 0;
        q.for_each_array_element(null_obj, 0, [&](void*, uint32_t, int) { ++count; });
        t_check_eq("for_each(null) 零回调", count, size_t(0));
        t_check("get_by_path(null)=nullptr", q.get_by_path(null_obj, "m") == nullptr);
        rc_arr4 obj{};
        t_check("合法 get_ptr 非空", q.get_ptr(&obj, "m") != nullptr);
    }

    // ==== [4] 空名字守卫 ====
    t_section(4, "空名字守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_calc>("rc_calc");
        (void)m.add_field<rc_calc>("base", &rc_calc::base);
        (void)m.add_method<&rc_calc::add>("add");
        reflect::query_view q = m.get<rc_calc>();
        t_check("field_by_name(null)=nullptr", q.field_by_name(nullptr) == nullptr);
        t_check("method_by_name(null)=nullptr", q.method_by_name(nullptr) == nullptr);
        t_check("find_overload(null)=nullptr", q.find_overload(nullptr, nullptr, 0) == nullptr);
        rc_calc obj{1};
        int out = 0;
        operating_message e1 = m.invoke<int>(out, obj, nullptr, 1, 2);
        t_check("invoke 空名 invalid_name", !e1 && e1.is_code(om_err_reflect_invalid_name));
        operating_message e2 = m.invoke_void(obj, nullptr);
        t_check("invoke_void 空名 invalid_name", !e2 && e2.is_code(om_err_reflect_invalid_name));
        auto v = m.try_invoke<int>(obj, nullptr, 1, 2);
        t_check("try_invoke 空名空结果", !v.has_value());
    }

    // ==== [5] field_view/method_view operator[] 守卫 (探针) ====
    t_check("fv_empty 进程内非致命", run_probe("fv_empty") == 0);
    t_check("fv_oob 进程内非致命", run_probe("fv_oob") == 0);
    t_check("mv_empty 进程内非致命", run_probe("mv_empty") == 0);
    t_section(5, "视图 operator[] 非致命兜底 (进程内 + 子进程)");
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r1 = launch_probe(exe, "fv_empty");
        t_check("fv_empty 非致命兜底退出码0", r1.launched && !r1.timed_out && (r1.code == 0));
        probe_result r2 = launch_probe(exe, "fv_oob");
        t_check("fv_oob 非致命兜底退出码0", r2.launched && !r2.timed_out && (r2.code == 0));
        probe_result r3 = launch_probe(exe, "mv_empty");
        t_check("mv_empty 非致命兜底退出码0", r3.launched && !r3.timed_out && (r3.code == 0));
    }
    else
    {
        t_check("取得自身 exe 路径", false);
    }
#endif
    {
        reflect::manager m;
        (void)m.add_type_as<rc_point>("rc_point");
        (void)m.add_field<rc_point>("x", &rc_point::x);
        reflect::field_view fv = m.get_fields<rc_point>();
        t_check_eq("合法 fv[0].offset", fv[0].offset, uint32_t(0));
        t_check_eq("fv.size", fv.size(), size_t(1));
    }

    // ==== [6] 枚举值名空守卫 ====
    t_section(6, "枚举值名空守卫");
    {
        reflect::manager m;
        operating_message e = m.add_enum<rc_color>("rc_color", {{rc_color::red, nullptr}});
        t_check("manager 空值名 invalid_name", !e && e.is_code(om_err_reflect_invalid_name));
        t_check("空值名未注册", m.store().find_enum<rc_color>() == nullptr);
        t_check("合法枚举注册", m.add_enum<rc_color>("rc_color",
                {{rc_color::red, "red"}, {rc_color::green, "green"}}).ok());
        t_check("枚举已注册", m.store().find_enum<rc_color>() != nullptr);
    }
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r = launch_probe(exe, "enum_null_value");
        t_check("storage 空值名非致命兜底退出码0 (子进程)", r.launched && !r.timed_out && (r.code == 0));
    }
#endif

    t_check("enum_null_value 进程内非致命", run_probe("enum_null_value") == 0);
    // ==== [7] 偏移截断守卫 ====
    t_section(7, "uint32 偏移截断守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_point>("rc_point");
        (void)m.add_field<rc_point>("x", &rc_point::x);
        (void)m.add_field<rc_point>("y", &rc_point::y);
        const int tid_int = type_id::get_type_id<int>();
        const size_t fcount0 = m.get<rc_point>().field_count();
        operating_message e1 = m.add_field_raw<rc_point>("bad_max", std::numeric_limits<size_t>::max(), tid_int, 4u, true);
        t_check("raw 超 PTRDIFF_MAX 偏移拒绝", !e1 && e1.is_code(om_err_invalid_argument));
        t_check_eq("拒绝后字段数不变", m.get<rc_point>().field_count(), fcount0);
        operating_message e2 = m.add_field_raw<rc_point>("big_off", 0x100000000ull, tid_int, 4u, true);
        t_check("raw UINT32_MAX+1 64 位宽偏移允许且原样保留", e2.ok() && m.get<rc_point>().field_by_name("big_off")->offset == static_cast<ptrdiff_t>(0x100000000ull));
        t_check("offset 大于 uint32 宽度不截断", m.get<rc_point>().field_by_name("big_off") != nullptr
                && m.get<rc_point>().field_by_name("big_off")->offset == static_cast<ptrdiff_t>(4294967300ull) - static_cast<ptrdiff_t>(4));
        operating_message e3 = m.add_field_raw<rc_point>("extra", sizeof(rc_point) + 8, tid_int, 4u, true);
        t_check("超 sizeof 手填偏移仍允许(设计)", e3.ok());
        operating_message e4 = m.store().rebind_field_at<rc_point, int>("x", 4294967300ull);
        t_check("rebind 64 位宽偏移允许", e4.ok() && m.get<rc_point>().field_by_name("x")->offset == static_cast<ptrdiff_t>(4294967300ull));
        (void)m.store().rebind_field_at<rc_point, int>("x", 0);
    }

    // ==== [8] retired 槽位追加守卫 ====
    t_section(8, "retired 槽位拒绝追加");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_base>("rc_base");
        (void)m.add_type_as<rc_derived>("rc_derived");
        (void)m.retire_type<rc_derived>();
        operating_message e = m.add_field<rc_derived>("d", &rc_derived::d);
        t_check("retired 后 add_field type_not_found",
                !e && e.is_code(om_err_reflect_type_not_found));
    }
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r = launch_probe(exe, "retired_append");
        t_check("storage retired register_base 非致命兜底退出码0 (子进程)",
                r.launched && !r.timed_out && (r.code == 0));
    }
#endif

    t_check("retired_append 进程内非致命", run_probe("retired_append") == 0);
    // ==== [9] purge_type frozen 守卫 ====
    t_section(9, "purge_type frozen 拒绝");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_frozen>("rc_frozen");
        (void)m.retire_type<rc_frozen>();
        m.freeze();
        operating_message e = m.purge_type<rc_frozen>();
        t_check("frozen purge 拒绝", !e && e.is_code(om_err_reflect_frozen));
        m.unfreeze();
        t_check("unfreeze purge 成功", m.purge_type<rc_frozen>().ok());
        t_check("purge 后不可见", !m.has<rc_frozen>());
    }

    // ==== [10] rename_type def 反查 ====
    t_section(10, "rename_type 补 bind_def_name");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_rename>("rc_old_name");
        const int tid = type_id::get_type_id<rc_rename>();
        t_check("rename 成功", m.rename_type<rc_rename>("rc_new_name").ok());
        t_check_eq("新名 def 反查命中", type_id::get_def_type_id("rc_new_name"), tid);
        t_check("新名 find 命中", m.find("rc_new_name").valid());
        t_check("旧名 find 失效", !m.find("rc_old_name").valid());
    }

    // ==== [11] 非默认构造类型注册 ====
    t_section(11, "非默认构造/引用聚合优雅跳过");
    {
        reflect::manager m;
        t_check("非默认构造 add_type_as", m.add_type_as<rc_nc>("rc_nc").ok());
        t_check("非默认构造 add_aggregate_type", m.add_aggregate_type<rc_nc>().ok());
        t_check("引用聚合 add_aggregate_type", m.add_aggregate_type<rc_ref>().ok());
        t_check_eq("引用聚合跳过遍历 field_count=0", m.get<rc_ref>().field_count(), size_t(0));
        t_check("普通聚合仍遍历", m.add_aggregate_type<rc_point>().ok());
        t_check_eq("普通聚合 field_count=2", m.get<rc_point>().field_count(), size_t(2));
    }

    // ==== [12] 私有析构注册 ====
    t_section(12, "私有析构可注册 + 工厂路径");
    {
        reflect::manager m;
        t_check("私有析构 add_type_as", m.add_type_as<rc_private_dtor>("rc_private_dtor").ok());
        const reflect::type_meta* meta = m.store().get_type(type_id::get_type_id<rc_private_dtor>());
        t_check("destruct_ 置空(不可访问)", meta != nullptr && meta->destruct_ == nullptr);
        t_check("free_heap_ 置空(不可访问)", meta != nullptr && meta->free_heap_ == nullptr);
        t_check("私有析构字段注册", m.add_field<rc_private_dtor>("x", &rc_private_dtor::x).ok());
        rc_private_dtor* obj = static_cast<rc_private_dtor*>(rc_private_dtor::create(nullptr));
        obj->x = 7;
        int* px = static_cast<int*>(m.get<rc_private_dtor>().get_ptr(obj, "x"));
        t_check("字段可读", px != nullptr && *px == 7);
        t_check("类内工厂 set_construct_destruct",
                m.set_construct_destruct<rc_private_dtor>(&rc_private_dtor::create,
                                                          &rc_private_dtor::destroy).ok());
        t_check("工厂后 free_heap_ 非空", meta->free_heap_ != nullptr);
        rc_private_dtor::destroy(obj);
    }

    // ==== [13] ub_access 尺寸守卫 ====
    t_section(13, "ub_access 行为不变 (MinGW 8B 安全)");
    {
        rc_point p{3, 4};
        int& rx = reflect::detail::ub_access<rc_point, int>(p, offsetof(rc_point, x));
        rx = 9;
        t_check_eq("ub_access 写穿字段", p.x, 9);
        int& ry = reflect::detail::ub_access<rc_point, int>(p, offsetof(rc_point, y));
        t_check_eq("ub_access 读字段", ry, 4);
    }

    // ==== [14] 无上限参数注册 (256 参数完整注册) ====
    t_section(14, "arg_count 无 255 上限");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_big>("rc_big");
        operating_message e1 = m.add_method<&rc_big::m256>("m256");
        t_check("256 参成员方法注册成功", e1.ok());
        operating_message e2 = m.add_static_method<rc_big, &rc_big::s256>("s256");
        t_check("256 参静态方法注册成功", e2.ok());
        t_check_eq("无截断方法数=2", m.get<rc_big>().method_count(), size_t(2));
        const reflect::method_meta* mm = m.get<rc_big>().method_by_name("m256");
        t_check("256 参 arg_count 记录为 256", mm != nullptr && mm->arg_count == 256u && mm->arg_type_ids != nullptr);
        (void)m.add_type_as<rc_calc>("rc_calc");
        t_check("正常方法仍可注册", m.add_method<&rc_calc::add>("add").ok());
    }

    // ==== [15] get_by_path 深度守卫 ====
    t_section(15, "路径环/深度守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_inner>("rc_inner");
        (void)m.add_type_as<rc_outer>("rc_outer");
        (void)m.add_field<rc_inner>("v", &rc_inner::v);
        (void)m.add_field<rc_outer>("inner", &rc_outer::inner);
        rc_outer o{};
        o.inner.v = 5;
        void* p = m.get<rc_outer>().get_by_path(&o, "inner.v");
        t_check("浅路径命中", p == &o.inner.v);
        (void)m.add_type_as<rc_self>("rc_self");
        const int tid = m.get<rc_self>().type_id_value();
        (void)m.add_field_raw<rc_self>("self", 0, tid, static_cast<uint32_t>(sizeof(rc_self)), true);
        rc_self s{};
        std::string path;
        for (int i = 0; i < 300; ++i)
        {
            path += "self.";
        }
        path += "self";
        t_check("300 层环路径截断 nullptr", m.get<rc_self>().get_by_path(&s, path.c_str()) == nullptr);
    }
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r = launch_probe(exe, "path_cycle");
        t_check("300001 层环路径无栈溢出 (子进程 exit 0)",
                r.launched && !r.timed_out && r.code == 0u);
    }
#endif

    // ==== [16] 方法/基类查重 ====
    t_section(16, "方法/基类查重 (保留同名重载)");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_calc>("rc_calc");
        (void)m.add_field<rc_calc>("base", &rc_calc::base);
        t_check("方法首次注册", m.add_method<&rc_calc::add>("add").ok());
        operating_message e1 = m.add_method<&rc_calc::add>("add");
        t_check("同函数重复 duplicate", !e1 && e1.is_code(om_err_reflect_duplicate));
        t_check_eq("重复后方法数=1", m.get<rc_calc>().method_count(), size_t(1));
        t_check("同名不同重载保留", m.add_method<&rc_calc::scale>("add").ok());
        t_check_eq("重载后方法数=2", m.get<rc_calc>().method_count(), size_t(2));
        t_check("指针方法首次注册", m.add_method("bump", &rc_calc::bump).ok());
        operating_message e2 = m.add_method("bump", &rc_calc::bump);
        t_check("指针方法重复 duplicate", !e2 && e2.is_code(om_err_reflect_duplicate));
        (void)m.add_type_as<rc_base>("rc_base");
        (void)m.add_type_as<rc_derived>("rc_derived");
        t_check("基类首次注册", m.add_base<rc_derived, rc_base>().ok());
        operating_message e3 = m.add_base<rc_derived, rc_base>();
        t_check("基类重复 duplicate", !e3 && e3.is_code(om_err_reflect_duplicate));
        operating_message e4 = m.add_base_with_offset<rc_derived, rc_base>(0);
        t_check("offset 基类重复 duplicate", !e4 && e4.is_code(om_err_reflect_duplicate));
    }

    // ==== [17] 私有标志 (设计保留) ====
    t_section(17, "显式注册私有标志设计保留");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_point>("rc_point");
        (void)m.add_field<rc_point>("x", &rc_point::x);
        const reflect::field_meta* f = m.get<rc_point>().field_by_name("x");
        t_check("显式注册字段 is_private 保持原设计", f != nullptr && f->is_private());
        t_check("set_field_flags 可清除", m.set_field_flags<rc_point>("x", 0).ok());
        t_check("清除后 is_private=false", !m.get<rc_point>().field_by_name("x")->is_private());
    }

    // ==== [18] 名字冲突上报 ====
    t_section(18, "名字冲突不静默");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_na>("shared_name");
        operating_message e = m.add_type_as<rc_nb>("shared_name");
        t_check("manager 同名异型 duplicate", !e && e.is_code(om_err_reflect_duplicate));
    }
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r = launch_probe(exe, "name_conflict");
        t_check("name_conflict 进程内非致命", run_probe("name_conflict") == 0);
        t_check("storage 名字冲突非致命兜底退出码0 (子进程)",
                r.launched && !r.timed_out && (r.code == 0));
    }
#endif

    // ==== [19] 重复 retire 语义 ====
    t_section(19, "重复 retire 报 busy");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_ret>("rc_ret");
        t_check("首次 retire 成功", m.retire_type<rc_ret>().ok());
        operating_message e = m.retire_type<rc_ret>();
        t_check("二次 retire busy", !e && e.is_code(om_err_reflect_busy));
        operating_message e2 = m.retire_type<rc_never>();
        t_check("未注册 retire type_not_found", !e2 && e2.is_code(om_err_reflect_type_not_found));
    }

    // ==== [20] retired 重注册错误码 ====
    t_section(20, "retired 重注册报 busy 非 OOM");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_rereg>("rc_rereg");
        (void)m.retire_type<rc_rereg>();
        operating_message e1 = m.add_type_as<rc_rereg>("rc_rereg");
        t_check("retired 重注册 busy", !e1 && e1.is_code(om_err_reflect_busy));
        t_check("非 OOM 误报", !e1.is_code(om_err_out_of_memory));
        operating_message e2 = m.add_aggregate_type<rc_rereg>();
        t_check("aggregate retired 重注册 busy", !e2 && e2.is_code(om_err_reflect_busy));
        t_check("purge 成功", m.purge_type<rc_rereg>().ok());
        t_check("purge 后可重注册", m.add_type_as<rc_rereg>("rc_rereg").ok());
    }

    // ==== [21] invoke 空对象 ====
    t_section(21, "非静态方法空对象守卫");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_calc>("rc_calc");
        (void)m.add_method<&rc_calc::add>("add");
        (void)m.add_method<&rc_calc::bump>("bump");
        (void)m.add_static_method<rc_calc, &rc_calc::s_static>("s_static");
        reflect::query_view q = m.get<rc_calc>();
        auto v = q.try_invoke<int>(nullptr, "add", 1, 2);
        t_check("try_invoke 空对象非静态空结果", !v.has_value());
        t_check("try_invoke void 空对象非静态 false", !q.try_invoke(nullptr, "bump"));
        auto sv = q.try_invoke<int>(nullptr, "s_static", 21);
        t_check("静态方法允许空对象", sv.has_value() && *sv == 42);
    }
#if defined(_WIN32)
    if (have_exe)
    {
        probe_result r = launch_probe(exe, "invoke_null_obj");
        t_check("invoke_null_obj 进程内非致命", run_probe("invoke_null_obj") == 0);
        t_check("invoke 空对象非静态非致命兜底退出码0 (子进程)",
                r.launched && !r.timed_out && (r.code == 0));
    }
#endif

    // ==== [22] rebind 补字段 ops ====
    t_section(22, "rebind_field_at 补 ensure_field_ops");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_holder>("rc_holder");
        const int tid_nt = type_id::get_type_id<rc_nt>();
        t_check("raw 注册非平凡字段", m.add_field_raw<rc_holder>("item",
                reflect::detail::offset_of(&rc_holder::item),
                tid_nt, static_cast<uint32_t>(sizeof(rc_nt)), false).ok());
        t_check("raw 注册不产生 ops", reflect::detail::global_ops().get(tid_nt) == nullptr);
        t_check("rebind 成功", m.store().rebind_field_at<rc_holder, rc_nt>(
                "item", reflect::detail::offset_of(&rc_holder::item)).ok());
        t_check("rebind 后 ops 存在", reflect::detail::global_ops().get(tid_nt) != nullptr);
    }

    // ==== [23] 基类环检测 ====
    t_section(23, "基类环/自环拒绝");
    {
        reflect::manager m;
        (void)m.add_type_as<rc_cyc_a>("rc_cyc_a");
        (void)m.add_type_as<rc_cyc_b>("rc_cyc_b");
        t_check("单向基类注册", m.add_base_with_offset<rc_cyc_a, rc_cyc_b>(0).ok());
        operating_message e1 = m.add_base_with_offset<rc_cyc_b, rc_cyc_a>(0);
        t_check("反向环 invalid_argument", !e1 && e1.is_code(om_err_invalid_argument));
        operating_message e2 = m.add_base_with_offset<rc_cyc_a, rc_cyc_a>(0);
        t_check("自环 invalid_argument", !e2 && e2.is_code(om_err_invalid_argument));
        operating_message e3 = m.add_base_with_adjuster<rc_cyc_b, rc_cyc_a>(&rc_adjust);
        t_check("adjuster 环 invalid_argument", !e3 && e3.is_code(om_err_invalid_argument));
    }

    return t_end("核心层修复回归");
}