#pragma once


#include <cstddef>
#include <string_view>
#include <format>
#include <ostream>
#include <cstdint>
#include <charconv>
#include <type_traits>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <tuple>
#include <utility>
#include <source_location>
#include "fnv1a.hpp"
#include "force_inline.hpp"

inline constexpr size_t om_text_capacity = 64;

enum class msg_level : uint8_t
{
    debug = 0,
    info  = 1,
    warn  = 2,
    error = 3
};

enum class om_text_mode : uint8_t
{
    off       = 0,
    plain     = 1,
    formatted = 2
};

namespace msg
{
    struct level_tag { msg_level lv; };
    struct code_tag
    {
        uint32_t code;
        [[nodiscard]] constexpr operator uint32_t() const noexcept { return code; }
    };
    struct loc_tag
    {
        std::source_location loc;
        [[nodiscard]] constexpr operator std::source_location() const noexcept { return loc; }
    };

    inline constexpr level_tag debug{msg_level::debug};
    inline constexpr level_tag info {msg_level::info};
    inline constexpr level_tag warn {msg_level::warn};
    inline constexpr level_tag error{msg_level::error};

    [[nodiscard]] constexpr code_tag errc(uint32_t c) noexcept { return {c}; }

    [[nodiscard]] inline loc_tag here(
        std::source_location l = std::source_location::current()) noexcept
    {
        return {l};
    }

    template<typename... Args>
    struct fmt_tag
    {
        static constexpr int kind = 1;
        std::format_string<Args...> fs;
        std::tuple<Args...> args;
    };

    template<typename... Args>
    struct fmt_rt_tag
    {
        static constexpr int kind = 2;
        std::string_view sv;
        std::tuple<Args...> args;
    };

    template<typename... Args>
    [[nodiscard]] constexpr auto fmt(
        std::format_string<std::decay_t<Args>...> f, Args&&... args) noexcept
    {
        return fmt_tag<std::decay_t<Args>...>{
            f, std::tuple<std::decay_t<Args>...>(
                   std::forward<Args>(args)...)};
    }

    template<typename... Args>
    [[nodiscard]] constexpr auto fmt_rt(std::string_view sv, Args&&... args) noexcept
    {
        return fmt_rt_tag<std::decay_t<Args>...>{
            sv, std::tuple<std::decay_t<Args>...>(
                    std::forward<Args>(args)...)};
    }

    template<typename F>
    requires std::invocable<F>
    struct lazy_tag
    {
        static constexpr int kind = 3;
        F fn;
    };

    template<typename F>
    [[nodiscard]] constexpr lazy_tag<std::remove_cvref_t<F>> defer(F&& f) noexcept
    {
        return {std::forward<F>(f)};
    }
}

template<typename T> struct is_msg_tag : std::false_type {};
template<> struct is_msg_tag<msg::level_tag> : std::true_type {};
template<> struct is_msg_tag<msg::code_tag>  : std::true_type {};
template<> struct is_msg_tag<msg::loc_tag>   : std::true_type {};
template<typename T> inline constexpr bool is_msg_tag_v = is_msg_tag<T>::value;

template<typename T> struct is_msg_lazy : std::false_type {};
template<typename F> struct is_msg_lazy<msg::lazy_tag<F>> : std::true_type {};
template<typename T> inline constexpr bool is_msg_lazy_v = is_msg_lazy<T>::value;

template<typename T> struct is_msg_fmt : std::false_type {};
template<typename... A> struct is_msg_fmt<msg::fmt_tag<A...>> : std::true_type {};
template<typename... A> struct is_msg_fmt<msg::fmt_rt_tag<A...>> : std::true_type {};
template<typename T> inline constexpr bool is_msg_fmt_v = is_msg_fmt<T>::value;

inline constexpr uint32_t om_user_pool_flag = 0x2000u;   // 错误码 bit13: 0 库池, 1 用户池

// 库错误码: 落在库池 1..8191, 0 保留给成功
[[nodiscard]] consteval uint32_t om_error_code(const char* name) noexcept
{
    const std::uint32_t folded = static_cast<std::uint32_t>(fnv1a_consteval(name)) & 0x1FFFu;
    return folded == 0u ? 1u : folded;
}

// 用户自定义错误码: 落在用户池 8192..16383, 不会与任何 om_err_* 相等
[[nodiscard]] consteval uint32_t om_user_error_code(const char* name) noexcept
{
    return om_error_code(name) | om_user_pool_flag;
}

// 码所在的池: 0 库池, 1 用户池
[[nodiscard]] constexpr uint32_t om_pool_of(msg::code_tag code) noexcept
{
    return code.code >> 13;
}

