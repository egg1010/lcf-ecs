// test_module_utf8pp_oom.cpp - utf8pp OOM 统一漏斗回归 (fix3-oom-utf8)
// 双模式:
//   主模式: 派生自身子进程, 捕获 stdout+stderr, 断言退出码 + 诊断/钩子标记
//   子模式: --case <名> 单独执行一个 OOM 注入场景
// 注入原理: 巨量请求走 list_memory_pool::allocate_new_big 的溢出守卫
//   (bytes > SIZE_MAX-15 静默返回 nullptr, 不触池内钩子/不 abort), 从而确定性
//   触达 utf8pp 自身的分配失败检查 → memory::handle_oom 漏斗。
// 断言政策 (与 fix3-oom-core 协调定稿):
//   注册钩子: utf8pp 站点触发钩子 (标记 "[HOOK] utf8pp::<站点>"), 诊断含
//             字面 "out_of_memory" 与站点名, 进程仍致命终止 (钩子仅通知)。
//   无钩子/注销钩子: utf8pp 站点仍致命终止, 诊断含站点名 + out_of_memory, 无钩子标记。
//   正常路径: 所有被改站点成功执行, 钩子绝不触发, 退出码 0。
// 退出码: MinGW abort() → 0xC0000409 (fastfail), 兼容 CRT 退出码 3。
#include "test_common.hpp"
#include "include/part/utf8pp/utf8pp.hpp"
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#endif

// ========== 子进程用例基础设施 ==========

static int g_case_failures = 0;

static void case_check_impl(bool ok, int line, const char* expr)
{
    if (!ok)
    {
        ++g_case_failures;
        std::fprintf(stderr, "case fail @%d: %s\n", line, expr);
    }
}

#define CASE_CHECK(cond) case_check_impl((cond), __LINE__, #cond)

static int case_done()
{
    return g_case_failures == 0 ? 0 : 10;
}

// OOM 通知钩子: 打印标记到 stderr (父进程捕获后断言)
static void oom_marker_hook(size_t bytes, const char* name) noexcept
{
    std::fprintf(stderr, "[HOOK] %s %zu\n", name ? name : "?", bytes);
    std::fflush(stderr);
}

// ---- 确定性巨量请求常量 (走溢出守卫, 见文件头注释) ----
// init_from_utf8: utf8pp_alloc(byte_len+1) = SIZE_MAX-7 > SIZE_MAX-15
static constexpr size_t k_init_len = SIZE_MAX - 8;
// grow_byte_capacity: calc_byte_growth(req)=req+req/2=SIZE_MAX-3, alloc(cap+1)=SIZE_MAX-2
static constexpr size_t k_reserve_req = 12297829382473034408ULL;
// grow_cp_capacity: calc_cp_growth(req)=req+req/2=SIZE_MAX/4, alloc(cap*4)=SIZE_MAX-3
static constexpr size_t k_reserve_cp_req = 3074457345618258602ULL;

// ---- 用例: init_from_utf8 漏斗 (注册钩子) ----
static int case_init_hook()
{
    memory::set_oom_hook(oom_marker_hook);
    (void)utf8pp("x", k_init_len);   // 分配失败 → handle_oom → 钩子 → abort
    return 0;                        // 不可达
}

// ---- 用例: init_from_utf8 漏斗 (无钩子) ----
static int case_init_nohook()
{
    (void)utf8pp("x", k_init_len);
    return 0;
}

// ---- 用例: grow_byte_capacity 漏斗 (注册钩子) ----
static int case_reserve_hook()
{
    memory::set_oom_hook(oom_marker_hook);
    utf8pp s;
    s.reserve(k_reserve_req);
    return 0;
}

// ---- 用例: grow_byte_capacity 漏斗 (无钩子) ----
static int case_reserve_nohook()
{
    utf8pp s;
    s.reserve(k_reserve_req);
    return 0;
}

