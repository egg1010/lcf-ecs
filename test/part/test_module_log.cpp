// test_module_log.cpp - 模块功能测试: log (logger / log_record / sink)
#include "test_common.hpp"
#include "include/part/log/logger.hpp"
#include <cstring>
#include <string>

// ==== 捕获 sink: 校验时间戳单调 / NUL 结尾 / 级别计数 ====
struct capture_ctx
{
    uint64_t count = 0;
    uint64_t ts_prev = 0;
    bool ts_ok = true;
    bool nul_ok = true;
    uint32_t level_count[7] = {0};
    log_record last{};
};

static void capture_sink(const log_record& rec, void* p) noexcept
{
    auto* c = static_cast<capture_ctx*>(p);
    ++c->count;
    if (rec.timestamp_ns < c->ts_prev) { c->ts_ok = false; }
    c->ts_prev = rec.timestamp_ns;
    if (rec.message[rec.message_length] != '\0') { c->nul_ok = false; }
    ++c->level_count[static_cast<size_t>(rec.level)];
    c->last = rec;
}

// 顺序 sink: 用 code 字段当序号校验 FIFO
struct order_ctx
{
    uint32_t expect = 0;
    bool ok = true;
};

static void order_sink(const log_record& rec, void* p) noexcept
{
    auto* c = static_cast<order_ctx*>(p);
    if (rec.code != c->expect) { c->ok = false; }
    ++c->expect;
}

// UTF-8 合法性校验 (截断不切分序列的验证)
static bool utf8_valid(const char* s, size_t n) noexcept
{
    size_t i = 0;
    while (i < n)
    {
        const auto c = static_cast<unsigned char>(s[i]);
        size_t extra = 0;
        if (c < 0x80u) { extra = 0; }
        else if ((c & 0xE0u) == 0xC0u) { extra = 1; }
        else if ((c & 0xF0u) == 0xE0u) { extra = 2; }
        else if ((c & 0xF8u) == 0xF0u) { extra = 3; }
        else { return false; }
        if (i + extra >= n) { return false; }
        for (size_t k = 1; k <= extra; ++k)
        {
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0u) != 0x80u) { return false; }
        }
        i += extra + 1;
    }
    return true;
}

// ==== 探针: 子进程运行, 预期正常退出 0 (验证极限路径无越界/不崩) ====
static int probe_overflow() noexcept
{
    capture_ctx ctx;
    logger<2> lg;
    lg.set_sink(&capture_sink, &ctx);
    for (int i = 0; i < 200000; ++i)
    {
        (void)lg.info("overflow probe");
    }
    if (lg.dropped_count() != 199998u) { return 1; }
    if (lg.flush() != 2u) { return 1; }
    return (ctx.count == 2u && ctx.nul_ok) ? 0 : 1;
}

static int probe_trunc() noexcept
{
    capture_ctx ctx;
    logger<8> lg;
    lg.set_sink(&capture_sink, &ctx);
    std::string big(4096, 'x');
    std::string utf8 = "x";
    for (int i = 0; i < 100; ++i) { utf8 += "中"; }
    if (!lg.info(big.c_str())) { return 1; }
    if (!lg.info(utf8.c_str())) { return 1; }
    if (!lg.info(nullptr)) { return 1; }
    if (!lg.info("")) { return 1; }
    (void)lg.flush();
    if (ctx.count != 4u || !ctx.nul_ok) { return 1; }
    return 0;
}

static void probe_oom_hook(size_t, const char*) noexcept {}

static int probe_oom() noexcept
{
    memory::set_oom_hook(&probe_oom_hook);
    operating_message om;
    logger<(size_t{1} << 40)> lg(om);
    if (om.ok()) { memory::set_oom_hook(nullptr); return 1; }
    if (lg.info("after oom")) { memory::set_oom_hook(nullptr); return 1; }
    if (lg.flush() != 0u) { memory::set_oom_hook(nullptr); return 1; }
    memory::set_oom_hook(nullptr);
    return 0;
}

#if defined(_WIN32)
namespace
{
// 派生子进程运行指定探针, 返回退出码; 超时强杀返回 -1 (避免 WER 挂起)
int run_probe(const char* mode) noexcept
{
    char self[MAX_PATH] = {0};
    (void)GetModuleFileNameA(nullptr, self, MAX_PATH);
    char cmd[MAX_PATH + 64] = {0};
    const int len = std::snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, mode);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(cmd)) { return -1; }
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
    {
        return -1;
    }
    (void)WaitForSingleObject(pi.hProcess, 8000);
    DWORD code = 0;
    (void)GetExitCodeProcess(pi.hProcess, &code);
    if (code == STILL_ACTIVE)
    {
        (void)TerminateProcess(pi.hProcess, 1);
        (void)WaitForSingleObject(pi.hProcess, 2000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return -1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}
} // namespace
#endif