inline constexpr msg::code_tag om_err_none = msg::code_tag{0};

// 库错误码唯一清单(标识符, 字符串名, 中文描述): 常量 / 查重表 / 目录都由它展开, 加减错误码只改这里
// 参数是"怎么展开一个条目"的宏名, 各用处自己定义并 #undef, 不会与用户宏相撞
#define LCF_OM_ERROR_LIST(LCF_OM_EXPAND_ERROR_ENTRY)                                              \
    LCF_OM_EXPAND_ERROR_ENTRY(type_mismatch,         "type_mismatch",            "类型不匹配")                           \
    LCF_OM_EXPAND_ERROR_ENTRY(invalid_entity,        "invalid_entity",           "实体无效")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(version_mismatch,      "version_mismatch",         "版本不匹配")                           \
    LCF_OM_EXPAND_ERROR_ENTRY(out_of_range,          "out_of_range",             "索引越界")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(null_pointer,          "null_pointer",             "空指针")                               \
    LCF_OM_EXPAND_ERROR_ENTRY(capacity_exceeded,     "capacity_exceeded",        "容量超限")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(not_found,             "not_found",                "未找到")                               \
    LCF_OM_EXPAND_ERROR_ENTRY(already_exists,        "already_exists",           "已存在")                               \
    LCF_OM_EXPAND_ERROR_ENTRY(out_of_memory,         "out_of_memory",            "内存分配失败")                         \
    LCF_OM_EXPAND_ERROR_ENTRY(invalid_argument,      "invalid_argument",         "参数非法")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(unsupported_operation, "unsupported_operation",    "当前模式不支持")                       \
    LCF_OM_EXPAND_ERROR_ENTRY(cancelled,             "cancelled",                "已取消")                               \
    LCF_OM_EXPAND_ERROR_ENTRY(timeout,               "timeout",                  "等待超时")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(not_running,           "not_running",              "目标未启动")                           \
    LCF_OM_EXPAND_ERROR_ENTRY(shutting_down,         "shutting_down",            "正在关闭")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(queue_full,            "queue_full",               "队列已满")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(decode_failed,         "decode_failed",            "解码失败")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(io_failed,             "io_failed",                "IO 失败")                              \
    LCF_OM_EXPAND_ERROR_ENTRY(checksum_failed,       "checksum_failed",          "校验失败")                             \
    LCF_OM_EXPAND_ERROR_ENTRY(spawn_failed,          "spawn_failed",             "执行体创建失败")                       \
    LCF_OM_EXPAND_ERROR_ENTRY(internal_invariant,    "internal_invariant",       "内部不变量破坏")                       \
    LCF_OM_EXPAND_ERROR_ENTRY(task_body_faulted,     "thread_task_body_faulted", "任务体执行异常")

#define LCF_OM_ERROR_ENTRY_DEFINE_CONSTANT(id, name, desc) inline constexpr msg::code_tag om_err_##id = msg::code_tag{om_error_code(name)};
LCF_OM_ERROR_LIST(LCF_OM_ERROR_ENTRY_DEFINE_CONSTANT)
#undef LCF_OM_ERROR_ENTRY_DEFINE_CONSTANT

#define LCF_OM_ERROR_ENTRY_EMIT_CODE(id, name, desc) om_err_##id,
inline constexpr msg::code_tag om_error_codes[] = {om_err_none, LCF_OM_ERROR_LIST(LCF_OM_ERROR_ENTRY_EMIT_CODE)};
#undef LCF_OM_ERROR_ENTRY_EMIT_CODE

inline constexpr size_t om_error_code_count = sizeof(om_error_codes) / sizeof(om_error_codes[0]);

// 库清单两两不等(含 om_err_none)
[[nodiscard]] consteval bool om_codes_distinct() noexcept
{
    for (size_t i = 0; i < om_error_code_count; ++i)
    {
        for (size_t j = i + 1; j < om_error_code_count; ++j)
        {
            if (om_error_codes[i].code == om_error_codes[j].code)
            {
                return false;
            }
        }
    }
    return true;
}

static_assert(om_codes_distinct(), "duplicate code in LCF_OM_ERROR_LIST");

// 模块自有清单查重: 自身两两不等、不落在用户池、不与库清单重合(反射等模块在编译期调用)
[[nodiscard]] consteval bool om_codes_distinct_from(const msg::code_tag* extra, size_t extra_count) noexcept
{
    for (size_t i = 0; i < extra_count; ++i)
    {
        if (extra[i].code == 0u || (extra[i].code & om_user_pool_flag) != 0u)
        {
            return false;
        }
        for (size_t j = 0; j < i; ++j)
        {
            if (extra[i].code == extra[j].code)
            {
                return false;
            }
        }
        for (size_t k = 0; k < om_error_code_count; ++k)
        {
            if (extra[i].code == om_error_codes[k].code)
            {
                return false;
            }
        }
    }
    return true;
}

