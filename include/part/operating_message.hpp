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
#include <new>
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

[[nodiscard]] constexpr uint32_t om_pool_of(uint32_t code) noexcept
{
    return (code >> 13u) & 1u;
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
    LCF_OM_EXPAND_ERROR_ENTRY(task_body_faulted,     "thread_task_body_faulted", "任务体执行异常")                       \
    LCF_OM_EXPAND_ERROR_ENTRY(busy,                  "thread_busy",               "资源繁忙")                           \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_type_not_found,        "reflect_type_not_found",        "反射类型未找到")          \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_field_not_found,       "reflect_field_not_found",       "反射字段未找到")          \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_method_not_found,      "reflect_method_not_found",      "反射方法未找到")          \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_enum_not_found,        "reflect_enum_not_found",        "反射枚举未找到")          \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_duplicate,             "reflect_duplicate",             "反射定义重复")            \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_frozen,                "reflect_frozen",                "反射已冻结不可写")        \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_busy,                  "reflect_busy",                  "反射类型正在使用")        \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_limit,                 "reflect_limit",                 "反射数量超限")            \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_invalid_name,          "reflect_invalid_name",          "反射名称非法")            \
    LCF_OM_EXPAND_ERROR_ENTRY(reflect_aggregate_unsupported, "reflect_aggregate_unsupported", "聚合类型含不支持自动反射的成员")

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

// === 库错误码目录 (编译期常量, 仅收录 bit13=0 的库码) ===
struct om_error_entry
{
    uint32_t code;
    std::string_view name;
    std::string_view description;
};

#define LCF_OM_ERROR_ENTRY_CATALOG_ROW(id, name, desc) {om_err_##id.code, name, desc},
inline constexpr om_error_entry om_error_catalog[] = {
    LCF_OM_ERROR_LIST(LCF_OM_ERROR_ENTRY_CATALOG_ROW)
};
#undef LCF_OM_ERROR_ENTRY_CATALOG_ROW

inline constexpr size_t om_error_catalog_count =
    sizeof(om_error_catalog) / sizeof(om_error_catalog[0]);

[[nodiscard]] constexpr bool om_catalog_codes_unique() noexcept
{
    for (size_t i = 0; i < om_error_catalog_count; ++i)
    {
        for (size_t j = i + 1; j < om_error_catalog_count; ++j)
        {
            if (om_error_catalog[i].code == om_error_catalog[j].code)
            {
                return false;
            }
        }
    }
    return true;
}

[[nodiscard]] constexpr bool om_catalog_names_unique() noexcept
{
    for (size_t i = 0; i < om_error_catalog_count; ++i)
    {
        for (size_t j = i + 1; j < om_error_catalog_count; ++j)
        {
            if (om_error_catalog[i].name == om_error_catalog[j].name)
            {
                return false;
            }
        }
    }
    return true;
}

static_assert(om_catalog_codes_unique(), "duplicate error code in catalog");
static_assert(om_catalog_names_unique(), "duplicate error name in catalog");

// === 用户错误码独立表 (仅收 bit13=1 的用户码, 自持有字符串, 与库表物理分离) ===
// 线程约定与项目一致: 模块自身不加锁; 注册/注销在单线程阶段进行, 运行期只读查询
namespace om_detail
{
    [[nodiscard]] inline operating_message make_fail(msg::code_tag code, msg_level level = msg_level::error) noexcept
    {
        operating_message om;
        om.write_failure(code.code, level);
        return om;
    }

    struct user_entry
    {
        uint32_t code{0};
        size_t name_len{0};
        size_t desc_len{0};
        char* name{nullptr};
        char* desc{nullptr};
    };

    [[nodiscard]] inline char* dup_cstr(std::string_view sv) noexcept
    {
        if (sv.size() == static_cast<size_t>(-1)) [[unlikely]]
        {
            return nullptr;
        }
        char* p = new (std::nothrow) char[sv.size() + 1];
        if (p == nullptr) [[unlikely]]
        {
            return nullptr;
        }
        if (!sv.empty())
        {
            std::memcpy(p, sv.data(), sv.size());
        }
        p[sv.size()] = '\0';
        return p;
    }

