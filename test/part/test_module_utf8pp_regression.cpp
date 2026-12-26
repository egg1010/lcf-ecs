// test_module_utf8pp_regression.cpp - utf8pp 组缺陷修复回归测试 (rev2-utf8)
// 双模式:
//   主模式: 正确性断言 + 派生自身子进程实证崩溃类缺陷 (退出码/超时判定)
//   子模式: --case <名> 单独执行一个危险场景, 值断言失败返回 10
// 崩溃类实证: 子进程退出码 (0xC0000005=ACCESS_VIOLATION, 0xC0000374=堆损坏,
//             0xC0000409=受控 abort/fastfail) + 守卫页 (PAGE_NOACCESS) 越界读实证
// 本文件同时是缺陷 A 的防回归编译单元: 直接调用 get()/operator[]/front()/back(),
// 必须在 -O1 门禁 (-std=c++20 -O1 -Wall -Wextra -Wpedantic -Wconversion -Wshadow) 下编译通过
#include "test_common.hpp"
#include "include/part/utf8pp/utf8pp.hpp"
#include <string>
#include <cstring>
#include <cstdio>
#include <istream>
#include <streambuf>
#include <iterator>
#include <type_traits>
#ifdef _WIN32
#include <windows.h>
#endif

// ========== 子进程用例基础设施 ==========

static int g_case_failures = 0;

// 子进程内的值断言: 失败计数并打印定位, 不中断 (尽量多收集证据)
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

// ---- 用例: getline 堆溢出 ----
// 自定义 streambuf: 首块 50B 无分隔符, 次块 1MiB 末尾带 '\n'
// 修复前: want=1MiB 未随预留封顶, sgetn 写出小缓冲之外 → 0xC0000005/0xC0000374
static constexpr size_t k_getline_big = 1024 * 1024;

class block_streambuf : public std::streambuf
{
protected:
    int_type underflow() override
    {
        if (stage_ == 0)
        {
            stage_ = 1;
            std::memset(small_, 'a', sizeof(small_));
            setg(small_, small_, small_ + sizeof(small_));
            return traits_type::to_int_type(small_[0]);
        }
        if (stage_ == 1)
        {
            stage_ = 2;
            std::memset(big_, 'b', k_getline_big - 1);
            big_[k_getline_big - 1] = '\n';
            setg(big_, big_, big_ + k_getline_big);
            return traits_type::to_int_type(big_[0]);
        }
        return traits_type::eof();
    }
private:
    int stage_ = 0;
    char small_[50];
    static char big_[k_getline_big];
};

char block_streambuf::big_[k_getline_big];

static int case_getline_blocks()
{
    block_streambuf sb;
    std::istream is(&sb);
    utf8pp line;
    getline(is, line, '\n');
    CASE_CHECK(line.size() == 50 + k_getline_big - 1);
    CASE_CHECK(!is.fail());
    CASE_CHECK(!is.eof());
    // 分隔符恰在块尾: 无多余字节可退回, 流已读尽
    utf8pp line2;
    getline(is, line2, '\n');
    CASE_CHECK(line2.empty());
    CASE_CHECK(is.fail());
    return case_done();
}

// ---- 用例: 非法 UTF-8 除零 ----
// "\x80\x80" 全是 continuation 字节 → cp_count_==0, 修复前 byte_size_/cp_count_ 除零
static int case_divzero()
{
    utf8pp bad("\x80\x80", 2);
    size_t pos = 99;
    int iv = bad.to_int(&pos);
    (void)iv;
    CASE_CHECK(pos == 0);
    long long lv = bad.to_ll(&pos);
    (void)lv;
    CASE_CHECK(pos == 0);
    unsigned long long uv = bad.to_ull(&pos);
    (void)uv;
    CASE_CHECK(pos == 0);
    double dv = bad.to_double(&pos);
    (void)dv;
    CASE_CHECK(pos == 0);
    return case_done();
}

// ---- 用例: display_width 死循环 ----
// 非法 lead 0x80 表值 0, 修复前 p+=0 死循环; 父进程以超时 kill 判定
static int case_hang_width()
{
    size_t w1 = utf8_display_width("\x80");
    (void)w1;
    utf8_view v("\x80");
    size_t w2 = v.display_width();
    (void)w2;
    utf8pp s("\x80");
    size_t w3 = s.display_width();
    (void)w3;
    return case_done();
}

