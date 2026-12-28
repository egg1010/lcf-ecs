#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <new>
#include <source_location>
#include <functional>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "config/reflect_config.hpp"
#include "part/dense.hpp"
#include "part/fnv1a.hpp"
#include "part/force_inline.hpp"
#include "part/stable_array.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"
#include "part/type/void_any.hpp"
#include "reflection/base/foundation.hpp"
#include "reflection/base/type_ops.hpp"
#include "reflection/base/invoke.hpp"
#include "reflection/base/meta.hpp"
#include "reflection/base/aggregate.hpp"

// storage.hpp - 反射注册存储: 字段/方法/枚举/基类/转换, 无数量硬上限, 无 abort, 事务发布
// 命名空间: reflect

namespace reflect {

namespace detail {

template<typename T>
struct is_std_array : std::false_type {};

template<typename U, size_t N>
struct is_std_array<std::array<U, N>> : std::true_type {};

template<typename T>
inline constexpr bool is_std_array_v = is_std_array<std::remove_cv_t<T>>::value;

template<typename T>
struct std_array_traits;

template<typename U, size_t N>
struct std_array_traits<std::array<U, N>>
{
    using element = U;
    static constexpr size_t size = N;
};

template<typename T>
using std_array_element_t = typename std_array_traits<std::remove_cv_t<T>>::element;

template<typename T>
inline constexpr size_t std_array_size_v = std_array_traits<std::remove_cv_t<T>>::size;

template<typename T, bool IsStdArray = is_std_array_v<T>>
struct array_base_element
{
    using type = std::remove_all_extents_t<T>;
};

template<typename T>
struct array_base_element<T, true>
{
    using type = std_array_element_t<T>;
};

template<typename T>
using array_element_of_t = typename array_base_element<T>::type;

template<typename T>
inline constexpr bool is_c_array_rank_le4_v =
    std::is_array_v<T> && std::extent_v<T, 0> > 0 && std::rank_v<T> >= 1 && std::rank_v<T> <= 4;

template<typename T>
concept array_field_type = (std::is_bounded_array_v<T> && std::extent_v<T, 0> > 0) || is_std_array_v<T>;

template<typename M>
concept member_object_pointer = std::is_member_object_pointer_v<M>;

template<typename T>
concept destructible_here = requires(T* p)
{
    p->~T();
};

inline constexpr uint8_t field_flags_of(bool is_const, bool is_private) noexcept
{
    uint8_t f = 0;
    if (is_const) { f |= field_flag_const; }
    if (is_private) { f |= field_flag_private; }
    return f;
}

template<typename T>
inline void ensure_field_ops() noexcept
{
    using bare_t = std::remove_cv_t<T>;
    if constexpr ((std::is_trivially_copyable_v<bare_t> || std::is_copy_constructible_v<bare_t>) && !std::is_array_v<bare_t>)
    {
        (void)detail::global_ops().register_type_ops<bare_t>();
    }
}

template<typename MFnType>
const int* method_arg_type_ids() noexcept
{
    constexpr size_t n = std::tuple_size_v<typename mfn_traits<MFnType>::args_tuple>;
    if constexpr (n == 0)
    {
        return nullptr;
    }
    else
    {
        return static_arg_ids_array<MFnType>().data();
    }
}

template<typename MFnType>
dense<int> make_arg_type_ids() noexcept
{
    return arg_ids_maker<MFnType>::make();
}

template<typename R>
void fill_return_kind(method_meta& mm) noexcept
{
    if constexpr (std::is_void_v<R>) { mm.return_kind = method_return_void; }
    else if constexpr (std::is_reference_v<R>) { mm.return_kind = method_return_ref; }
    else { mm.return_kind = method_return_value; }
    if constexpr (std::is_reference_v<R>) { mm.return_is_const = std::is_const_v<std::remove_reference_t<R>>; }
}

template<typename Sig>
struct fn_arity;

template<typename R, typename... Args>
struct fn_arity<R(Args...)> : std::integral_constant<size_t, sizeof...(Args)> {};

template<typename R, typename... Args>
struct fn_arity<R(Args...) noexcept> : std::integral_constant<size_t, sizeof...(Args)> {};

template<typename Sig>
struct fn_return_of;

template<typename R, typename... Args>
struct fn_return_of<R(Args...)> { using type = R; };

template<typename R, typename... Args>
struct fn_return_of<R(Args...) noexcept> { using type = R; };

template<typename Sig>
struct fn_args_tuple;

template<typename R, typename... Args>
struct fn_args_tuple<R(Args...)> { using type = std::tuple<Args...>; };

template<typename R, typename... Args>
struct fn_args_tuple<R(Args...) noexcept> { using type = std::tuple<Args...>; };

template<typename Tup, size_t... Is>
const std::array<int, sizeof...(Is)>& static_tuple_arg_ids_impl(std::index_sequence<Is...>) noexcept
{
    static const std::array<int, sizeof...(Is)> ids{
        type_id::get_type_id<canonical_type_t<std::tuple_element_t<Is, Tup>>>()...};
    return ids;
}

template<typename Tup>
const int* static_tuple_arg_ids() noexcept
{
    constexpr size_t n = std::tuple_size_v<Tup>;
    if constexpr (n == 0) { return nullptr; }
    else { return static_tuple_arg_ids_impl<Tup>(std::make_index_sequence<n>{}).data(); }
}

template<typename FnType>
void fill_static_signature(method_meta& mm) noexcept
{
    using sig = std::remove_pointer_t<FnType>;
    using rt = typename fn_return_of<sig>::type;
    using tup = typename fn_args_tuple<sig>::type;
    mm.arg_count = static_cast<uint32_t>(fn_arity<sig>::value);
    mm.return_type_id = return_type_id<rt>();
    mm.arg_type_ids = static_tuple_arg_ids<tup>();
    mm.is_static = true;
    fill_return_kind<rt>(mm);
}

// 确保 dense<int> 至少有 n 项可用 (新增项填 -1), 失败返回 false 不中断程序
[[nodiscard]] inline bool ensure_int_slots(dense<int>& v, size_t n) noexcept
{
    if (v.size() >= n) { return true; }
    v.increase_capacity(n);
    while (v.size() < n)
    {
        const size_t before = v.size();
        v.emplace_back(-1);
        if (v.size() != before + 1) { return false; }
    }
    return true;
}

inline constexpr size_t max_field_offset = static_cast<size_t>(std::numeric_limits<ptrdiff_t>::max());

} // namespace detail

class storage
{
public:
    stable_array<type_meta*> type_entries_;

    storage() noexcept = default;
    [[nodiscard]] uint64_t meta_epoch() const noexcept { return meta_epoch_; }

    // 本类型局部元数据版本: 仅当本类型字段/继承关系或祖先字段变化时变化, 供扁平缓存按需失效
    [[nodiscard]] uint64_t type_local_version(int tid) const noexcept
    {
        type_meta* m = (tid > 0 && static_cast<size_t>(tid) < type_entries_.size()) ? type_entries_[static_cast<size_t>(tid)] : nullptr;
        return (m != nullptr && m->local_version != 0) ? m->local_version : 1;
    }

    template<typename T>
    operating_message reserve_fields(size_t count) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        if (!m->fields.reserve(count) || !m->field_names.reserve(count))
        {
            return detail::report(om_err_out_of_memory, m->name, nullptr, count, msg_level::error);
        }
        return {};
    }