[[nodiscard]] inline bool validate_format(std::string_view fmt, size_t expected_count) noexcept
{
    size_t count = 0;
    size_t i = 0;
    const size_t sz = fmt.size();
    while (i < sz)
    {
        char c = fmt[i];
        if (c == '{')
        {
            if (i + 1 < sz && fmt[i + 1] == '{')
            {
                i += 2;
                continue;
            }
            ++count;
            while (i < sz && fmt[i] != '}')
            {
                ++i;
            }
            if (i >= sz)
            {
                return false;
            }
            ++i;
        }
        else if (c == '}')
        {
            if (i + 1 < sz && fmt[i + 1] == '}')
            {
                i += 2;
                continue;
            }
            return false;
        }
        else
        {
            ++i;
        }
    }
    return count == expected_count;
}

class operating_message
{
public:
    operating_message() noexcept = default;

    [[nodiscard]] constexpr operator bool() const noexcept { return ok(); }
    [[nodiscard]] constexpr bool ok() const noexcept { return bits_ == 0u; }

    [[nodiscard]] constexpr uint32_t code() const noexcept { return bits_ & code_mask; }
    [[nodiscard]] constexpr bool is_code(uint32_t c) const noexcept
    {
        return code() == (c & code_mask);
    }

    [[nodiscard]] constexpr msg_level level() const noexcept
    {
        return static_cast<msg_level>(bits_ >> level_shift);
    }

    // 站点信息已移出对象：排障依赖错误码名称与调用栈
    [[nodiscard]] constexpr std::string_view text() const noexcept { return {}; }
    [[nodiscard]] constexpr bool truncated() const noexcept { return false; }
    [[nodiscard]] constexpr size_t message_size() const noexcept { return 0; }

    constexpr void set_text_mode(om_text_mode) noexcept {}
    [[nodiscard]] constexpr om_text_mode text_mode() const noexcept { return om_text_mode::off; }
    constexpr void set_min_level(msg_level) noexcept {}
    [[nodiscard]] constexpr msg_level get_min_level() const noexcept { return msg_level::debug; }

    void reset() noexcept { bits_ = 0u; }
    void clear_message() noexcept {}

    operating_message& write_failure(uint32_t code,
                                     msg_level level,
                                     std::source_location = std::source_location::current()) noexcept
    {
        if (!ok())
        {
            return *this;
        }
        bits_ = static_cast<uint16_t>((code & code_mask) |
                                      (static_cast<uint32_t>(level) << level_shift));
        return *this;
    }

    operating_message& write_failure_text(uint32_t code,
                                          msg_level level,
                                          std::source_location site,
                                          std::string_view) noexcept
    {
        return write_failure(code, level, site);
    }

    template <typename... Args>
    LCF_FORCE_INLINE operating_message& write(bool success, Args&&... args) noexcept
    {
        if (success || !ok())
        {
            return *this;
        }
        write(std::forward<Args>(args)...);
        if (ok())
        {
            bits_ = static_cast<std::uint16_t>(
                (om_err_internal_invariant.code & code_mask) |
                (static_cast<std::uint32_t>(msg_level::error) << level_shift));
        }
        return *this;
    }

    template <typename... Args>
    LCF_FORCE_INLINE operating_message& write(Args&&... args) noexcept
    {
        uint32_t parsed_code = 0u;
        msg_level parsed_level = msg_level::error;
        (scan_one_(args, parsed_code, parsed_level), ...);
        if (ok() && parsed_code != 0u)
        {
            bits_ = static_cast<uint16_t>((parsed_code & code_mask) |
                                          (static_cast<uint32_t>(parsed_level) << level_shift));
        }
        return *this;
    }

    template <typename... Args>
    [[nodiscard]] LCF_FORCE_INLINE bool check(bool cond, Args&&... args) noexcept
    {
        if (!cond)
        {
            write(false, std::forward<Args>(args)...);
        }
        return cond;
    }

    operating_message& operator+=(std::string_view) noexcept { return *this; }

    operating_message& operator+=(const operating_message& other) noexcept
    {
        if (ok() && !other.ok())
        {
            bits_ = other.bits_;
        }
        return *this;
    }

