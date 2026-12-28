#pragma once

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "config/reflect_config.hpp"
#include "part/dense.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"
#include "reflection/base/foundation.hpp"
#include "reflection/base/invoke.hpp"
#include "reflection/core/storage.hpp"
#include "reflection/core/query.hpp"
#include "reflection/ops/views.hpp"

// manager.hpp - 反射高层管理器: 冻结/改名/删改/属性/继承/构造销毁与完整注册接口
// 命名空间: reflect

namespace reflect {

// 字段视图: 本类型直接字段顺序遍历, 越界访问不 abort 而是上报并给兜底对象
class field_view
{
public:
    class iterator
    {
        const type_meta* meta_{nullptr};
        size_t idx_{0};

    public:
        iterator() noexcept = default;
        iterator(const type_meta* m, size_t i) noexcept : meta_(m), idx_(i) {}
        const field_meta& operator*() const noexcept { return field_view::deref(meta_, idx_); }
        const field_meta* operator->() const noexcept { return &field_view::deref(meta_, idx_); }
        iterator& operator++() noexcept { ++idx_; return *this; }
        iterator operator++(int) noexcept { iterator t = *this; ++idx_; return t; }
        bool operator==(const iterator& o) const noexcept { return meta_ == o.meta_ && idx_ == o.idx_; }
        bool operator!=(const iterator& o) const noexcept { return !(*this == o); }
    };

    field_view() noexcept = default;
    explicit field_view(const type_meta* m) noexcept : meta_(m) {}

    [[nodiscard]] size_t size() const noexcept { return meta_ ? meta_->field_count : 0; }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] iterator begin() const noexcept { return iterator(meta_, 0); }
    [[nodiscard]] iterator end() const noexcept { return iterator(meta_, size()); }
    [[nodiscard]] const field_meta& operator[](size_t i) const noexcept { return deref(meta_, i); }
    [[nodiscard]] const field_meta* at(size_t i) const noexcept
    {
        return (meta_ != nullptr && i < meta_->field_count) ? &meta_->fields[i] : nullptr;
    }

private:
    const type_meta* meta_{nullptr};

    static const field_meta& deref(const type_meta* m, size_t i) noexcept
    {
        if (m != nullptr && i < m->field_count) { return m->fields[i]; }
        (void)detail::report(om_err_out_of_range, m ? m->name : nullptr, nullptr, i);
        static const field_meta fallback{};
        return fallback;
    }
};

// 方法视图: 本类型直接方法顺序遍历
class method_view
{
public:
    class iterator
    {
        const type_meta* meta_{nullptr};
        size_t idx_{0};

    public:
        iterator() noexcept = default;
        iterator(const type_meta* m, size_t i) noexcept : meta_(m), idx_(i) {}
        const method_meta& operator*() const noexcept { return method_view::deref(meta_, idx_); }
        const method_meta* operator->() const noexcept { return &method_view::deref(meta_, idx_); }
        iterator& operator++() noexcept { ++idx_; return *this; }
        iterator operator++(int) noexcept { iterator t = *this; ++idx_; return t; }
        bool operator==(const iterator& o) const noexcept { return meta_ == o.meta_ && idx_ == o.idx_; }
        bool operator!=(const iterator& o) const noexcept { return !(*this == o); }
    };

    method_view() noexcept = default;
    explicit method_view(const type_meta* m) noexcept : meta_(m) {}

    [[nodiscard]] size_t size() const noexcept { return meta_ ? meta_->method_count : 0; }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] iterator begin() const noexcept { return iterator(meta_, 0); }
    [[nodiscard]] iterator end() const noexcept { return iterator(meta_, size()); }
    [[nodiscard]] const method_meta& operator[](size_t i) const noexcept { return deref(meta_, i); }
    [[nodiscard]] const method_meta* at(size_t i) const noexcept
    {
        return (meta_ != nullptr && i < meta_->method_count) ? &meta_->methods[i] : nullptr;
    }

private:
    const type_meta* meta_{nullptr};

    static const method_meta& deref(const type_meta* m, size_t i) noexcept
    {
        if (m != nullptr && i < m->method_count) { return m->methods[i]; }
        (void)detail::report(om_err_out_of_range, m ? m->name : nullptr, nullptr, i);
        static const method_meta fallback{};
        return fallback;
    }
};