int main(int argc, char** argv)
{
#if defined(_WIN32)
    if (argc > 1)
    {
        if (std::strcmp(argv[1], "probe-overflow") == 0) { return probe_overflow(); }
        if (std::strcmp(argv[1], "probe-trunc") == 0) { return probe_trunc(); }
        if (std::strcmp(argv[1], "probe-oom") == 0) { return probe_oom(); }
        return 2;
    }
#else
    (void)argc;
    (void)argv;
#endif
    t_begin("test_module_log — 模块功能测试: log");

    t_section(1, "构造与默认状态");
    {
        logger<8> lg;
        t_check("初始 pending==0", lg.pending_count() == 0);
        t_check("初始 dropped==0", lg.dropped_count() == 0);
        t_check("默认级别 info", lg.level() == log_level::info);
        t_check("默认策略 drop_new", lg.overflow_policy() == log_overflow_policy::drop_new);
        t_check("容量 8", lg.capacity() == 8);
        t_check("初始 status ok", lg.status().ok());
        t_check("空 flush 返回 0", lg.flush() == 0);
    }

    t_section(2, "级别过滤");
    {
        logger<8> lg;
        lg.set_level(log_level::warn);
        t_check("trace 被滤", !lg.trace("t"));
        t_check("debug 被滤", !lg.debug("d"));
        t_check("info 被滤", !lg.info("i"));
        t_check("warn 通过", lg.warn("w"));
        t_check("error 通过", lg.error("e"));
        t_check("fatal 通过", lg.fatal("f"));
        t_check("pending==3", lg.pending_count() == 3);
        lg.set_level(log_level::off);
        t_check("off 档 fatal 也被滤", !lg.fatal("x"));
        t_check("off 级别 record 拒绝", !lg.record(log_level::off, "x"));
        t_check("过滤不产生错误", lg.status().ok());
        lg.clear();
    }

    t_section(3, "record / flush 往返 (消息/级别/code/site)");
    {
        capture_ctx ctx;
        logger<8> lg;
        lg.set_sink(&capture_sink, &ctx);
        const uint32_t line = static_cast<uint32_t>(__LINE__ + 1);
        t_check("record 入缓冲", lg.record(log_level::warn, "hello log", 42u));
        t_check("flush 排出 1", lg.flush() == 1);
        t_check("sink 收到 1 条", ctx.count == 1);
        t_check("消息内容一致", std::strcmp(ctx.last.message, "hello log") == 0);
        t_check("消息长度 9", ctx.last.message_length == 9);
        t_check("级别 warn", ctx.last.level == log_level::warn);
        t_check("code==42", ctx.last.code == 42);
        t_check("site 行号正确", ctx.last.site.line() == line);
        t_check("site 文件正确", std::strstr(ctx.last.site.file_name(), "test_module_log") != nullptr);
        t_check("时间戳非零", ctx.last.timestamp_ns > 0);
        // 毒化: last 填 0xCD 后 sink 必须完整覆写关键字段 (可平凡复制, memset 合法)
        std::memset(static_cast<void*>(&ctx.last), 0xCD, sizeof(ctx.last));
        (void)lg.info("poison");
        (void)lg.flush();
        t_check("毒化后 sink 覆写完整", ctx.last.level == log_level::info
              && ctx.last.message_length == 6
              && ctx.last.message[6] == '\0'
              && std::strcmp(ctx.last.message, "poison") == 0);
    }

    t_section(4, "时间戳单调 + NUL 结尾");
    {
        capture_ctx ctx;
        logger<128> lg;
        lg.set_sink(&capture_sink, &ctx);
        for (int i = 0; i < 100; ++i)
        {
            (void)lg.info("ts");
        }
        t_check("flush 排出 100", lg.flush() == 100);
        t_check("时间戳单调不减", ctx.ts_ok);
        t_check("全部 NUL 结尾", ctx.nul_ok);
    }

    t_section(5, "缓冲满 drop_new + om 上报");
    {
        order_ctx ord;
        logger<4> lg;
        lg.set_sink(&order_sink, &ord);
        bool first4 = true;
        for (uint32_t i = 0; i < 4; ++i)
        {
            if (!lg.record(log_level::info, "m", i)) { first4 = false; }
        }
        t_check("前 4 条全入", first4 && lg.pending_count() == 4);
        t_check("第 5 条拒绝", !lg.record(log_level::info, "m", 99u));
        t_check("dropped==1", lg.dropped_count() == 1);
        t_check("om 上报 capacity_exceeded", lg.status().is_code(om_err_capacity_exceeded.code));
        t_check("拒绝后 pending 不变", lg.pending_count() == 4);
        t_check("flush 排出 4", lg.flush() == 4);
        t_check("FIFO 顺序 0..3", ord.ok && ord.expect == 4);
        t_check("排空后可继续写入", lg.record(log_level::info, "again", 4u));
        lg.clear();
    }

    t_section(6, "缓冲满 overwrite_oldest");
    {
        order_ctx ord;
        ord.expect = 2;   // 最旧两条被淘汰
        logger<4> lg;
        lg.set_sink(&order_sink, &ord);
        lg.set_overflow_policy(log_overflow_policy::overwrite_oldest);
        for (uint32_t i = 0; i < 6; ++i)
        {
            if (!lg.record(log_level::info, "m", i)) { ord.ok = false; }
        }
        t_check("覆盖策略全接受", ord.ok);
        t_check("pending 仍 4", lg.pending_count() == 4);
        t_check("dropped==2 (淘汰最旧)", lg.dropped_count() == 2);
        t_check("flush 排出 4", lg.flush() == 4);
        t_check("存活的是 2..5", ord.ok && ord.expect == 6);
        t_check("覆盖不产生 om 错误", lg.status().ok());
        lg.clear();
    }

    t_section(7, "长消息截断 + UTF-8 边界");
    {
        capture_ctx ctx;
        logger<8> lg;
        lg.set_sink(&capture_sink, &ctx);
        std::string big(4096, 'x');
        (void)lg.info(big.c_str());
        (void)lg.flush();
        t_check("截断到 255", ctx.last.message_length == log_message_capacity - 1);
        t_check("截断后 NUL 结尾", ctx.last.message[log_message_capacity - 1] == '\0');

        // "x" + 100×"中": 切口 255 落在第 85 个三字节字符内部 → 回退到 253
        std::string utf8 = "x";
        for (int i = 0; i < 100; ++i) { utf8 += "中"; }
        (void)lg.info(utf8.c_str());
        (void)lg.flush();
        t_check("UTF-8 切口回退到 253", ctx.last.message_length == 253);
        t_check("截断后仍是合法 UTF-8", utf8_valid(ctx.last.message, ctx.last.message_length));

        // 恰好 255 字节 (85×"中") 不触发回退
        std::string exact;
        for (int i = 0; i < 85; ++i) { exact += "中"; }
        (void)lg.info(exact.c_str());
        (void)lg.flush();
        t_check("整边界 255 不回退", ctx.last.message_length == 255);
        t_check("整边界合法 UTF-8", utf8_valid(ctx.last.message, ctx.last.message_length));

        t_check("log_utf8_cut 短文本原样", log_utf8_cut("abc", 255) == 3);
        t_check("log_utf8_cut 空文本 0", log_utf8_cut("", 255) == 0);
    }

    t_section(8, "空消息 / nullptr / 便捷接口");
    {
        capture_ctx ctx;
        logger<8> lg;
        lg.set_sink(&capture_sink, &ctx);
        t_check("nullptr 记为空消息", lg.info(nullptr));
        (void)lg.flush();
        t_check("空消息长度 0", ctx.last.message_length == 0 && ctx.last.message[0] == '\0');
        (void)lg.record(log_level::info, "");
        (void)lg.flush();
        t_check("空串长度 0", ctx.last.message_length == 0);
        t_check("record 裸指针 nullptr 安全", lg.record(log_level::info, static_cast<const char*>(nullptr)));
        lg.clear();
        t_check("级别计数 warn==0", ctx.level_count[static_cast<size_t>(log_level::warn)] == 0);
    }

    t_section(9, "sink ctx 传递 / 默认 sink 格式");
    {
        capture_ctx ctx;
        logger<8> lg;
        lg.set_sink(&capture_sink, &ctx);
        (void)lg.info("ctx");
        (void)lg.flush();
        t_check("ctx 指针送达", ctx.count == 1);

        // 默认 sink 写临时文件, 校验格式含级别名/消息/code
        // (Windows CRT tmpfile 在无管理员权限时失败, 改用命名临时文件)
        std::FILE* f = std::fopen("test_module_log_sink.tmp", "w+b");
        t_check("临时文件可用", f != nullptr);
        if (f)
        {
            lg.set_sink(&default_log_sink, f);
            (void)lg.record(log_level::error, "fmt check", 7u);
            (void)lg.flush();
            std::rewind(f);
            char buf[512] = {0};
            const size_t got = std::fread(buf, 1, sizeof(buf) - 1, f);
            buf[got] = '\0';
            t_check("含级别名 error", std::strstr(buf, "error") != nullptr);
            t_check("含消息与 code", std::strstr(buf, "fmt check") != nullptr
                  && std::strstr(buf, "code=7") != nullptr);
            std::fclose(f);
            (void)std::remove("test_module_log_sink.tmp");
        }
        // 恢复默认: 置空 sink 回落 stderr, 只验证不崩
        lg.set_sink(nullptr, nullptr);
        (void)lg.info("restored default sink");
        t_check("置空恢复默认 sink 不崩", lg.flush() == 1);
    }

    t_section(10, "flush 限量 / clear / 重复调用");
    {
        capture_ctx ctx;
        logger<8> lg;
        lg.set_sink(&capture_sink, &ctx);
        for (int i = 0; i < 6; ++i) { (void)lg.info("b"); }
        t_check("flush(3) 排出 3", lg.flush(3) == 3);
        t_check("剩余 3", lg.pending_count() == 3);
        t_check("flush(0) 排出 0", lg.flush(0) == 0);
        t_check("flush() 排空 3", lg.flush() == 3);
        for (int i = 0; i < 4; ++i) { (void)lg.info("c"); }
        lg.clear();
        t_check("clear 后 pending==0", lg.pending_count() == 0);
        t_check("clear 后 flush==0", lg.flush() == 0);
        for (int i = 0; i < 3; ++i)
        {
            lg.set_level(log_level::debug);
            lg.set_level(log_level::info);
            lg.set_sink(&capture_sink, &ctx);
            (void)lg.flush();
            lg.clear();
        }
        t_check("重复配置/flush/clear 稳定", lg.status().ok() && ctx.count == 6);
        t_check("重复空 flush 稳定", lg.flush() == 0 && lg.flush() == 0);
    }

    t_section(11, "极限: 10 万条记录 + 周期排空");
    {
        capture_ctx ctx;
        logger<1024> lg;
        lg.set_sink(&capture_sink, &ctx);
        uint64_t accepted = 0;
        for (int i = 0; i < 100000; ++i)
        {
            if (lg.info("bulk")) { ++accepted; }
            if (lg.pending_count() == lg.capacity()) { (void)lg.flush(); }
        }
        (void)lg.flush();
        t_check("全部被接收 (无丢弃)", accepted == 100000 && lg.dropped_count() == 0);
        t_check("sink 收到 10 万条", ctx.count == 100000);
        t_check("时间戳全程单调", ctx.ts_ok);
        t_check("无错误上报", lg.status().ok());
    }

    t_section(12, "容量边界 (最小容量 / 取整)");
    {
        logger<1> lg1;
        t_check("容量 1 可用", lg1.capacity() == 1 && lg1.info("a"));
        t_check("容量 1 满拒绝", !lg1.info("b") && lg1.dropped_count() == 1);
        t_check("容量 1 flush", lg1.flush() == 1);
        logger<5> lg5;
        t_check("容量 5 取整到 8", lg5.capacity() == 8);
        bool ok8 = true;
        for (int i = 0; i < 8; ++i)
        {
            if (!lg5.info("x")) { ok8 = false; }
        }
        t_check("取整后 8 条全入", ok8);
        t_check("第 9 条拒绝", !lg5.info("y"));
        lg5.clear();
    }

    t_section(13, "资源不足: 可恢复 OOM 构造");
    {
        memory::set_oom_hook(&probe_oom_hook);
        operating_message om;
        logger<(size_t{1} << 40)> lg(om);
        t_check("OOM 上报 out_of_memory", om.is_code(om_err_out_of_memory.code));
        t_check("OOM 后 record 安全拒绝", !lg.info("x"));
        t_check("OOM 后 pending==0", lg.pending_count() == 0);
        t_check("OOM 后 flush==0", lg.flush() == 0);
        t_check("OOM 后 dropped 计数", lg.dropped_count() == 1);
        lg.clear();
        t_check("OOM 后 clear 不崩", true);
        memory::set_oom_hook(nullptr);
    }

    t_section(14, "子进程探针 (极限路径无越界/不崩)");
    {
#if defined(_WIN32)
        t_check("probe-overflow 子进程退出 0", run_probe("probe-overflow") == 0);
        t_check("probe-trunc 子进程退出 0", run_probe("probe-trunc") == 0);
        t_check("probe-oom 子进程退出 0", run_probe("probe-oom") == 0);
#else
        t_check("probe-overflow 退出 0", probe_overflow() == 0);
        t_check("probe-trunc 退出 0", probe_trunc() == 0);
        t_check("probe-oom 退出 0", probe_oom() == 0);
#endif
    }

    return t_end("log 功能 ");
}
