#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "config/reflect_config.hpp"
#include "part/fnv1a.hpp"
#include "part/force_inline.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"
#include "part/type/void_any.hpp"

// foundation.hpp - 类型名 / 错误码 / 名字索引 / 偏移 / 授权
// 命名空间: reflect

namespace reflect {
namespace detail {

template<typename T>
constexpr std::string_view raw_type_name() noexcept
{
#if defined(_MSC_VER) && !defined(__clang__)
    return __FUNCSIG__;
#else
    return __PRETTY_FUNCTION__;
#endif
}

constexpr std::string_view strip_elaborated(std::string_view s) noexcept
{
    constexpr std::string_view tags[4] = {"struct ", "class ", "enum ", "union "};
    for (size_t i = 0; i < 4; ++i)
    {
        const std::string_view tag = tags[i];
        if (s.size() > tag.size() && s.substr(0, tag.size()) == tag)
        {
            return s.substr(tag.size());
        }
    }
    return s;
}

template<typename T>
constexpr std::string_view type_name_of() noexcept
{
    constexpr std::string_view raw = raw_type_name<T>();
#if defined(_MSC_VER) && !defined(__clang__)
    constexpr std::string_view key = "raw_type_name<";
#else
    constexpr std::string_view key = "T = ";
#endif
    constexpr size_t begin = raw.find(key);
    if (begin == std::string_view::npos)
    {
        return {};
    }
    constexpr size_t from = begin + key.size();
#if defined(_MSC_VER) && !defined(__clang__)
    size_t end = raw.rfind(">(");
    if (end == std::string_view::npos)
    {
        end = raw.rfind('>');
    }
#else
    size_t end = raw.find_first_of(";]", from);
#endif
    if (end == std::string_view::npos || end <= from)
    {
        return {};
    }
    return strip_elaborated(raw.substr(from, end - from));
}

// 以空字符结尾的静态副本, 供接受 const char* 的注册接口使用
template<typename T>
[[nodiscard]] const char* type_name_cstr() noexcept
{
    static const std::string buffer(type_name_of<T>());
    return buffer.c_str();
}

} // namespace detail
} // namespace reflect

// ============================================================================
// 反射错误码: 常量已统一在 part/operating_message.hpp 的 LCF_OM_ERROR_LIST 中定义,
// 此处不再重复定义常量, 仅导出列表与枚举表供查重/兼容使用。
// ============================================================================

#define LCF_REFLECT_ERROR_LIST(LCF_REFLECT_EXPAND_ERROR_ENTRY)                              \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_type_not_found,         "reflect_type_not_found")         \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_field_not_found,        "reflect_field_not_found")        \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_method_not_found,       "reflect_method_not_found")       \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_enum_not_found,         "reflect_enum_not_found")         \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_duplicate,              "reflect_duplicate")              \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_frozen,                 "reflect_frozen")                 \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_busy,                   "reflect_busy")                   \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_limit,                  "reflect_limit")                  \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_invalid_name,           "reflect_invalid_name")           \
    LCF_REFLECT_EXPAND_ERROR_ENTRY(reflect_aggregate_unsupported,  "reflect_aggregate_unsupported")

#define LCF_REFLECT_ERROR_ENTRY_EMIT_CODE(id, name) om_err_##id,
inline constexpr msg::code_tag om_reflect_error_codes[] = {LCF_REFLECT_ERROR_LIST(LCF_REFLECT_ERROR_ENTRY_EMIT_CODE)};
#undef LCF_REFLECT_ERROR_ENTRY_EMIT_CODE

// 反射码已全部并入 LCF_OM_ERROR_LIST 主目录, 此处仅自检本表内部不重复、非空码且不在用户池
inline constexpr bool reflect_codes_self_distinct() noexcept
{
    constexpr size_t n = sizeof(om_reflect_error_codes) / sizeof(om_reflect_error_codes[0]);
    for (size_t i = 0; i < n; ++i)
    {
        if (om_reflect_error_codes[i].code == 0u || (om_reflect_error_codes[i].code & om_user_pool_flag) != 0u)
        {
            return false;
        }
        for (size_t j = i + 1; j < n; ++j)
        {
            if (om_reflect_error_codes[i].code == om_reflect_error_codes[j].code)
            {
                return false;
            }
        }
    }
    return true;
}
static_assert(reflect_codes_self_distinct(), "duplicate reflect error code in LCF_REFLECT_ERROR_LIST");