// ---- 用例: 大小写重建陈旧 uniform ----
// ı(U+0131, 2字节) → I(1字节): 重建路径, 修复前 uniform_byte_len_ 残留 2 → 越界读
static int case_case_rebuild()
{
    utf8pp s("\xC4\xB1\xC4\xB1");
    s.to_upper();
    CASE_CHECK(s.size() == 2);
    CASE_CHECK(s.get(0) == 73);
    CASE_CHECK(s.get(1) == 73);
    CASE_CHECK(s[1] == 73);
    CASE_CHECK(s.substr(1, 1) == utf8pp("I"));
    // 长串: 陈旧 uniform 偏移 (2*i) 远超精确重建后的分配, 越分配读
    std::string many;
    for (int i = 0; i < 64; ++i)
    {
        many += "\xC4\xB1";
    }
    utf8pp t(many);
    t.to_upper();
    CASE_CHECK(t.size() == 64);
    CASE_CHECK(t.get(63) == 73);
    CASE_CHECK(t.substr(63, 1) == utf8pp("I"));
    size_t cnt = 0;
    for (char32_t cp : t)
    {
        CASE_CHECK(cp == 73);
        ++cnt;
    }
    CASE_CHECK(cnt == 64);
    return case_done();
}

// ---- 用例: rebuild 容量守卫 ----
// 修复前: 无容量检查直接写 data_[new_byte_size] → 越界写; 修复后: 上报 OOM 并安全返回 (不 abort)
static int case_rebuild_abort()
{
    std::string long_str(200, 'x');
    utf8pp s(long_str);
    static int hook_hits = 0;
    const auto prev_hook = ::get_om_error_hook();
    ::set_om_error_hook([](const operating_message&, const om_error_site&, void*) noexcept
    { ++hook_hits; }, nullptr);
    s.rebuild(s.capacity() + 1);
    ::set_om_error_hook(prev_hook, nullptr);
    CASE_CHECK(s.byte_size() == 200);
    CASE_CHECK(hook_hits >= 1);
    return case_done();
}

// ---- 用例: replace_range_core 堆溢出 (缺陷B) ----
// 修复前: 只 ensure_byte_capacity, cp_offsets_ 写入超 cp 容量 → 堆损坏
static int case_replace_grow()
{
    utf8pp s("0123456789abcdef");
    std::string xs(1000, 'X');
    utf8pp big(xs);
    s.replace(0, 1, big);
    CASE_CHECK(s.size() == 1015);
    CASE_CHECK(s.get(0) == U'X');
    CASE_CHECK(s.get(999) == U'X');
    CASE_CHECK(s.get(1000) == U'1');
    CASE_CHECK(s.get(1014) == U'f');
    CASE_CHECK(s.c_str()[1015] == '\0');
    size_t cnt = 0;
    for (char32_t cp : s)
    {
        (void)cp;
        ++cnt;
    }
    CASE_CHECK(cnt == 1015);
    return case_done();
}

// ---- 用例: append(char32_t*,size_t) uniform 损坏 (缺陷C) ----
// 修复前: 两分支均不维护 uniform_byte_len_ → 陈旧 uniform 越界读
static int case_append_u32()
{
    utf8pp s("\xE4\xB8\xAD\xE4\xB8\xAD\xE4\xB8\xAD");
    const char32_t add[2] = {U'A', U'B'};
    s.append(add, 2);
    CASE_CHECK(s.size() == 5);
    CASE_CHECK(s.get(3) == 65);
    CASE_CHECK(s.get(4) == 66);
    CASE_CHECK(s.substr(3, 2) == utf8pp("AB"));
    CASE_CHECK(s.to_utf8_view().size_bytes() == 11);
    // 非均匀串 (offsets 状态) 走 was_state_2 分支
    utf8pp t("\xE4\xB8\xAD" "A" "\xE4\xB8\xAD");
    t.append(add, 2);
    CASE_CHECK(t.size() == 5);
    CASE_CHECK(t.get(3) == 65);
    CASE_CHECK(t.get(4) == 66);
    CASE_CHECK(t.substr(3, 2) == utf8pp("AB"));
    return case_done();
}

