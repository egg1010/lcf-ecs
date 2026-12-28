// test_module_operating_message.cpp - 模块功能测试: operating_message
#include "test_common.hpp"
#include "include/part/operating_message.hpp"
#include "include/part/om_extensions.hpp"
#include <string>
#include <string_view>
#include <type_traits>
#include <cstring>
#include <cstdlib>
#include <source_location>
#if defined(_WIN32)
    #include <process.h>
#else
    #include <sys/mman.h>
    #include <sys/wait.h>
    #include <unistd.h>
    #include <signal.h>
#endif

// 子进程探针: 非 NUL 结尾消息置于可读页末尾, 紧邻下一页设为不可访问。
// 修复后 fail_ 用 %.*s 按长度打印, 清洁 abort; 修复前 %s 越界读不可访问页 → 访问违例。
static int om_nonnul_probe() noexcept
{
    const char text[16] = {'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O','P'};
#if defined(_WIN32)
    // 抑制 abort 的故障报告弹窗, 确保静默退出 (退出码 3)
#if defined(_MSC_VER)
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const size_t pg = si.dwPageSize;
    char* base = static_cast<char*>(VirtualAlloc(nullptr, pg * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (base == nullptr)
    {
        return 90;
    }
    DWORD old_protect;
    VirtualProtect(base + pg, pg, PAGE_NOACCESS, &old_protect);
    char* message = base + pg - 16;
    std::memcpy(message, text, 16);
    std::string_view sv(message, 16);
    msg::fail_(sv, std::source_location::current());
    return 0;
#else
    const size_t pg = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    char* base = static_cast<char*>(mmap(nullptr, pg * 2, PROT_READ | PROT_WRITE,
                                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    if (base == MAP_FAILED)
    {
        return 90;
    }
    mprotect(base + pg, pg, PROT_NONE);
    char* message = base + pg - 16;
    std::memcpy(message, text, 16);
    std::string_view sv(message, 16);
    msg::fail_(sv, std::source_location::current());
    return 0;
#endif
}

int main(int argc, char** argv)
{
    // 子进程分支: 由第 9 节派生, 仅运行探针
    if (argc > 1 && std::strcmp(argv[1], "--om-nonnul-probe") == 0)
    {
        return om_nonnul_probe();
    }

    t_begin("test_module_operating_message — 模块功能测试: operating_message");

    t_section(1, "对象形态");
    {
        t_check("可平凡复制", std::is_trivially_copyable_v<operating_message>);
        t_check("大小不超过 128 字节", sizeof(operating_message) <= 128);
        t_check("文本容量为 64", om_text_capacity == 64);
    }

    t_section(2, "成功/失败状态");
    {
        operating_message om;
        t_check("默认成功", static_cast<bool>(om));

        om.write(false, "something failed");
        t_check("write(false) 置失败", !static_cast<bool>(om));

        om.reset();
        t_check("reset 恢复成功", static_cast<bool>(om));
    }

    t_section(3, "对象不保存文本");
    {
        operating_message om;
        om.write(false, "plain text");
        t_check("字符串实参不存入对象, 失败回退 internal_invariant", om.is_code(om_err_internal_invariant));
        static_assert(sizeof(operating_message) == 2, "错误对象应为 2 字节");

        om.reset();
        om.write(msg::fmt("x={} y={}", 1, 2));
        t_check("格式化参数不影响状态", static_cast<bool>(om));
    }

    t_section(4, "写入与对象大小");
    {
        operating_message om;
        om.write("hello ", 42);
        t_check("非标签参数被忽略", static_cast<bool>(om));

        std::string big(200, 'A');
        om.write(big);
        t_check("长字符串实参被忽略且不分配", static_cast<bool>(om));

        static_assert(sizeof(operating_message) == 2, "错误对象应为 2 字节");
        t_check("对象大小为 2 字节", sizeof(operating_message) == 2);
    }

    t_section(5, "错误码与诊断字段");
    {
        operating_message om;
        om.write_failure(om_err_invalid_entity.code, msg_level::warn, msg::here());
        t_check("失败状态", !static_cast<bool>(om));
        t_check("错误码生效", om.is_code(om_err_invalid_entity));
        t_check("级别生效", om.level() == msg_level::warn);

        operating_message ok;
        ok.write("success");
        t_check("成功 code 为 0", ok.code() == 0);

        const msg::code_tag codes[] = {
            om_err_type_mismatch, om_err_invalid_entity, om_err_version_mismatch,
            om_err_out_of_range, om_err_null_pointer, om_err_capacity_exceeded,
            om_err_not_found, om_err_already_exists, om_err_out_of_memory,
            om_err_invalid_argument, om_err_unsupported_operation, om_err_cancelled,
            om_err_timeout, om_err_not_running, om_err_shutting_down,
            om_err_queue_full, om_err_decode_failed, om_err_io_failed,
            om_err_checksum_failed, om_err_spawn_failed,
            om_err_internal_invariant, om_err_task_body_faulted,
        };
        const size_t code_count = sizeof(codes) / sizeof(codes[0]);
        bool all_positive = true;
        bool all_distinct = true;
        bool all_named = true;
        for (size_t i = 0; i < code_count; ++i)
        {
            all_positive = all_positive && codes[i].code != 0 && codes[i].code <= 0x7FFFFFFFu;
            all_named = all_named && om_error_name(codes[i].code) != "unknown";
            for (size_t j = i + 1; j < code_count; ++j)
            {
                all_distinct = all_distinct && codes[i].code != codes[j].code;
            }
        }
        t_check("错误码落在正 int32 范围", all_positive);
        t_check("错误码互不重复", all_distinct);
        t_check("错误码均有名称", all_named);
        t_check("目录去重检查通过", om_catalog_codes_unique());

        t_check("目录覆盖全部库码", om_error_catalog_count + 1 == om_error_code_count);

        bool all_in_library_pool = true;
        for (size_t i = 0; i < om_error_code_count; ++i)
        {
            all_in_library_pool = all_in_library_pool && om_pool_of(om_error_codes[i]) == 0u;
        }
        t_check("库码全部在库池", all_in_library_pool);

        const msg::code_tag my_code = msg::code_tag{om_user_error_code("my_error")};
        const msg::code_tag same_name_code = msg::code_tag{om_user_error_code("null_pointer")};
        t_check("用户码落在用户池", om_pool_of(my_code) == 1u && my_code.code <= 0x3FFFu);
        t_check("同名用户码不等于库码", same_name_code.code != om_err_null_pointer.code);

        bool user_code_hits_library = false;
        for (size_t i = 0; i < om_error_code_count; ++i)
        {
            user_code_hits_library = user_code_hits_library || same_name_code.code == om_error_codes[i].code;
        }
        t_check("用户码不与任何库码相等", !user_code_hits_library);
        t_check("用户码有名称与描述",
            om_error_name(my_code.code) == "user_error" && om_error_desc(my_code.code) == "用户自定义错误");
    }

    t_section(6, "首错工具");
    {
        operating_message first;
        t_check("写入首错", om_write_first_failure(
            &first, true, msg_level::warn, om_err_queue_full, msg::here()));
        t_check("首错码正确", first.is_code(om_err_queue_full));

        t_check("后续失败不覆盖", !om_write_first_failure(
            &first, true, msg_level::error, om_err_timeout, msg::here()));
        t_check("首错码保持", first.is_code(om_err_queue_full));

        t_check("空目标不写", !om_write_first_failure(
            nullptr, true, msg_level::error, om_err_timeout, msg::here()));

        operating_message src;
        src.write_failure(om_err_io_failed.code, msg_level::error, msg::here());
        operating_message dst;
        t_check("合并到成功目标", om_merge_first_failure(dst, src));
        t_check("合并后码正确", dst.is_code(om_err_io_failed));
        t_check("目标已失败不覆盖", !om_merge_first_failure(dst, src));
        t_check("合并后码保持", dst.is_code(om_err_io_failed));
    }

    t_section(7, "check 前置条件");
    {
        operating_message om;
        bool r1 = om.check(true, "should not appear");
        t_check("check(true) 返回真", r1);
        t_check("check(true) 不写入", static_cast<bool>(om));

        bool r2 = om.check(false, "condition failed");
        t_check("check(false) 返回假", !r2);
        t_check("check(false) 置失败", !static_cast<bool>(om));
    }

    t_section(8, "粘性失败");
    {
        operating_message om;
        om.write(false, om_err_timeout, "first");
        om.write(true, "second");
        t_check("失败粘性保持", !static_cast<bool>(om));
        t_check("首错码保持", om.is_code(om_err_timeout));
    }

    t_section(9, "非 NUL view 打印 (子进程)");
    {
#if defined(_WIN32)
        char exe[MAX_PATH];
        DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        t_check("取得自身路径", n > 0 && n < MAX_PATH);
        intptr_t rc = _spawnl(_P_WAIT, exe, exe, "--om-nonnul-probe", nullptr);
        // 修复后: %.*s 按长度打印 → 清洁 abort (MSVC 退出码 3; MinGW 无 _set_abort_behavior
        //         时 abort 走 fastfail 0xC0000409); 修复前: %s 越界读 → 0xC0000005
        t_check("子进程不 abort 且不越界 (正常退出码 0)", rc == 0);
#else
        pid_t pid = fork();
        if (pid == 0)
        {
            _exit(om_nonnul_probe() == 0 ? 0 : 1);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        // 修复后: SIGABRT; 修复前: 越界读 → SIGSEGV
        t_check("子进程不 abort 且不越界 (正常退出码 0)",
                WIFEXITED(status) && WEXITSTATUS(status) == 0);
#endif
    }

    t_section(10, "om_record 仅存级别与码, 历史记录与刷新");
    {
        t_check("om_record 为 8 字节 (level + code)", sizeof(om_record) == 8);

        om_history hist;
        operating_message om;
        om.write_failure(om_err_timeout.code, msg_level::warn, msg::here());
        om_history_push(hist, om, msg_level::warn);

        size_t visited = 0;
        om_history_visit(hist, [&](msg_level lv, uint32_t code) {
            ++visited;
            t_check("历史记录级别与码精确", lv == msg_level::warn && code == om_err_timeout.code);
        });
        t_check("历史可访问 1 条", visited == 1);

        size_t flushed = 0;
        om_history_flush(hist, [&](msg_level, uint32_t code) {
            ++flushed;
            t_check("刷新记录码精确", code == om_err_timeout.code);
        });
        t_check("刷新后历史清空", flushed == 1 && hist.size() == 0);

        om_logger logger(&hist, [](msg_level lv, uint32_t code) {
            t_check("om_logger 回调收到级别与码", lv == msg_level::error && code == om_err_not_found.code);
        });
        logger.write(msg_level::error, false, om_err_not_found);
        t_check("om_logger 写入后历史 1 条且内部失败", hist.size() == 1 && !logger && logger.code() == om_err_not_found.code);
    }

    t_section(12, "统一错误码查询与错误上报钩子");
    {
        t_check("库通用错误码可查到英文名", om_error_name(om_err_out_of_range) == std::string_view("out_of_range"));
        const std::string_view d = om_error_desc(om_err_out_of_range);
        t_check("库通用错误码可查到中文说明", !d.empty() && d != std::string_view("未知错误"));
        t_check("反射错误码统一进目录可按数字码查名", om_error_name(om_error_code("reflect_duplicate")) == std::string_view("reflect_duplicate"));
        t_check("反射错误码统一进目录可按数字码查中文", om_error_desc(om_error_code("reflect_frozen")) != std::string_view("未知错误"));

        operating_message ok_om;
        t_check("成功 om 重载返回 ok", om_error_name(ok_om) == std::string_view("ok") && om_error_desc(ok_om) == std::string_view("成功"));

        static int hook_calls = 0;
        static om_error_site seen_site{};
        static uint32_t seen_code = 0;
        set_om_error_hook(+[](const operating_message& om, const om_error_site& site, void*) noexcept {
            ++hook_calls;
            seen_site = site;
            seen_code = om.code();
        });
        const operating_message ret = report_error(om_err_not_found, om_error_site{"Player", "hp", 7, std::source_location::current()});
        t_check("report_error 返回失败 om 并触发一次钩子", !ret && hook_calls == 1 && seen_code == ret.code());
        t_check("钩子 site 保留 subject/item/index",
                std::strcmp(seen_site.subject, "Player") == 0 && std::strcmp(seen_site.item, "hp") == 0 && seen_site.index == 7);
        t_check("last_om_error 记录现场", last_om_error().om.code() == ret.code() && last_om_error().site.index == 7);
        (void)report_error(ret, om_error_site{"Enemy", "mp", 2, std::source_location::current()});
        t_check("om 重载保留首错码且更新现场", hook_calls == 2 && last_om_error().site.subject != nullptr && std::strcmp(last_om_error().site.subject, "Enemy") == 0);
                hook_calls = 0;
        LCF_TRAP();
        t_check("LCF_TRAP 宏为空操作不触发 trap 不上报", hook_calls == 0);
        msg::debug_break();
        t_check("msg::debug_break 非终止走钩子并可正常继续执行", hook_calls == 1 && last_om_error().om.code() == om_err_internal_invariant.code);
        set_om_error_hook(nullptr);
    }

    return t_end("operating_message ");
}