namespace reflect {

using ::om_err_reflect_type_not_found;
using ::om_err_reflect_field_not_found;
using ::om_err_reflect_method_not_found;
using ::om_err_reflect_enum_not_found;
using ::om_err_reflect_duplicate;
using ::om_err_reflect_frozen;
using ::om_err_reflect_busy;
using ::om_err_reflect_limit;
using ::om_err_reflect_invalid_name;
using ::om_err_reflect_aggregate_unsupported;

// 反射错误码与库通用码共用全局目录查询, 支持 om / uint32_t 直接拿到英文标识与中文说明
[[nodiscard]] inline std::string_view error_name(uint32_t code) noexcept { return ::om_error_name(code); }
[[nodiscard]] inline std::string_view error_desc(uint32_t code) noexcept { return ::om_error_desc(code); }
[[nodiscard]] inline std::string_view error_name(const operating_message& om) noexcept { return ::om_error_name(om); }
[[nodiscard]] inline std::string_view error_desc(const operating_message& om) noexcept { return ::om_error_desc(om); }

namespace detail {

// 轻量失败消息构造: 只写码与级别, 不触发全局上报钩子 (热路径查重预检用)
// 需要走统一上报钩子的路径由调用点显式调 report_error / om_error_report 系列函数
inline operating_message failure(msg::code_tag code, msg_level level = msg_level::warn) noexcept
{
    operating_message message;
    message.write_failure(code.code, level, std::source_location::current());
    return message;
}

// 整码版本: 供非 msg::code_tag 的位掩码码使用
inline operating_message failure_code(uint32_t code, msg_level level = msg_level::warn) noexcept
{
    operating_message message;
    message.write_failure(code, level, std::source_location::current());
    return message;
}

// 非 abort 兜底上报: 写失败码并经统一钩子/last_error 上报, 附类型名/成员名现场, 零热路径开销
inline operating_message report(msg::code_tag code, const char* subject = nullptr, const char* item = nullptr,
                                size_t index = 0, msg_level level = msg_level::warn) noexcept
{
    return ::report_error(code, om_error_site{subject, item, index, std::source_location::current()}, level);
}

inline operating_message report_code(uint32_t code, const char* subject = nullptr, const char* item = nullptr,
                                     size_t index = 0, msg_level level = msg_level::warn) noexcept
{
    operating_message om = failure_code(code, level);
    return ::report_error(om, om_error_site{subject, item, index, std::source_location::current()});
}

inline operating_message report(uint32_t code, const char* subject = nullptr, const char* item = nullptr,
                                size_t index = 0, msg_level level = msg_level::warn) noexcept
{
    return report_code(code, subject, item, index, level);
}

} // namespace detail
} // namespace reflect

// ============================================================================
// 成员偏移量访问工具
// ============================================================================

namespace reflect {

// 私有成员偏移量描述
struct offset_desc
{
    const char* name;
    size_t offset;
    int type_id;
    uint32_t size;
    bool trivially_copyable;
};

namespace detail {

// 通过成员指针计算字节偏移 (不解引用对象指针; 与 ub_access 共享同一表示约定)
// 适用非虚继承下成员函数指针/数据成员指针 (Itanium / MSVC / MinGW 首字即字节偏移)
template<typename T, typename M>
LCF_FORCE_INLINE size_t offset_of(M T::*member) noexcept
{
    M T::* mptr = member;
    size_t raw = 0;
    constexpr size_t copy_n = sizeof(raw) < sizeof(mptr) ? sizeof(raw) : sizeof(mptr);
    std::memcpy(&raw, &mptr, copy_n);
    return raw;
}

// UB 反向构造成员指针, 突破私有访问限制 (仅用于非虚继承的标准偏移)
template<typename T, typename M>
LCF_FORCE_INLINE M& ub_access(T& obj, size_t offset) noexcept
{
    M T::*mptr = nullptr;
    size_t raw = offset;
    static_assert(sizeof(mptr) <= sizeof(raw),
                  "ub_access: member pointer larger than size_t on this ABI");
    std::memcpy(&mptr, &raw, sizeof(mptr));
    return obj.*mptr;
}

// 直接字节偏移访问 (对齐由调用方 offset 保证)
template<typename M>
LCF_FORCE_INLINE M& offset_access(void* obj, size_t offset) noexcept
{
    return *reinterpret_cast<M*>(static_cast<char*>(obj) + offset);
}

template<typename M>
LCF_FORCE_INLINE const M& offset_access(const void* obj, size_t offset) noexcept
{
    return *reinterpret_cast<const M*>(static_cast<const char*>(obj) + offset);
}

} // namespace detail
} // namespace reflect