// ---- 用例: replace_all 非法 old_cp 未初始化损坏 (缺陷D) ----
// 修复前: utf8_encode_one(D800) 失败不写 out_len → old_len=0, memcmp 长0恒真,
//         memcpy new_len 逐位置损坏; 含 NUL 码点串放大损坏
static int case_replace_all_bad()
{
    char raw[127];
    for (int i = 0; i < 127; ++i)
    {
        raw[i] = static_cast<char>(i);
    }
    utf8pp s(raw, 127);
    CASE_CHECK(s.size() == 127);
    s.replace_all(static_cast<char32_t>(0xD800), U'中');
    CASE_CHECK(s.size() == 127);
    CASE_CHECK(std::memcmp(s.data(), raw, 127) == 0);
    CASE_CHECK(s.get(65) == 65);
    // 合法替换语义保持: 变宽 (1字节→3字节) 与缩宽 (3字节→1字节)
    utf8pp t("aXa");
    t.replace_all(U'X', U'中');
    CASE_CHECK(t.size() == 3);
    CASE_CHECK(t.get(1) == 0x4E2D);
    CASE_CHECK(t.to_utf8_view().size_bytes() == 5);
    utf8pp u("a\xE4\xB8\xAD" "a");
    u.replace_all(U'中', U'X');
    CASE_CHECK(u.size() == 3);
    CASE_CHECK(u.get(1) == U'X');
    CASE_CHECK(u.to_utf8_view().size_bytes() == 3);
    return case_done();
}

// ---- 用例: 截断尾序列精确容量消费路径 (缺陷H) ----
// shrink_to_fit 后分配精确 (cap+1), 修复前无界解码越分配读
static int case_h_exact()
{
    utf8pp s("\xE4");
    s.shrink_to_fit();
    CASE_CHECK(s.size() == 1);
    CASE_CHECK(s.get(0) == 0xFFFD);
    size_t w = s.display_width();
    (void)w;
    std::u32string u = s.to_u32string();
    CASE_CHECK(u.size() == 1);
    CASE_CHECK(u[0] == 0xFFFD);
    dense<utf8pp> parts = s.split(U',');
    CASE_CHECK(parts.size() == 1);
    s.trim_left();
    CASE_CHECK(s.size() == 1);
    size_t cnt = 0;
    for (char32_t cp : s)
    {
        CASE_CHECK(cp == 0xFFFD);
        ++cnt;
    }
    CASE_CHECK(cnt == 1);
    // 合法前缀 + 截断尾: 混合串各消费路径
    utf8pp m("A\xE4");
    m.shrink_to_fit();
    CASE_CHECK(m.size() == 2);
    CASE_CHECK(m.get(1) == 0xFFFD);
    CASE_CHECK(*m.rbegin() == 0xFFFD);
    size_t wm = m.display_width();
    (void)wm;
    std::u32string u2 = m.to_u32string();
    CASE_CHECK(u2.size() == 2);
    CASE_CHECK(u2[0] == U'A');
    CASE_CHECK(u2[1] == 0xFFFD);
    dense<utf8pp> parts2 = m.split(U',');
    CASE_CHECK(parts2.size() == 1);
    m.trim_left();
    CASE_CHECK(m.size() == 2);
    // 截断的 3 字节序列只剩 2 字节
    utf8pp t("\xE4\xBD");
    t.shrink_to_fit();
    CASE_CHECK(t.size() == 1);
    CASE_CHECK(t.get(0) == 0xFFFD);
    std::u32string u3 = t.to_u32string();
    CASE_CHECK(u3.size() == 1);
    CASE_CHECK(u3[0] == 0xFFFD);
    return case_done();
}