    struct user_table
    {
        user_entry* items{nullptr};
        size_t size{0};
        size_t capacity{0};
        uint32_t slots_[8192]{};  // low (1..8191) -> items 下标+1, 0 表示空, 按码 O(1) 直查

        user_table() noexcept = default;
        user_table(const user_table&) = delete;
        user_table& operator=(const user_table&) = delete;

        ~user_table() noexcept { clear_all(); }

        void clear_all() noexcept
        {
            for (size_t i = 0; i < size; ++i)
            {
                delete[] items[i].name;
                delete[] items[i].desc;
            }
            delete[] items;
            items = nullptr;
            size = 0;
            capacity = 0;
            for (size_t i = 0; i < 8192; ++i) { slots_[i] = 0; }
        }

        [[nodiscard]] bool grow() noexcept
        {
            const size_t new_cap = capacity == 0 ? 16 : (capacity * 2 > capacity ? capacity * 2 : 0);
            if (new_cap == 0) [[unlikely]]
            {
                return false;
            }
            user_entry* next = new (std::nothrow) user_entry[new_cap];
            if (next == nullptr) [[unlikely]]
            {
                return false;
            }
            for (size_t i = 0; i < size; ++i)
            {
                next[i] = items[i];
            }
            delete[] items;
            items = next;
            capacity = new_cap;
            return true;
        }

        [[nodiscard]] size_t find_by_code(uint32_t code) const noexcept
        {
            const uint32_t low = code & 0x1FFFu;
            if (low == 0) [[unlikely]] { return size; }
            const uint32_t p1 = slots_[low];
            if (p1 == 0 || p1 > size) [[unlikely]] { return size; }
            return (items[p1 - 1].code == code) ? static_cast<size_t>(p1 - 1) : size;
        }

        [[nodiscard]] size_t find_by_name(std::string_view name) const noexcept
        {
            for (size_t i = 0; i < size; ++i)
            {
                if (items[i].name_len == name.size() &&
                    (name.empty() || std::memcmp(items[i].name, name.data(), name.size()) == 0))
                {
                    return i;
                }
            }
            return size;
        }

        [[nodiscard]] bool update_desc(user_entry& e, std::string_view desc) noexcept
        {
            char* nd = dup_cstr(desc);
            if (nd == nullptr) [[unlikely]]
            {
                return false;
            }
            delete[] e.desc;
            e.desc = nd;
            e.desc_len = desc.size();
            return true;
        }
    };

    inline user_table& user_table_instance() noexcept
    {
        static user_table table{};
        return table;
    }

    [[nodiscard]] inline uint32_t normalize_user_low(uint32_t hint) noexcept
    {
        const uint32_t low = hint & 0x1FFFu;
        return low == 0u ? 1u : low;
    }

    // 分配不与任何用户码冲突的码位; 碰撞时线性探测消解, 绝不触碰库池
    [[nodiscard]] inline operating_message store_user_entry(
        uint32_t code_hint, std::string_view name, std::string_view desc,
        bool dedupe_name, uint32_t& out_code, bool update_by_code) noexcept
    {
        user_table& tbl = user_table_instance();
        if (dedupe_name)
        {
            const size_t by_name = tbl.find_by_name(name);
            if (by_name != tbl.size)
            {
                if (!tbl.update_desc(tbl.items[by_name], desc)) [[unlikely]]
                {
                    return make_fail(om_err_out_of_memory);
                }
                out_code = tbl.items[by_name].code;
                return operating_message{};
            }
        }
        else
        {
            const uint32_t hinted = normalize_user_low(code_hint) | om_user_pool_flag;
            const size_t by_code = tbl.find_by_code(hinted);
            if (update_by_code && by_code != tbl.size)
            {
                if (!tbl.update_desc(tbl.items[by_code], desc)) [[unlikely]]
                {
                    return make_fail(om_err_out_of_memory);
                }
                out_code = tbl.items[by_code].code;
                return operating_message{};
            }
        }

        uint32_t low = normalize_user_low(code_hint);
        uint32_t chosen = low | om_user_pool_flag;
        bool found = false;
        for (size_t probe = 0; probe < 0x1FFFu; ++probe)
        {
            if (tbl.find_by_code(chosen) == tbl.size)
            {
                found = true;
                break;
            }
            ++low;
            if (low > 0x1FFFu)
            {
                low = 1u;
            }
            chosen = low | om_user_pool_flag;
        }
        if (!found) [[unlikely]]
        {
            return make_fail(om_err_capacity_exceeded);
        }

        if (tbl.size >= tbl.capacity && !tbl.grow()) [[unlikely]]
        {
            return make_fail(om_err_out_of_memory);
        }
        char* owned_name = dup_cstr(name);
        if (owned_name == nullptr) [[unlikely]]
        {
            return make_fail(om_err_out_of_memory);
        }
        char* owned_desc = dup_cstr(desc);
        if (owned_desc == nullptr) [[unlikely]]
        {
            delete[] owned_name;
            return make_fail(om_err_out_of_memory);
        }

        user_entry& dst = tbl.items[tbl.size++];
        dst.code = chosen;
        dst.name = owned_name;
        dst.name_len = name.size();
        dst.desc = owned_desc;
        dst.desc_len = desc.size();
        tbl.slots_[chosen & 0x1FFFu] = static_cast<uint32_t>(tbl.size);
        out_code = chosen;
        return operating_message{};
    }
}