// ============================================================================
// 名字索引: 开放寻址哈希表
// 名字指针由调用方持有 (storage 内由字符串池保证生命周期), 索引不拷贝字符串
// OOM 安全: rehash 失败原表完全不动, 不出现半初始化槽位
// ============================================================================

namespace reflect {
namespace detail {

struct name_entry
{
    uint64_t hash{0};
    const char* name{nullptr};
    uint32_t length{0};
    int32_t type_id{-1};    // >=0 有效; -1 墓碑或空槽 (空槽 length == 0)
};

class name_index
{
public:
    name_index() noexcept = default;
    name_index(const name_index&) = delete;
    name_index& operator=(const name_index&) = delete;

    name_index(name_index&& other) noexcept
        : table_(other.table_), cap_(other.cap_), size_(other.size_), tombstones_(other.tombstones_)
    {
        other.table_ = nullptr;
        other.cap_ = 0;
        other.size_ = 0;
        other.tombstones_ = 0;
    }

    name_index& operator=(name_index&& other) noexcept
    {
        if (this != &other)
        {
            release();
            table_ = other.table_;
            cap_ = other.cap_;
            size_ = other.size_;
            tombstones_ = other.tombstones_;
            other.table_ = nullptr;
            other.cap_ = 0;
            other.size_ = 0;
            other.tombstones_ = 0;
        }
        return *this;
    }

    ~name_index() noexcept { release(); }

    // 绑定名字; 同名同 id 幂等返回 true, 同名异 id 返回 false, 内存不足返回 false
    bool bind(std::string_view name, int type_id) noexcept
    {
        if (name.empty() || type_id <= 0) [[unlikely]]
        {
            return false;
        }
        if (table_ == nullptr || (size_ + tombstones_ + 1) * 10 >= cap_ * 7) [[unlikely]]
        {
            const size_t next_cap = (table_ == nullptr) ? 64 : cap_ * 2;
            if (!rehash(next_cap))
            {
                return false;
            }
        }

        const uint64_t h = fnv1a_runtime(name.data(), name.size());
        const uint32_t len = static_cast<uint32_t>(name.size());
        size_t slot = static_cast<size_t>(h) & (cap_ - 1);
        size_t tomb = cap_;
        size_t stop = cap_;
        for (size_t probe = 0; probe < cap_; ++probe)
        {
            const name_entry& e = table_[slot];
            if (e.length == 0)
            {
                stop = slot;
                break;
            }
            if (e.type_id < 0)
            {
                if (tomb == cap_)
                {
                    tomb = slot;
                }
            }
            else if (e.hash == h && e.length == len
                     && std::memcmp(e.name, name.data(), len) == 0)
            {
                return e.type_id == type_id;
            }
            slot = (slot + 1) & (cap_ - 1);
        }
        (void)stop;

        const size_t target = (tomb != cap_) ? tomb : slot;
        name_entry& dst = table_[target];
        if (dst.length != 0 && dst.type_id < 0)
        {
            --tombstones_;
        }
        dst.hash = h;
        dst.name = name.data();
        dst.length = len;
        dst.type_id = type_id;
        ++size_;
        return true;
    }

    // 改名; 新名被其他 id 占用返回 false, 失败时保留原名
    bool rebind(std::string_view old_name, std::string_view new_name, int type_id) noexcept
    {
        if (old_name.empty() || new_name.empty() || type_id <= 0)
        {
            return false;
        }
        const int occupied = resolve(new_name);
        if (occupied >= 0 && occupied != type_id)
        {
            return false;
        }
        if (old_name == new_name)
        {
            return resolve(old_name) == type_id || bind(new_name, type_id);
        }
        if (!unbind(old_name))
        {
            return false;
        }
        if (!bind(new_name, type_id))
        {
            (void)bind(old_name, type_id);
            return false;
        }
        return true;
    }