    template<typename T>
    operating_message reserve_methods(size_t count) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        if (!m->methods.reserve(count) || !m->method_names.reserve(count))
        {
            return detail::report(om_err_out_of_memory, m->name, nullptr, count, msg_level::error);
        }
        return {};
    }

    ~storage() noexcept
    {
        for (size_t i = 0; i < type_entries_.size(); ++i)
        {
            delete type_entries_[i];
            type_entries_[i] = nullptr;
        }
        for (size_t i = 0; i < enum_entries_.size(); ++i)
        {
            delete enum_entries_[i];
            enum_entries_[i] = nullptr;
        }
        for (size_t i = 0; i < arena_pages_.size(); ++i)
        {
            delete[] arena_pages_[i];
            arena_pages_[i] = nullptr;
        }
        arena_pages_.clear();
        owned_names_.clear();
    }

    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    storage(storage&&) = delete;
    storage& operator=(storage&&) = delete;

    // === 类型注册 ===

    template<typename T>
    operating_message register_type(const char* name) noexcept
    {
        return register_type_impl<T, true>(name);
    }

    template<typename T>
    operating_message register_type_only(const char* name) noexcept
    {
        return register_type_impl<T, false>(name);
    }

    // === 字段注册 ===

    template<typename T, typename M>
    operating_message register_field_runtime(const char* name, M T::* ptr,
        const std::source_location& loc = std::source_location::current()) noexcept
    {
        (void)loc;
        if constexpr (detail::array_field_type<M>)
        {
            return register_array_field_runtime<T, M>(name, ptr);
        }
        else
        {
            return register_scalar_field<T, M>(name, ptr);
        }
    }

    template<typename T, typename M>
        requires (detail::member_object_pointer<M T::*> && detail::array_field_type<M>)
    operating_message register_array_field_runtime(const char* name, M T::* ptr,
        const std::source_location& loc = std::source_location::current()) noexcept
    {
        (void)loc;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }

        using raw_m = std::remove_cv_t<M>;
        using element_type = detail::array_element_of_t<raw_m>;
        constexpr size_t r_dim = std::is_array_v<raw_m> ? std::rank_v<raw_m> : size_t{1};
        static_assert(r_dim >= 1);
        size_t dims[r_dim]{};
        if constexpr (std::is_array_v<raw_m>)
        {
            fill_ext_size<raw_m>(dims, std::make_index_sequence<r_dim>{});
        }
        else
        {
            dims[0] = detail::std_array_size_v<raw_m>;
        }

        size_t total = 1;
        for (size_t i = 0; i < r_dim; ++i)
        {
            if (dims[i] == 0 || total > std::numeric_limits<size_t>::max() / dims[i])
            {
                return detail::report(om_err_out_of_range, m->name, name);
            }
            total *= dims[i];
        }

        std::array<size_t, 4> ext4{0, 0, 0, 0};
        for (size_t i = 0; i < r_dim && i < 4; ++i) { ext4[i] = dims[i]; }
        const size_t* extra = r_dim > 4 ? dims + 4 : nullptr;
        const size_t extra_n = r_dim > 4 ? r_dim - 4 : 0;
        const size_t stride = sizeof(element_type);
        const int elem_tid = type_id::get_type_id<std::remove_cv_t<element_type>>();
        const bool tc = std::is_trivially_copyable_v<element_type>;
        const ptrdiff_t offset = static_cast<ptrdiff_t>(detail::offset_of(ptr));
        const uint8_t flags = detail::field_flags_of(std::is_const_v<M>, true);

        operating_message r = try_append_field(m, name, offset, elem_tid, flags,
            static_cast<uint32_t>(r_dim), total, ext4, stride, tc, nullptr, nullptr, extra, extra_n);
        if (!r) { return r; }
        detail::ensure_field_ops<std::remove_cv_t<element_type>>();
        return {};
    }

    template<typename T, typename M>
    operating_message register_member_runtime(const char* type_name, const char* field_name, M T::* ptr,
        const std::source_location& loc = std::source_location::current()) noexcept
    {
        (void)type_name;
        (void)loc;
        if constexpr (detail::array_field_type<M>)
        {
            return register_array_field_runtime<T, M>(field_name, ptr);
        }
        else
        {
            return register_scalar_field<T, M>(field_name, ptr);
        }
    }

    // 任意维数组按显式维度注册 (维度个数不设 4 维上限; 元素类型已登记时自动取大小, 否则须传 elem_stride)
    template<typename T>
    operating_message register_array_field_span(const char* name, size_t offset, int elem_type_id,
        std::span<const size_t> extents, size_t elem_stride = 0, bool tc = true) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (elem_type_id <= 0 || extents.empty() || offset > detail::max_field_offset)
        {
            return detail::report(om_err_invalid_argument, detail::type_name_cstr<T>(), name);
        }
        if (extents.size() > static_cast<size_t>(std::numeric_limits<uint32_t>::max()))
        {
            return detail::report(om_err_capacity_exceeded, detail::type_name_cstr<T>(), name);
        }
        size_t stride = elem_stride;
        if (stride == 0)
        {
            const type_meta* em = get_type(elem_type_id);
            if (em != nullptr) { stride = em->size; }
        }
        if (stride == 0)
        {
            return detail::report(om_err_invalid_argument, detail::type_name_cstr<T>(), name);
        }
        size_t total = 1;
        for (size_t i = 0; i < extents.size(); ++i)
        {
            const size_t d = extents[i];
            if (d == 0 || total > std::numeric_limits<size_t>::max() / d)
            {
                return detail::report(om_err_out_of_range, detail::type_name_cstr<T>(), name);
            }
            total *= d;
        }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        std::array<size_t, 4> ext4{0, 0, 0, 0};
        for (size_t i = 0; i < extents.size() && i < 4; ++i) { ext4[i] = extents[i]; }
        const size_t* extra = extents.size() > 4 ? extents.data() + 4 : nullptr;
        const size_t extra_n = extents.size() > 4 ? extents.size() - 4 : 0;
        return try_append_field(m, name, static_cast<ptrdiff_t>(offset), elem_type_id,
            detail::field_flags_of(false, true), static_cast<uint32_t>(extents.size()),
            total, ext4, stride, tc, nullptr, nullptr, extra, extra_n);
    }

    // 字段访问器注册: 用用户给的读写回调支持位域、引用成员与计算属性 (write_fn 为空即只读)
    template<typename T>
    operating_message register_field_accessor(const char* name, int field_type_id,
        field_read_func read_fn, field_write_func write_fn = nullptr) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (read_fn == nullptr || field_type_id <= 0)
        {
            return detail::report(om_err_invalid_argument, detail::type_name_cstr<T>(), name);
        }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        const uint8_t flags = detail::field_flags_of(write_fn == nullptr, true);
        return try_append_field(m, name, 0, field_type_id, flags, 0, 0, {0, 0, 0, 0}, 0, true, read_fn, write_fn);
    }

    template<typename T>
    operating_message add_field_raw(const char* name, size_t offset, int field_type_id, uint32_t size, bool trivially_copyable) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (field_type_id <= 0) { return detail::report(om_err_invalid_argument, nullptr, name); }
        if (offset > detail::max_field_offset) { return detail::report(om_err_invalid_argument, nullptr, name); }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        return try_append_field(m, name, static_cast<ptrdiff_t>(offset), field_type_id,
                                field_flag_private, 0, 0, {0, 0, 0, 0}, size, trivially_copyable);
    }

    template<typename T>
    operating_message add_private_offsets(const offset_desc* descs, size_t count) noexcept
    {
        if (descs == nullptr && count > 0)
        {
            return detail::report(om_err_invalid_argument, detail::type_name_cstr<T>());
        }
        for (size_t i = 0; i < count; ++i)
        {
            operating_message r = add_field_raw<T>(descs[i].name, descs[i].offset, descs[i].type_id,
                                                   descs[i].size, descs[i].trivially_copyable);
            if (!r) { return r; }
        }
        return {};
    }

    // === 方法注册 ===

    template<auto Fn>
    operating_message register_method(const char* name, int vt_off = -1,
        const std::source_location& loc = std::source_location::current()) noexcept
    {
        (void)loc;
        using mfn_type = decltype(Fn);
        static_assert(std::is_member_function_pointer_v<mfn_type>);
        using traits = detail::mfn_traits<mfn_type>;
        using C = typename traits::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if constexpr (sizeof(mfn_type) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<C>(), name);
        }
        else
        {
            type_meta* m = ensure_live_type<C>();
            if (m == nullptr) { return slot_block_reason<C>(); }
            auto inv = &detail::mfn_invoker_t<Fn, mfn_type>::invoke;
            static const mfn_type holder = Fn;
            const void* bytes = &holder;
            if (method_matches(m, name, inv, bytes, sizeof(mfn_type))) { return {}; }
            method_meta mm{};
            mm.name = intern_name(std::string_view(name));
            if (mm.name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
            mm.arg_count = static_cast<uint32_t>(traits::arg_count);
            mm.return_type_id = detail::return_type_id<typename traits::return_type>();
            mm.invoker = inv;
            mm.is_const = traits::is_const;
            mm.is_static = false;
            mm.is_volatile = traits::is_volatile;
            mm.is_noexcept = traits::is_noexcept;
            mm.ref_qual = static_cast<uint8_t>(traits::ref_qual);
            mm.arg_type_ids = detail::method_arg_type_ids<mfn_type>();
            mm.vtable_offset = vt_off;
            mm.fn_size = static_cast<uint8_t>(sizeof(mfn_type));
            std::memcpy(mm.fn_storage.data(), bytes, sizeof(mfn_type));
            detail::fill_return_kind<typename traits::return_type>(mm);
            return append_method(m, mm);
        }
    }

    template<typename C, auto Fn>
    operating_message register_static_method(const char* name,
        const std::source_location& loc = std::source_location::current()) noexcept
    {
        (void)loc;
        using fn_type = decltype(Fn);
        static_assert(std::is_pointer_v<fn_type> && std::is_function_v<std::remove_pointer_t<fn_type>>);
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if constexpr (sizeof(fn_type) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<C>(), name);
        }
        else
        {
            type_meta* m = ensure_live_type<C>();
            if (m == nullptr) { return slot_block_reason<C>(); }
            auto inv = &detail::sfn_invoker_t<Fn, fn_type>::invoke;
            static const fn_type holder = Fn;
            const void* bytes = &holder;
            if (method_matches(m, name, inv, bytes, sizeof(fn_type))) { return {}; }
            method_meta mm{};
            mm.name = intern_name(std::string_view(name));
            if (mm.name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
            detail::fill_static_signature<fn_type>(mm);
            mm.invoker = inv;
            mm.fn_size = static_cast<uint8_t>(sizeof(fn_type));
            std::memcpy(mm.fn_storage.data(), bytes, sizeof(fn_type));
            return append_method(m, mm);
        }
    }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message register_method_ptr(const char* name, Fn ptr, int vt_off = -1) noexcept
    {
        using traits = detail::mfn_traits<Fn>;
        using C = typename traits::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (ptr == nullptr) { return detail::report(om_err_invalid_argument, nullptr, name); }
        if constexpr (sizeof(Fn) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<C>(), name);
        }
        else
        {
            type_meta* m = ensure_live_type<C>();
            if (m == nullptr) { return slot_block_reason<C>(); }
            auto inv = &detail::mfn_ptr_invoker<Fn>::invoke;
            if (method_matches(m, name, inv, &ptr, sizeof(Fn)))
            {
                return detail::report(om_err_reflect_duplicate, m->name, name);
            }
            method_meta mm{};
            mm.name = intern_name(std::string_view(name));
            if (mm.name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
            mm.arg_count = static_cast<uint32_t>(traits::arg_count);
            mm.return_type_id = detail::return_type_id<typename traits::return_type>();
            mm.invoker = inv;
            mm.is_const = traits::is_const;
            mm.is_static = false;
            mm.is_volatile = traits::is_volatile;
            mm.is_noexcept = traits::is_noexcept;
            mm.ref_qual = static_cast<uint8_t>(traits::ref_qual);
            mm.arg_type_ids = detail::method_arg_type_ids<Fn>();
            mm.vtable_offset = vt_off;
            mm.fn_size = static_cast<uint8_t>(sizeof(Fn));
            std::memcpy(mm.fn_storage.data(), &ptr, sizeof(Fn));
            detail::fill_return_kind<typename traits::return_type>(mm);
            return append_method(m, mm);
        }
    }

    template<typename C, typename Fn>
        requires std::is_function_v<std::remove_pointer_t<Fn>>
    operating_message register_static_ptr(const char* name, Fn ptr) noexcept
    {
        using fn_type = std::remove_pointer_t<Fn>*;
        using stored_fn = fn_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (ptr == nullptr) { return detail::report(om_err_invalid_argument, nullptr, name); }
        if constexpr (sizeof(stored_fn) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<C>(), name);
        }
        else
        {
            type_meta* m = ensure_live_type<C>();
            if (m == nullptr) { return slot_block_reason<C>(); }
            auto inv = &detail::sfn_ptr_invoker<stored_fn>::invoke;
            if (method_matches(m, name, inv, &ptr, sizeof(stored_fn)))
            {
                return detail::report(om_err_reflect_duplicate, m->name, name);
            }
            method_meta mm{};
            mm.name = intern_name(std::string_view(name));
            if (mm.name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
            detail::fill_static_signature<stored_fn>(mm);
            mm.invoker = inv;
            mm.fn_size = static_cast<uint8_t>(sizeof(stored_fn));
            std::memcpy(mm.fn_storage.data(), &ptr, sizeof(stored_fn));
            return append_method(m, mm);
        }
    }

    // === 枚举注册 ===

    template<typename E>
        requires std::is_enum_v<E>
    operating_message register_enum(const char* name, std::initializer_list<std::pair<E, const char*>> values) noexcept
    {
        return register_enum_items<E>(name, values.begin(), values.size());
    }

    template<typename E>
        requires std::is_enum_v<E>
    operating_message register_enum_items(const char* name, const std::pair<E, const char*>* items, size_t count) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        if (items == nullptr && count > 0) { return detail::report(om_err_invalid_argument, name); }
        for (size_t i = 0; i < count; ++i)
        {
            if (!valid_name(items[i].second)) { return invalid_name_failure(items[i].second); }
        }

        using UT = std::underlying_type_t<E>;
        auto val_of = [](const std::pair<E, const char*>& kv) noexcept -> uint64_t
        {
            return static_cast<uint64_t>(static_cast<UT>(kv.first));
        };
        auto same_name = [](const char* a, const char* b) noexcept -> bool
        {
            return a != nullptr && b != nullptr && std::strcmp(a, b) == 0;
        };

        // 预检冲突: 同批内部或已有项之间, 同值异名 / 同名异值 一律整批拒绝
        for (size_t i = 0; i < count; ++i)
        {
            const uint64_t iv = val_of(items[i]);
            for (size_t k = 0; k < i; ++k)
            {
                const uint64_t kv = val_of(items[k]);
                if ((iv == kv && !same_name(items[i].second, items[k].second))
                    || (iv != kv && same_name(items[i].second, items[k].second)))
                {
                    return detail::report(om_err_reflect_duplicate, name, items[i].second);
                }
            }
        }
        const int tid = type_id::get_type_id<E>();
        const enum_meta* existing = find_enum(tid);
        if (existing != nullptr)
        {
            for (size_t i = 0; i < count; ++i)
            {
                const uint64_t iv = val_of(items[i]);
                for (size_t k = 0; k < existing->values.size(); ++k)
                {
                    const enum_value_entry& ev = existing->values[k];
                    if ((ev.value == iv && !same_name(ev.name, items[i].second))
                        || (ev.value != iv && same_name(ev.name, items[i].second)))
                    {
                        return detail::report(om_err_reflect_duplicate, existing->name, items[i].second);
                    }
                }
            }
        }

        if (!ensure_enum_slots(static_cast<size_t>(tid) + 1))
        {
            return detail::report(om_err_out_of_memory, name, nullptr, 0, msg_level::error);
        }
        enum_meta* em = enum_entries_[static_cast<size_t>(tid)];
        if (em == nullptr)
        {
            em = new (std::nothrow) enum_meta{};
            if (em == nullptr) { return detail::report(om_err_out_of_memory, name, nullptr, 0, msg_level::error); }
            enum_entries_[static_cast<size_t>(tid)] = em;
        }
        const bool was_registered = (em->registered != 0);
        const size_t old_size = em->values.size();
        const char* stored_enum_name = was_registered ? em->name : intern_name(std::string_view(name));
        if (stored_enum_name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }

        // 合并写入: 已存在的相同 (value, name) 幂等跳过 (含本次已写入项自动去重), OOM 回滚到调用前大小
        for (size_t i = 0; i < count; ++i)
        {
            const uint64_t iv = val_of(items[i]);
            bool already = false;
            for (size_t k = 0; k < em->values.size(); ++k)
            {
                const enum_value_entry& ev = em->values[k];
                if (ev.value == iv && same_name(ev.name, items[i].second)) { already = true; break; }
            }
            if (already) { continue; }

            const char* vn = intern_name(std::string_view(items[i].second));
            if (vn == nullptr)
            {
                rollback_enum_values(em, old_size);
                return detail::failure(om_err_out_of_memory, msg_level::error);
            }
            em->values.increase_capacity(em->values.size() + 1);
            const size_t b = em->values.size();
            em->values.emplace_back(enum_value_entry{iv, vn, fnv1a_runtime(vn)});
            if (em->values.size() != b + 1)
            {
                rollback_enum_values(em, old_size);
                return detail::report(om_err_out_of_memory, name, vn, i, msg_level::error);
            }
        }
        em->name = stored_enum_name;
        em->underlying_type_id = type_id::get_type_id<UT>();
        em->type_id = tid;
        em->registered = true;
        return {};
    }

    template<typename E>
        requires std::is_enum_v<E>
    operating_message register_enum_type() noexcept
    {
        const int tid = type_id::get_type_id<E>();
        if (!ensure_enum_slots(static_cast<size_t>(tid) + 1))
        {
            return detail::report(om_err_out_of_memory, detail::type_name_cstr<E>(), nullptr, 0, msg_level::error);
        }
        enum_meta* em = enum_entries_[static_cast<size_t>(tid)];
        if (em == nullptr)
        {
            em = new (std::nothrow) enum_meta{};
            if (em == nullptr) { return detail::report(om_err_out_of_memory, detail::type_name_cstr<E>(), nullptr, 0, msg_level::error); }
            enum_entries_[static_cast<size_t>(tid)] = em;
        }
        if (em->name == nullptr) { em->name = intern_name(std::string_view(detail::type_name_cstr<E>())); }
        em->underlying_type_id = type_id::get_type_id<std::underlying_type_t<E>>();
        em->type_id = tid;
        em->registered = true;
        return {};
    }

    // === 基类 / 转换 ===

    template<typename Derived, typename Base>
    operating_message register_base(ptrdiff_t offset = 0) noexcept
    {
        return add_base_entry<Derived, Base>(offset, nullptr);
    }

    template<typename Derived, typename Base>
    operating_message register_base_typed() noexcept
    {
        static_assert(std::is_base_of_v<Base, Derived>, "Derived must inherit from Base");
        if constexpr (std::is_convertible_v<Derived*, Base*>)
        {
            auto adjust = +[](void* p) noexcept -> void*
            {
                if (p == nullptr) { return nullptr; }
                return static_cast<void*>(static_cast<Base*>(static_cast<Derived*>(p)));
            };
            return add_base_entry<Derived, Base>(0, adjust);
        }
        else
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<Derived>(), detail::type_name_cstr<Base>());
        }
    }

    template<typename T, typename U>
        requires (std::is_convertible_v<T, U> || std::is_constructible_v<U, const T&>)
    operating_message register_convert() noexcept
    {
        auto fn = +[](const void* src, void* dst) noexcept
        {
            *static_cast<U*>(dst) = static_cast<U>(*static_cast<const T*>(src));
        };
        return register_convert_entry(type_id::get_type_id<T>(), type_id::get_type_id<U>(), fn);
    }

    template<typename T, typename U, auto Fn>
    operating_message register_convert_nttp() noexcept
    {
        auto fn = +[](const void* src, void* dst) noexcept
        {
            const T& f = *static_cast<const T*>(src);
            if constexpr (std::is_invocable_v<decltype(Fn), const T&, U*>)
            {
                std::invoke(Fn, f, static_cast<U*>(dst));
            }
            else if constexpr (std::is_invocable_v<decltype(Fn), const T&>)
            {
                using r_t = std::invoke_result_t<decltype(Fn), const T&>;
                if constexpr (std::is_void_v<r_t>) { std::invoke(Fn, f); }
                else { *static_cast<U*>(dst) = static_cast<U>(std::invoke(Fn, f)); }
            }
            else
            {
                static_assert(std::is_invocable_v<decltype(Fn), const T&>,
                    "convert functor must be callable as (const T&) -> U or (const T&, U*)");
            }
        };
        static_assert(std::is_invocable_v<decltype(Fn), const T&, U*> || std::is_invocable_v<decltype(Fn), const T&>,
            "convert functor must be callable as (const T&) -> U or (const T&, U*)");
        return register_convert_entry(type_id::get_type_id<T>(), type_id::get_type_id<U>(), fn);
    }

    // lambda/仿函数方法注册: 支持首参为 T&/const T&/T* 的成员式 lambda 或无对象参数的静态式 lambda, 内联存储零分配
    template<typename T, typename Fn>
    operating_message register_method_fn(const char* name, Fn fn) noexcept
    {
        using bare_fn = std::remove_cv_t<Fn>;
        static_assert(std::is_class_v<bare_fn>, "add_method_fn expects a lambda or functor object");
        if constexpr (!std::is_trivially_copyable_v<bare_fn> || sizeof(bare_fn) > fn_storage_size
                      || !requires { &bare_fn::operator(); })
        {
            return detail::report(om_err_unsupported_operation, detail::type_name_cstr<T>(), name);
        }
        else
        {
            using tr = detail::lambda_method_traits<T, bare_fn>;
            operating_message gate = check_writable();
            if (!gate) { return gate; }
            if (!valid_name(name)) { return invalid_name_failure(name); }
            type_meta* m = ensure_live_type<T>();
            if (m == nullptr) { return slot_block_reason<T>(); }
            if (method_matches(m, name, &detail::fn_lambda_invoker<T, bare_fn>::invoke, &fn, sizeof(bare_fn)))
            {
                return detail::report(om_err_reflect_duplicate, m->name, name);
            }
            const char* stored_name = intern_name(std::string_view(name));
            if (stored_name == nullptr) { return detail::report(om_err_out_of_memory, m->name, name, 0, msg_level::error); }
            method_meta mm{};
            mm.name = stored_name;
            mm.arg_count = static_cast<uint32_t>(tr::arg_count);
            mm.return_type_id = detail::return_type_id<typename tr::return_type>();
            mm.invoker = &detail::fn_lambda_invoker<T, bare_fn>::invoke;
            mm.is_const = false;
            mm.is_static = tr::is_static;
            mm.arg_type_ids = (tr::arg_count > 0) ? detail::lambda_arg_ids_holder<T, bare_fn>().data() : nullptr;
            mm.vtable_offset = -1;
            mm.fn_size = static_cast<uint8_t>(sizeof(bare_fn));
            std::memcpy(mm.fn_storage.data(), &fn, sizeof(bare_fn));
            detail::fill_return_kind<typename tr::return_type>(mm);
            mm.is_noexcept = false;
            mm.is_volatile = false;
            return append_method(m, mm);
        }
    }

    operating_message register_convert_entry(int from_tid, int to_tid, void (*fn)(const void*, void*) noexcept) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (fn == nullptr || from_tid <= 0 || to_tid <= 0) { return detail::report(om_err_invalid_argument); }
        type_meta* m = ensure_live_type_id(from_tid);
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        for (size_t i = 0; i < m->converters.size(); ++i)
        {
            if (m->converters[i].target_type_id == to_tid) { return detail::report(om_err_reflect_duplicate, m->name); }
        }
        const size_t b = m->converters.size();
        m->converters.emplace_back(convert_entry{to_tid, fn, nullptr, nullptr});
        if (m->converters.size() != b + 1)
        {
            return detail::report(om_err_out_of_memory, m->name, nullptr, 0, msg_level::error);
        }
        return {};
    }

    template<typename T, typename U>
    operating_message register_convert_fn(void (*fn)(const void*, void*) noexcept) noexcept
    {
        return register_convert_entry(type_id::get_type_id<T>(), type_id::get_type_id<U>(), fn);
    }

    template<typename T, typename U>
    operating_message register_convert_fn(void (*fn)(const T&, U*) noexcept) noexcept
    {
        if (fn == nullptr) { return detail::report(om_err_invalid_argument); }
        struct invoke_helper
        {
            static void call(const void* src, void* dst, void* ctx) noexcept
            {
                auto f = reinterpret_cast<void (*)(const T&, U*)>(ctx);
                if (f != nullptr && src != nullptr && dst != nullptr) { f(*static_cast<const T*>(src), static_cast<U*>(dst)); }
            }
        };
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        const int to_tid = type_id::get_type_id<U>();
        for (size_t i = 0; i < m->converters.size(); ++i)
        {
            if (m->converters[i].target_type_id == to_tid) { return detail::report(om_err_reflect_duplicate, m->name); }
        }
        convert_entry e{};
        e.target_type_id = to_tid;
        e.convert_fn = nullptr;
        e.ctx_fn = &invoke_helper::call;
        e.ctx = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(fn));
        const size_t b = m->converters.size();
        m->converters.emplace_back(e);
        if (m->converters.size() != b + 1)
        {
            return detail::report(om_err_out_of_memory, m->name, nullptr, 0, msg_level::error);
        }
        return {};
    }

    // === 生命周期与状态 ===

    void freeze() noexcept { frozen_ = true; }
    void unfreeze() noexcept { frozen_ = false; }
    [[nodiscard]] bool frozen() const noexcept { return frozen_; }
    [[nodiscard]] size_t type_count() const noexcept { return type_count_; }

    [[nodiscard]] bool type_name_taken(const char* name) const noexcept
    {
        if (name == nullptr || name[0] == '\0') { return false; }
        return names_.resolve(std::string_view(name)) >= 0;
    }

    [[nodiscard]] bool type_retired(int tid) const noexcept
    {
        type_meta* m = raw_slot(tid);
        return m != nullptr && m->state == static_cast<uint8_t>(type_state::retired);
    }

    [[nodiscard]] bool base_reaches(int from_tid, int target_tid) const noexcept
    {
        if (from_tid == target_tid) { return true; }
        dense<int> worklist;
        dense<int> visited;
        worklist.emplace_back(from_tid);
        visited.emplace_back(from_tid);
        if (worklist.size() == 0) { return false; }
        for (size_t wi = 0; wi < worklist.size(); ++wi)
        {
            const type_meta* cur = get_type(worklist[wi]);
            if (cur == nullptr) { continue; }
            for (size_t bi = 0; bi < cur->base_offsets.size(); ++bi)
            {
                const int next = cur->base_offsets[bi].base_type_id;
                if (next == target_tid) { return true; }
                bool seen = false;
                for (size_t v = 0; v < visited.size(); ++v)
                {
                    if (visited[v] == next) { seen = true; break; }
                }
                if (!seen)
                {
                    const size_t vb = visited.size();
                    visited.emplace_back(next);
                    if (visited.size() != vb + 1) { return false; }
                    const size_t wb = worklist.size();
                    worklist.emplace_back(next);
                    if (worklist.size() != wb + 1) { return false; }
                }
            }
        }
        return false;
    }

    template<typename T>
    operating_message retire_type() noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = raw_slot(type_id::get_type_id<T>());
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (m->state == static_cast<uint8_t>(type_state::retired))
        {
            return detail::report(om_err_reflect_busy, m->name);
        }
        if (m->name != nullptr) { (void)names_.unbind(std::string_view(m->name)); }
        m->state = static_cast<uint8_t>(type_state::retired);
        return {};
    }

    template<typename T>
    operating_message purge_type() noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        const int tid = type_id::get_type_id<T>();
        type_meta* m = raw_slot(tid);
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (m->state != static_cast<uint8_t>(type_state::retired))
        {
            return detail::report(om_err_reflect_busy, m->name);
        }
        if (m->name != nullptr) { (void)names_.unbind(std::string_view(m->name)); }
        delete m;
        type_entries_[static_cast<size_t>(tid)] = nullptr;
        if (type_count_ > 0) { --type_count_; }
        return {};
    }

    template<typename E>
    operating_message remove_enum() noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        const int tid = type_id::get_type_id<E>();
        if (tid <= 0 || static_cast<size_t>(tid) >= enum_entries_.size()) { return detail::report(om_err_reflect_enum_not_found); }
        enum_meta* em = enum_entries_[static_cast<size_t>(tid)];
        if (em == nullptr || !em->registered) { return detail::report(om_err_reflect_enum_not_found); }
        enum_entries_[static_cast<size_t>(tid)] = nullptr;
        delete em;
        return {};
    }

    template<typename D, typename B>
    operating_message remove_base() noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* dm = live_meta<D>();
        type_meta* bm = live_meta<B>();
        if (dm == nullptr || bm == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const int bid = type_id::get_type_id<B>();
        bool found = false;
        for (size_t i = 0; i < dm->base_offsets.size(); ++i)
        {
            if (dm->base_offsets[i].base_type_id == bid)
            {
                dm->base_offsets.erase_unordered(i);
                found = true;
                break;
            }
        }
        if (!found) { return detail::report(om_err_not_found, dm->name, bm->name); }
        const int did = type_id::get_type_id<D>();
        for (size_t i = 0; i < bm->derived_type_ids.size(); ++i)
        {
            if (bm->derived_type_ids[i] == did)
            {
                bm->derived_type_ids.erase_unordered(i);
                break;
            }
        }
        bump_local_version_for_type(did);
        return {};
    }

    template<typename T>
    operating_message remove_field(const char* name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const int pos1 = (name != nullptr) ? m->field_names.resolve(std::string_view(name)) : -1;
        if (pos1 <= 0 || static_cast<size_t>(pos1) > m->field_count)
        {
            return detail::report(om_err_reflect_field_not_found, m->name, name);
        }
        const size_t idx = static_cast<size_t>(pos1 - 1);
        const size_t n = m->field_count;
        for (size_t j = idx; j + 1 < n; ++j)
        {
            m->fields[j] = std::move(m->fields[j + 1]);
        }
        m->fields[n - 1] = field_meta{};
        m->field_count = n - 1;
        rebuild_field_index(m);
        bump_local_version_for_type(m->type_id);
        return {};
    }

    // 从指定类型删除指定名全部重载
    template<typename T>
    operating_message remove_method(const char* name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        return remove_methods_matching(m, name, nullptr, nullptr, 0, false);
    }

    // 无 T 版本: 按名字在已注册类型中查找并删除匹配方法
    operating_message remove_method(const char* name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        for (size_t i = 0; i < type_entries_.size(); ++i)
        {
            type_meta* cur = type_entries_[i];
            if (cur == nullptr || cur->state != static_cast<uint8_t>(type_state::live)) { continue; }
            for (size_t j = 0; j < cur->method_count; ++j)
            {
                if (cur->methods[j].name != nullptr && std::strcmp(cur->methods[j].name, name) == 0)
                {
                    return remove_methods_matching(cur, name, nullptr, nullptr, 0, false);
                }
            }
        }
        return detail::report(om_err_reflect_method_not_found, nullptr, name);
    }

    template<auto Fn>
    operating_message remove_method(const char* name) noexcept
    {
        using mfn_type = decltype(Fn);
        static_assert(std::is_member_function_pointer_v<mfn_type>);
        using C = typename detail::mfn_traits<mfn_type>::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<C>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (sizeof(mfn_type) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, m->name, name);
        }
        static const mfn_type holder = Fn;
        invoker_func inv = &detail::mfn_invoker_t<Fn, mfn_type>::invoke;
        return remove_methods_matching(m, name, inv, &holder, sizeof(mfn_type), true);
    }

    template<typename C, auto Fn>
    operating_message remove_static_method(const char* name) noexcept
    {
        using fn_type = decltype(Fn);
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<C>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (sizeof(fn_type) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, m->name, name);
        }
        static const fn_type holder = Fn;
        const void* inv = &detail::sfn_invoker_t<Fn, fn_type>::invoke;
        return remove_methods_matching(m, name, inv, &holder, sizeof(fn_type), true);
    }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message remove_method_ptr(const char* name, Fn ptr) noexcept
    {
        using C = typename detail::mfn_traits<Fn>::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<C>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (sizeof(Fn) > fn_storage_size)
        {
            return detail::report(om_err_unsupported_operation, m->name, name);
        }
        invoker_func inv = &detail::mfn_ptr_invoker<Fn>::invoke;
        return remove_methods_matching(m, name, inv, &ptr, sizeof(Fn), true);
    }

    // === 改 ===

    template<typename T>
    operating_message rename_type(const char* new_name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(new_name)) { return invalid_name_failure(new_name); }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const char* stored_name = intern_name(std::string_view(new_name));
        if (stored_name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
        const int owner = names_.resolve(std::string_view(stored_name));
        if (owner >= 0 && owner != m->type_id)
        {
            return detail::report(om_err_reflect_duplicate, m->name, new_name);
        }
        bool ok = (m->name != nullptr)
            ? names_.rebind(std::string_view(m->name), std::string_view(stored_name), m->type_id)
            : names_.bind(std::string_view(stored_name), m->type_id);
        if (!ok)
        {
            return detail::report(om_err_out_of_memory, m->name, new_name, 0, msg_level::error);
        }
        m->name = stored_name;
        (void)type_id::bind_def_name(std::string_view(stored_name), m->type_id);
        return {};
    }

    template<typename T>
    operating_message rename_field(const char* old_name, const char* new_name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(old_name) || !valid_name(new_name)) { return invalid_name_failure(new_name); }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const int pos1 = m->field_names.resolve(std::string_view(old_name));
        if (pos1 <= 0 || static_cast<size_t>(pos1) > m->field_count)
        {
            return detail::report(om_err_reflect_field_not_found, m->name, old_name);
        }
        const char* stored_name = intern_name(std::string_view(new_name));
        if (stored_name == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }

        // 下标不变: 先插入新名映射 (失败时旧索引原样未动), 成功后再摘除旧名映射
        const size_t fidx = static_cast<size_t>(pos1 - 1);
        const int ins = m->field_names.insert_unique(
            std::string_view(stored_name, std::strlen(stored_name)), pos1);
        if (ins == 0)
        {
            return detail::report(om_err_reflect_duplicate, m->name, new_name);
        }
        if (ins < 0)
        {
            return detail::report(om_err_out_of_memory, m->name, new_name, fidx, msg_level::error);
        }
        if (!m->field_names.unbind(std::string_view(old_name)))
        {
            (void)m->field_names.unbind(std::string_view(stored_name, std::strlen(stored_name)));
            rebuild_field_index(m);
            return detail::report(om_err_out_of_memory, m->name, old_name, fidx, msg_level::error);
        }
        m->fields[fidx].name = stored_name;
        bump_local_version_for_type(m->type_id);
        return {};
    }

    template<typename T, typename M>
    operating_message rebind_field_at(const char* name, size_t offset) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (offset > detail::max_field_offset) { return detail::report(om_err_invalid_argument, m->name, name); }
        const int pos1 = (name != nullptr) ? m->field_names.resolve(std::string_view(name)) : -1;
        if (pos1 <= 0 || static_cast<size_t>(pos1) > m->field_count)
        {
            return detail::report(om_err_reflect_field_not_found, m->name, name);
        }
        const size_t fidx = static_cast<size_t>(pos1 - 1);
        field_meta& f = m->fields[fidx];

        if constexpr (detail::array_field_type<M>)
        {
            using raw_m = std::remove_cv_t<M>;
            using element_type = detail::array_element_of_t<raw_m>;
            constexpr size_t r_dim = std::is_array_v<raw_m> ? std::rank_v<raw_m> : size_t{1};
            std::array<size_t, 4> dims4{0, 0, 0, 0};
            constexpr size_t max_dim_probe = (std::is_array_v<raw_m> && std::rank_v<raw_m> > 64) ? std::rank_v<raw_m> : 64;
            size_t alldims[max_dim_probe]{};
            size_t total = 1;
            size_t dims_cap = 1;
            if constexpr (std::is_array_v<raw_m>)
            {
                fill_ext_size<raw_m>(alldims, std::make_index_sequence<std::rank_v<raw_m>>{});
                dims_cap = std::rank_v<raw_m>;
            }
            else
            {
                alldims[0] = detail::std_array_size_v<raw_m>;
            }
            for (size_t i = 0; i < dims_cap; ++i)
            {
                if (alldims[i] == 0 || total > std::numeric_limits<size_t>::max() / alldims[i])
                {
                    return detail::report(om_err_out_of_range, m->name, name);
                }
                total *= alldims[i];
            }
            for (size_t i = 0; i < 4; ++i) { dims4[i] = (i < dims_cap) ? alldims[i] : size_t{0}; }

            field_cold_meta* c = detail::ensure_field_cold_meta(m, f);
            if (c == nullptr)
            {
                return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
            }
            c->ext_extents.clear();
            c->extents = dims4;
            if (dims_cap > 4)
            {
                c->ext_extents.increase_capacity(dims_cap - 4);
                for (size_t i = 4; i < dims_cap; ++i)
                {
                    const size_t b = c->ext_extents.size();
                    c->ext_extents.emplace_back(alldims[i]);
                    if (c->ext_extents.size() != b + 1)
                    {
                        return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
                    }
                }
            }

            f.flags = detail::field_flags_of(std::is_const_v<M>, f.is_private());
            c->read_accessor = nullptr;
            c->write_accessor = nullptr;
            f.type_id = type_id::get_type_id<std::remove_cv_t<element_type>>();
            f.array_rank = static_cast<uint32_t>(r_dim);
            f.total_elements = total;
            f.offset = static_cast<ptrdiff_t>(offset);
            f.element_stride = sizeof(element_type);
            f.trivially_copyable = std::is_trivially_copyable_v<element_type>;
            detail::ensure_field_ops<std::remove_cv_t<element_type>>();
        }
        else
        {
            f.flags = detail::field_flags_of(std::is_const_v<M>, f.is_private());
            if (f.cold != nullptr)
            {
                f.cold->read_accessor = nullptr;
                f.cold->write_accessor = nullptr;
                f.cold->extents = {0, 0, 0, 0};
                f.cold->ext_extents.clear();
            }
            f.type_id = type_id::get_type_id<std::remove_cv_t<M>>();
            f.array_rank = 0;
            f.total_elements = 0;
            f.offset = static_cast<ptrdiff_t>(offset);
            f.element_stride = sizeof(M);
            f.trivially_copyable = std::is_trivially_copyable_v<std::remove_cv_t<M>>;
            detail::ensure_field_ops<std::remove_cv_t<M>>();
        }
        bump_local_version_for_type(m->type_id);
        return {};
    }

    template<auto Fn>
    operating_message rename_method(const char* old_name, const char* new_name) noexcept
    {
        using mfn_type = decltype(Fn);
        using C = typename detail::mfn_traits<mfn_type>::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<C>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (!valid_name(old_name) || !valid_name(new_name)) { return invalid_name_failure(new_name); }
        static const mfn_type holder = Fn;
        invoker_func inv = &detail::mfn_invoker_t<Fn, mfn_type>::invoke;
        return rename_method_matching(m, old_name, new_name, inv, &holder, sizeof(mfn_type));
    }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message rename_method_ptr(const char* old_name, const char* new_name, Fn ptr) noexcept
    {
        using C = typename detail::mfn_traits<Fn>::class_type;
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<C>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (!valid_name(old_name) || !valid_name(new_name)) { return invalid_name_failure(new_name); }
        invoker_func inv = &detail::mfn_ptr_invoker<Fn>::invoke;
        return rename_method_matching(m, old_name, new_name, inv, &ptr, sizeof(Fn));
    }

    template<typename T>
    operating_message set_field_flags(const char* name, uint8_t flags) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const int pos1 = (name != nullptr) ? m->field_names.resolve(std::string_view(name)) : -1;
        if (pos1 <= 0 || static_cast<size_t>(pos1) > m->field_count)
        {
            return detail::report(om_err_reflect_field_not_found, m->name, name);
        }
        field_meta& ff = m->fields[static_cast<size_t>(pos1 - 1)];
        ff.flags = static_cast<uint8_t>((flags & static_cast<uint8_t>(~field_flag_accessor)) | (ff.flags & field_flag_accessor));
        return {};
    }

    template<typename T, typename V>
    operating_message set_field_attr(const char* field, const char* key, V&& value) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(key)) { return invalid_name_failure(key); }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        const int pos1 = (field != nullptr) ? m->field_names.resolve(std::string_view(field)) : -1;
        if (pos1 <= 0 || static_cast<size_t>(pos1) > m->field_count)
        {
            return detail::report(om_err_reflect_field_not_found, m->name, field);
        }
        field_meta& f = m->fields[static_cast<size_t>(pos1 - 1)];
        const uint64_t kh = fnv1a_runtime(key);
        if (f.cold != nullptr)
        {
            dense<attr_entry>& ca = f.cold->attrs;
            for (size_t i = 0; i < ca.size(); ++i)
            {
                if (ca[i].key_hash == kh)
                {
                    ca[i].value = void_any(std::forward<V>(value));
                    return {};
                }
            }
        }

        attr_entry e{};
        e.key_hash = kh;
        e.value = void_any(std::forward<V>(value));
        field_cold_meta* c = detail::ensure_field_cold_meta(m, f);
        if (c == nullptr)
        {
            return detail::report(om_err_out_of_memory, m->name, field, 0, msg_level::error);
        }
        const size_t b = c->attrs.size();
        c->attrs.emplace_back(std::move(e));
        if (c->attrs.size() != b + 1)
        {
            return detail::report(om_err_out_of_memory, m->name, field, 0, msg_level::error);
        }
        return {};
    }

    template<typename T>
    operating_message set_construct_destruct(construct_func create, destruct_func destroy) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (create == nullptr || destroy == nullptr) { return detail::report(om_err_invalid_argument); }
        type_meta* m = live_meta<T>();
        if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        m->default_construct_ = create;
        m->free_heap_ = destroy;
        m->has_default_construct = true;
        return {};
    }

    template<typename D, typename B>
    operating_message add_base_with_adjuster(void* (*adjust)(void*) noexcept) noexcept
    {
        return add_base_entry<D, B>(0, adjust);
    }

    template<typename D, typename B>
    operating_message add_base_with_offset(ptrdiff_t offset) noexcept
    {
        return add_base_entry<D, B>(offset, nullptr);
    }

    // === 纯查询 (不产生错误, 不触发上报) ===

    [[nodiscard]] const type_meta* get_type(int tid) const noexcept
    {
        return live_meta_by_id(tid);
    }

    [[nodiscard]] const type_meta* find_type(const char* name) const noexcept
    {
        if (name == nullptr || name[0] == '\0') { return nullptr; }
        return live_meta_by_id(names_.resolve(std::string_view(name)));
    }

    [[nodiscard]] const enum_meta* find_enum(int tid) const noexcept
    {
        if (tid <= 0 || static_cast<size_t>(tid) >= enum_entries_.size()) { return nullptr; }
        const enum_meta* em = enum_entries_[static_cast<size_t>(tid)];
        return (em != nullptr && em->registered) ? em : nullptr;
    }

    template<typename E>
    [[nodiscard]] const enum_meta* find_enum() const noexcept
    {
        return find_enum(type_id::get_type_id<E>());
    }