#ifdef _WIN32
// ---- 用例: 守卫页越界读实证 (缺陷H/3, utf8_view 消费路径) ----
// 两页虚拟内存, 第二页 PAGE_NOACCESS; 数据顶到第一页末尾,
// 任何越逻辑尾的读取立即 ACCESS_VIOLATION (修复前必崩, 修复后必须存活)
static int case_guard_page()
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    SIZE_T page = si.dwPageSize;
    char* mem = static_cast<char*>(VirtualAlloc(nullptr, page * 2,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!mem)
    {
        return 21;
    }
    DWORD old_prot = 0;
    if (!VirtualProtect(mem + page, page, PAGE_NOACCESS, &old_prot))
    {
        VirtualFree(mem, 0, MEM_RELEASE);
        return 21;
    }
    char* edge = mem + page;    // 可读区间的开尾, 触之即崩

    // 截断 3 字节 lead: 无界解码会读 edge[0..1]
    edge[-1] = '\xE4';
    utf8_view v1(edge - 1, 1);
    CASE_CHECK(v1.size() == 1);
    CASE_CHECK(v1.get(0) == 0xFFFD);
    CASE_CHECK(v1.front() == 0xFFFD);
    CASE_CHECK(v1.back() == 0xFFFD);
    size_t w1 = v1.display_width();
    (void)w1;
    size_t cnt1 = 0;
    for (char32_t cp : v1)
    {
        CASE_CHECK(cp == 0xFFFD);
        ++cnt1;
    }
    CASE_CHECK(cnt1 == 1);
    CASE_CHECK(*v1.rbegin() == 0xFFFD);
    CASE_CHECK(v1.trimmed_left().byte_size() <= 1);
    CASE_CHECK(v1.trimmed_right().byte_size() <= 1);

    // 截断 2 字节 lead
    edge[-1] = '\xC4';
    utf8_view v2(edge - 1, 1);
    CASE_CHECK(v2.get(0) == 0xFFFD);
    size_t w2 = v2.display_width();
    (void)w2;

    // 非法 lead 0x80: 死循环守卫 (step?step:1)
    // 注: 0x80 是 continuation 字节, count_codepoints 不计入 → size()==0 (既有计数语义)
    edge[-1] = '\x80';
    utf8_view v3(edge - 1, 1);
    size_t w3 = v3.display_width();
    (void)w3;
    CASE_CHECK(v3.size() == 0);

    // 合法 CJK 顶页尾: 有界解码不得误伤合法读取
    edge[-3] = '\xE4';
    edge[-2] = '\xB8';
    edge[-1] = '\xAD';
    utf8_view v4(edge - 3, 3);
    CASE_CHECK(v4.size() == 1);
    CASE_CHECK(v4.get(0) == 0x4E2D);
    CASE_CHECK(v4.display_width() == 2);
    CASE_CHECK(*v4.rbegin() == 0x4E2D);
    size_t cnt4 = 0;
    for (char32_t cp : v4)
    {
        CASE_CHECK(cp == 0x4E2D);
        ++cnt4;
    }
    CASE_CHECK(cnt4 == 1);

    // 合法 ASCII + 截断尾混合顶页尾
    edge[-2] = 'A';
    edge[-1] = '\xE4';
    utf8_view v5(edge - 2, 2);
    CASE_CHECK(v5.size() == 2);
    CASE_CHECK(v5.get(0) == U'A');
    CASE_CHECK(v5.get(1) == 0xFFFD);
    CASE_CHECK(*v5.rbegin() == 0xFFFD);
    size_t w5 = v5.display_width();
    (void)w5;
    size_t cnt5 = 0;
    for (char32_t cp : v5)
    {
        (void)cp;
        ++cnt5;
    }
    CASE_CHECK(cnt5 == 2);

    VirtualFree(mem, 0, MEM_RELEASE);
    return case_done();
}
#endif

// ========== 子进程派生 (父进程侧) ==========

#ifdef _WIN32
struct child_result
{
    DWORD code;
    bool timed_out;
};

// 派生自身执行 --case <名>, 限时等待; 超时 TerminateProcess 判失败 (死循环检测)
static child_result run_child(const char* case_name, DWORD timeout_ms)
{
    child_result r;
    r.code = 0xFFFFFFFFu;
    r.timed_out = false;
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, exe, static_cast<DWORD>(sizeof(exe)));
    if (n == 0 || n >= sizeof(exe))
    {
        return r;
    }
    char cmd[MAX_PATH + 128];
    std::snprintf(cmd, sizeof(cmd), "\"%s\" --case %s", exe, case_name);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    std::memset(&si, 0, sizeof(si));
    std::memset(&pi, 0, sizeof(pi));
    si.cb = static_cast<DWORD>(sizeof(si));
    if (!CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
    {
        return r;
    }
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
    return r;
}
#endif

