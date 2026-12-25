// test_module_oom_unify.cpp — part 核心容器 OOM 统一回归
// 政策: 单一错误码 om_err_out_of_memory + 单一漏斗 memory::handle_oom /
//       handle_oom_recoverable + 统一 oom_hook (致命站点 abort 前也通知)。
// 覆盖:
//   1) 可恢复站点 (进程内, 注册钩子): layered acquire/acquire_sized 的 om& 与无 om
//      重载、ring_buffer om& 构造重载 → 返回失败哨兵 + 写错误码, 不崩溃。
//   2) 致命站点 (子进程): dense(普通/过对齐)、string_to_code、multi_block_bitmask、
//      class_pool(data/bitmap)、ring_buffer 默认构造、漏斗本身 →
//      注册钩子: 触发钩子 + 诊断含 [OOM]/out_of_memory/站点名 + 非零退出;
//      注销钩子: 仍致命终止, 无钩子输出。
// OOM 注入 (禁 sanitizer): 巨量请求 (SIZE_MAX 量级, nothrow new 必失败)、
//   Job 提交上限 + 池填满 (string_to_code: 专用段分配必然失败)、
//   Job 对象进程提交内存上限 (bitmask 34GB 请求 / class_pool bitmap 二段分配)。
#include "test_common.hpp"
#include "include/part/memory/oom_handler.hpp"
#include "include/part/memory/layered_allocator.hpp"
#include "include/part/dense.hpp"
#include "include/part/class_pool.hpp"
#include "include/part/multi_block_bitmask.hpp"
#include "include/part/ring_buffer.hpp"
#include "include/part/string_to_code.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

namespace {

// 巨量请求: 远超任何可提交内存, nothrow new 确定性失败; 不触发容器溢出 TRAP
constexpr size_t HUGE_REQ = static_cast<size_t>(1) << 62;

// AddressSanitizer 检测: MSVC/GCC 定义 __SANITIZE_ADDRESS__, clang 用 __has_feature。
// GCC 15 之前没有 __has_feature, 不能在同一表达式中与 defined() 短路, 必须嵌套判断。
#if defined(__SANITIZE_ADDRESS__)
#define LCF_TEST_ADDRESS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define LCF_TEST_ADDRESS_SANITIZER 1
#else
#define LCF_TEST_ADDRESS_SANITIZER 0
#endif
#else
#define LCF_TEST_ADDRESS_SANITIZER 0
#endif
// 非 Windows 平台不编译致命场景表, 该常量可能未被引用
[[maybe_unused]] constexpr bool k_address_sanitizer = LCF_TEST_ADDRESS_SANITIZER != 0;

// ==== 进程内可恢复测试用计数钩子 ====
int g_calls = 0;
size_t g_last_bytes = 0;
char g_last_name[128] = {};
bool g_saw_layered_acquire = false;
bool g_saw_layered_sized = false;

void recover_hook(size_t requested_bytes, const char* name) noexcept
{
    ++g_calls;
    g_last_bytes = requested_bytes;
    std::snprintf(g_last_name, sizeof(g_last_name), "%s", name ? name : "");
    if (name && std::strcmp(name, "layered_allocator::acquire") == 0) g_saw_layered_acquire = true;
    if (name && std::strcmp(name, "layered_allocator::acquire_sized") == 0) g_saw_layered_sized = true;
}

void reset_hook_stats() noexcept
{
    g_calls = 0;
    g_last_bytes = 0;
    g_last_name[0] = '\0';
    g_saw_layered_acquire = false;
    g_saw_layered_sized = false;
}

#if defined(_WIN32)
// ==== 子进程致命场景 ====
struct alignas(64) payload64 { char data[64]; };

void child_marker_hook(size_t requested_bytes, const char* name) noexcept
{
    std::fprintf(stderr, "HOOK_CALLED:%s:%zu\n", name ? name : "null", requested_bytes);
    std::fflush(stderr);
}

// Job 对象: 限制本进程提交内存, 使指定量级的 nothrow new 确定性失败
void limit_process_memory(size_t bytes) noexcept
{
    HANDLE job = CreateJobObjectA(nullptr, nullptr);
    if (!job)
    {
        std::fprintf(stderr, "JOB_CREATE_FAILED\n");
        std::fflush(stderr);
        std::_Exit(2);
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    info.ProcessMemoryLimit = bytes;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info,
                                 static_cast<DWORD>(sizeof(info))) ||
        !AssignProcessToJobObject(job, GetCurrentProcess()))
    {
        std::fprintf(stderr, "JOB_SETUP_FAILED\n");
        std::fflush(stderr);
        std::_Exit(2);
    }
}