// ---- 用例: grow_cp_capacity 漏斗 (注册钩子) ----
static int case_reserve_cp_hook()
{
    memory::set_oom_hook(oom_marker_hook);
    utf8pp s;
    s.reserve_cp(k_reserve_cp_req);
    return 0;
}

// ---- 用例: grow_cp_capacity 漏斗 (无钩子) ----
static int case_reserve_cp_nohook()
{
    utf8pp s;
    s.reserve_cp(k_reserve_cp_req);
    return 0;
}

// ---- 用例: 注销钩子后仍致命终止 ----
static int case_hook_unregister()
{
    memory::set_oom_hook(oom_marker_hook);
    memory::set_oom_hook(nullptr);   // 注销
    (void)utf8pp("x", k_init_len);
    return 0;
}

// ---- 用例: 正常路径全绿, 钩子不触发 ----
// 覆盖全部被改站点的成功路径 (堆分配, >SSO_CAPACITY=103)
static int case_normal()
{
    memory::set_oom_hook(oom_marker_hook);

    // init_from_utf8 堆路径
    utf8pp a(std::string(200, 'a'));
    CASE_CHECK(a.byte_size() == 200);

    // substr 堆路径 + 触发 a 构建 cp_offsets_ (state 2)
    utf8pp c = a.substr(0, 150);
    CASE_CHECK(c.byte_size() == 150);

    // copy_ctor 堆路径 + copy_ctor_cp_offsets (a 已 state 2)
    utf8pp d(a);
    CASE_CHECK(d.byte_size() == 200);

    // grow_byte_capacity / grow_cp_capacity 成功路径
    a.reserve(500);
    a.reserve_cp(500);
    CASE_CHECK(a.capacity() >= 500);

    // replace_all(const utf8pp&, const utf8pp&) 增长路径
    a.replace_all(utf8pp("a"), utf8pp("bb"));
    CASE_CHECK(a.byte_size() == 400);

    // replace_all(char32_t, char32_t) 变宽路径 (1→2 字节)
    utf8pp e(std::string(150, 'x'));
    e.replace_all(U'x', U'\u00E9');
    CASE_CHECK(e.byte_size() == 300);

    // case_transform_inplace 重建路径 (U+0131 2字节 → U+0049 1字节, 宽度变化)
    std::string f_str;
    for (int i = 0; i < 100; ++i) f_str += "\xC4\xB1";
    utf8pp f(f_str);
    f.to_upper();
    CASE_CHECK(f.byte_size() == 100);

    // shrink_to_fit + shrink_to_fit_cp 堆缩减路径
    utf8pp b(std::string(200, 'x'));
    (void)b.substr(0, 10);          // 构建 cp_offsets_ (state 2)
    b.reserve(1000);
    b.reserve_cp(1000);
    b.shrink_to_fit();
    CASE_CHECK(b.byte_size() == 200);

    // build_cp_cache (迭代触发预解码缓存)
    size_t n = 0;
    for (char32_t cp : d) { (void)cp; ++n; }
    CASE_CHECK(n == d.size());

    memory::set_oom_hook(nullptr);
    return case_done();
}

// ========== 子进程派生 + 输出捕获 (父进程侧) ==========

#ifdef _WIN32
struct child_result
{
    DWORD code;
    bool timed_out;
};

// 临时输出目录: %TEMP%\fix3-oom-utf8\ (创建一次)
static std::string oom_temp_dir()
{
    char base[MAX_PATH];
    DWORD n = GetTempPathA(static_cast<DWORD>(sizeof(base)), base);
    std::string dir(base, (n > 0 && n < sizeof(base)) ? n : 0);
    dir += "fix3-oom-utf8";
    CreateDirectoryA(dir.c_str(), nullptr);   // 已存在则失败, 无妨
    return dir;
}