// 上报现场上下文 (字符串须长生命周期, 如静态类型名或字符串池指针, 不可指向临时缓冲)
struct om_error_site
{
    const char* subject{nullptr};  // 上下文主体 (如类型名)
    const char* item{nullptr};     // 上下文条目 (如字段名)
    size_t index{0};               // 附加数值 (下标或请求字节数)
    std::source_location loc{std::source_location::current()};
};

using om_error_hook = void (*)(const operating_message& om, const om_error_site& site, void* user) noexcept;

namespace om_detail
{
    inline om_error_hook& hook_slot() noexcept
    {
        static om_error_hook hook = nullptr;
        return hook;
    }

    inline void*& hook_user_slot() noexcept
    {
        static void* user = nullptr;
        return user;
    }
}

struct om_error_record
{
    operating_message om{};
    om_error_site site{};
};

[[nodiscard]] inline om_error_record& om_last_error_slot() noexcept
{
    static om_error_record rec{};
    return rec;
}

inline void set_om_error_hook(om_error_hook hook, void* user = nullptr) noexcept
{
    om_detail::hook_user_slot() = user;
    om_detail::hook_slot() = hook;
}

[[nodiscard]] inline om_error_hook get_om_error_hook() noexcept
{
    return om_detail::hook_slot();
}

[[nodiscard]] inline const om_error_record& last_om_error() noexcept
{
    return om_last_error_slot();
}

// 统一上报入口: 只在失败路径调用; 不改动 operating_message 热路径
inline operating_message report_error(msg::code_tag code, const om_error_site& site = {},
                                      msg_level level = msg_level::error) noexcept
{
    operating_message om;
    om.write_failure(code.code, level, site.loc);
    om_last_error_slot() = om_error_record{om, site};
    if (const om_error_hook hook = om_detail::hook_slot()) [[unlikely]]
    {
        hook(om, site, om_detail::hook_user_slot());
    }
    return om;
}

inline operating_message report_error(const operating_message& om,
                                      const om_error_site& site = {}) noexcept
{
    if (om.ok())
    {
        return om;
    }
    om_last_error_slot() = om_error_record{om, site};
    if (const om_error_hook hook = om_detail::hook_slot()) [[unlikely]]
    {
        hook(om, site, om_detail::hook_user_slot());
    }
    return om;
}

// === 用户码登记/查询接口 (均可选使用: 不登记也能正常创建与传递用户 om) ===

[[nodiscard]] constexpr uint32_t om_pool_of(const operating_message& om) noexcept
{
    return (om.code() >> 13u) & 1u;
}

// 直接构造用户错误 om (不登记即可用): 强制置 bit13 落入用户池, 绝不与库码相等
[[nodiscard]] inline operating_message make_user_error(
    uint32_t code, msg_level level = msg_level::error) noexcept
{
    operating_message om;
    om.write_failure((code | om_user_pool_flag) & 0x3FFFu, level);
    return om;
}

namespace om_detail
{
    // 按指定用户码位登记/更新中文描述 (必要时同名顺延新码位)
    [[nodiscard]] inline operating_message register_desc_for_code(
        uint32_t raw_code, std::string_view description, uint32_t* out_code) noexcept
    {
        uint32_t final_code = (raw_code & 0x1FFFu);
        if (final_code == 0u) { final_code = 1u; }
        operating_message status = store_user_entry(
            final_code, "user_error", description, false, final_code, true);
        if (out_code != nullptr)
        {
            *out_code = final_code;
        }
        return status;
    }
}