    // 解绑; 槽位留墓碑以维持探测链
    bool unbind(std::string_view name) noexcept
    {
        name_entry* e = find_entry_mut(name);
        if (e == nullptr || e->type_id < 0)
        {
            return false;
        }
        e->type_id = -1;
        --size_;
        ++tombstones_;
        return true;
    }

    // 查询; 未绑定返回 -1
    [[nodiscard]] int resolve(std::string_view name) const noexcept
    {
        const name_entry* e = find_entry(name);
        return (e == nullptr || e->type_id < 0) ? -1 : e->type_id;
    }

    // 查找已绑定名字的字符串指针 (驻留池指针), 未找到返回 nullptr
    [[nodiscard]] const char* find_name(std::string_view name) const noexcept
    {
        const name_entry* e = find_entry(name);
        return (e == nullptr || e->type_id < 0) ? nullptr : e->name;
    }

    [[nodiscard]] size_t size() const noexcept { return size_; }
    [[nodiscard]] size_t capacity() const noexcept { return cap_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    // 清空所有条目, 释放底层表 (下次 bind 时按需重建)
    void clear() noexcept
    {
        release();
    }

private:
    void release() noexcept
    {
        delete[] table_;
        table_ = nullptr;
        cap_ = 0;
        size_ = 0;
        tombstones_ = 0;
    }

    [[nodiscard]] const name_entry* find_entry(std::string_view name) const noexcept
    {
        if (name.empty() || table_ == nullptr || cap_ == 0)
        {
            return nullptr;
        }
        const uint64_t h = fnv1a_runtime(name.data(), name.size());
        const uint32_t len = static_cast<uint32_t>(name.size());
        size_t slot = static_cast<size_t>(h) & (cap_ - 1);
        for (size_t probe = 0; probe < cap_; ++probe)
        {
            const name_entry& e = table_[slot];
            if (e.length == 0)
            {
                return nullptr;
            }
            if (e.type_id >= 0 && e.hash == h && e.length == len
                && std::memcmp(e.name, name.data(), len) == 0)
            {
                return &e;
            }
            slot = (slot + 1) & (cap_ - 1);
        }
        return nullptr;
    }

    [[nodiscard]] name_entry* find_entry_mut(std::string_view name) noexcept
    {
        return const_cast<name_entry*>(find_entry(name));
    }

    static void insert_raw(name_entry* table, size_t cap, const name_entry& e) noexcept
    {
        size_t slot = static_cast<size_t>(e.hash) & (cap - 1);
        while (table[slot].length != 0)
        {
            slot = (slot + 1) & (cap - 1);
        }
        table[slot] = e;
    }

    // 重建表; 容量必须为 2 的幂且大于现有条目数; 分配失败原表不动返回 false
    bool rehash(size_t capacity) noexcept
    {
        if (capacity < 16 || (capacity & (capacity - 1)) != 0)
        {
            return false;
        }
        name_entry* next = new (std::nothrow) name_entry[capacity]();
        if (next == nullptr)
        {
            return false;
        }
        size_t kept = 0;
        for (size_t i = 0; i < cap_; ++i)
        {
            const name_entry& e = table_[i];
            if (e.length == 0 || e.type_id < 0)
            {
                continue;
            }
            insert_raw(next, capacity, e);
            ++kept;
        }
        release();
        table_ = next;
        cap_ = capacity;
        size_ = kept;
        tombstones_ = 0;
        return true;
    }

    name_entry* table_{nullptr};
    size_t cap_{0};
    size_t size_{0};
    size_t tombstones_{0};
};

} // namespace detail
} // namespace reflect

// ============================================================================
// 私有成员授权入口
// 类内写 template<typename> friend struct ::reflect::reflect_access;
// 类外特化 reflect_access<T>, 提供 fields() / methods() / static_methods()
// ============================================================================

namespace reflect {

template<typename Cls>
struct reflect_access;

namespace detail {

template<typename T>
concept has_access_fields = requires { reflect_access<T>::fields(); };

template<typename T>
concept has_access_methods = requires { reflect_access<T>::methods(); };

template<typename T>
concept has_access_static_methods = requires { reflect_access<T>::static_methods(); };

// 类内自定义字段元数据探测: 类内提供 static auto reflect_fields() -> 元组 { {"名", &T::成员}, ... }
template<typename T>
concept has_member_reflect_fields = requires { T::reflect_fields(); };

} // namespace detail
} // namespace reflect