static std::string read_file(const char* path)
{
    std::string out;
    std::FILE* fp = std::fopen(path, "rb");
    if (!fp) return out;
    char buf[4096];
    size_t got;
    while ((got = std::fread(buf, 1, sizeof(buf), fp)) > 0)
    {
        out.append(buf, got);
    }
    std::fclose(fp);
    return out;
}

// 派生自身执行 --case <名>, stdout+stderr 重定向到临时文件, 限时等待
static child_result run_child_capture(const char* case_name, DWORD timeout_ms, std::string& output)
{
    child_result r;
    r.code = 0xFFFFFFFFu;
    r.timed_out = false;
    output.clear();

    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, exe, static_cast<DWORD>(sizeof(exe)));
    if (n == 0 || n >= sizeof(exe)) return r;

    char cmd[MAX_PATH + 128];
    std::snprintf(cmd, sizeof(cmd), "\"%s\" --case %s", exe, case_name);

    std::string out_path = oom_temp_dir() + "\\out_" + case_name + ".txt";

    SECURITY_ATTRIBUTES sa;
    sa.nLength = static_cast<DWORD>(sizeof(sa));
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle = TRUE;
    HANDLE hFile = CreateFileA(out_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
        &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return r;

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    std::memset(&si, 0, sizeof(si));
    std::memset(&pi, 0, sizeof(pi));
    si.cb = static_cast<DWORD>(sizeof(si));
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hFile;
    si.hStdError = hFile;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi))
    {
        CloseHandle(hFile);
        return r;
    }
    CloseHandle(hFile);   // 父进程关闭自身副本, 子进程持有继承副本

    DWORD wait = WaitForSingleObject(pi.hProcess, timeout_ms);
    if (wait == WAIT_TIMEOUT)
    {
        TerminateProcess(pi.hProcess, 0xDEADu);
        WaitForSingleObject(pi.hProcess, 2000);
        r.timed_out = true;
    }
    GetExitCodeProcess(pi.hProcess, &r.code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    output = read_file(out_path.c_str());
    return r;
}

static bool is_abort_code(DWORD code)
{
    return code == 0xC0000409u || code == 3u;
}

static bool contains(const std::string& hay, const char* needle)
{
    return hay.find(needle) != std::string::npos;
}
#endif

// ========== 主测试 ==========