class manager
{
public:
    manager() noexcept = default;

    [[nodiscard]] storage& store() noexcept { return store_; }
    [[nodiscard]] const storage& store() const noexcept { return store_; }

    void freeze() noexcept { store_.freeze(); }
    void unfreeze() noexcept { store_.unfreeze(); }
    [[nodiscard]] bool frozen() const noexcept { return store_.frozen(); }

    // === 增: 类型 ===

    template<typename T>
    operating_message add_type() noexcept
    {
        return add_type_as<T>(detail::type_name_cstr<T>());
    }

    template<typename T>
    operating_message add_type_as(const char* name) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return bad_name(); }
        return store_.register_type_only<T>(name);
    }

    template<typename T>
    operating_message add_aggregate_type(const char* name = nullptr) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (name != nullptr && !valid_name(name)) { return bad_name(); }
        return store_.register_type<T>(name != nullptr ? name : detail::type_name_cstr<T>());
    }

    // === 增: 字段 ===

    template<typename T, typename M>
    operating_message add_field(const char* name, M T::* ptr) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return bad_name(); }
        query_view q = get<T>();
        if (!q.valid()) { return detail::report(om_err_reflect_type_not_found); }
        if (detail::find_local_field(q.meta(), std::string_view(name)) != nullptr)
        {
            return detail::report(om_err_reflect_duplicate, q.name(), name);
        }
        return store_.register_member_runtime<T, M>(q.name(), name, ptr);
    }

    template<typename T, typename Tuple>
    operating_message add_fields(Tuple&& fields) noexcept
    {
        if constexpr (is_flat_pair_tuple_v<Tuple>)
        {
            return this->add_field<T>(std::get<0>(std::forward<Tuple>(fields)), std::get<1>(std::forward<Tuple>(fields)));
        }
        else
        {
            return std::apply([this](auto&&... pair)
            {
                operating_message result;
                const int fold_seq_[] = {0, ((this->add_field<T>(field_pair_name(pair), field_pair_ptr(pair))), 0)...}; (void)fold_seq_;
                return result;
            }, std::forward<Tuple>(fields));
        }
    }

    template<typename T, typename M>
    operating_message add_fields(std::pair<const char*, M T::*> pair) noexcept
    {
        return add_field<T>(pair.first, pair.second);
    }

    // 使用类内 static auto reflect_fields() 元组一次性注册
    template<typename T>
    operating_message add_reflect_fields() noexcept
    {
        if constexpr (detail::has_member_reflect_fields<T>) { return add_fields<T>(T::reflect_fields()); }
        else { return detail::report(om_err_unsupported_operation); }
    }

    template<typename T>
    operating_message add_array_field(const char* name, size_t offset, int elem_type_id,
        std::span<const size_t> extents, size_t elem_stride = 0, bool tc = true) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.register_array_field_span<T>(name, offset, elem_type_id, extents, elem_stride, tc);
    }

    template<typename T>
    operating_message add_field_accessor(const char* name, int field_type_id,
        field_read_func read_fn, field_write_func write_fn = nullptr) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.register_field_accessor<T>(name, field_type_id, read_fn, write_fn);
    }

    template<typename T>
    operating_message add_field_raw(const char* name, size_t offset, int field_type_id, uint32_t size, bool trivially_copyable) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.add_field_raw<T>(name, offset, field_type_id, size, trivially_copyable);
    }

    template<typename T>
    operating_message add_private_offsets(const offset_desc* descs, size_t count) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.add_private_offsets<T>(descs, count);
    }

    // === 增: 方法 ===

    template<auto Fn>
    operating_message add_method(const char* name) noexcept
    {
        using mfn_type = decltype(Fn);
        static_assert(std::is_member_function_pointer_v<mfn_type>);
        using C = typename detail::mfn_traits<mfn_type>::class_type;
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return bad_name(); }
        query_view q = get<C>();
        if (q.valid() && find_duplicate_local_method(q, name, &detail::mfn_invoker_t<Fn, mfn_type>::invoke,
                                                     method_bytes<Fn>(), sizeof(mfn_type)))
        {
            return detail::report(om_err_reflect_duplicate, q.name(), name);
        }
        return store_.register_method<Fn>(name, -1);
    }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message add_method(const char* name, Fn ptr) noexcept
    {
        return store_.register_method_ptr(name, ptr);
    }

    template<typename T, typename Fn>
        requires (!std::is_member_function_pointer_v<Fn>)
    operating_message add_method(const char* name, Fn fn) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.register_method_fn<T>(name, std::move(fn));
    }

    template<typename Tuple>
    operating_message add_methods(Tuple&& pairs) noexcept
    {
        if constexpr (is_flat_pair_tuple_v<Tuple>)
        {
            return this->add_method(std::get<0>(std::forward<Tuple>(pairs)), std::get<1>(std::forward<Tuple>(pairs)));
        }
        else
        {
            return std::apply([this](auto&&... pair)
            {
                operating_message result;
                const int fold_seq_[] = {0, ((this->add_method(field_pair_name(pair), field_pair_ptr(pair))), 0)...}; (void)fold_seq_;
                return result;
            }, std::forward<Tuple>(pairs));
        }
    }

    template<typename C, typename Tuple>
    operating_message add_static_methods(Tuple&& pairs) noexcept
    {
        if constexpr (is_flat_pair_tuple_v<Tuple>)
        {
            return this->add_static_method<C>(std::get<0>(std::forward<Tuple>(pairs)), std::get<1>(std::forward<Tuple>(pairs)));
        }
        else
        {
            return std::apply([this](auto&&... pair)
            {
                operating_message result;
                const int fold_seq_[] = {0, ((this->add_static_method<C>(field_pair_name(pair), field_pair_ptr(pair))), 0)...}; (void)fold_seq_;
                return result;
            }, std::forward<Tuple>(pairs));
        }
    }

    template<typename T>
    operating_message add_accessed_members() noexcept
    {
        operating_message result = writable();
        if (!result) { return result; }
        if constexpr (detail::has_access_fields<T>) { result += add_fields<T>(reflect_access<T>::fields()); }
        if constexpr (detail::has_access_methods<T>) { result += add_methods(reflect_access<T>::methods()); }
        if constexpr (detail::has_access_static_methods<T>) { result += add_static_methods<T>(reflect_access<T>::static_methods()); }
        if constexpr (!detail::has_access_fields<T> && !detail::has_access_methods<T> && !detail::has_access_static_methods<T>)
        {
            return detail::report(om_err_unsupported_operation);
        }
        return result;
    }

    template<typename C, typename Fn>
        requires std::is_function_v<std::remove_pointer_t<Fn>>
    operating_message add_static_method(const char* name, Fn ptr) noexcept
    {
        return store_.register_static_ptr<C>(name, ptr);
    }

    template<typename C, auto Fn>
    operating_message add_static_method(const char* name) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return bad_name(); }
        using fn_type = decltype(Fn);
        static const fn_type holder = Fn;
        query_view q = get<C>();
        if (q.valid() && find_duplicate_local_method(q, name,
                reinterpret_cast<invoker_func>(&detail::sfn_invoker_t<Fn, fn_type>::invoke), &holder, sizeof(fn_type)))
        {
            return detail::report(om_err_reflect_duplicate, q.name(), name);
        }
        return store_.register_static_method<C, Fn>(name);
    }

    template<auto Fn>
    operating_message add_virtual_method(const char* name, int vtable_offset) noexcept
    {
        using mfn_type = decltype(Fn);
        static_assert(std::is_member_function_pointer_v<mfn_type>);
        using C = typename detail::mfn_traits<mfn_type>::class_type;
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!valid_name(name)) { return bad_name(); }
        query_view q = get<C>();
        if (q.valid() && find_duplicate_local_method(q, name, &detail::mfn_invoker_t<Fn, mfn_type>::invoke,
                                                     method_bytes<Fn>(), sizeof(mfn_type)))
        {
            return detail::report(om_err_reflect_duplicate, q.name(), name);
        }
        return store_.register_method<Fn>(name, vtable_offset);
    }

    // === 增: 枚举 / 基类 / 转换 / 属性 ===

    template<typename E>
        requires std::is_enum_v<E>
    operating_message add_enum(const char* name, std::initializer_list<std::pair<E, const char*>> items) noexcept
    {
        return store_.register_enum<E>(name, items);
    }

    template<typename E>
        requires std::is_enum_v<E>
    operating_message add_enum(const char* name, const std::pair<E, const char*>* items, size_t count) noexcept
    {
        return store_.register_enum_items<E>(name, items, count);
    }

    template<typename E>
        requires std::is_enum_v<E>
    operating_message add_enum(const char* name, std::span<const std::pair<E, const char*>> items) noexcept
    {
        return store_.register_enum_items<E>(name, items.data(), items.size());
    }

    template<typename D, typename B>
    operating_message add_base() noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!has<D>() || !has<B>()) { return detail::report(om_err_reflect_type_not_found); }
        return store_.register_base_typed<D, B>();
    }

    template<typename D, typename B>
    operating_message add_base_with_offset(ptrdiff_t offset) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!has<D>() || !has<B>()) { return detail::report(om_err_reflect_type_not_found); }
        return store_.add_base_with_offset<D, B>(offset);
    }

    template<typename D, typename B>
    operating_message add_base_with_adjuster(void* (*adjust)(void*) noexcept) noexcept
    {
        return store_.add_base_with_adjuster<D, B>(adjust);
    }

    template<typename T>
    operating_message set_construct_destruct(construct_func create, destruct_func destroy) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.set_construct_destruct<T>(create, destroy);
    }

    template<typename From, typename To>
    operating_message add_convert() noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if (!has<From>()) { return detail::report(om_err_reflect_type_not_found); }
        return store_.register_convert<From, To>();
    }

    template<typename From, typename To, auto Fn>
    operating_message add_convert() noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        return store_.register_convert_nttp<From, To, Fn>();
    }

    template<typename From, typename To>
    operating_message add_convert(void (*fn)(const void*, void*) noexcept) noexcept
    {
        return store_.register_convert_fn<From, To>(fn);
    }

    template<typename From, typename To>
    operating_message add_convert(void (*fn)(const From&, To*) noexcept) noexcept
    {
        return store_.register_convert_fn<From, To>(fn);
    }

    template<typename T, typename V>
    operating_message add_field_attr(const char* field, const char* key, V&& value) noexcept
    {
        return store_.set_field_attr<T>(field, key, std::forward<V>(value));
    }

    // === 删 ===

    template<typename T>
    operating_message retire_type() noexcept { return store_.retire_type<T>(); }

    template<typename T>
    operating_message purge_type() noexcept { return store_.purge_type<T>(); }

    template<typename T>
    operating_message remove_field(const char* name) noexcept { return store_.remove_field<T>(name); }

    template<auto Fn>
    operating_message remove_method(const char* name) noexcept { return store_.remove_method<Fn>(name); }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message remove_method(const char* name, Fn ptr) noexcept
    {
        return store_.remove_method_ptr(name, ptr);
    }

    template<typename C, auto Fn>
    operating_message remove_static_method(const char* name) noexcept
    {
        return store_.remove_static_method<C, Fn>(name);
    }

    template<typename E>
    operating_message remove_enum() noexcept { return store_.remove_enum<E>(); }

    template<typename D, typename B>
    operating_message remove_base() noexcept { return store_.remove_base<D, B>(); }

    // === 改 ===

    template<typename T>
    operating_message rename_type(const char* new_name) noexcept { return store_.rename_type<T>(new_name); }

    template<typename T>
    operating_message rename_field(const char* old_name, const char* new_name) noexcept
    {
        return store_.rename_field<T>(old_name, new_name);
    }

    template<typename T, typename M>
    operating_message rebind_field(const char* name, M T::* ptr) noexcept
    {
        operating_message gate = writable();
        if (!gate) { return gate; }
        if constexpr (detail::array_field_type<M>) { return detail::report(om_err_unsupported_operation); }
        else { return store_.rebind_field_at<T, M>(name, detail::offset_of(ptr)); }
    }

    template<auto Fn>
    operating_message rename_method(const char* old_name, const char* new_name) noexcept
    {
        return store_.rename_method<Fn>(old_name, new_name);
    }

    template<typename Fn>
        requires std::is_member_function_pointer_v<Fn>
    operating_message rename_method(const char* old_name, const char* new_name, Fn ptr) noexcept
    {
        return store_.rename_method_ptr(old_name, new_name, ptr);
    }

    template<typename T>
    operating_message set_field_flags(const char* name, uint8_t flags) noexcept
    {
        return store_.set_field_flags<T>(name, flags);
    }

    template<typename T, typename V>
    operating_message set_field_attr(const char* field, const char* key, V&& value) noexcept
    {
        return store_.set_field_attr<T>(field, key, std::forward<V>(value));
    }

    // === 查 (纯查询不产生错误) ===

    template<typename T>
    [[nodiscard]] query_view get() noexcept
    {
        return query_view(store_.get_type(type_id::get_type_id<T>()), &store_);
    }

    [[nodiscard]] query_view find(const char* type_name) noexcept
    {
        return query_view(store_.find_type(type_name), &store_);
    }

    template<typename T>
    [[nodiscard]] bool has() noexcept
    {
        return store_.get_type(type_id::get_type_id<T>()) != nullptr;
    }

    template<typename T>
    [[nodiscard]] const field_meta* field(const char* name) noexcept
    {
        return get<T>().field_by_name(name);
    }

    template<typename T>
    [[nodiscard]] const method_meta* method(const char* name) noexcept
    {
        return get<T>().method_by_name(name);
    }

    // === 调用 ===

    // 有返回值方法: 结果写 out (支持返回值/引用到值拷贝)
    template<typename R, typename T, typename... Args>
    operating_message invoke(R& out, T& obj, const char* name, Args&&... args) noexcept
    {
        query_view q = get<T>();
        return q.template invoke_into<R>(out, &obj, name, std::forward<Args>(args)...);
    }

    template<typename T, typename... Args>
    operating_message invoke_void(T& obj, const char* name, Args&&... args) noexcept
    {
        return get<T>().invoke_void_call(static_cast<void*>(&obj), name, std::forward<Args>(args)...);
    }

    // 直接以已知 method_meta 记录调用 (m 可来自本类型或基类记录, 自动调整对象地址)
    template<typename R, typename T, typename... Args>
    operating_message invoke_method(R& out, T& obj, const method_meta* m, Args&&... args) noexcept
    {
        query_view q = get<T>();
        return q.template invoke_method_into<R>(out, &obj, m, std::forward<Args>(args)...);
    }

    template<typename T, typename... Args>
    operating_message invoke_method_void(T& obj, const method_meta* m, Args&&... args) noexcept
    {
        query_view q = get<T>();
        return q.invoke_method_void(&obj, m, std::forward<Args>(args)...);
    }

    template<typename R = void, typename T, typename... Args>
    [[nodiscard]] auto try_invoke_method(T& obj, const method_meta* m, Args&&... args) noexcept
    {
        if (m == nullptr)
        {
            if constexpr (std::is_void_v<R>) { return false; }
            else if constexpr (std::is_reference_v<R>) { return static_cast<std::remove_reference_t<R>*>(nullptr); }
            else { return std::optional<R>{}; }
        }
        query_view q = get<T>();
        return q.template try_invoke_method<R>(&obj, m, std::forward<Args>(args)...);
    }

    template<typename R = void, typename T, typename... Args>
    [[nodiscard]] auto try_invoke(T& obj, const char* name, Args&&... args) noexcept
    {
        query_view q = get<T>();
        if (!q.valid())
        {
            if constexpr (std::is_void_v<R>) { return false; }
            else if constexpr (std::is_reference_v<R>) { return static_cast<std::remove_reference_t<R>*>(nullptr); }
            else { return std::optional<R>{}; }
        }
        return q.template try_invoke<R>(&obj, name, std::forward<Args>(args)...);
    }

    // === 视图 (绑定本实例 storage) ===

    template<typename T>
    [[nodiscard]] field_view get_fields() noexcept { return field_view(get<T>().meta()); }

    template<typename T>
    [[nodiscard]] method_view get_methods() noexcept { return method_view(get<T>().meta()); }

    template<typename T>
    [[nodiscard]] compare_view get_compare() noexcept { return reflect::get_compare(get<T>()); }

    template<typename T>
    [[nodiscard]] hash_view get_hash() noexcept { return reflect::get_hash(get<T>()); }

    template<typename T>
    [[nodiscard]] construct_view get_construct() noexcept { return reflect::get_construct(get<T>()); }

    template<typename T>
    [[nodiscard]] convert_view get_convert() noexcept { return reflect::get_convert(get<T>()); }

    template<typename T>
    [[nodiscard]] attribute_view get_attributes() noexcept { return reflect::get_attributes(get<T>()); }

    template<typename T>
    [[nodiscard]] virtual_dispatch_view get_virtual_dispatch() noexcept { return reflect::get_virtual_dispatch(get<T>()); }

    template<typename T>
    [[nodiscard]] inheritance_view get_inheritance() noexcept { return reflect::get_inheritance(get<T>(), store_); }

    template<typename T>
    [[nodiscard]] container_view get_container(void* obj) noexcept { return as_container(get<T>(), obj); }

    template<typename E>
    [[nodiscard]] enum_view get_enum() noexcept { return enum_view(store_.find_enum<E>()); }

    [[nodiscard]] size_t type_count() const noexcept { return store_.type_count(); }

    // 批量预留指定类型字段/方法的底层存储与哈希索引容量
    template<typename T>
    operating_message reserve_fields(size_t count) noexcept { return store_.reserve_fields<T>(count); }

    template<typename T>
    operating_message reserve_methods(size_t count) noexcept { return store_.reserve_methods<T>(count); }