int child_main(const std::string& arg) noexcept
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    const size_t colon = arg.find(':');
    if (colon == std::string::npos) return 2;
    const std::string name = arg.substr(0, colon);
    const std::string mode = arg.substr(colon + 1);
    if (mode == "hook") memory::set_oom_hook(&child_marker_hook);

    if (name == "dense_plain")
    {
        // SIZE_MAX/4 字节: 不触发溢出 TRAP, nothrow new 必失败
        dense<char> d(SIZE_MAX / 4);
    }
    else if (name == "dense_aligned")
    {
        // alignof(T)=64 > 默认 new 对齐 → 走 aligned nothrow new 分支
        dense<payload64> d(SIZE_MAX / 128);
    }
    else if (name == "stc")
    {
        // Job 提交上限 256MB: 先建 2MiB 源串, 再用 8192 字节块把提交内存填到上限;
        // 之后 >512KiB 的请求只能走专用段 → new_os_segment 的 OS 分配必然失败。
        // 有钩子: 池可恢复返回空 → string_to_code::assign_heap 自身漏斗致命。
        // 无钩子: 池的 new_os_segment 漏斗直接致命 (站点名见 fatal_scenario::site_nohook)。
        limit_process_memory(size_t{256} << 20);
        std::string s(size_t{2} << 20, 'x');
        memory::layered_allocator& a = string_to_code::allocator();
        for (int i = 0; i < 100000; ++i)
        {
            if (a.acquire(8192) == nullptr)
            {
                break;   // 已到提交上限: 之后的专用段分配必然失败
            }
        }
        string_to_code::code_value v{utf8_view(s)};
    }
    else if (name == "bitmask")
    {
        // uint32 块数上限 → alloc_overflow 请求 ~34GB; Job 上限确保确定性失败
        limit_process_memory(size_t{256} << 20);
        multi_block_bitmask m;
        m.set_bit(0, 0, 0);
        m.reserve_blocks(0xFFFFFFFFu);   // 仅设置块数, 槽位为空不立即分配
        m.set_bit(0, 1, 0);              // 首次溢出块分配 → alloc_overflow(0xFFFFFFFE)
    }
    else if (name == "cp_data")
    {
        class_pool<char> p(SIZE_MAX / 4);
    }
    else if (name == "cp_bitmap")
    {
        // Job 上限 256MB: data 230MB 成功, 随后 bitmap 28.75MB 提交失败
        // (230 + 28.75 > 256, 与基线占用无关; data 成功要求基线 < 26MB)
        limit_process_memory(size_t{256} << 20);
        class_pool<char> p(230u << 20);
    }
    else if (name == "ring_fatal")
    {
        ring_buffer<char, HUGE_REQ> rb;
    }
    else if (name == "fatal_funnel")
    {
        memory::handle_oom(4096, "test::fatal_funnel");
    }
    else if (name == "recoverable")
    {
        const bool ok = memory::handle_oom_recoverable(4096, "test::recoverable");
        std::printf("RECOVERABLE_RETURNED:%d\n", ok ? 1 : 0);
        return ok ? 1 : 0;
    }
    else
    {
        return 2;
    }
    // 致命场景若未终止则视为注入失败 (父进程断言非零退出会捕获)
    std::fprintf(stderr, "NO_ABORT\n");
    std::fflush(stderr);
    return 0;
}

// ==== 父进程: 子进程驱动 ====
struct child_run
{
    bool launched = false;
    bool hung = false;
    unsigned long code = 0;
    std::string out;
};

