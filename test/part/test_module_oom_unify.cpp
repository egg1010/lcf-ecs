// test_module_oom_unify.cpp — part 核心容器 OOM 统一回归
// 政策: 单一错误码 om_err_out_of_memory + 单一漏斗 memory::handle_oom /
//       handle_oom_recoverable + 统一 oom_hook (致命站点 abort 前也通知)。
// 覆盖:
//   1) 可恢复站点 (进程内, 注册钩子): layered acquire/acquire_sized 的 om& 与无 om
//      重载、ring_buffer om& 构造重载 → 返回失败哨兵 + 写错误码, 不崩溃。
//   2) OOM 站点非致命路径 (进程内 + Windows 子进程): dense(普通/过对齐)、string_to_code、
//      multi_block_bitmask、class_pool(data/bitmap)、ring_buffer 默认构造、漏斗本身 →
//      注册钩子: 触发钩子 + last_om_error 记录 out_of_memory + 正常返回退出码 0;
//      注销钩子: 同样非致命返回, 不触发 legacy 钩子。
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
// 非 Windows 平台不编译 Job 内存上限场景, 该常量可能未被引用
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

struct alignas(64) payload64 { char data[64]; };

int g_child_oom_hits = 0;

void child_marker_hook(size_t requested_bytes, const char* name) noexcept
{
    ++g_child_oom_hits;
    std::fprintf(stderr, "HOOK_CALLED:%s:%zu\n", name ? name : "null", requested_bytes);
    std::fflush(stderr);
}

bool child_oom_ok(bool with_hook, const char* expected_site) noexcept
{
    if (!last_om_error().om.is_code(om_err_out_of_memory)) return false;
    if (with_hook && g_child_oom_hits == 0) return false;
    if (expected_site != nullptr && (last_om_error().site.subject == nullptr || std::strcmp(last_om_error().site.subject, expected_site) != 0)) return false;
    return true;
}

// 执行非 Job 内存注入的非致命 OOM 场景; 全部断言通过返回 0, 否则非零
int run_common_oom_scenario(const char* name, bool with_hook) noexcept
{
    g_child_oom_hits = 0;
    memory::set_oom_hook(with_hook ? &child_marker_hook : nullptr);

    if (std::strcmp(name, "dense_plain") == 0)
    {
        dense<char> d(SIZE_MAX / 4);
        if (d.size() != 0) { memory::set_oom_hook(nullptr); return 21; }
        const bool ok = child_oom_ok(with_hook, "dense::allocate_data");
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 22;
    }
    if (std::strcmp(name, "dense_aligned") == 0)
    {
        dense<payload64> d(SIZE_MAX / 128);
        if (d.size() != 0) { memory::set_oom_hook(nullptr); return 23; }
        const bool ok = child_oom_ok(with_hook, "dense::allocate_data");
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 24;
    }
    if (std::strcmp(name, "cp_data") == 0)
    {
        class_pool<char> p(SIZE_MAX / 4);
        const bool ok = child_oom_ok(with_hook, nullptr);  // class_pool OOM 可能由外层或池内层上报
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 25;
    }
    if (std::strcmp(name, "ring_fatal") == 0)
    {
        ring_buffer<char, HUGE_REQ> rb;
        if (rb.size() != 0) { memory::set_oom_hook(nullptr); return 26; }
        const bool ok = child_oom_ok(with_hook, "ring_buffer::ring_buffer");
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 27;
    }
    if (std::strcmp(name, "fatal_funnel") == 0)
    {
        memory::handle_oom(4096, "test::fatal_funnel");
        const bool ok = child_oom_ok(with_hook, "test::fatal_funnel");
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 28;
    }
    if (std::strcmp(name, "recoverable") == 0)
    {
        const bool ok_ret = memory::handle_oom_recoverable(4096, "test::recoverable");
        std::printf("RECOVERABLE_RETURNED:%d\n", ok_ret ? 1 : 0);
        const bool ok = (!ok_ret) && child_oom_ok(with_hook, "test::recoverable");
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 29;
    }
    memory::set_oom_hook(nullptr);
    return 2;
}

#if defined(_WIN32)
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