// ========== 主测试 ==========

int main(int argc, char** argv)
{
    // 子进程模式: 单用例执行
    if (argc >= 3 && std::strcmp(argv[1], "--case") == 0)
    {
        const char* name = argv[2];
        if (std::strcmp(name, "getline_blocks") == 0) { return case_getline_blocks(); }
        if (std::strcmp(name, "divzero") == 0) { return case_divzero(); }
        if (std::strcmp(name, "hang_width") == 0) { return case_hang_width(); }
        if (std::strcmp(name, "case_rebuild") == 0) { return case_case_rebuild(); }
        if (std::strcmp(name, "rebuild_abort") == 0) { return case_rebuild_abort(); }
        if (std::strcmp(name, "replace_grow") == 0) { return case_replace_grow(); }
        if (std::strcmp(name, "append_u32") == 0) { return case_append_u32(); }
        if (std::strcmp(name, "replace_all_bad") == 0) { return case_replace_all_bad(); }
        if (std::strcmp(name, "h_exact") == 0) { return case_h_exact(); }
#ifdef _WIN32
        if (std::strcmp(name, "guard_page") == 0) { return case_guard_page(); }
#endif
        return 20;
    }

    t_begin("test_module_utf8pp_regression — utf8pp 缺陷修复回归");

    t_section(1, "A: get()/operator[]/front()/back() -O1 编译门禁 + 值一致");
    {
        // 本编译单元在 -O1 门禁下编译通过即缺陷 A 的防回归证明
        utf8pp s("abc\xE4\xB8\xAD");
        t_check("get(0)==97", s.get(0) == 97);
        t_check("get(3)==U+4E2D", s.get(3) == 0x4E2D);
        t_check("operator[] 一致", s[0] == 97 && s[3] == 0x4E2D);
        t_check("front()==97", s.front() == 97);
        t_check("back()==U+4E2D", s.back() == 0x4E2D);
        const utf8pp& cs = s;
        t_check("const 路径一致", cs.get(3) == 0x4E2D && cs[0] == 97
            && cs.front() == 97 && cs.back() == 0x4E2D);
    }

    t_section(2, "E: reverse ASCII 快路径缓存失效");
    {
        utf8pp r("abc");
        (void)*r.begin();    // 先建 cp 缓存
        r.reverse();
        t_check("reverse 后 get(0)==99", r.get(0) == 99);
        t_check("reverse 后 get(2)==97", r.get(2) == 97);
        t_check("reverse 后迭代器一致", *r.begin() == 99);
    }

    t_section(3, "F: to_upper/to_lower ASCII 快路径缓存失效");
    {
        utf8pp u("abc");
        (void)*u.begin();    // 先建 cp 缓存
        u.to_upper();
        t_check("to_upper 后 get(0)==65", u.get(0) == 65);
        t_check("to_upper 后迭代器一致", *u.begin() == 65);
        u.to_lower();
        t_check("to_lower 后 get(0)==97", u.get(0) == 97);
        t_check("to_lower 后迭代器一致", *u.begin() == 97);
    }

    t_section(4, "M: 代理迭代器类别不得谎报 contiguous");
    {
        static_assert(std::is_same_v<
            std::iterator_traits<utf8pp::const_iterator>::iterator_category,
            std::random_access_iterator_tag>,
            "代理迭代器 (operator* 返回值) 必须是 random_access, 不是 contiguous");
        utf8pp s("abc\xE4\xB8\xAD");
        auto it = s.begin();
        t_check("迭代器随机访问 *(it+3)", *(it + 3) == 0x4E2D);
        t_check("迭代器距离 end-begin==4", (s.end() - s.begin()) == 4);
    }

    t_section(5, "N: ends_with 空串空指针守卫");
    {
        utf8pp e;
        t_check("空串 ends_with(utf8pp 非空)==false", !e.ends_with(utf8pp("x")));
        t_check("空串 ends_with(const char*)==false", !e.ends_with("x"));
        t_check("空串 ends_with(string_view)==false", !e.ends_with(std::string_view("x")));
        t_check("空串 ends_with(空 utf8pp)==true", e.ends_with(utf8pp()));
        t_check("空串 ends_with(\"\")==true", e.ends_with(""));
        utf8pp abc("abc");
        t_check("正常 ends_with 语义保持", abc.ends_with("bc") && !abc.ends_with("ab"));
    }

    t_section(6, "I: copy() 字节数钳制");
    {
        utf8pp c("\xE4\xB8\xAD\xE4\xB8\xAD");
        char buf[16] = {};
        size_t n = c.copy(buf, 2);
        t_check("copy 返回字节数 6", n == 6);
        t_check("copy 内容一致", std::memcmp(buf, "\xE4\xB8\xAD\xE4\xB8\xAD", 6) == 0);
        size_t n2 = c.copy(buf, 100);
        t_check("copy n 按码点钳制", n2 == 6);
        size_t n3 = c.copy(buf, 2, 5);
        t_check("copy pos 越界返回 0", n3 == 0);
    }

    t_section(7, "5: rebuild 容量内边界安全");
    {
        std::string long_str(200, 'x');
        utf8pp s(long_str);
        size_t cap = s.capacity();
        t_check("长串在堆上", cap >= 200);
        s.rebuild(cap);    // 恰等于容量: 允许, data_[cap] 在 cap+1 分配内
        t_check("rebuild(cap) 字节长度", s.to_utf8_view().size_bytes() == cap);
        t_check("rebuild(cap) NUL 终止", s.data()[cap] == '\0');
        s.rebuild(0);
        t_check("rebuild(0) 空串", s.to_utf8_view().size_bytes() == 0 && s.data()[0] == '\0');
    }

    t_section(8, "H: 截断尾序列有界解码 (值语义)");
    {
        utf8_view tv("\xE4");
        t_check("截断尾 size()==1", tv.size() == 1);
        t_check("截断尾 get(0)==U+FFFD", tv.get(0) == 0xFFFD);
        t_check("截断尾 display_width 可终止", tv.display_width() >= 1);
        t_check("合法 ASCII 宽度不变", utf8_display_width("abc") == 3);
        t_check("合法 CJK 宽度不变", utf8_display_width("\xE4\xB8\xAD\xE6\x96\x87") == 4);
    }

#ifdef _WIN32
    t_section(9, "崩溃类子进程实证 (退出码 + 守卫页 + 超时)");
    {
        child_result r1 = run_child("getline_blocks", 15000);
        t_check("1 getline 50B→1MiB 不溢出 (退出码 0)", !r1.timed_out && r1.code == 0);
        child_result r2 = run_child("divzero", 15000);
        t_check("2 非法 UTF-8 to_int 等不除零 (退出码 0)", !r2.timed_out && r2.code == 0);
        child_result r3 = run_child("hang_width", 5000);
        t_check("3 非法 lead display_width 限时退出", !r3.timed_out && r3.code == 0);
        child_result r4 = run_child("case_rebuild", 15000);
        t_check("4 大小写重建后 get/substr 一致 (退出码 0)", !r4.timed_out && r4.code == 0);
        child_result r5 = run_child("rebuild_abort", 15000);
        // 全库不 abort: 容量超限改为上报错误并返回原内容
        t_check("5 rebuild(cap+1) 上报且不终止 (退出码 0)", !r5.timed_out && r5.code == 0);
        child_result r6 = run_child("replace_grow", 15000);
        t_check("B replace 大增长不堆损坏 (退出码 0)", !r6.timed_out && r6.code == 0);
        child_result r7 = run_child("append_u32", 15000);
        t_check("C append(char32_t*) uniform 一致 (退出码 0)", !r7.timed_out && r7.code == 0);
        child_result r8 = run_child("replace_all_bad", 15000);
        t_check("D replace_all 非法 cp 不损坏 (退出码 0)", !r8.timed_out && r8.code == 0);
        child_result r9 = run_child("h_exact", 15000);
        t_check("H 精确容量截断尾消费路径安全 (退出码 0)", !r9.timed_out && r9.code == 0);
        child_result r10 = run_child("guard_page", 15000);
        t_check("H/3 守卫页实证: 越界读即崩, 修复后存活 (退出码 0)", !r10.timed_out && r10.code == 0);
    }
#endif

    return t_end("test_module_utf8pp_regression");
}