int main(int argc, char** argv)
{
    // 子进程模式
    if (argc >= 3 && std::strcmp(argv[1], "--case") == 0)
    {
        const char* name = argv[2];
        if (std::strcmp(name, "init_hook") == 0) { return case_init_hook(); }
        if (std::strcmp(name, "init_nohook") == 0) { return case_init_nohook(); }
        if (std::strcmp(name, "reserve_hook") == 0) { return case_reserve_hook(); }
        if (std::strcmp(name, "reserve_nohook") == 0) { return case_reserve_nohook(); }
        if (std::strcmp(name, "reserve_cp_hook") == 0) { return case_reserve_cp_hook(); }
        if (std::strcmp(name, "reserve_cp_nohook") == 0) { return case_reserve_cp_nohook(); }
        if (std::strcmp(name, "hook_unregister") == 0) { return case_hook_unregister(); }
        if (std::strcmp(name, "normal") == 0) { return case_normal(); }
        return 20;
    }

#ifndef _WIN32
    // 非 Windows: 子进程捕获基础设施不可用, 仅跑正常路径子用例
    t_begin("test_module_utf8pp_oom — utf8pp OOM 漏斗回归");
    t_section(1, "正常路径 (非 Windows 跳过子进程实证)");
    t_check("normal 用例退出码 0", case_normal() == 0);
    return t_end("test_module_utf8pp_oom");
#else
    t_begin("test_module_utf8pp_oom — utf8pp OOM 漏斗回归");

    t_section(1, "注册钩子: utf8pp 站点触发钩子 + 诊断含 out_of_memory + 仍致命");
    {
        std::string out;
        child_result r1 = run_child_capture("init_hook", 15000, out);
        t_check("init 钩子: 致命终止", !r1.timed_out && is_abort_code(r1.code));
        t_check("init 钩子: 触发 utf8pp 站点钩子", contains(out, "[HOOK] utf8pp::init_from_utf8"));
        t_check("init 钩子: 诊断含 out_of_memory+站点", contains(out, "out_of_memory")
            && contains(out, "utf8pp::init_from_utf8"));

        child_result r2 = run_child_capture("reserve_hook", 15000, out);
        t_check("reserve 钩子: 致命终止", !r2.timed_out && is_abort_code(r2.code));
        t_check("reserve 钩子: 触发 utf8pp 站点钩子", contains(out, "[HOOK] utf8pp::grow_byte_capacity"));
        t_check("reserve 钩子: 诊断含 out_of_memory+站点", contains(out, "out_of_memory")
            && contains(out, "utf8pp::grow_byte_capacity"));

        child_result r3 = run_child_capture("reserve_cp_hook", 15000, out);
        t_check("reserve_cp 钩子: 致命终止", !r3.timed_out && is_abort_code(r3.code));
        t_check("reserve_cp 钩子: 触发 utf8pp 站点钩子", contains(out, "[HOOK] utf8pp::grow_cp_capacity"));
        t_check("reserve_cp 钩子: 诊断含 out_of_memory+站点", contains(out, "out_of_memory")
            && contains(out, "utf8pp::grow_cp_capacity"));
    }

    t_section(2, "无钩子: utf8pp 漏斗自身致命终止 (非池内), 诊断含站点+out_of_memory");
    {
        std::string out;
        child_result r1 = run_child_capture("init_nohook", 15000, out);
        t_check("init 无钩子: 致命终止", !r1.timed_out && is_abort_code(r1.code));
        t_check("init 无钩子: 诊断含站点+out_of_memory", contains(out, "utf8pp::init_from_utf8")
            && contains(out, "out_of_memory"));
        t_check("init 无钩子: 无钩子标记", !contains(out, "[HOOK]"));

        child_result r2 = run_child_capture("reserve_nohook", 15000, out);
        t_check("reserve 无钩子: 致命终止", !r2.timed_out && is_abort_code(r2.code));
        t_check("reserve 无钩子: 诊断含站点+out_of_memory", contains(out, "utf8pp::grow_byte_capacity")
            && contains(out, "out_of_memory"));
        t_check("reserve 无钩子: 无钩子标记", !contains(out, "[HOOK]"));

        child_result r3 = run_child_capture("reserve_cp_nohook", 15000, out);
        t_check("reserve_cp 无钩子: 致命终止", !r3.timed_out && is_abort_code(r3.code));
        t_check("reserve_cp 无钩子: 诊断含站点+out_of_memory", contains(out, "utf8pp::grow_cp_capacity")
            && contains(out, "out_of_memory"));
        t_check("reserve_cp 无钩子: 无钩子标记", !contains(out, "[HOOK]"));
    }

    t_section(3, "注销钩子后仍致命终止, 无钩子标记");
    {
        std::string out;
        child_result r = run_child_capture("hook_unregister", 15000, out);
        t_check("注销钩子: 致命终止", !r.timed_out && is_abort_code(r.code));
        t_check("注销钩子: 诊断含站点+out_of_memory", contains(out, "utf8pp::init_from_utf8")
            && contains(out, "out_of_memory"));
        t_check("注销钩子: 无钩子标记", !contains(out, "[HOOK]"));
    }

    t_section(4, "正常路径: 全部被改站点成功执行, 钩子不触发");
    {
        std::string out;
        child_result r = run_child_capture("normal", 15000, out);
        t_check("normal: 退出码 0", !r.timed_out && r.code == 0);
        t_check("normal: 钩子绝不触发", !contains(out, "[HOOK]"));
    }

    return t_end("test_module_utf8pp_oom");
#endif
}