// 按已有错误码 om 补上中文描述 (只写用户表, 绝不改库码描述; 同码已登记则更新描述)
[[nodiscard]] inline operating_message om_register_user_error(
    const operating_message& om, std::string_view description, uint32_t* out_code = nullptr) noexcept
{
    return om_detail::register_desc_for_code(om.code(), description, out_code);
}

// 按数值码位补中文描述 (自动强制 bit13 入用户池)
[[nodiscard]] inline operating_message om_register_user_error(
    uint32_t code, std::string_view description, uint32_t* out_code = nullptr) noexcept
{
    return om_detail::register_desc_for_code(code, description, out_code);
}

// 按名称分配/复用一个不碰撞的用户码并登记中文描述 (适合模块初始化阶段注册)
[[nodiscard]] inline operating_message om_register_user_error(
    std::string_view name, std::string_view description, uint32_t* out_code) noexcept
{
    if (name.empty() || out_code == nullptr)
    {
        return om_detail::make_fail(om_err_invalid_argument);
    }
    const uint32_t hint = static_cast<uint32_t>(fnv1a_runtime(name.data(), name.size()) & 0x1FFFu);
    uint32_t final_code = hint;
    operating_message status = om_detail::store_user_entry(
        hint, name, description, true, final_code, false);
    *out_code = final_code;
    return status;
}

// 一步分配并返回用户码 (失败返回 0)
[[nodiscard]] inline uint32_t om_alloc_user_error_code(
    std::string_view name, std::string_view description) noexcept
{
    uint32_t code = 0;
    operating_message status = om_register_user_error(name, description, &code);
    return status.ok() ? code : 0u;
}

[[nodiscard]] inline bool om_unregister_user_error(uint32_t code) noexcept
{
    if ((code & om_user_pool_flag) == 0u)
    {
        return false;
    }
    om_detail::user_table& tbl = om_detail::user_table_instance();
    const size_t idx = tbl.find_by_code(code);
    if (idx == tbl.size)
    {
        return false;
    }
    delete[] tbl.items[idx].name;
    delete[] tbl.items[idx].desc;
    --tbl.size;
    if (idx != tbl.size)
    {
        tbl.items[idx] = tbl.items[tbl.size];
        tbl.slots_[tbl.items[idx].code & 0x1FFFu] = static_cast<uint32_t>(idx + 1);
    }
    tbl.slots_[code & 0x1FFFu] = 0u;
    tbl.items[tbl.size] = om_detail::user_entry{};
    return true;
}

[[nodiscard]] inline bool om_is_user_error_registered(uint32_t code) noexcept
{
    if ((code & om_user_pool_flag) == 0u)
    {
        return false;
    }
    const om_detail::user_table& tbl = om_detail::user_table_instance();
    return tbl.find_by_code(code) != tbl.size;
}

[[nodiscard]] inline size_t om_user_error_count() noexcept
{
    return om_detail::user_table_instance().size;
}

// === 中文描述与名称查询: 按 bit13 分流到库表或用户表, 互不跨池 ===

#define LCF_OM_NAME_CASE(id, name, desc) case om_err_##id.code: return std::string_view(name);
#define LCF_OM_DESC_CASE(id, name, desc) case om_err_##id.code: return std::string_view(desc);

[[nodiscard]] inline std::string_view om_error_name(uint32_t code) noexcept
{
    if (code == 0u)
    {
        return "ok";
    }
    if ((code & om_user_pool_flag) != 0u)
    {
        const om_detail::user_table& tbl = om_detail::user_table_instance();
        const size_t idx = tbl.find_by_code(code);
        return idx != tbl.size ? std::string_view(tbl.items[idx].name, tbl.items[idx].name_len)
                               : std::string_view("user_error");
    }
    switch (code)
    {
        LCF_OM_ERROR_LIST(LCF_OM_NAME_CASE)
        default: break;
    }
    return "unknown";
}