child_run spawn_child(const std::string& exe, const std::string& scenario,
                      const std::string& logpath) noexcept
{
    child_run r;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = static_cast<DWORD>(sizeof(sa));
    sa.bInheritHandle = TRUE;
    HANDLE h = CreateFileA(logpath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return r;

    STARTUPINFOA si{};
    si.cb = static_cast<DWORD>(sizeof(si));
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = h;
    si.hStdError = h;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    std::string cmd = "\"" + exe + "\" " + scenario;
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                                   0, nullptr, nullptr, &si, &pi);
    CloseHandle(h);
    if (!ok) return r;
    r.launched = true;

    const DWORD w = WaitForSingleObject(pi.hProcess, 60000);
    if (w == WAIT_TIMEOUT)
    {
        r.hung = true;
        TerminateProcess(pi.hProcess, 99);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    r.code = static_cast<unsigned long>(code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    std::ifstream f(logpath, std::ios::binary);
    if (f) r.out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return r;
}

bool has(const std::string& haystack, const char* needle) noexcept
{
    return haystack.find(needle) != std::string::npos;
}
#endif

// ==== 第 1 节: 可恢复站点 (进程内) ====
void test_recoverable_inproc()
{
    t_section(1, "可恢复站点: 失败哨兵 + out_of_memory + 钩子 (不崩溃)");
    reset_hook_stats();
    memory::set_oom_hook(&recover_hook);

    // 漏斗本身: 有钩子 → 通知后返回 false
    const bool ok = memory::handle_oom_recoverable(777, "test::inproc");
    t_check("recoverable 有钩子返回 false", !ok);
    t_check_eq("钩子恰好触发一次", g_calls, 1);
    t_check_eq("钩子收到请求字节", g_last_bytes, static_cast<size_t>(777));
    t_check("钩子收到站点名", std::strcmp(g_last_name, "test::inproc") == 0);

    memory::layered_allocator alloc;
    operating_message error;

    // layered om& 重载: 内层池 + 外层各通知一次 (钩子仅通知, 幂等)
    reset_hook_stats();
    void* p = alloc.acquire(HUGE_REQ, error);
    t_check("layered om 重载巨量返回空", p == nullptr);
    t_check("写 out_of_memory", error.is_code(om_err_out_of_memory));
    t_check("级别 error", error.level() == msg_level::error);
    t_check_eq("内层+外层各通知一次", g_calls, 2);
    t_check("外层通知名 layered_allocator::acquire", g_saw_layered_acquire);

    // layered acquire_sized om& 重载
    reset_hook_stats();
    error.reset();
    p = alloc.acquire_sized<HUGE_REQ>(error);
    t_check("acquire_sized om 重载巨量返回空", p == nullptr);
    t_check("acquire_sized 写 out_of_memory", error.is_code(om_err_out_of_memory));
    t_check_eq("acquire_sized 内外各一次", g_calls, 2);
    t_check("外层通知名 layered_allocator::acquire_sized", g_saw_layered_sized);

    // layered 无 om 重载: 仅通知, 仍返回 nullptr (B 改动)
    reset_hook_stats();
    p = alloc.acquire(HUGE_REQ);
    t_check("无 om 重载巨量返回空不崩溃", p == nullptr);
    t_check_eq("无 om 重载也通知钩子", g_calls, 2);
    t_check("无 om 重载外层通知名一致", g_saw_layered_acquire);

    reset_hook_stats();
    p = alloc.acquire_sized<HUGE_REQ>();
    t_check("acquire_sized 无 om 巨量返回空", p == nullptr);
    t_check_eq("acquire_sized 无 om 通知钩子", g_calls, 2);
    t_check("acquire_sized 无 om 通知名一致", g_saw_layered_sized);

    // ring_buffer om& 构造重载 (F 加法): 失败 → 空缓冲 + 错误码, 对象安全可用
    reset_hook_stats();
    error.reset();
    ring_buffer<char, HUGE_REQ> rb(error);
    t_check("ring om 构造写 out_of_memory", error.is_code(om_err_out_of_memory));
    t_check("ring om 构造级别 error", error.level() == msg_level::error);
    t_check_eq("ring om 构造钩子一次", g_calls, 1);
    t_check("失败后为空缓冲", rb.empty() && rb.size() == 0);
    t_check("失败后 try_push 返回假", !rb.try_push('x'));
    t_check("失败后 front 为空", rb.front() == nullptr);
    t_check("失败后 capacity 不变", rb.capacity() == HUGE_REQ);

    // 成功路径不受钩子影响
    reset_hook_stats();
    ring_buffer<char, 16> ok_rb;
    t_check("正常 ring 构造可用", ok_rb.try_push('a'));
    t_check_eq("成功分配不触发钩子", g_calls, 0);

    // 注销钩子后正常分配仍可用 (巨量请求此时会致命, 不在进程内试)
    memory::set_oom_hook(nullptr);
    void* q = alloc.acquire(64);
    t_check("注销钩子后正常分配可用", q != nullptr);
}

#if defined(_WIN32)
// ==== 第 2 节: 致命站点 (子进程) ====
struct fatal_scenario
{
    const char* name;
    const char* site;              // hook 模式期望的站点名
    bool recoverable;   // true: 有钩子时应返回 false 而非终止
    const char* site_nohook = nullptr;   // nohook 模式期望的站点名 (nullptr = 同 site)
};

void test_fatal_subprocess()
{
    t_section(2, "致命站点: 诊断 + 错误码 + 钩子 + 终止 (子进程)");

    char exe_buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
    if (!t_check("取得自身可执行路径", n != 0 && n < MAX_PATH)) return;
    const std::string exe(exe_buf);

    char tmp_buf[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, tmp_buf);
    const std::string dir = std::string(tmp_buf) + "fix3-oom-core";
    CreateDirectoryA(dir.c_str(), nullptr);   // 已存在则忽略

    static const fatal_scenario scenarios[] = {
        { "dense_plain",   "dense::allocate_data",                  false },
        { "dense_aligned", "dense::allocate_data",                  false },
        { "stc",           "string_to_code::assign_heap",           false, "list_memory_pool::new_os_segment" },
        { "bitmask",       "multi_block_bitmask::alloc_overflow",   false },
        { "cp_data",       "class_pool::allocate_data",             false },
        { "cp_bitmap",     "class_pool::allocate_bitmap",           false },
        { "ring_fatal",    "ring_buffer::ring_buffer",              false },
        { "fatal_funnel",  "test::fatal_funnel",                    false },
        { "recoverable",   "test::recoverable",                     true  },
    };

    for (const fatal_scenario& s : scenarios)
    {
        // cp_bitmap 用 Job 提交上限做二段分配 (data 230MB 成功 → bitmap 28.75MB 失败)，
        // 依赖进程基线占用 < 26MB。ASan 运行时基线远超此值，data 段会先于 bitmap 段失败，
        // 注入手法与 sanitizer 不兼容 (见文件头「OOM 注入 禁 sanitizer」)，故 ASan 下跳过。
        if (k_address_sanitizer &&
            (std::strcmp(s.name, "cp_bitmap") == 0 || std::strcmp(s.name, "stc") == 0))
        {
            std::printf("      [%s 跳过: ASan 基线占用使 Job 提交上限注入失效]\n", s.name);
            continue;
        }
        for (const char* mode : { "hook", "nohook" })
        {
            const bool with_hook = std::strcmp(mode, "hook") == 0;
            const std::string label = std::string(s.name) + "/" + mode;
            const std::string scenario = std::string(s.name) + ":" + mode;
            const std::string logpath = dir + "\\" + s.name + "_" + mode + ".log";
            const child_run r = spawn_child(exe, scenario, logpath);
            if (!t_check((label + " 子进程启动").c_str(), r.launched)) continue;
            std::printf("      [%s exit=%lu%s]\n", label.c_str(), r.code,
                        r.hung ? " HUNG" : "");

            if (s.recoverable && with_hook)
            {
                t_check((label + " 返回 false 退出 0").c_str(),
                        r.code == 0 && has(r.out, "RECOVERABLE_RETURNED:0"));
                t_check((label + " 钩子触发").c_str(),
                        has(r.out, "HOOK_CALLED:test::recoverable"));
                t_check((label + " 无致命诊断").c_str(), !has(r.out, "[OOM]"));
                continue;
            }
            t_check((label + " 致命终止 (非零退出)").c_str(), r.code != 0 && !r.hung);
            t_check((label + " 诊断含 [OOM]").c_str(), has(r.out, "[OOM]"));
            t_check((label + " 诊断含 out_of_memory").c_str(), has(r.out, "out_of_memory"));
            // 无钩子时池自身的可恢复站点会先致命 (站点名不同), 见 fatal_scenario::site_nohook
            const char* expected_site = (!with_hook && s.site_nohook != nullptr) ? s.site_nohook : s.site;
            t_check((label + " 诊断含站点名").c_str(), has(r.out, expected_site));
            if (with_hook)
            {
                const std::string marker = std::string("HOOK_CALLED:") + s.site;
                t_check((label + " 致命前触发钩子").c_str(), has(r.out, marker.c_str()));
            }
            else
            {
                t_check((label + " 注销钩子无钩子输出").c_str(), !has(r.out, "HOOK_CALLED:"));
            }
        }
    }
}
#endif

} // namespace

int main(int argc, char** argv)
{
#if defined(_WIN32)
    if (argc > 1) return child_main(argv[1]);
#else
    (void)argc;
    (void)argv;
#endif

    t_begin("test_module_oom_unify — part 核心容器 OOM 统一回归");
    test_recoverable_inproc();
#if defined(_WIN32)
    test_fatal_subprocess();
#else
    std::printf("  [第2节 致命站点子进程测试仅 Windows 运行: POSIX 子进程驱动待移植]\n");
#endif
    return t_end("oom_unify ");
}