    friend std::ostream& operator<<(std::ostream& os, const operating_message& msg)
    {
        if (msg.ok())
        {
            os << "ok";
            return os;
        }
        os << "code=" << msg.code() << " level=" << static_cast<int>(msg.level());
        return os;
    }

private:
    static constexpr uint32_t code_mask = 0x3FFFu;
    static constexpr uint32_t level_shift = 14u;

    LCF_FORCE_INLINE static void scan_one_(const msg::code_tag& tag, uint32_t& code,
                                       msg_level&) noexcept
    {
        code = tag.code;
    }

    LCF_FORCE_INLINE static void scan_one_(const msg::level_tag& tag, uint32_t&,
                                       msg_level& level) noexcept
    {
        level = tag.lv;
    }

    template <typename T>
    LCF_FORCE_INLINE static void scan_one_(const T&, uint32_t&, msg_level&) noexcept
    {
    }

    std::uint16_t bits_{0u};
};

static_assert(std::is_trivially_copyable_v<operating_message>,
              "operating_message must stay trivially copyable");
static_assert(sizeof(operating_message) == 2,
              "operating_message must stay 2 bytes");

namespace msg
{
    [[noreturn]] inline void fail_(std::string_view what,
                                   std::source_location loc) noexcept
    {
        // what 未必以 NUL 结尾: 用 %.*s 按长度打印, 避免 %s 越界读
        const int len = static_cast<int>(
            what.size() < 4096u ? what.size() : static_cast<size_t>(4096u));
        std::fprintf(stderr, "FAIL: %s:%u %.*s\n",
                     loc.file_name(), loc.line(), len, what.data());
        std::abort();
    }

    inline void expect_ok(const operating_message& om,
                          std::source_location loc = std::source_location::current()) noexcept
    {
        if (!static_cast<bool>(om))
        {
            fail_("expected success", loc);
        }
    }

    inline void expect_code(const operating_message& om, uint32_t expected,
                            std::source_location loc = std::source_location::current()) noexcept
    {
        if (!om.is_code(expected))
        {
            fail_("expected code mismatch", loc);
        }
    }

    inline void expect_fail(const operating_message& om,
                            std::source_location loc = std::source_location::current()) noexcept
    {
        if (static_cast<bool>(om))
        {
            fail_("expected failure but succeeded", loc);
        }
    }

    [[noreturn]] LCF_FORCE_INLINE void debug_break() noexcept
    {
#if defined(_MSC_VER)
        __debugbreak();
        __assume(0);   // __debugbreak 会返回: 声明后续不可达, 保持 noreturn 语义
#else
        LCF_TRAP();
#endif
    }
}

// 文本/级别过滤功能已移除, 以下接口为空操作, 保留仅为兼容
struct [[deprecated("级别过滤已移除, 此接口为空操作")]] min_level_guard
{
    operating_message& om_;
    msg_level old_;
    min_level_guard(operating_message& om, msg_level lv) noexcept
        : om_(om), old_(om.get_min_level())
    {
        om_.set_min_level(lv);
    }
    ~min_level_guard() noexcept
    {
        om_.set_min_level(old_);
    }
    min_level_guard(const min_level_guard&) = delete;
    min_level_guard& operator=(const min_level_guard&) = delete;
};

struct [[deprecated("文本已移除, 此接口为空操作")]] message_snapshot
{
    size_t size_;
    bool switch_;
    uint32_t code_;
};

// snapshot_of 仅服务于 message_snapshot, 一并标记弃用 (避免返回弃用类型触发告警)
// MSVC 对弃用函数定义内引用弃用类型同样告警 (C4996), 仅在两处定义内部屏蔽
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
[[deprecated("文本已移除, 此接口为空操作")]]
[[nodiscard]] inline message_snapshot snapshot_of(const operating_message& om) noexcept
{
    return message_snapshot{om.message_size(), static_cast<bool>(om), om.code()};
}

[[deprecated("文本已移除, 此接口恒返回空")]]
[[nodiscard]] inline std::string_view appended_since(
    const operating_message& om, const message_snapshot& snap) noexcept
{
    if (om.message_size() <= snap.size_)
    {
        return {};
    }
    std::string_view full = om.text();
    return full.substr(snap.size_);
}
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

[[deprecated("文本已移除, 此接口为空操作")]]
inline void om_clear_if_over(operating_message& om, size_t threshold) noexcept
{
    if (om.message_size() > threshold)
    {
        om.clear_message();
    }
}

// 构造一次失败：返回带码、级别、站点的错误对象；成功路径不调用
[[nodiscard]] inline operating_message om_failure(
    msg::code_tag code,
    msg_level level,
    std::source_location site = std::source_location::current()) noexcept
{
    operating_message message;
    message.write_failure(code, level, site);
    return message;
}