[[nodiscard]] inline std::string_view om_error_desc(uint32_t code) noexcept
{
    if (code == 0u)
    {
        return "成功";
    }
    if ((code & om_user_pool_flag) != 0u)
    {
        const om_detail::user_table& tbl = om_detail::user_table_instance();
        const size_t idx = tbl.find_by_code(code);
        if (idx == tbl.size)
        {
            return "用户自定义错误";
        }
        return tbl.items[idx].desc_len != 0
            ? std::string_view(tbl.items[idx].desc, tbl.items[idx].desc_len)
            : std::string_view("用户自定义错误");
    }
    switch (code)
    {
        LCF_OM_ERROR_LIST(LCF_OM_DESC_CASE)
        default: break;
    }
    return "未知错误";
}

#undef LCF_OM_NAME_CASE
#undef LCF_OM_DESC_CASE

[[nodiscard]] inline std::string_view om_error_name(const operating_message& om) noexcept
{
    return om.ok() ? std::string_view("ok") : om_error_name(om.code());
}

[[nodiscard]] inline std::string_view om_error_desc(const operating_message& om) noexcept
{
    return om.ok() ? std::string_view("成功") : om_error_desc(om.code());
}

[[nodiscard]] inline const char* om_error_name_cstr(uint32_t code) noexcept
{
    return om_error_name(code).data();
}

[[nodiscard]] inline const char* om_error_desc_cstr(uint32_t code) noexcept
{
    return om_error_desc(code).data();
}

[[nodiscard]] inline const char* om_error_desc_cstr(const operating_message& om) noexcept
{
    return om_error_desc(om).data();
}

// 可选挂载的中文打印钩子: set_om_error_hook(&om_print_chinese_hook)
inline void om_print_chinese_hook(const operating_message& om,
                                  const om_error_site& site, void*) noexcept
{
    if (om.ok())
    {
        return;
    }
    const std::string_view en = om_error_name(om);
    const std::string_view cn = om_error_desc(om);
    std::fprintf(stderr, "[OM] %.*s (%.*s, code=%u, level=%d",
                 static_cast<int>(cn.size()), cn.data(),
                 static_cast<int>(en.size()), en.data(),
                 om.code(), static_cast<int>(om.level()));
    if (site.subject != nullptr)
    {
        std::fprintf(stderr, ", subject=%s", site.subject);
    }
    if (site.item != nullptr)
    {
        std::fprintf(stderr, ", item=%s", site.item);
    }
    if (site.index != 0)
    {
        std::fprintf(stderr, ", index=%zu", site.index);
    }
    std::fprintf(stderr, ") %s:%u\n", site.loc.file_name(),
                 static_cast<unsigned>(site.loc.line()));
}

namespace msg
{
    // 不 abort: 断言失败转为错误上报, 返回 false 供调用方短路
    inline void fail_(std::string_view what,
                                   std::source_location loc) noexcept
    {
        (void)what;
        report_error(om_err_internal_invariant, om_error_site{nullptr, nullptr, 0, loc});
    }

    [[nodiscard]] inline bool expect_ok(const operating_message& om,
                          std::source_location loc = std::source_location::current()) noexcept
    {
        if (!static_cast<bool>(om)) [[unlikely]]
        {
            report_error(om, om_error_site{"expect_ok", nullptr, 0, loc});
            return false;
        }
        return true;
    }

    [[nodiscard]] inline bool expect_code(const operating_message& om, uint32_t expected,
                             std::source_location loc = std::source_location::current()) noexcept
    {
        if (!om.is_code(expected)) [[unlikely]]
        {
            report_error(om, om_error_site{"expect_code", nullptr, expected, loc});
            return false;
        }
        return true;
    }

    [[nodiscard]] inline bool expect_fail(const operating_message& om,
                            std::source_location loc = std::source_location::current()) noexcept
    {
        if (static_cast<bool>(om)) [[unlikely]]
        {
            report_error(om_err_internal_invariant, om_error_site{"expect_fail", nullptr, 0, loc});
            return false;
        }
        return true;
    }

    // 全库不触发 trap / abort / 终止进程: 走统一上报钩子 (含用户断点回调) 后正常返回
    LCF_FORCE_INLINE void debug_break() noexcept
    {
        ::report_error(om_err_internal_invariant, om_error_site{"msg::debug_break", nullptr, 0, std::source_location::current()});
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