private:
    dense<enum_meta*> enum_entries_;
    dense<char*> owned_names_;                  // 所有驻留字符串指针表 (下标即 intern id-1)
    dense<char*> arena_pages_;                  // 页式字符串池后备内存块 (析构统一释放页块)
    size_t arena_used_{0};
    size_t arena_cap_bytes_{0};
    char* arena_cur_{nullptr};
    detail::name_index intern_index_;
    detail::name_index names_;
    bool frozen_{false};
    size_t type_count_{0};
    mutable uint64_t meta_epoch_{1};

    static bool valid_name(const char* name) noexcept { return name != nullptr && name[0] != '\0'; }

    static operating_message invalid_name_failure(const char* item = nullptr) noexcept
    {
        return detail::report(om_err_reflect_invalid_name, nullptr, item);
    }

    operating_message check_writable() const noexcept
    {
        if (frozen_) { return detail::report(om_err_reflect_frozen); }
        ++meta_epoch_;
        return {};
    }

    // 仅失效指定类型及其派生链的扁平字段缓存 (其他无关类型缓存保持不动)
    void bump_local_version_for_type(int tid) noexcept
    {
        type_meta* root = (tid > 0 && static_cast<size_t>(tid) < type_entries_.size())
            ? type_entries_[static_cast<size_t>(tid)] : nullptr;
        if (root == nullptr || root->derived_type_ids.size() == 0)
        {
            if (root != nullptr) { bump_one_local_version(*root); }
            return;
        }
        int stack[128];
        int top = 0;
        bump_one_local_version(*root);
        for (size_t i = 0; i < root->derived_type_ids.size(); ++i)
        {
            if (top < 128) { stack[top++] = root->derived_type_ids[i]; }
        }
        while (top > 0)
        {
            const int cur_tid = stack[--top];
            if (cur_tid <= 0 || static_cast<size_t>(cur_tid) >= type_entries_.size()) { continue; }
            type_meta* cm = type_entries_[static_cast<size_t>(cur_tid)];
            if (cm == nullptr) { continue; }
            bump_one_local_version(*cm);
            for (size_t i = 0; i < cm->derived_type_ids.size() && top < 128; ++i)
            {
                stack[top++] = cm->derived_type_ids[i];
            }
        }
    }

    static void bump_one_local_version(type_meta& m) noexcept
    {
        ++m.local_version;
        if (m.local_version == 0) { m.local_version = 1; }
    }

    type_meta* raw_slot(int tid) const noexcept
    {
        if (tid <= 0 || static_cast<size_t>(tid) >= type_entries_.size()) { return nullptr; }
        return type_entries_[static_cast<size_t>(tid)];
    }

    type_meta* live_meta_by_id(int tid) const noexcept
    {
        type_meta* m = raw_slot(tid);
        return (m != nullptr && m->state == static_cast<uint8_t>(type_state::live)) ? m : nullptr;
    }

    template<typename T>
    type_meta* live_meta() const noexcept
    {
        return live_meta_by_id(type_id::get_type_id<T>());
    }

    // ensure_live_type 失败时统一取原因: retired 返回 busy 并上报, OOM 已在内部上报这里仅回码
    template<typename T>
    operating_message slot_block_reason() const noexcept
    {
        const int tid = type_id::get_type_id<T>();
        type_meta* raw = raw_slot(tid);
        if (raw != nullptr && raw->state == static_cast<uint8_t>(type_state::retired))
        {
            return detail::report(om_err_reflect_busy, raw->name);
        }
        return detail::failure(om_err_out_of_memory, msg_level::error);
    }

    const char* intern_name(std::string_view sv) noexcept
    {
        if (sv.empty())
        {
            static const char empty_s[1] = {'\0'};
            return empty_s;
        }
        size_t slot_idx = 0;
        const int new_id = static_cast<int>(owned_names_.size() + 1);
        if (new_id > 2147483640) { return nullptr; }
        const int id = intern_index_.intern_or_insert(sv, new_id, slot_idx);
        if (id <= 0) { return nullptr; }
        if (slot_idx == static_cast<size_t>(-1))
        {
            // 已驻留: 零堆分配零拷贝直接复用
            return (static_cast<size_t>(id) <= owned_names_.size()) ? owned_names_[static_cast<size_t>(id - 1)] : nullptr;
        }

        const size_t need = sv.size() + 1;
        size_t cur_left = (arena_used_ <= arena_cap_bytes_) ? (arena_cap_bytes_ - arena_used_) : size_t{0};
        if (arena_cur_ == nullptr || cur_left < need)
        {
            size_t page_bytes = size_t{65536};
            while (page_bytes < need && page_bytes < (size_t{1} << 40)) { page_bytes <<= 1; }
            if (page_bytes < need) { page_bytes = need; }
            char* page = new (std::nothrow) char[page_bytes];
            if (page == nullptr) { return nullptr; }
            const size_t pbefore = arena_pages_.size();
            arena_pages_.emplace_back(page);
            if (arena_pages_.size() != pbefore + 1)
            {
                delete[] page;
                return nullptr;
            }
            arena_cur_ = page;
            arena_used_ = 0;
            arena_cap_bytes_ = page_bytes;
        }
        char* copy = arena_cur_ + arena_used_;
        std::memcpy(copy, sv.data(), sv.size());
        copy[sv.size()] = '\0';
        const size_t before = owned_names_.size();
        owned_names_.emplace_back(copy);
        if (owned_names_.size() != before + 1)
        {
            return nullptr;
        }
        arena_used_ += need;
        intern_index_.set_entry_name(slot_idx, copy);
        return copy;
    }

    operating_message attach_type_name(type_meta* m, const char* name) noexcept
    {
        if (m == nullptr || !valid_name(name)) { return invalid_name_failure(name); }
        if (m->name != nullptr) { return {}; }
        const char* stored = intern_name(std::string_view(name));
        if (stored == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
        const int owner = names_.resolve(std::string_view(stored));
        if (owner >= 0 && owner != m->type_id)
        {
            return detail::report(om_err_reflect_duplicate, m->name, name);
        }
        if (!names_.bind(std::string_view(stored), m->type_id))
        {
            return detail::report(om_err_out_of_memory, m->name, name, 0, msg_level::error);
        }
        m->name = stored;
        (void)type_id::bind_def_name(std::string_view(stored), m->type_id);
        return {};
    }

    template<typename T>
    void fill_type_identity(type_meta* m) noexcept
    {
        m->type_id = type_id::get_type_id<T>();
        m->size = sizeof(T);
        m->align = alignof(T);
        m->owner_storage = this;
        if constexpr (std::is_default_constructible_v<T>)
        {
            m->default_construct_ = +[](void* buf) noexcept -> void*
            {
                if (buf != nullptr) { return static_cast<void*>(new (buf) T{}); }
                return static_cast<void*>(new (std::nothrow) T{});
            };
            m->has_default_construct = true;
        }
        if constexpr (detail::destructible_here<T>)
        {
            m->free_heap_ = +[](void* p) noexcept
            {
                if (p != nullptr) { delete static_cast<T*>(p); }
            };
            if constexpr (!std::is_trivially_destructible_v<T>)
            {
                m->destruct_ = +[](void* p) noexcept
                {
                    if (p != nullptr) { static_cast<T*>(p)->~T(); }
                };
            }
            (void)detail::global_ops().register_type_ops<T>();
        }
        if constexpr (detail::sequential_container<T>)
        {
            (void)detail::global_ops().register_sequential<T>();
            m->container_ops = detail::global_ops().get_container(m->type_id);
        }
    }

    type_meta* ensure_live_type_id(int tid) noexcept
    {
        type_meta* m = raw_slot(tid);
        if (m != nullptr)
        {
            return (m->state == static_cast<uint8_t>(type_state::live)) ? m : nullptr;
        }
        m = new (std::nothrow) type_meta{};
        if (m == nullptr) { return nullptr; }
        m->type_id = tid;
        m->size = 0;
        m->align = 1;
        m->owner_storage = this;
        m->state = static_cast<uint8_t>(type_state::live);
        if (!type_entries_.ensure(static_cast<size_t>(tid) + 1))
        {
            delete m;
            return nullptr;
        }
        type_entries_[static_cast<size_t>(tid)] = m;
        ++type_count_;
        return m;
    }

    template<typename T>
    type_meta* ensure_live_type(const char* explicit_name = nullptr) noexcept
    {
        const int tid = type_id::get_type_id<T>();
        type_meta* m = raw_slot(tid);
        if (m != nullptr)
        {
            if (m->state != static_cast<uint8_t>(type_state::live)) { return nullptr; }
            if (m->name == nullptr && explicit_name != nullptr) { (void)attach_type_name(m, explicit_name); }
            return m;
        }
        m = new (std::nothrow) type_meta{};
        if (m == nullptr)
        {
            (void)detail::report(om_err_out_of_memory, detail::type_name_cstr<T>(), nullptr, 0, msg_level::error);
            return nullptr;
        }
        fill_type_identity<T>(m);
        m->state = static_cast<uint8_t>(type_state::live);
        const char* use_name = (explicit_name != nullptr && explicit_name[0] != '\0')
            ? explicit_name : detail::type_name_cstr<T>();
        operating_message r = attach_type_name(m, use_name);
        if (!r)
        {
            delete m;
            return nullptr;
        }
        if (!type_entries_.ensure(static_cast<size_t>(tid) + 1))
        {
            if (m->name != nullptr) { (void)names_.unbind(std::string_view(m->name)); }
            delete m;
            (void)detail::report(om_err_out_of_memory, detail::type_name_cstr<T>(), nullptr, 0, msg_level::error);
            return nullptr;
        }
        type_entries_[static_cast<size_t>(tid)] = m;
        ++type_count_;
        return m;
    }

    template<typename T, bool Traverse>
    operating_message register_type_impl(const char* name) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (name != nullptr && name[0] == '\0') { return invalid_name_failure(name); }
        const int tid = type_id::get_type_id<T>();
        type_meta* existing = raw_slot(tid);
        if (existing != nullptr)
        {
            if (existing->state == static_cast<uint8_t>(type_state::retired))
            {
                return detail::report(om_err_reflect_busy, existing->name);
            }
            if (existing->state != static_cast<uint8_t>(type_state::live))
            {
                return detail::report(om_err_reflect_type_not_found);
            }
            if (existing->name == nullptr && name != nullptr)
            {
                operating_message nr = attach_type_name(existing, name);
                if (!nr) { return nr; }
            }
            if constexpr (Traverse)
            {
                operating_message pre = aggregate_auto_precheck<T>();
                if (!pre) { return pre; }
            }
            if constexpr (Traverse && std::is_aggregate_v<T> && std::is_default_constructible_v<T>)
            {
                if (existing->field_count == 0)
                {
                    operating_message tr = traverse_aggregate_into<T>(existing);
                    if (!tr) { return tr; }
                }
            }
            return {};
        }

        if constexpr (Traverse)
        {
            operating_message pre = aggregate_auto_precheck<T>();
            if (!pre) { return pre; }
        }
        type_meta* m = new (std::nothrow) type_meta{};
        if (m == nullptr)
        {
            return detail::report(om_err_out_of_memory, detail::type_name_cstr<T>(), nullptr, 0, msg_level::error);
        }
        fill_type_identity<T>(m);
        if constexpr (Traverse && std::is_aggregate_v<T> && std::is_default_constructible_v<T>)
        {
            {
                operating_message tr = traverse_aggregate_into<T>(m);
                if (!tr)
                {
                    delete m;
                    return tr;
                }
            }
        }
        const char* use_name = (name != nullptr && name[0] != '\0') ? name : detail::type_name_cstr<T>();
        const char* stored = intern_name(std::string_view(use_name));
        if (stored == nullptr)
        {
            delete m;
            return detail::failure(om_err_out_of_memory, msg_level::error);
        }
        const int owner = names_.resolve(std::string_view(stored));
        if (owner >= 0 && owner != tid)
        {
            delete m;
            return detail::report(om_err_reflect_duplicate, use_name);
        }
        if (!type_entries_.ensure(static_cast<size_t>(tid) + 1))
        {
            delete m;
            return detail::report(om_err_out_of_memory, use_name, nullptr, 0, msg_level::error);
        }
        if (!names_.bind(std::string_view(stored), tid))
        {
            delete m;
            return detail::report(om_err_out_of_memory, use_name, nullptr, 0, msg_level::error);
        }
        m->name = stored;
        m->state = static_cast<uint8_t>(type_state::live);
        type_entries_[static_cast<size_t>(tid)] = m;
        ++type_count_;
        (void)type_id::bind_def_name(std::string_view(stored), tid);
        return {};
    }

    // 自动展开前置判定: 位域/裸数组花括号省略/含数据基类不可分解/超上限 -> 整类型失败且不触碰任何类型槽
    template<typename T>
    operating_message aggregate_auto_precheck() noexcept
    {
        if constexpr (!std::is_aggregate_v<T> || !std::is_default_constructible_v<T>)
        {
            return {};
        }
        else
        {
            if constexpr (detail::exceeds_field_limit_v<T>)
            {
                return detail::report(om_err_reflect_limit,
                                      detail::type_name_cstr<T>(), nullptr,
                                      static_cast<size_t>(REFLECT_MAX_FIELDS), msg_level::warn);
            }
            else if constexpr (detail::aggregate_has_data_base_v<T>
                               || detail::has_bitfield_v<T> || detail::has_raw_array_member_v<T>)
            {
                return detail::report(om_err_reflect_aggregate_unsupported,
                                      detail::type_name_cstr<T>(), nullptr, 0, msg_level::warn);
            }
            else
            {
                return {};
            }
        }
    }

    template<typename T>
    operating_message traverse_aggregate_into(type_meta* m) noexcept
    {
        if constexpr (detail::exceeds_field_limit_v<T>)
        {
            return detail::report(om_err_reflect_limit, m->name, nullptr, static_cast<size_t>(REFLECT_MAX_FIELDS), msg_level::warn);
        }
        else if constexpr (!std::is_aggregate_v<T> || !std::is_default_constructible_v<T>)
        {
            (void)m;
            return {};
        }
        else
        {
            const size_t before = m->field_count;
            T obj{};
            const size_t base_addr = reinterpret_cast<size_t>(std::addressof(obj));
            operating_message err;
            bool bad_ref_member = false;
            detail::for_each_member(obj, [&](auto&& member, size_t idx)
            {
                if (!err || bad_ref_member) { return; }
                using member_arg_t = std::remove_cvref_t<decltype(member)>;
                if constexpr (std::is_same_v<member_arg_t, detail::ref_member_tag>)
                {
                    bad_ref_member = true;
                    return;
                }
                else
                {
                    using member_type = member_arg_t;
                    const auto addr_m = reinterpret_cast<size_t>(std::addressof(member));
                    if (addr_m < base_addr || addr_m - base_addr > sizeof(T) || sizeof(member_type) > sizeof(T) - (addr_m - base_addr))
                    {
                        bad_ref_member = true;
                        return;
                    }
                    const ptrdiff_t offset = static_cast<ptrdiff_t>(addr_m - base_addr);
                    char auto_name[48]{};
                    int pos = 0;
                    const char prefix[] = "field_";
                    for (int k = 0; prefix[k] != '\0'; ++k) { auto_name[pos++] = prefix[k]; }
                    size_t n = idx;
                    char digits[24];
                    int dn = 0;
                    do
                    {
                        digits[dn++] = static_cast<char>('0' + static_cast<int>(n % 10));
                        n /= 10;
                    } while (n > 0 && dn < 23);
                    while (dn > 0 && pos < 47) { auto_name[pos++] = digits[--dn]; }
                    auto_name[pos] = '\0';

                    operating_message r;
                    if constexpr (std::is_array_v<member_type>)
                    {
                        r = append_array_member_into<member_type>(m, auto_name, offset, nullptr);
                    }
                    else if constexpr (detail::is_std_array_v<member_type>)
                    {
                        r = append_std_array_member_into<member_type>(m, auto_name, offset);
                    }
                    else
                    {
                        r = try_append_field(m, auto_name, offset,
                            type_id::get_type_id<detail::canonical_type_t<member_type>>(),
                            detail::field_flags_of(std::is_const_v<std::remove_reference_t<decltype(member)>>, false),
                            0, 0, {0, 0, 0, 0}, sizeof(member_type), std::is_trivially_copyable_v<member_type>);
                        if (r) { detail::ensure_field_ops<std::remove_cv_t<member_type>>(); }
                    }
                    if (!r) { err = r; }
                }
            });
            if (bad_ref_member)
            {
                while (m->field_count > before)
                {
                    --m->field_count;
                    m->fields[m->field_count] = field_meta{};
                }
                rebuild_field_index(m);
                return detail::report(om_err_reflect_aggregate_unsupported, m->name, nullptr, 0, msg_level::warn);
            }
            if (!err)
            {
                while (m->field_count > before)
                {
                    --m->field_count;
                    m->fields[m->field_count] = field_meta{};
                }
                rebuild_field_index(m);
                return err;
            }
            return {};
        }
    }

    template<typename MemberArr>
    operating_message append_array_member_into(type_meta* m, const char* name, ptrdiff_t offset, const void* elem_ptr) noexcept
    {
        (void)elem_ptr;
        using raw_m = std::remove_cv_t<MemberArr>;
        using elem = detail::array_element_of_t<raw_m>;
        constexpr uint32_t rank = static_cast<uint32_t>(std::rank_v<raw_m>);
        size_t dims[rank > 0 ? rank : 1]{};
        fill_ext_size<raw_m>(dims, std::make_index_sequence<std::rank_v<raw_m>>{});
        size_t total = 1;
        for (uint32_t i = 0; i < rank; ++i) { total *= dims[i]; }
        std::array<size_t, 4> ext_arr{0, 0, 0, 0};
        for (uint32_t i = 0; i < rank && i < 4; ++i) { ext_arr[i] = dims[i]; }
        const size_t* extra = rank > 4 ? dims + 4 : nullptr;
        const size_t extra_n = rank > 4 ? static_cast<size_t>(rank - 4) : size_t{0};
        operating_message r = try_append_field(m, name, offset, type_id::get_type_id<std::remove_cv_t<elem>>(),
            detail::field_flags_of(std::is_const_v<MemberArr>, false), rank,
            total, ext_arr, sizeof(elem), std::is_trivially_copyable_v<elem>, nullptr, nullptr, extra, extra_n);
        if (r) { detail::ensure_field_ops<std::remove_cv_t<elem>>(); }
        return r;
    }

    template<typename StdArr>
    operating_message append_std_array_member_into(type_meta* m, const char* name, ptrdiff_t offset) noexcept
    {
        using raw_s = std::remove_cv_t<StdArr>;
        using elem = detail::std_array_element_t<raw_s>;
        const size_t n = detail::std_array_size_v<raw_s>;
        const std::array<size_t, 4> ext_arr{n, 0, 0, 0};
        operating_message r = try_append_field(m, name, offset, type_id::get_type_id<std::remove_cv_t<elem>>(),
            detail::field_flags_of(std::is_const_v<StdArr>, false), 1,
            n, ext_arr, sizeof(elem), std::is_trivially_copyable_v<elem>);
        if (r) { detail::ensure_field_ops<std::remove_cv_t<elem>>(); }
        return r;
    }

    static void rebuild_field_index(type_meta* m) noexcept
    {
        m->field_names.clear_keep_capacity();
        (void)m->field_names.reserve(m->field_count);
        for (size_t i = 0; i < m->field_count; ++i)
        {
            if (m->fields[i].name != nullptr
                && !m->field_names.bind(std::string_view(m->fields[i].name), static_cast<int>(i + 1)))
            {
                m->field_names.clear();
                return;
            }
        }
    }

    operating_message try_append_field(type_meta* m, const char* name, ptrdiff_t offset, int field_type_id,
                                       uint8_t flags, uint32_t rank, size_t total,
                                       const std::array<size_t, 4>& ext, size_t stride, bool tc,
                                       field_read_func ra = nullptr, field_write_func wa = nullptr,
                                       const size_t* extra_dims = nullptr, size_t extra_n = 0) noexcept
    {
        if (m == nullptr || !valid_name(name)) { return invalid_name_failure(name); }
        const std::string_view sv(name);
        const size_t fidx = m->field_count;
        if (fidx >= 2147483640u)
        {
            return detail::report(om_err_capacity_exceeded, m->name, name, fidx, msg_level::error);
        }
        if (!m->fields.ensure(fidx + 1))
        {
            return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
        }
        const char* stored_name = intern_name(sv);
        if (stored_name == nullptr)
        {
            return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
        }
        field_meta fm{};
        fm.name = stored_name;
        fm.offset = offset;
        fm.type_id = field_type_id;
        fm.flags = (ra != nullptr) ? static_cast<uint8_t>(flags | field_flag_accessor) : flags;
        fm.array_rank = rank;
        fm.total_elements = total;
        fm.element_stride = stride;
        fm.trivially_copyable = tc;
        fm.cold = nullptr;

        m->fields[fidx] = fm;
        const int ins = m->field_names.insert_unique(std::string_view(stored_name, sv.size()), static_cast<int>(fidx + 1));
        if (ins != 1)
        {
            m->fields[fidx] = field_meta{};
            if (ins == 0) { return detail::report(om_err_reflect_duplicate, m->name, name); }
            return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
        }

        // 仅数组或访问器字段按需分配冷块 (标量普通字段 cold 保持 nullptr, 零冷池开销)
        if (rank > 0 || ra != nullptr || wa != nullptr)
        {
            field_cold_meta* c = detail::ensure_field_cold_meta(m, m->fields[fidx]);
            bool cold_ok = (c != nullptr);
            if (cold_ok && c != nullptr)
            {
                c->extents = ext;
                c->read_accessor = ra;
                c->write_accessor = wa;
                if (extra_dims != nullptr && extra_n > 0)
                {
                    c->ext_extents.increase_capacity(extra_n);
                    for (size_t i = 0; i < extra_n; ++i)
                    {
                        const size_t b = c->ext_extents.size();
                        c->ext_extents.emplace_back(extra_dims[i]);
                        if (c->ext_extents.size() != b + 1) { cold_ok = false; break; }
                    }
                }
            }
            if (!cold_ok)
            {
                (void)m->field_names.unbind(std::string_view(stored_name, sv.size()));
                m->fields[fidx] = field_meta{};
                return detail::report(om_err_out_of_memory, m->name, name, fidx, msg_level::error);
            }
        }

        m->field_count = fidx + 1;
        bump_local_version_for_type(m->type_id);
        return {};
    }

    template<typename T, typename M>
    operating_message register_scalar_field(const char* name, M T::* ptr) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return invalid_name_failure(name); }
        type_meta* m = ensure_live_type<T>();
        if (m == nullptr) { return slot_block_reason<T>(); }
        const size_t offset = detail::offset_of(ptr);
        if (offset > detail::max_field_offset) { return detail::report(om_err_out_of_range, m->name, name); }
        using bare_t = std::remove_cv_t<M>;
        const int tid = type_id::get_type_id<bare_t>();
        operating_message r = try_append_field(m, name, static_cast<ptrdiff_t>(offset), tid,
            detail::field_flags_of(std::is_const_v<M>, true), 0, 0, {0, 0, 0, 0},
            sizeof(M), std::is_trivially_copyable_v<bare_t>);
        if (r) { detail::ensure_field_ops<bare_t>(); }
        return r;
    }

    static bool method_matches(const type_meta* m, const char* name, invoker_func inv,
                               const void* bytes, size_t n_bytes) noexcept
    {
        if (m == nullptr || name == nullptr) { return false; }
        auto eq_fn = [&](const method_meta& mm) noexcept -> bool
        {
            if (mm.name == nullptr || std::strcmp(mm.name, name) != 0) { return false; }
            if (n_bytes == 0) { return inv == nullptr || mm.invoker == inv; }
            if (mm.fn_size != n_bytes) { return false; }
            return bytes != nullptr && std::memcmp(mm.fn_storage.data(), bytes, n_bytes) == 0;
        };
        if (m->method_names.size() > 0)
        {
            // O(1) 按名定位首个同名项, 只沿该名字的同名重载链匹配 (不回扫全表其他方法)
            int head1 = m->method_names.resolve(std::string_view(name));
            if (head1 <= 0 || static_cast<size_t>(head1) > m->method_count) { return false; }
            int cur = head1 - 1;
            for (size_t steps = 0; cur >= 0 && steps < m->method_count; ++steps)
            {
                if (eq_fn(m->methods[static_cast<size_t>(cur)])) { return true; }
                cur = m->methods[static_cast<size_t>(cur)].next_same_name;
            }
            return false;
        }
        for (size_t i = 0; i < m->method_count; ++i)
        {
            if (eq_fn(m->methods[i])) { return true; }
        }
        return false;
    }

    operating_message append_method(type_meta* m, const method_meta& mm) noexcept
    {
        const size_t midx = m->method_count;
        if (midx + 1 >= static_cast<size_t>(0x7fffffff))
        {
            return detail::report(om_err_out_of_range, m->name, mm.name, midx);
        }
        if (!m->methods.ensure(midx + 1) || !detail::ensure_int_slots(m->method_chain_tails, midx + 1))
        {
            return detail::report(om_err_out_of_memory, m->name, mm.name, midx, msg_level::error);
        }
        int head1 = -1;
        if (mm.name != nullptr) { head1 = m->method_names.resolve(std::string_view(mm.name)); }
        method_meta to_add = mm;
        to_add.next_same_name = -1;
        to_add.declaring_type_id = m->type_id;
        m->methods[midx] = to_add;
        if (mm.name != nullptr)
        {
            std::string_view nm(mm.name);
            if (head1 > 0 && static_cast<size_t>(head1) <= midx)
            {
                const size_t head_idx = static_cast<size_t>(head1 - 1);
                size_t tail_idx = head_idx;
                if (head_idx < m->method_chain_tails.size())
                {
                    const int t = m->method_chain_tails[head_idx];
                    if (t >= 0 && static_cast<size_t>(t) <= midx) { tail_idx = static_cast<size_t>(t); }
                }
                m->methods[tail_idx].next_same_name = static_cast<int>(midx);
                m->method_chain_tails[head_idx] = static_cast<int>(midx);
                m->method_chain_tails[midx] = static_cast<int>(midx);
            }
            else
            {
                m->method_chain_tails[midx] = static_cast<int>(midx);
                if (!m->method_names.bind(nm, static_cast<int>(midx + 1)))
                {
                    m->methods[midx] = method_meta{};
                    m->method_chain_tails[midx] = -1;
                    return detail::report(om_err_out_of_memory, m->name, mm.name, midx, msg_level::error);
                }
            }
        }
        m->method_count = midx + 1;
        return {};
    }

    // 重建方法名哈希索引与同名重载链 (降序预处理实现 O(N) 时间与链表头=最小下标)
    void rebuild_method_index(type_meta* m) noexcept
    {
        if (m == nullptr) { return; }
        m->method_names.clear_keep_capacity();
        (void)m->method_names.reserve(m->method_count);
        if (!detail::ensure_int_slots(m->method_chain_tails, m->method_count)) { return; }
        for (size_t ii = m->method_count; ii-- > 0;)
        {
            method_meta& cur = m->methods[ii];
            cur.next_same_name = -1;
            m->method_chain_tails[ii] = static_cast<int>(ii);
            if (cur.name == nullptr || ii + 1 >= static_cast<size_t>(0x7fffffff)) { continue; }
            std::string_view nm(cur.name);
            const int head1 = m->method_names.resolve(nm);
            if (head1 > 0 && static_cast<size_t>(head1 - 1) <= m->method_count)
            {
                const size_t old_head = static_cast<size_t>(head1 - 1);
                int group_tail = static_cast<int>(ii);
                if (old_head < m->method_chain_tails.size()) { group_tail = m->method_chain_tails[old_head]; }
                cur.next_same_name = head1 - 1;
                m->method_chain_tails[ii] = group_tail;
                if (!m->method_names.unbind(nm))
                {
                    m->method_names.clear();
                    return;
                }
            }
            if (!m->method_names.bind(nm, static_cast<int>(ii + 1)))
            {
                m->method_names.clear();
                return;
            }
        }
    }

    void compact_methods(type_meta* m, size_t remove_idx) noexcept
    {
        const size_t n = m->method_count;
        for (size_t j = remove_idx; j + 1 < n; ++j)
        {
            m->methods[j] = std::move(m->methods[j + 1]);
        }
        m->methods[n - 1] = method_meta{};
        m->method_count = n - 1;
    }

    operating_message remove_methods_matching(type_meta* m, const char* name, invoker_func inv,
                                              const void* bytes, size_t n_bytes, bool match_invoker) noexcept
    {
        if (!valid_name(name)) { return invalid_name_failure(name); }
        size_t removed = 0;
        for (size_t i = 0; i < m->method_count;)
        {
            const method_meta& mm = m->methods[i];
            bool hit = (mm.name != nullptr && std::strcmp(mm.name, name) == 0);
            if (hit && (bytes == nullptr || n_bytes == 0) && match_invoker && mm.invoker != inv) { hit = false; }
            if (hit && bytes != nullptr && n_bytes > 0)
            {
                hit = (mm.fn_size == n_bytes && std::memcmp(mm.fn_storage.data(), bytes, n_bytes) == 0);
            }
            if (hit)
            {
                compact_methods(m, i);
                ++removed;
            }
            else { ++i; }
        }
        if (removed == 0) { return detail::report(om_err_reflect_method_not_found, m->name, name); }
        rebuild_method_index(m);
        return {};
    }

    operating_message rename_method_matching(type_meta* m, const char* old_name, const char* new_name,
                                             invoker_func inv, const void* bytes, size_t n_bytes) noexcept
    {
        bool any = false;
        for (size_t i = 0; i < m->method_count; ++i)
        {
            const method_meta& mm = m->methods[i];
            if (mm.name == nullptr || std::strcmp(mm.name, old_name) != 0) { continue; }
            if ((bytes == nullptr || n_bytes == 0) && inv != nullptr && mm.invoker != inv) { continue; }
            if (bytes != nullptr && n_bytes > 0
                && (mm.fn_size != n_bytes || std::memcmp(mm.fn_storage.data(), bytes, n_bytes) != 0))
            {
                continue;
            }
            any = true;
            break;
        }
        if (!any) { return detail::report(om_err_reflect_method_not_found, m->name, old_name); }
        const char* stored_new = intern_name(std::string_view(new_name));
        if (stored_new == nullptr) { return detail::failure(om_err_out_of_memory, msg_level::error); }
        for (size_t i = 0; i < m->method_count; ++i)
        {
            method_meta& mm = m->methods[i];
            if (mm.name == nullptr || std::strcmp(mm.name, old_name) != 0) { continue; }
            if ((bytes == nullptr || n_bytes == 0) && inv != nullptr && mm.invoker != inv) { continue; }
            if (bytes != nullptr && n_bytes > 0
                && (mm.fn_size != n_bytes || std::memcmp(mm.fn_storage.data(), bytes, n_bytes) != 0))
            {
                continue;
            }
            mm.name = stored_new;
        }
        rebuild_method_index(m);
        return {};
    }

    static void rollback_enum_values(enum_meta* em, size_t old_size) noexcept
    {
        while (em->values.size() > old_size)
        {
            em->values.erase_unordered(em->values.size() - 1);
        }
    }

    template<typename D, typename B>
    operating_message add_base_entry(ptrdiff_t offset, void* (*adjust)(void*) noexcept) noexcept
    {
        operating_message gate = check_writable();
        if (!gate) { return gate; }
        const int did = type_id::get_type_id<D>();
        const int bid = type_id::get_type_id<B>();
        if (did == bid || base_reaches(bid, did))
        {
            return detail::report(om_err_invalid_argument, detail::type_name_cstr<D>(), detail::type_name_cstr<B>());
        }
        type_meta* dm = ensure_live_type<D>();
        type_meta* bm = ensure_live_type<B>();
        if (dm == nullptr || bm == nullptr)
        {
            return detail::report(om_err_reflect_type_not_found);
        }
        for (size_t i = 0; i < dm->base_offsets.size(); ++i)
        {
            if (dm->base_offsets[i].base_type_id == bid)
            {
                return detail::report(om_err_reflect_duplicate, dm->name, bm->name);
            }
        }
        const size_t bb = bm->derived_type_ids.size();
        bm->derived_type_ids.emplace_back(did);
        if (bm->derived_type_ids.size() != bb + 1)
        {
            return detail::report(om_err_out_of_memory, dm->name, bm->name, 0, msg_level::error);
        }
        const size_t db = dm->base_offsets.size();
        dm->base_offsets.emplace_back(base_offset_entry{bid, offset, adjust});
        if (dm->base_offsets.size() != db + 1)
        {
            bm->derived_type_ids.erase_unordered(bm->derived_type_ids.size() - 1);
            return detail::report(om_err_out_of_memory, dm->name, bm->name, 0, msg_level::error);
        }
        bump_local_version_for_type(did);
        return {};
    }

    bool ensure_enum_slots(size_t count) noexcept
    {
        while (enum_entries_.size() < count)
        {
            const size_t before = enum_entries_.size();
            if (enum_entries_.size() >= count) { break; }
            enum_entries_.increase_capacity(count);
            enum_entries_.emplace_back(static_cast<enum_meta*>(nullptr));
            if (enum_entries_.size() != before + 1) { return false; }
        }
        return enum_entries_.size() >= count;
    }

    template<typename Arr, size_t... Is>
    static void fill_ext_size(size_t* ext, std::index_sequence<Is...>) noexcept
    {
        ((ext[Is] = static_cast<size_t>(std::extent_v<Arr, Is>)), ...);
        (void)ext;
    }

    template<typename Arr, size_t... Is>
    static void fill_ext_impl(uint32_t (&ext)[4], std::index_sequence<Is...>) noexcept
    {
        ((ext[Is] = static_cast<uint32_t>(std::extent_v<Arr, Is>)), ...);
        (void)ext;
    }
};

// 默认全局存储实例 (独立 manager 之外的便捷入口)
inline storage& global() noexcept
{
    static storage instance;
    return instance;
}

} // namespace reflect