// Job 提交上限是否真正生效: 超过上限的提交必须失败. 不生效的环境 (如 Wine 不执行 JOB_OBJECT_LIMIT_PROCESS_MEMORY)
// 会让后续"应当失败"的大分配真正成功并吃光宿主内存, 必须跳过这些场景
bool job_memory_limit_enforced(size_t limit_bytes) noexcept
{
    void* p = VirtualAlloc(nullptr, limit_bytes + (size_t{64} << 20), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (p == nullptr) return true;
    VirtualFree(p, 0, MEM_RELEASE);
    return false;
}

// 返回 true 表示 Job 上限未生效, 调用方应跳过场景并以退出码 0 结束
bool skip_if_job_limit_ineffective(const std::string& name) noexcept
{
    if (job_memory_limit_enforced(size_t{256} << 20)) return false;
    std::printf("JOB_LIMIT_NOT_ENFORCED:%s\n", name.c_str());
    std::fflush(stdout);
    memory::set_oom_hook(nullptr);
    return true;
}

int child_main(const std::string& arg) noexcept
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    const size_t colon = arg.find(':');
    if (colon == std::string::npos) return 2;
    const std::string name = arg.substr(0, colon);
    const std::string mode = arg.substr(colon + 1);
    const bool with_hook = (mode == "hook");

    // 非 Job 场景统一走共享非致命检查
    if (name == "dense_plain" || name == "dense_aligned" || name == "cp_data"
        || name == "ring_fatal" || name == "fatal_funnel" || name == "recoverable")
    {
        return run_common_oom_scenario(name.c_str(), with_hook);
    }

    g_child_oom_hits = 0;
    memory::set_oom_hook(with_hook ? &child_marker_hook : nullptr);

    if (name == "stc")
    {
        // Job 提交上限 256MB 下非致命 OOM: 分配失败应触发 out_of_memory 而不终止
        limit_process_memory(size_t{256} << 20);
        if (skip_if_job_limit_ineffective(name)) return 0;
        std::string s(size_t{2} << 20, 'x');
        memory::layered_allocator& a = string_to_code::allocator();
        for (int i = 0; i < 100000; ++i)
        {
            if (a.acquire(8192) == nullptr)
            {
                break;
            }
        }
        string_to_code::code_value v{utf8_view(s)};
        (void)v;
        const bool ok = last_om_error().om.is_code(om_err_out_of_memory) && (!with_hook || g_child_oom_hits > 0);
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 31;
    }
    if (name == "bitmask")
    {
        limit_process_memory(size_t{256} << 20);
        if (skip_if_job_limit_ineffective(name)) return 0;
        multi_block_bitmask m;
        m.set_bit(0, 0, 0);
        m.reserve_blocks(0xFFFFFFFFu);
        m.set_bit(0, 1, 0);
        const bool ok = last_om_error().om.is_code(om_err_out_of_memory) && (!with_hook || g_child_oom_hits > 0);
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 32;
    }
    if (name == "cp_bitmap")
    {
        limit_process_memory(size_t{256} << 20);
        if (skip_if_job_limit_ineffective(name)) return 0;
        class_pool<char> p(230u << 20);
        const bool ok = last_om_error().om.is_code(om_err_out_of_memory) && (!with_hook || g_child_oom_hits > 0);
        memory::set_oom_hook(nullptr);
        return ok ? 0 : 33;
    }
    memory::set_oom_hook(nullptr);
    return 2;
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

void test_fatal_subprocess()
{
    t_section(2, "非致命 OOM 场景: 进程内全量 + Windows 子进程隔离验证");
    // 跨平台进程内验证非 Job 场景
    const char* names[] = {"dense_plain", "dense_aligned", "cp_data", "ring_fatal", "fatal_funnel", "recoverable"};
    for (const char* nm : names)
    {
        for (const bool wh : {false, true})
        {
            const std::string label = std::string(nm) + (wh ? " 有钩子非致命" : " 无钩子非致命");
            t_check(label.c_str(), run_common_oom_scenario(nm, wh) == 0);
        }
    }
    memory::set_oom_hook(nullptr);

#if defined(_WIN32)
    char exe_buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, exe_buf, MAX_PATH);
    if (!t_check("取得自身可执行路径", n != 0 && n < MAX_PATH)) return;
    const std::string exe(exe_buf);

    char tmp_buf[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, tmp_buf);
    const std::string dir = std::string(tmp_buf) + "fix3-oom-core";
    CreateDirectoryA(dir.c_str(), nullptr);

    static const char* const win_scenarios[] = {
        "dense_plain", "dense_aligned", "stc", "bitmask", "cp_data", "cp_bitmap", "ring_fatal", "fatal_funnel", "recoverable"
    };
    for (const char* sc_name : win_scenarios)
    {
        if (k_address_sanitizer &&
            (std::strcmp(sc_name, "cp_bitmap") == 0 || std::strcmp(sc_name, "stc") == 0))
        {
            std::printf("      [%s 跳过: ASan 基线占用使 Job 提交上限注入失效]\n", sc_name);
            continue;
        }
        for (const char* mode : {"hook", "nohook"})
        {
            const bool with_hook = std::strcmp(mode, "hook") == 0;
            const std::string label = std::string(sc_name) + "/" + mode;
            const std::string scenario = std::string(sc_name) + ":" + mode;
            const std::string logpath = dir + "\\" + sc_name + "_" + mode + ".log";
            const child_run r = spawn_child(exe, scenario, logpath);
            if (!t_check((label + " 子进程启动").c_str(), r.launched)) continue;
            t_check((label + " 非致命正常退出码 0 不超时").c_str(), r.code == 0 && !r.hung);
            if (has(r.out, "JOB_LIMIT_NOT_ENFORCED:"))
            {
                std::printf("      [%s 跳过: Job 提交上限未生效 (如 Wine 环境)]\n", label.c_str());
                continue;
            }
            if (std::strcmp(sc_name, "recoverable") == 0)
            {
                t_check((label + " 打印 RECOVERABLE_RETURNED:0").c_str(), has(r.out, "RECOVERABLE_RETURNED:0"));
            }
            if (with_hook)
            {
                t_check((label + " 子进程触发钩子标记").c_str(), has(r.out, "HOOK_CALLED:"));
            }
            else
            {
                t_check((label + " 无钩子模式无 HOOK_CALLED 标记").c_str(), !has(r.out, "HOOK_CALLED:"));
            }
        }
    }
#endif
}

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
    test_fatal_subprocess();
    return t_end("oom_unify ");
}