private:
    storage store_;

    static bool valid_name(const char* name) noexcept { return name != nullptr && name[0] != '\0'; }

    static operating_message bad_name() noexcept
    {
        return detail::report(om_err_reflect_invalid_name);
    }

    operating_message writable() noexcept
    {
        if (store_.frozen()) { return detail::report(om_err_reflect_frozen); }
        return {};
    }

    template<typename T>
    inline static constexpr bool is_flat_pair_tuple_v = []() constexpr -> bool
    {
        using U = std::remove_cvref_t<T>;
        if constexpr (!requires { std::tuple_size<U>::value; }) { return false; }
        else if constexpr (std::tuple_size_v<U> != 2) { return false; }
        else
        {
            using A = decltype(std::get<0>(std::declval<U&>()));
            using B = decltype(std::get<1>(std::declval<U&>()));
            using Bv = std::remove_cvref_t<B>;
            return std::is_convertible_v<A, const char*>
                && (std::is_member_pointer_v<Bv> || std::is_pointer_v<Bv>);
        }
    }();

    template<typename P>
    static auto field_pair_name(P&& p) noexcept -> decltype(std::get<0>(p))
    {
        return std::get<0>(std::forward<P>(p));
    }

    template<typename P>
    static auto field_pair_ptr(P&& p) noexcept -> decltype(std::get<1>(p))
    {
        return std::get<1>(std::forward<P>(p));
    }

    template<auto Fn>
    static const void* method_bytes() noexcept
    {
        static const auto holder = Fn;
        return &holder;
    }

    static bool find_duplicate_local_method(const query_view& q, const char* name, invoker_func inv,
                                            const void* bytes, size_t n) noexcept
    {
        const type_meta* m = q.meta();
        if (m == nullptr) { return false; }
        for (size_t i = 0; i < m->method_count; ++i)
        {
            const method_meta& mm = m->methods[i];
            if (mm.name == nullptr || std::strcmp(mm.name, name) != 0) { continue; }
            if (bytes == nullptr || n == 0)
            {
                if (mm.invoker == inv) { return true; }
                continue;
            }
            if (mm.fn_size == n && std::memcmp(mm.fn_storage.data(), bytes, n) == 0) { return true; }
        }
        return false;
    }
};

} // namespace reflect
