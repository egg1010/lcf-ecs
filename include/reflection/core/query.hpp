#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <new>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

#include "part/dense.hpp"
#include "part/fnv1a.hpp"
#include "part/force_inline.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"
#include "reflection/core/storage.hpp"

// query.hpp - 反射查询视图: 继承可见、O(1) 字段名索引、非 abort 兜底
// 命名空间: reflect

namespace reflect {

namespace detail {

LCF_FORCE_INLINE bool inline_cstr_eq(const char* a, const char* b) noexcept
{
    if (a == nullptr || b == nullptr) { return a == b; }
    size_t i = 0;
    while (a[i] != '\0')
    {
        if (a[i] != b[i]) { return false; }
        if (b[i + 1] == '\0') { return a[i + 1] == '\0'; }
        ++i;
        if (a[i] == '\0') { return b[i] == '\0'; }
        if (a[i] != b[i]) { return false; }
        ++i;
    }
    return b[i] == '\0';
}

inline const storage* query_effective_store(const type_meta* meta, const storage* store) noexcept
{
    if (store != nullptr) { return store; }
    if (meta != nullptr && meta->owner_storage != nullptr) { return meta->owner_storage; }
    return &global();
}

inline const type_meta* query_resolve_type(const type_meta* context_meta, const storage* store, int tid) noexcept
{
    if (tid <= 0) { return nullptr; }
    const storage* s = query_effective_store(context_meta, store);
    const type_meta* m = s != nullptr ? s->get_type(tid) : nullptr;
    if (m == nullptr) { m = global().get_type(tid); }
    return m;
}

inline void* adjust_base_ptr(void* obj, const base_offset_entry& be) noexcept
{
    if (obj == nullptr) { return nullptr; }
    if (be.adjust_fn != nullptr) { return be.adjust_fn(obj); }
    return static_cast<void*>(static_cast<char*>(obj) + be.offset);
}

inline const char* adjust_base_cptr(const char* obj, const base_offset_entry& be) noexcept
{
    if (obj == nullptr) { return nullptr; }
    if (be.adjust_fn != nullptr) { return static_cast<const char*>(be.adjust_fn(const_cast<char*>(obj))); }
    return obj + be.offset;
}

inline constexpr uint32_t query_inherit_depth_limit = LCF_REFLECT_MAX_INHERITANCE_DEPTH;

// 沿已注册基类链把 from_tid 对象指针换算到声明类 to_tid 子对象地址; 不可达返回 nullptr
inline void* adjust_to_type_subobject(const type_meta* context_meta, const storage* store, void* obj,
    int from_tid, int to_tid, uint32_t depth) noexcept
{
    if (obj == nullptr || to_tid <= 0 || from_tid == to_tid) { return obj; }
    if (depth >= query_inherit_depth_limit) { return nullptr; }
    const type_meta* m = query_resolve_type(context_meta, store, from_tid);
    if (m == nullptr) { return nullptr; }
    if (m->type_id == to_tid) { return obj; }
    for (size_t i = 0; i < m->base_offsets.size(); ++i)
    {
        const base_offset_entry& be = m->base_offsets[i];
        void* child = adjust_base_ptr(obj, be);
        if (void* hit = adjust_to_type_subobject(context_meta, store, child, be.base_type_id, to_tid, depth + 1))
        {
            return hit;
        }
    }
    return nullptr;
}

LCF_FORCE_INLINE const field_meta* find_local_field(const type_meta* m, std::string_view name) noexcept;
LCF_FORCE_INLINE const field_meta* find_local_field_cstr(const type_meta* m, const char* cname) noexcept;
inline const method_meta* find_local_method(const type_meta* m, std::string_view name) noexcept;
inline const method_meta* find_local_method_cstr(const type_meta* m, const char* cname) noexcept;
inline const field_meta* find_field_inherited(const type_meta* m, std::string_view name,
    const storage* store, const char* obj_addr, uint32_t depth, const char** out_addr) noexcept;

inline resolved_field find_resolved_fallback(const type_meta* m, std::string_view name,
    const storage* store, uint32_t depth) noexcept
{
    resolved_field out{};
    if (m == nullptr || name.empty() || depth >= query_inherit_depth_limit) { return out; }
    if (const field_meta* local = find_local_field(m, name))
    {
        out.meta = local;
        out.merged_offset = local->offset;
        return out;
    }
    for (size_t i = 0; i < m->base_offsets.size(); ++i)
    {
        const base_offset_entry& be = m->base_offsets[i];
        const type_meta* bm = query_resolve_type(m, store, be.base_type_id);
        if (bm == nullptr) { continue; }
        resolved_field sub = find_resolved_fallback(bm, name, store, depth + 1);
        if (sub.meta != nullptr)
        {
            if (be.adjust_fn == nullptr) { sub.merged_offset += be.offset; }
            out.meta = sub.meta;
            out.merged_offset = sub.merged_offset;
            out.steps = nullptr;
            out.step_count = 0;
            return out;
        }
    }
    return out;
}

template<typename R>
inline bool try_read_field_value(const type_meta* m, const storage* store, const void* obj,
    const field_meta* fm, R& out) noexcept
{
    (void)store;
    if (m == nullptr || obj == nullptr || fm == nullptr || fm->array_rank > 0) { return false; }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return false; }
    if (fm->has_accessor())
    {
        if (const field_read_func rf = fm->read_accessor(); rf != nullptr) { rf(obj, &out); }
        return true;
    }
    const void* p = static_cast<const void*>(static_cast<const char*>(obj) + fm->offset);
    if constexpr (std::is_trivially_copyable_v<R>) { std::memcpy(&out, p, sizeof(R)); return true; }
    else if constexpr (std::is_copy_assignable_v<R>) { out = *static_cast<const R*>(p); return true; }
    else { (void)p; return false; }
}

template<typename R>
inline operating_message read_field_value_checked(const type_meta* m, const storage* store, const void* obj,
    const field_meta* fm, size_t idx_for_report, R& out, const char* fname = nullptr) noexcept
{
    (void)store;
    if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
    if (obj == nullptr) { return detail::report(om_err_null_pointer, m->name, fname); }
    if (fm == nullptr || fm->array_rank > 0) { return detail::report(om_err_reflect_field_not_found, m->name, fname); }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>())
    {
        return detail::report(om_err_type_mismatch, m->name, fname != nullptr ? fname : fm->name, idx_for_report);
    }
    if (fm->has_accessor())
        {
            const field_read_func rf = fm->read_accessor();
            if (rf == nullptr) { return detail::report(om_err_unsupported_operation, m->name, fm->name); }
            rf(obj, &out);
            return {};
        }
    const void* p = static_cast<const void*>(static_cast<const char*>(obj) + fm->offset);
    if constexpr (std::is_trivially_copyable_v<R>) { std::memcpy(&out, p, sizeof(R)); return {}; }
    else if constexpr (std::is_copy_assignable_v<R>) { out = *static_cast<const R*>(p); return {}; }
    else { (void)p; return detail::report(om_err_unsupported_operation, m->name, fm->name); }
}

template<typename R>
inline bool try_write_field_value(const type_meta* m, const storage* store, void* obj,
    const field_meta* fm, const R& value) noexcept
{
    (void)store;
    if (m == nullptr || obj == nullptr || fm == nullptr || fm->array_rank > 0) { return false; }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return false; }
    if (fm->has_accessor())
    {
        const field_write_func wf = fm->write_accessor();
        if (wf == nullptr) { return false; }
        wf(obj, &value);
        return true;
    }
    if (fm->is_const()) { return false; }
    void* p = static_cast<void*>(static_cast<char*>(obj) + fm->offset);
    if constexpr (std::is_trivially_copyable_v<R>) { std::memcpy(p, &value, sizeof(R)); return true; }
    else if constexpr (std::is_copy_assignable_v<R>) { *static_cast<R*>(p) = value; return true; }
    else { (void)p; return false; }
}

template<typename R>
inline operating_message write_field_value_checked(const type_meta* m, const storage* store, void* obj,
    const field_meta* fm, size_t idx_for_report, const R& value, const char* fname = nullptr) noexcept
{
    (void)store;
    if (m == nullptr) { return detail::report(om_err_reflect_type_not_found); }
    if (obj == nullptr) { return detail::report(om_err_null_pointer, m->name, fname); }
    if (fm == nullptr || fm->array_rank > 0) { return detail::report(om_err_reflect_field_not_found, m->name, fname); }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>())
    {
        return detail::report(om_err_type_mismatch, m->name, fname != nullptr ? fname : fm->name, idx_for_report);
    }
    if (fm->has_accessor())
    {
        const field_write_func wf = fm->write_accessor();
        if (wf == nullptr) { return detail::report(om_err_unsupported_operation, m->name, fm->name); }
        wf(obj, &value);
        return {};
    }
    if (fm->is_const()) { return detail::report(om_err_unsupported_operation, m->name, fm->name); }
    void* p = static_cast<void*>(static_cast<char*>(obj) + fm->offset);
    if constexpr (std::is_trivially_copyable_v<R>) { std::memcpy(p, &value, sizeof(R)); return {}; }
    else if constexpr (std::is_copy_assignable_v<R>) { *static_cast<R*>(p) = value; return {}; }
    else { (void)p; return detail::report(om_err_unsupported_operation, m->name, fm->name); }
}

LCF_FORCE_INLINE const field_meta* find_local_field(const type_meta* m, std::string_view name) noexcept
{
    if (m == nullptr || name.empty() || m->field_count == 0) { return nullptr; }
    if (m->field_count > 16 && m->field_names.size() == m->field_count)
    {
        const int pos1 = m->field_names.resolve(name);
        if (pos1 > 0 && static_cast<size_t>(pos1) <= m->field_count) { return &m->fields[static_cast<size_t>(pos1 - 1)]; }
        return nullptr;
    }
    for (size_t i = 0; i < m->field_count; ++i)
    {
        const field_meta& fm = m->fields[i];
        if (fm.name != nullptr && std::strlen(fm.name) == name.size()
            && std::memcmp(fm.name, name.data(), name.size()) == 0) { return &fm; }
    }
    return nullptr;
}

LCF_FORCE_INLINE const field_meta* find_local_field_cstr(const type_meta* m, const char* cname) noexcept
{
    if (m == nullptr || cname == nullptr || cname[0] == '\0' || m->field_count == 0) { return nullptr; }
    if (m->field_count <= 16)
    {
        for (size_t i = 0; i < m->field_count; ++i)
        {
            const field_meta& fm = m->fields[i];
            if (fm.name != nullptr && std::strcmp(fm.name, cname) == 0) { return &fm; }
        }
        return nullptr;
    }
    return find_local_field(m, std::string_view(cname));
}

// === 继承链扁平字段索引: 每类型按派生优先惰性构建一次, 本类型局部版本变化时重建 (不随全局代次误失效) ===
inline void build_flat_fields_rec(const type_meta* m, const storage* st,
    detail::flat_base_step* path, int* type_path, uint32_t depth,
    type_meta* root, bool& failed) noexcept
{
    if (failed || m == nullptr || depth >= query_inherit_depth_limit) { return; }
    for (uint32_t k = 0; k < depth; ++k)
    {
        if (type_path[k] == m->type_id) { return; }
    }
    type_path[depth] = m->type_id;

    for (size_t i = 0; i < m->field_count; ++i)
    {
        const field_meta& fm = m->fields[i];
        if (fm.name == nullptr || fm.name[0] == '\0') { continue; }
        const std::string_view sv(fm.name);
        if (root->flat_fields.resolve(sv) > 0) { continue; }

        detail::flat_field_entry fe{};
        fe.meta = &fm;
        ptrdiff_t fixed_sum = 0;
        bool has_adjust = false;
        for (uint32_t k = 0; k < depth; ++k)
        {
            if (path[k].adjust != nullptr) { has_adjust = true; }
            else { fixed_sum += path[k].offset; }
        }
        if (!has_adjust)
        {
            fe.merged_offset = fixed_sum + fm.offset;
            fe.step_start = 0;
            fe.step_count = 0;
        }
        else
        {
            if (root->flat_step_pool.size() > 0xFFFFFFFEu || root->flat_step_pool.size() + depth > 0xFFFFFFFFu)
            {
                failed = true;
                return;
            }
            fe.step_start = static_cast<uint32_t>(root->flat_step_pool.size());
            for (uint32_t k = 0; k < depth; ++k)
            {
                const size_t before = root->flat_step_pool.size();
                root->flat_step_pool.emplace_back(path[k]);
                if (root->flat_step_pool.size() != before + 1)
                {
                    failed = true;
                    return;
                }
            }
            fe.step_count = depth;
            fe.merged_offset = fm.offset;
        }

        const size_t fi = root->flat_entry_count;
        if (fi >= 0x7FFFFFFEu) { failed = true; return; }
        root->flat_entries.emplace_back(fe);
        if (root->flat_entries.size() != fi + 1) { failed = true; return; }
        if (!root->flat_fields.bind(sv, static_cast<int>(fi + 1))) { failed = true; return; }
        ++root->flat_entry_count;
    }

    for (size_t b = 0; b < m->base_offsets.size(); ++b)
    {
        const base_offset_entry& be = m->base_offsets[b];
        const type_meta* bm = query_resolve_type(m, st, be.base_type_id);
        if (bm == nullptr) { continue; }
        path[depth] = detail::flat_base_step{be.offset, be.adjust_fn};
        build_flat_fields_rec(bm, st, path, type_path, depth + 1, root, failed);
        if (failed) { return; }
    }
}

inline void ensure_flat_field_index(const type_meta* m, const storage* store) noexcept
{
    if (m == nullptr) { return; }
    const storage* st = query_effective_store(m, store);
    if (st == nullptr) { return; }
    const uint64_t ver = (m->local_version != 0) ? m->local_version : 1;
    if (ver != 0 && m->flat_built_epoch == ver) { return; }

    m->flat_entry_count = 0;
    m->flat_entries.clear();
    m->flat_step_pool.clear();
    m->flat_fields.clear_keep_capacity();
    std::array<detail::flat_base_step, query_inherit_depth_limit> path{};
    std::array<int, query_inherit_depth_limit> type_path{};
    bool failed = false;
    build_flat_fields_rec(m, st, path.data(), type_path.data(), 0, const_cast<type_meta*>(m), failed);
    if (failed)
    {
        m->flat_entry_count = 0;
        m->flat_entries.clear();
        m->flat_step_pool.clear();
        m->flat_fields.clear_keep_capacity();
        m->flat_built_epoch = 0;
    }
    else
    {
        m->flat_built_epoch = ver;
    }
}

inline const field_meta* find_field_inherited(const type_meta* m, std::string_view name,
    const storage* store, const char* obj_addr, uint32_t depth, const char** out_addr) noexcept
{
    if (m == nullptr || name.empty() || depth >= query_inherit_depth_limit) { return nullptr; }
    if (const field_meta* local = find_local_field(m, name)) {
        if (out_addr != nullptr)
        {
            *out_addr = (obj_addr != nullptr && !local->has_accessor()) ? (obj_addr + local->offset) : nullptr;
        }
        return local;
    }
    for (size_t i = 0; i < m->base_offsets.size(); ++i)
    {
        const base_offset_entry& be = m->base_offsets[i];
        const type_meta* bm = query_resolve_type(m, store, be.base_type_id);
        if (bm == nullptr) { continue; }
        const char* sub_obj = (obj_addr != nullptr) ? adjust_base_cptr(obj_addr, be) : nullptr;
        if (const field_meta* hit = find_field_inherited(bm, name, store, sub_obj, depth + 1, out_addr)) {
            return hit;
        }
    }
    return nullptr;
}


inline const method_meta* find_local_method(const type_meta* m, std::string_view name) noexcept
{
    if (m == nullptr || name.empty() || m->method_count == 0) { return nullptr; }
    if (m->method_names.size() > 0)
    {
        const int pos1 = m->method_names.resolve(name);
        if (pos1 > 0 && static_cast<size_t>(pos1) <= m->method_count)
        {
            return &m->methods[static_cast<size_t>(pos1 - 1)];
        }
        return nullptr;
    }
    for (size_t i = 0; i < m->method_count; ++i)
    {
        const method_meta& mm = m->methods[i];
        if (mm.name != nullptr && std::strlen(mm.name) == name.size()
            && std::memcmp(mm.name, name.data(), name.size()) == 0)
        {
            return &mm;
        }
    }
    return nullptr;
}

inline const method_meta* find_local_method_cstr(const type_meta* m, const char* cname) noexcept
{
    if (m == nullptr || cname == nullptr || cname[0] == '\0' || m->method_count == 0) { return nullptr; }
    return find_local_method(m, std::string_view(cname));
}

inline const method_meta* find_method_by_name_inherited(const type_meta* m, std::string_view name,
    const storage* store, uint32_t depth) noexcept
{
    if (m == nullptr || name.empty() || depth >= query_inherit_depth_limit) { return nullptr; }
    if (const method_meta* local = find_local_method(m, name)) { return local; }
    for (size_t i = 0; i < m->base_offsets.size(); ++i)
    {
        const type_meta* bm = query_resolve_type(m, store, m->base_offsets[i].base_type_id);
        if (bm == nullptr) { continue; }
        if (const method_meta* hit = find_method_by_name_inherited(bm, name, store, depth + 1)) { return hit; }
    }
    return nullptr;
}

inline bool args_exact_match(const method_meta& mm, const int* given_ids, size_t n_args) noexcept
{
    if (mm.arg_count != n_args) { return false; }
    if (n_args > 0 && (given_ids == nullptr || mm.arg_type_ids == nullptr)) { return false; }
    for (size_t j = 0; j < n_args; ++j)
    {
        if (mm.arg_type_ids[j] != given_ids[j]) { return false; }
    }
    return true;
}

template<typename R>
inline bool return_compatible(const method_meta& m) noexcept
{
    if constexpr (std::is_void_v<R>)
    {
        return m.return_kind == method_return_void && m.return_type_id == -1;
    }
    else if constexpr (std::is_reference_v<R>)
    {
        return m.return_kind == method_return_ref && m.return_type_id == return_type_id<R>()
            && (std::is_const_v<std::remove_reference_t<R>> || !m.return_is_const);
    }
    else
    {
        if (m.return_type_id != return_type_id<R>()) { return false; }
        if (m.return_kind == method_return_ref)
        {
            return std::is_copy_constructible_v<R>;
        }
        return m.return_kind == method_return_value;
    }
}

template<typename R>
LCF_FORCE_INLINE bool fast_return_ok(const method_meta& mm, int want_ret) noexcept
{
    if constexpr (std::is_void_v<R>) { (void)mm; (void)want_ret; return false; }
    else
    {
        constexpr bool can_copy = std::is_copy_constructible_v<R>;
        if (mm.return_type_id != want_ret) { return false; }
        if (mm.return_kind == method_return_ref)
        {
            if constexpr (std::is_reference_v<R>)
            {
                return std::is_const_v<std::remove_reference_t<R>> || !mm.return_is_const;
            }
            else
            {
                return can_copy;
            }
        }
        if constexpr (std::is_reference_v<R>) { return false; }
        else { return mm.return_kind == method_return_value; }
    }
}

template<typename R>
LCF_FORCE_INLINE const method_meta* resolve_local_overload(const type_meta* meta, const char* name,
    const int* given_ids, size_t n_args, int want_ret) noexcept
{
    const size_t mc = meta->method_count;
    if (mc > 32 && meta->method_names.size() > 0 && mc <= meta->method_names.size() * 4)
    {
        const int head1 = meta->method_names.resolve(std::string_view(name));
        if (head1 <= 0 || static_cast<size_t>(head1) > mc) { return nullptr; }
        int cur = head1 - 1;
        while (cur >= 0 && static_cast<size_t>(cur) < mc)
        {
            const method_meta& mm = meta->methods[static_cast<size_t>(cur)];
            if constexpr (std::is_void_v<R>)
            {
                if (mm.return_kind == method_return_void && args_exact_match(mm, given_ids, n_args)) { return &mm; }
            }
            else
            {
                if (args_exact_match(mm, given_ids, n_args) && fast_return_ok<R>(mm, want_ret)) { return &mm; }
            }
            cur = mm.next_same_name;
        }
        return nullptr;
    }
    for (size_t i = 0; i < mc; ++i)
    {
        const method_meta& mm = meta->methods[i];
        if (!inline_cstr_eq(mm.name, name)) { continue; }
        if constexpr (std::is_void_v<R>)
        {
            if (mm.return_kind == method_return_void && args_exact_match(mm, given_ids, n_args)) { return &mm; }
        }
        else
        {
            if (args_exact_match(mm, given_ids, n_args) && fast_return_ok<R>(mm, want_ret)) { return &mm; }
        }
    }
    return nullptr;
}

LCF_FORCE_INLINE const method_meta* resolve_overload_no_ret(const type_meta* meta, const char* name,
    const int* given_ids, size_t n_args) noexcept
{
    const size_t mc = meta->method_count;
    if (mc > 32 && meta->method_names.size() > 0 && mc <= meta->method_names.size() * 4)
    {
        const int head1 = meta->method_names.resolve(std::string_view(name));
        if (head1 <= 0 || static_cast<size_t>(head1) > mc) { return nullptr; }
        int cur = head1 - 1;
        while (cur >= 0 && static_cast<size_t>(cur) < mc)
        {
            const method_meta& mm = meta->methods[static_cast<size_t>(cur)];
            if (args_exact_match(mm, given_ids, n_args)) { return &mm; }
            cur = mm.next_same_name;
        }
        return nullptr;
    }
    for (size_t i = 0; i < mc; ++i)
    {
        const method_meta& mm = meta->methods[i];
        if (inline_cstr_eq(mm.name, name) && args_exact_match(mm, given_ids, n_args)) { return &mm; }
    }
    return nullptr;
}

inline const method_meta* find_overload_in(const type_meta* meta, const char* name,
    const int* given_ids, size_t n_args, const storage* store, uint32_t depth) noexcept
{
    if (meta == nullptr || name == nullptr || depth >= query_inherit_depth_limit) { return nullptr; }
    if (const method_meta* hit = resolve_overload_no_ret(meta, name, given_ids, n_args)) { return hit; }
    for (size_t i = 0; i < meta->base_offsets.size(); ++i)
    {
        const type_meta* bm = query_resolve_type(meta, store, meta->base_offsets[i].base_type_id);
        if (bm == nullptr) { continue; }
        if (const method_meta* hit = find_overload_in(bm, name, given_ids, n_args, store, depth + 1)) { return hit; }
    }
    return nullptr;
}



[[nodiscard]] inline const method_meta* find_overload(const type_meta* meta, const char* name,
                                                      const int* given_ids, size_t n_args) noexcept
{
    const storage* store = meta != nullptr ? meta->owner_storage : nullptr;
    return find_overload_in(meta, name, given_ids, n_args, store, 0);
}

// 按调用实参解析方法 (canonical 类型匹配 + 返回值类别检查), 含基类方法
template<typename R>
[[nodiscard]] inline const method_meta* resolve_call_in(const type_meta* meta, const char* name,
    const int* given_ids, size_t n_args, const storage* store, uint32_t depth) noexcept
{
    if (meta == nullptr || depth >= query_inherit_depth_limit) { return nullptr; }
    const int ret_id = std::is_void_v<R> ? -1 : return_type_id<R>();
    if (const method_meta* hit = resolve_local_overload<R>(meta, name, given_ids, n_args, ret_id)) { return hit; }
    for (size_t b = 0; b < meta->base_offsets.size(); ++b)
    {
        const type_meta* bm = query_resolve_type(meta, store, meta->base_offsets[b].base_type_id);
        if (bm != nullptr)
        {
            if (const method_meta* hit = resolve_call_in<R>(bm, name, given_ids, n_args, store, depth + 1)) { return hit; }
        }
    }
    return nullptr;
}




template<typename R = void, typename... Args>
[[nodiscard]] inline const method_meta* resolve_call(const type_meta* meta, const char* name, Args&&... args) noexcept
{
    (void)sizeof...(args);
    if (meta == nullptr || name == nullptr) { return nullptr; }
    std::array<int, sizeof...(Args)> given_ids{ type_id::get_type_id<canonical_type_t<Args>>()... };
    return resolve_call_in<R>(meta, name, given_ids.data(), sizeof...(Args), meta->owner_storage, 0);
}

template<typename R>
inline void resolve_call_on_obj_in(const type_meta* meta, void* obj, const char* name,
    const int* given_ids, size_t n_args, const storage* store, uint32_t depth,
    const method_meta*& out_m, void*& out_obj) noexcept
{
    if (out_m != nullptr || meta == nullptr || depth >= query_inherit_depth_limit) { return; }
    const int ret_id = std::is_void_v<R> ? -1 : return_type_id<R>();
    if (const method_meta* hit = resolve_local_overload<R>(meta, name, given_ids, n_args, ret_id))
    {
        out_m = hit;
        out_obj = obj;
        return;
    }
    for (size_t b = 0; b < meta->base_offsets.size(); ++b)
    {
        const auto& be = meta->base_offsets[b];
        const type_meta* bm = query_resolve_type(meta, store, be.base_type_id);
        if (bm == nullptr) { continue; }
        void* child_obj = obj;
        if (child_obj != nullptr)
        {
            child_obj = be.adjust_fn != nullptr ? be.adjust_fn(child_obj) : (static_cast<char*>(child_obj) + be.offset);
        }
        resolve_call_on_obj_in<R>(bm, child_obj, name, given_ids, n_args, store, depth + 1, out_m, out_obj);
        if (out_m != nullptr) { return; }
    }
}




// 解析重载并同时算出该方法声明类子对象的 obj 指针 (多继承/虚继承/私有继承 adjuster 均精确)
template<typename R = void, typename... Args>
inline void resolve_call_on_obj(const type_meta* meta, void* obj, const char* name,
    const method_meta*& out_m, void*& out_obj, Args&&... args) noexcept
{
    out_m = nullptr;
    out_obj = obj;
    if (meta == nullptr || name == nullptr) { return; }
    std::array<int, sizeof...(Args)> given_ids{ type_id::get_type_id<canonical_type_t<Args>>()... };
    (void)sizeof...(args);
    const storage* st = meta->owner_storage;
    resolve_call_on_obj_in<R>(meta, obj, name, given_ids.data(), sizeof...(Args), st, 0, out_m, out_obj);
}

template<typename R, typename... Args>
inline R call_method(const method_meta* m, void* obj, Args&&... args) noexcept
{
    std::array<const void*, sizeof...(Args)> arg_ptrs{ static_cast<const void*>(std::addressof(args))... };
    const void* fn_arg = m->fn_storage.data();
    if constexpr (std::is_void_v<R>)
    {
        m->invoker(obj, arg_ptrs.data(), nullptr, fn_arg);
    }
    else if constexpr (std::is_reference_v<R>)
    {
        void* addr = nullptr;
        m->invoker(obj, arg_ptrs.data(), &addr, fn_arg);
        using pointee_t = std::remove_reference_t<R>;
        return *static_cast<pointee_t*>(addr);
    }
    else
    {
        if (m->return_kind == method_return_ref)
        {
            void* addr = nullptr;
            m->invoker(obj, arg_ptrs.data(), &addr, fn_arg);
            return R(*static_cast<const R*>(addr));
        }
        alignas(R) std::byte result_buf[sizeof(R)];
        m->invoker(obj, arg_ptrs.data(), result_buf, fn_arg);
        R* p = std::launder(reinterpret_cast<R*>(result_buf));
        if constexpr (std::is_move_constructible_v<R>)
        {
            R ret(std::move(*p));
            p->~R();
            return ret;
        }
        else if constexpr (std::is_copy_constructible_v<R>)
        {
            R ret(*p);
            p->~R();
            return ret;
        }
    }
}

// 写入调用者提供的已构造对象引用 (整类型返回失败的显式通道)
template<typename R, typename... Args>
operating_message invoke_to_out(const method_meta* m, void* obj, R* out, Args&&... args) noexcept
{
    if (m == nullptr || m->invoker == nullptr) { return detail::report(om_err_reflect_method_not_found); }
    if (obj == nullptr && !m->is_static) { return detail::report(om_err_null_pointer); }
    std::array<const void*, sizeof...(Args)> arg_ptrs{ static_cast<const void*>(std::addressof(args))... };
    if constexpr (std::is_void_v<R>)
    {
        (void)out;
        m->invoker(obj, arg_ptrs.data(), nullptr, m->fn_storage.data());
        return {};
    }
    else
    {
        if (out == nullptr) { return detail::report(om_err_null_pointer); }
        if constexpr (std::is_assignable_v<R&, R>)
        {
            if (m->return_kind == method_return_ref)
            {
                void* addr = nullptr;
                m->invoker(obj, arg_ptrs.data(), &addr, m->fn_storage.data());
                if (addr == nullptr) { return detail::report(om_err_null_pointer); }
                *out = *static_cast<const R*>(addr);
                return {};
            }
            if constexpr (std::is_trivially_destructible_v<R> && std::is_trivially_copyable_v<R>)
            {
                m->invoker(obj, arg_ptrs.data(), out, m->fn_storage.data());
                return {};
            }
            else
            {
                alignas(R) std::byte result_buf[sizeof(R)];
                m->invoker(obj, arg_ptrs.data(), result_buf, m->fn_storage.data());
                R* p = std::launder(reinterpret_cast<R*>(result_buf));
                *out = std::move(*p);
                p->~R();
                return {};
            }
        }
        else
        {
            return detail::report(om_err_unsupported_operation);
        }
    }
}

} // namespace detail

namespace detail
{
// 扁平条目热路径指针查找: 单指针返回无 sret; out_cache_ok 告知扁平缓存是否可用
LCF_FORCE_INLINE const detail::flat_field_entry* lookup_flat_entry(const type_meta* meta, const storage* store,
    std::string_view name, bool& cache_ok) noexcept
{
    cache_ok = false;
    if (meta == nullptr || name.empty()) { return nullptr; }
    ensure_flat_field_index(meta, store);
    if (meta->flat_built_epoch == 0) { return nullptr; }
    cache_ok = true;
    const int pos1 = meta->flat_fields.resolve(name);
    if (pos1 <= 0 || static_cast<size_t>(pos1) > meta->flat_entry_count) { return nullptr; }
    return &meta->flat_entries[static_cast<size_t>(pos1 - 1)];
}

[[nodiscard]] LCF_FORCE_INLINE void* flat_entry_addr(const type_meta* meta, const detail::flat_field_entry* e, void* obj) noexcept
{
    if (e == nullptr || obj == nullptr || e->meta == nullptr || e->meta->has_accessor()) { return nullptr; }
    if (e->step_count == 0) [[likely]] { return static_cast<void*>(static_cast<char*>(obj) + e->merged_offset); }
    char* p = static_cast<char*>(obj);
    const detail::flat_base_step* st = meta->flat_step_pool.data() + e->step_start;
    for (uint32_t i = 0; i < e->step_count; ++i)
    {
        if (st[i].adjust != nullptr) { p = static_cast<char*>(st[i].adjust(p)); }
        else { p += st[i].offset; }
        if (p == nullptr) { return nullptr; }
    }
    return p + e->merged_offset;
}


template<typename R>
inline R* try_get_by_name_fallback(const type_meta* meta, const storage* store, void* obj, const char* field_name) noexcept
{
    const char* faddr = nullptr;
    const field_meta* fm = find_field_inherited(meta, std::string_view(field_name), store, static_cast<const char*>(obj), 0, &faddr);
    if (fm == nullptr || faddr == nullptr || fm->array_rank > 0 || fm->is_const() || fm->has_accessor()) { return nullptr; }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
    return reinterpret_cast<R*>(const_cast<char*>(faddr));
}

template<typename R>
inline const R* try_get_by_name_cfallback(const type_meta* meta, const storage* store, const void* obj, const char* field_name) noexcept
{
    const char* faddr = nullptr;
    const field_meta* fm = find_field_inherited(meta, std::string_view(field_name), store, static_cast<const char*>(obj), 0, &faddr);
    if (fm == nullptr || faddr == nullptr || fm->array_rank > 0 || fm->has_accessor()) { return nullptr; }
    if (fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
    return reinterpret_cast<const R*>(faddr);
}

LCF_FORCE_INLINE resolved_field make_resolved_from_entry(const type_meta* meta, const detail::flat_field_entry* e) noexcept
{
    resolved_field out{};
    if (meta == nullptr || e == nullptr) { return out; }
    out.meta = e->meta;
    out.merged_offset = e->merged_offset;
    out.step_count = e->step_count;
    out.steps = (e->step_count > 0) ? (meta->flat_step_pool.data() + e->step_start) : nullptr;
    return out;
}

}

class query_view
{
public:
    query_view() noexcept = default;
    explicit query_view(const type_meta* m, storage* s = nullptr) noexcept
        : meta_(m), store_(s) {}

    [[nodiscard]] bool valid() const noexcept { return meta_ != nullptr; }
    [[nodiscard]] const type_meta* meta() const noexcept { return meta_; }
    [[nodiscard]] const char* name() const noexcept { return meta_ ? meta_->name : nullptr; }
    [[nodiscard]] size_t size() const noexcept { return meta_ ? meta_->size : 0; }
    [[nodiscard]] size_t align() const noexcept { return meta_ ? meta_->align : 0; }

    // 本类型直接声明字段数 (基类字段由按名查询自动可见, 不混入索引枚举以保持布局语义)
    [[nodiscard]] size_t field_count() const noexcept { return meta_ ? meta_->field_count : 0; }
    [[nodiscard]] size_t method_count() const noexcept { return meta_ ? meta_->method_count : 0; }
    [[nodiscard]] int type_id_value() const noexcept { return meta_ ? meta_->type_id : -1; }

    // 软失败指针访问: 越界返回 nullptr, 不产生错误
    [[nodiscard]] const field_meta* field_ptr(size_t i) const noexcept
    {
        return (meta_ != nullptr && i < meta_->field_count) ? &meta_->fields[i] : nullptr;
    }

    [[nodiscard]] const method_meta* method_ptr(size_t i) const noexcept
    {
        return (meta_ != nullptr && i < meta_->method_count) ? &meta_->methods[i] : nullptr;
    }

    // 引用访问: 越界不 abort, 上报错误并返回静态兜底对象引用
    [[nodiscard]] const field_meta& field(size_t i) const noexcept
    {
        if (meta_ != nullptr && i < meta_->field_count) { return meta_->fields[i]; }
        detail::report(om_err_out_of_range, name(), nullptr, i);
        static const field_meta fallback{};
        return fallback;
    }

    [[nodiscard]] const method_meta& method(size_t i) const noexcept
    {
        if (meta_ != nullptr && i < meta_->method_count) { return meta_->methods[i]; }
        detail::report(om_err_out_of_range, name(), nullptr, i);
        static const method_meta fallback{};
        return fallback;
    }

    // 按名查找本类型直接声明字段 (不含基类, O(1) 哈希索引)
    [[nodiscard]] const field_meta* local_field_by_name(const char* name) const noexcept
    {
        if (meta_ == nullptr || name == nullptr || name[0] == '\0') { return nullptr; }
        return detail::find_local_field_cstr(meta_, name);
    }

    // 按名查找字段 (含基类字段, 派生优先 O(1) 扁平哈希索引)
    [[nodiscard]] LCF_FORCE_INLINE const field_meta* field_by_name(const char* name) const noexcept
    {
        if (meta_ == nullptr || name == nullptr || name[0] == '\0') { return nullptr; }
        if (meta_->base_offsets.size() == 0) [[likely]] { return detail::find_local_field_cstr(meta_, name); }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(name), cache_ok);
        if (e != nullptr) { return e->meta; }
        if (!cache_ok) { return detail::find_field_inherited(meta_, std::string_view(name), store_, nullptr, 0, nullptr); }
        return nullptr;
    }

    // 一次查得字段定位项: 缓存命中时后续 address(obj) 仅 O(步数) 地址运算 (accessor 字段返回 meta 但 address 为 nullptr)
    // 返回的 steps 指向该类型缓存, 下次元数据变更前有效
    [[nodiscard]] resolved_field find_field(const char* name) const noexcept
    {
        resolved_field out{};
        if (meta_ == nullptr || name == nullptr || name[0] == '\0') { return out; }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(name), cache_ok);
        if (e != nullptr) { return detail::make_resolved_from_entry(meta_, e); }
        if (!cache_ok) { return detail::find_resolved_fallback(meta_, std::string_view(name), store_, 0); }
        return out;
    }

    [[nodiscard]] const method_meta* method_by_name(const char* name) const noexcept
    {
        if (meta_ == nullptr || name == nullptr || name[0] == '\0') { return nullptr; }
        return detail::find_method_by_name_inherited(meta_, std::string_view(name), store_, 0);
    }

    template<typename R>
    [[nodiscard]] R* try_get_at(void* obj, size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        if (obj == nullptr || fm == nullptr || fm->array_rank > 0 || fm->is_const() || fm->has_accessor()
            || fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
        return reinterpret_cast<R*>(static_cast<char*>(obj) + fm->offset);
    }

    template<typename R>
    [[nodiscard]] const R* try_get_at(const void* obj, size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        if (obj == nullptr || fm == nullptr || fm->array_rank > 0 || fm->has_accessor()
            || fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
        return reinterpret_cast<const R*>(static_cast<const char*>(obj) + fm->offset);
    }

    template<typename R>
    [[nodiscard]] R& get(void* obj, size_t i) const noexcept
    {
        static_assert(std::is_default_constructible_v<std::remove_const_t<R>>, "non-default-constructible R: use try_get_at");
        if (R* p = try_get_at<R>(obj, i)) { return *p; }
        detail::report(om_err_type_mismatch, name(), nullptr, i);
        static std::remove_const_t<R> fallback{};
        return fallback;
    }

    template<typename R>
    [[nodiscard]] const R& get(const void* obj, size_t i) const noexcept
    {
        static_assert(std::is_default_constructible_v<R>, "non-default-constructible R: use try_get_at");
        if (const R* p = try_get_at<R>(obj, i)) { return *p; }
        detail::report(om_err_type_mismatch, name(), nullptr, i);
        static R fallback{};
        return fallback;
    }

    template<typename R>
    [[nodiscard]] LCF_FORCE_INLINE R* try_get_by_name(void* obj, const char* field_name) const noexcept
    {
        if (obj == nullptr || meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return nullptr; }
        if (meta_->base_offsets.size() == 0) [[likely]]
        {
            const field_meta* fm = detail::find_local_field_cstr(meta_, field_name);
            if (fm == nullptr || fm->array_rank > 0 || fm->is_const() || fm->has_accessor()
                || fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
            return reinterpret_cast<R*>(static_cast<char*>(obj) + fm->offset);
        }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(field_name), cache_ok);
        if (e != nullptr)
        {
            const field_meta* fm = e->meta;
            if (fm == nullptr || fm->array_rank > 0 || fm->is_const() || fm->has_accessor()
                || fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
            void* addr = detail::flat_entry_addr(meta_, e, obj);
            return (addr != nullptr) ? reinterpret_cast<R*>(addr) : nullptr;
        }
        if (!cache_ok) { return detail::try_get_by_name_fallback<R>(meta_, store_, obj, field_name); }
        return nullptr;
    }

    template<typename R>
    [[nodiscard]] const R* try_get_by_name(const void* obj, const char* field_name) const noexcept
    {
        if (obj == nullptr || meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return nullptr; }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(field_name), cache_ok);
        if (e != nullptr)
        {
            const field_meta* fm = e->meta;
            if (fm == nullptr || fm->array_rank > 0 || fm->has_accessor()
                || fm->type_id != type_id::get_type_id<std::remove_cv_t<R>>()) { return nullptr; }
            const void* addr = detail::flat_entry_addr(meta_, e, const_cast<void*>(obj));
            return (addr != nullptr) ? reinterpret_cast<const R*>(addr) : nullptr;
        }
        if (!cache_ok) { return detail::try_get_by_name_cfallback<R>(meta_, store_, obj, field_name); }
        return nullptr;
    }

    template<typename R>
    [[nodiscard]] R& get_by_name(void* obj, const char* field_name) const noexcept
    {
        static_assert(std::is_default_constructible_v<std::remove_const_t<R>>, "non-default-constructible R: use try_get_by_name");
        if (R* p = try_get_by_name<R>(obj, field_name)) { return *p; }
        detail::report(om_err_reflect_field_not_found, name(), field_name);
        static std::remove_const_t<R> fallback{};
        return fallback;
    }

    template<typename R>
    [[nodiscard]] const R& get_by_name(const void* obj, const char* field_name) const noexcept
    {
        static_assert(std::is_default_constructible_v<R>, "non-default-constructible R: use try_get_by_name");
        if (const R* p = try_get_by_name<R>(obj, field_name)) { return *p; }
        detail::report(om_err_reflect_field_not_found, name(), field_name);
        static R fallback{};
        return fallback;
    }

    [[nodiscard]] void* get_ptr(void* obj, const char* field_name) const noexcept
    {
        if (obj == nullptr || meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return nullptr; }
        if (meta_->base_offsets.size() == 0) [[likely]]
        {
            const field_meta* fm = detail::find_local_field_cstr(meta_, field_name);
            if (fm == nullptr || fm->has_accessor()) { return nullptr; }
            return static_cast<void*>(static_cast<char*>(obj) + fm->offset);
        }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(field_name), cache_ok);
        if (e != nullptr)
        {
            if (e->meta == nullptr || e->meta->has_accessor()) { return nullptr; }
            return detail::flat_entry_addr(meta_, e, obj);
        }
        if (!cache_ok)
        {
            const char* faddr = nullptr;
            const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_,
                static_cast<const char*>(obj), 0, &faddr);
            if (fm == nullptr || fm->has_accessor()) { return nullptr; }
            return const_cast<char*>(faddr);
        }
        return nullptr;
    }

    [[nodiscard]] const void* get_ptr(const void* obj, const char* field_name) const noexcept
    {
        if (obj == nullptr || meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return nullptr; }
        bool cache_ok = false;
        const detail::flat_field_entry* e = detail::lookup_flat_entry(meta_, store_, std::string_view(field_name), cache_ok);
        if (e != nullptr)
        {
            if (e->meta == nullptr || e->meta->has_accessor()) { return nullptr; }
            return detail::flat_entry_addr(meta_, e, const_cast<void*>(obj));
        }
        if (!cache_ok)
        {
            const char* faddr = nullptr;
            const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_,
                static_cast<const char*>(obj), 0, &faddr);
            if (fm == nullptr || fm->has_accessor()) { return nullptr; }
            return faddr;
        }
        return nullptr;
    }

    // === 值语义字段读写 (兼容普通字段与 accessor 位域/引用成员/计算属性字段; 不产生堆分配) ===

    template<typename R>
    [[nodiscard]] bool try_get_value(const void* obj, size_t field_idx, R& out) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        return detail::try_read_field_value<R>(meta_, store_, obj, fm, out);
    }

    template<typename R>
    [[nodiscard]] bool try_get_value(const void* obj, const char* field_name, R& out) const noexcept
    {
        if (meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return false; }
        const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_, nullptr, 0, nullptr);
        return detail::try_read_field_value<R>(meta_, store_, obj, fm, out);
    }

    template<typename R>
    [[nodiscard]] operating_message read_field(const void* obj, size_t field_idx, R& out) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (fm == nullptr) { return detail::report(om_err_out_of_range, name(), nullptr, field_idx); }
        return detail::read_field_value_checked<R>(meta_, store_, obj, fm, field_idx, out);
    }

    template<typename R>
    [[nodiscard]] operating_message read_field(const void* obj, const char* field_name, R& out) const noexcept
    {
        if (meta_ == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (field_name == nullptr || field_name[0] == '\0') { return detail::report(om_err_reflect_invalid_name); }
        const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_, nullptr, 0, nullptr);
        if (fm == nullptr) { return detail::report(om_err_reflect_field_not_found, name(), field_name); }
        return detail::read_field_value_checked<R>(meta_, store_, obj, fm, 0, out, field_name);
    }

    template<typename R>
    [[nodiscard]] bool try_set_value(void* obj, size_t field_idx, const R& value) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        return detail::try_write_field_value<R>(meta_, store_, obj, fm, value);
    }

    template<typename R>
    [[nodiscard]] bool try_set_value(void* obj, const char* field_name, const R& value) const noexcept
    {
        if (meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return false; }
        const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_, nullptr, 0, nullptr);
        return detail::try_write_field_value<R>(meta_, store_, obj, fm, value);
    }

    template<typename R>
    [[nodiscard]] operating_message write_field(void* obj, size_t field_idx, const R& value) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (fm == nullptr) { return detail::report(om_err_out_of_range, name(), nullptr, field_idx); }
        return detail::write_field_value_checked<R>(meta_, store_, obj, fm, field_idx, value);
    }

    template<typename R>
    [[nodiscard]] operating_message write_field(void* obj, const char* field_name, const R& value) const noexcept
    {
        if (meta_ == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (field_name == nullptr || field_name[0] == '\0') { return detail::report(om_err_reflect_invalid_name); }
        const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_, nullptr, 0, nullptr);
        if (fm == nullptr) { return detail::report(om_err_reflect_field_not_found, name(), field_name); }
        return detail::write_field_value_checked<R>(meta_, store_, obj, fm, 0, value, field_name);
    }

    [[nodiscard]] bool is_array(size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        return fm != nullptr && fm->array_rank > 0;
    }

    [[nodiscard]] bool is_array_by_name(const char* field_name) const noexcept
    {
        const field_meta* f = field_by_name(field_name);
        return f != nullptr && f->array_rank > 0;
    }

    [[nodiscard]] uint32_t array_rank(size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        return fm != nullptr ? fm->array_rank : 0;
    }

    [[nodiscard]] size_t array_total_elements(size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        return fm != nullptr ? fm->total_elements : 0;
    }

    [[nodiscard]] size_t array_element_stride(size_t i) const noexcept
    {
        const field_meta* fm = field_ptr(i);
        return fm != nullptr ? fm->element_stride : 0;
    }

    [[nodiscard]] size_t array_extent(size_t field_idx, size_t dim) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        return fm != nullptr ? fm->extent_at(dim) : 0;
    }

    [[nodiscard]] uint32_t array_rank_by_name(const char* field_name) const noexcept
    {
        const field_meta* fm = field_by_name(field_name);
        return fm != nullptr ? fm->array_rank : 0;
    }

    [[nodiscard]] size_t array_total_elements_by_name(const char* field_name) const noexcept
    {
        const field_meta* fm = field_by_name(field_name);
        return fm != nullptr ? fm->total_elements : 0;
    }

    [[nodiscard]] size_t array_extent_by_name(const char* field_name, size_t dim) const noexcept
    {
        const field_meta* fm = field_by_name(field_name);
        return fm != nullptr ? fm->extent_at(dim) : 0;
    }

    [[nodiscard]] void* array_element_ptr(void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (obj == nullptr || fm == nullptr || fm->array_rank == 0 || fm->has_accessor()
            || static_cast<size_t>(element_idx) >= fm->total_elements) { return nullptr; }
        return static_cast<void*>(static_cast<char*>(obj) + fm->offset + static_cast<ptrdiff_t>(static_cast<size_t>(element_idx) * fm->element_stride));
    }

    [[nodiscard]] const void* array_element_ptr(const void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        return array_element_ptr(const_cast<void*>(obj), field_idx, element_idx);
    }

    [[nodiscard]] void* array_element_ptr_by_name(void* obj, const char* field_name, size_t element_idx) const noexcept
    {
        if (obj == nullptr || meta_ == nullptr || field_name == nullptr || field_name[0] == '\0') { return nullptr; }
        const char* faddr = nullptr;
        const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_,
                                                           static_cast<const char*>(obj), 0, &faddr);
        if (fm == nullptr || faddr == nullptr || fm->array_rank == 0 || element_idx >= fm->total_elements) { return nullptr; }
        return const_cast<char*>(faddr) + static_cast<size_t>(element_idx) * fm->element_stride;
    }

    [[nodiscard]] const void* array_element_ptr_by_name(const void* obj, const char* field_name, size_t element_idx) const noexcept
    {
        return array_element_ptr_by_name(const_cast<void*>(obj), field_name, element_idx);
    }

    template<typename T>
    [[nodiscard]] T* try_array_get(void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (obj == nullptr || fm == nullptr || fm->array_rank == 0 || fm->is_const()
            || fm->type_id != type_id::get_type_id<std::remove_cv_t<std::remove_reference_t<T>>>()) { return nullptr; }
        void* p = array_element_ptr(obj, field_idx, element_idx);
        return p != nullptr ? static_cast<T*>(p) : nullptr;
    }

    template<typename T>
    [[nodiscard]] const T* try_array_get(const void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (obj == nullptr || fm == nullptr || fm->array_rank == 0
            || fm->type_id != type_id::get_type_id<std::remove_cv_t<std::remove_reference_t<T>>>()) { return nullptr; }
        const void* p = array_element_ptr(obj, field_idx, element_idx);
        return p != nullptr ? static_cast<const T*>(p) : nullptr;
    }

    template<typename T>
    [[nodiscard]] T& array_get(void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        static_assert(std::is_default_constructible_v<std::remove_const_t<T>>, "non-default-constructible T: use try_array_get");
        if (T* p = try_array_get<T>(obj, field_idx, element_idx)) { return *p; }
        detail::report(om_err_out_of_range, name(), nullptr, field_idx);
        static std::remove_const_t<T> fallback{};
        return fallback;
    }

    template<typename T>
    [[nodiscard]] const T& array_get(const void* obj, size_t field_idx, size_t element_idx) const noexcept
    {
        static_assert(std::is_default_constructible_v<T>, "non-default-constructible T: use try_array_get");
        if (const T* p = try_array_get<T>(obj, field_idx, element_idx)) { return *p; }
        detail::report(om_err_out_of_range, name(), nullptr, field_idx);
        static T fallback{};
        return fallback;
    }

    template<typename T>
    [[nodiscard]] T& array_get_by_name(void* obj, const char* field_name, size_t element_idx) const noexcept
    {
        static_assert(std::is_default_constructible_v<std::remove_const_t<T>>, "non-default-constructible T: use try_array_get");
        T* p = try_array_get_by_name<T>(obj, field_name, element_idx);
        if (p != nullptr) { return *p; }
        detail::report(om_err_out_of_range, name(), field_name, element_idx);
        static std::remove_const_t<T> fallback{};
        return fallback;
    }

    template<typename T>
    [[nodiscard]] const T& array_get_by_name(const void* obj, const char* field_name, size_t element_idx) const noexcept
    {
        if (obj != nullptr && field_name != nullptr)
        {
            const char* faddr = nullptr;
            const field_meta* fm = detail::find_field_inherited(meta_, std::string_view(field_name), store_, static_cast<const char*>(obj), 0, &faddr);
            if (fm != nullptr && faddr != nullptr && fm->array_rank > 0 && element_idx < fm->total_elements
                && fm->type_id == type_id::get_type_id<std::remove_cv_t<std::remove_reference_t<T>>>())
            {
                return *reinterpret_cast<const T*>(faddr + static_cast<size_t>(element_idx) * fm->element_stride);
            }
        }
        static_assert(std::is_default_constructible_v<T>, "non-default-constructible T: use pointer access");
        detail::report(om_err_out_of_range, name(), field_name, element_idx);
        static T fallback{};
        return fallback;
    }

    template<typename T>
    [[nodiscard]] T* try_array_get_by_name(void* obj, const char* field_name, size_t element_idx) const noexcept
    {
        void* p = array_element_ptr_by_name(obj, field_name, element_idx);
        if (p == nullptr) { return nullptr; }
        const field_meta* fm = field_by_name(field_name);
        if (fm == nullptr || fm->is_const()
            || fm->type_id != type_id::get_type_id<std::remove_cv_t<std::remove_reference_t<T>>>()) { return nullptr; }
        return static_cast<T*>(p);
    }

    template<typename T>
    bool try_array_set(void* obj, size_t field_idx, size_t element_idx, const T& value) const noexcept
    {
        if constexpr (!std::is_assignable_v<T&, const T&>) { (void)obj; (void)field_idx; (void)element_idx; (void)value; return false; }
        else
        {
            T* p = try_array_get<T>(obj, field_idx, element_idx);
            if (p == nullptr) { return false; }
            *p = value;
            return true;
        }
    }

    template<typename T>
    void array_set(void* obj, size_t field_idx, size_t element_idx, const T& value) const noexcept
    {
        if (!try_array_set<T>(obj, field_idx, element_idx, value))
        {
            detail::report(om_err_out_of_range, name(), nullptr, field_idx);
        }
    }

    template<typename T>
    bool try_array_set_by_name(void* obj, const char* field_name, size_t element_idx, const T& value) const noexcept
    {
        T* p = try_array_get_by_name<T>(obj, field_name, element_idx);
        if (p == nullptr) { return false; }
        if constexpr (std::is_assignable_v<T&, const T&>) { *p = value; return true; }
        else { return false; }
    }

    template<typename T>
    void array_set_by_name(void* obj, const char* field_name, size_t element_idx, const T& value) const noexcept
    {
        if (!try_array_set_by_name<T>(obj, field_name, element_idx, value))
        {
            detail::report(om_err_out_of_range, name(), field_name, element_idx);
        }
    }

    template<typename F>
    void for_each_array_element(void* obj, size_t field_idx, F&& f) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (obj == nullptr || fm == nullptr || fm->array_rank == 0) { return; }
        char* base = static_cast<char*>(obj) + fm->offset;
        for (size_t i = 0; i < fm->total_elements; ++i)
        {
            f(static_cast<void*>(base + static_cast<size_t>(i) * fm->element_stride), static_cast<uint32_t>(i), fm->type_id);
        }
    }

    template<typename F>
    void for_each_array_element(const void* obj, size_t field_idx, F&& f) const noexcept
    {
        const field_meta* fm = field_ptr(field_idx);
        if (obj == nullptr || fm == nullptr || fm->array_rank == 0) { return; }
        const char* base = static_cast<const char*>(obj) + fm->offset;
        for (size_t i = 0; i < fm->total_elements; ++i)
        {
            f(static_cast<const void*>(base + static_cast<size_t>(i) * fm->element_stride), static_cast<uint32_t>(i), fm->type_id);
        }
    }

    [[nodiscard]] const method_meta* find_overload(const char* name, const int* given_ids, size_t n_args) const noexcept
    {
        if (meta_ == nullptr) { return nullptr; }
        return detail::find_overload_in(meta_, name, given_ids, n_args, store_, 0);
    }

    // 显式错误码调用接口: 结果写 out, 失败返回具体原因 (推荐用法)
    template<typename R, typename... Args>
    operating_message invoke_into(R& out, void* obj, const char* call_name, Args&&... args) const noexcept
    {
        static_assert(!std::is_reference_v<R>, "invoke_into 的 R 用值类型; 引用返回请用 try_invoke<T&> 或 try_invoke<const T&>");
        if (meta_ == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (call_name == nullptr) { return detail::report(om_err_reflect_invalid_name); }
        const method_meta* m = nullptr;
        void* call_obj = obj;
        detail::resolve_call_on_obj<R>(meta_, obj, call_name, m, call_obj, args...);
        if (m == nullptr) { return detail::report(om_err_reflect_method_not_found, meta_->name, call_name); }
        if (call_obj == nullptr && !m->is_static) { return detail::report(om_err_null_pointer, meta_->name, call_name); }
        return detail::invoke_to_out<R>(m, call_obj, &out, std::forward<Args>(args)...);
    }

    // === 直接以已知 method_meta 记录调用 (自动把 obj 换算到方法声明类型的子对象地址) ===

    template<typename R, typename... Args>
    operating_message invoke_method_into(R& out, void* obj, const method_meta* m, Args&&... args) const noexcept
    {
        static_assert(!std::is_reference_v<R>, "invoke_method_into 的 R 用值类型");
        if (m == nullptr) { return detail::report(om_err_reflect_method_not_found, meta_ ? meta_->name : nullptr); }
        if (obj == nullptr && !m->is_static) { return detail::report(om_err_null_pointer, meta_ ? meta_->name : nullptr, m->name); }
        if (!detail::return_compatible<R>(*m)) { return detail::report(om_err_type_mismatch, meta_ ? meta_->name : nullptr, m->name); }
        void* sub_obj = m->is_static ? obj : detail::adjust_to_type_subobject(meta_, store_, obj,
            meta_ ? meta_->type_id : -1, m->declaring_type_id, 0);
        if (sub_obj == nullptr && !m->is_static) { return detail::report(om_err_type_mismatch, meta_ ? meta_->name : nullptr, m->name); }
        return detail::invoke_to_out<R>(m, sub_obj, &out, std::forward<Args>(args)...);
    }

    template<typename... Args>
    operating_message invoke_method_void(void* obj, const method_meta* m, Args&&... args) const noexcept
    {
        if (m == nullptr) { return detail::report(om_err_reflect_method_not_found, meta_ ? meta_->name : nullptr); }
        if (obj == nullptr && !m->is_static) { return detail::report(om_err_null_pointer, meta_ ? meta_->name : nullptr, m->name); }
        void* sub_obj = m->is_static ? obj : detail::adjust_to_type_subobject(meta_, store_, obj,
            meta_ ? meta_->type_id : -1, m->declaring_type_id, 0);
        if (sub_obj == nullptr && !m->is_static) { return detail::report(om_err_type_mismatch, meta_ ? meta_->name : nullptr, m->name); }
        detail::call_method<void>(m, sub_obj, std::forward<Args>(args)...);
        return {};
    }

    template<typename R = void, typename... Args>
    [[nodiscard]] auto try_invoke_method(void* obj, const method_meta* m, Args&&... args) const noexcept
    {
        void* sub_obj = nullptr;
        if (m != nullptr)
        {
            if (m->is_static) { sub_obj = obj; }
            else if (obj != nullptr)
            {
                sub_obj = detail::adjust_to_type_subobject(meta_, store_, obj,
                    meta_ ? meta_->type_id : -1, m->declaring_type_id, 0);
            }
        }
        const bool bad = (m == nullptr)
            || (m != nullptr && obj == nullptr && !m->is_static)
            || (m != nullptr && obj != nullptr && sub_obj == nullptr && !m->is_static)
            || (m != nullptr && !detail::return_compatible<R>(*m));
        if constexpr (std::is_void_v<R>)
        {
            if (bad) { return false; }
            detail::call_method<void>(m, sub_obj, std::forward<Args>(args)...);
            return true;
        }
        else if constexpr (std::is_reference_v<R>)
        {
            using pointee_t = std::remove_reference_t<R>;
            if (bad) { return static_cast<pointee_t*>(nullptr); }
            return &detail::call_method<R>(m, sub_obj, std::forward<Args>(args)...);
        }
        else
        {
            if (bad) { return std::optional<R>{}; }
            if constexpr (std::is_move_constructible_v<R> || std::is_copy_constructible_v<R>)
            {
                return std::optional<R>(detail::call_method<R>(m, sub_obj, std::forward<Args>(args)...));
            }
            else
            {
                return std::optional<R>{};
            }
        }
    }

    template<typename... Args>
    operating_message invoke_void_call(void* obj, const char* call_name, Args&&... args) const noexcept
    {
        if (meta_ == nullptr) { return detail::report(om_err_reflect_type_not_found); }
        if (call_name == nullptr) { return detail::report(om_err_reflect_invalid_name); }
        const method_meta* m = nullptr;
        void* call_obj = obj;
        detail::resolve_call_on_obj<void>(meta_, obj, call_name, m, call_obj, args...);
        if (m == nullptr) { return detail::report(om_err_reflect_method_not_found, meta_->name, call_name); }
        if (call_obj == nullptr && !m->is_static) { return detail::report(om_err_null_pointer, meta_->name, call_name); }
        detail::call_method<void>(m, call_obj, std::forward<Args>(args)...);
        return {};
    }

    // 兼容原签名: 失败时不 abort, 上报具体原因并返回安全兜底值
    template<typename R = void, typename... Args>
    R invoke(void* obj, const char* call_name, Args&&... args) const noexcept
    {
        if constexpr (std::is_void_v<R>)
        {
            (void)invoke_void_call(obj, call_name, std::forward<Args>(args)...);
        }
        else if constexpr (std::is_reference_v<R>)
        {
            using pointee_t = std::remove_reference_t<R>;
            using bare_t = std::remove_const_t<pointee_t>;
            if (meta_ != nullptr && call_name != nullptr)
            {
                const method_meta* m = nullptr;
                void* call_obj = obj;
                detail::resolve_call_on_obj<R>(meta_, obj, call_name, m, call_obj, args...);
                if (m != nullptr && (call_obj != nullptr || m->is_static))
                {
                    return detail::call_method<R>(m, call_obj, std::forward<Args>(args)...);
                }
                if (m != nullptr)
                {
                    detail::report(om_err_null_pointer, name(), call_name);
                }
                else
                {
                    detail::report(om_err_reflect_method_not_found, name(), call_name);
                }
            }
            else
            {
                detail::report(meta_ == nullptr ? om_err_reflect_type_not_found : om_err_reflect_invalid_name);
            }
            static_assert(std::is_default_constructible_v<bare_t>, "non-default-constructible ref fallback: use try_invoke");
            static bare_t fallback{};
            return static_cast<R>(fallback);
        }
        else
        {
            static_assert(std::is_default_constructible_v<R>, "invoke<R> requires default-constructible R; use try_invoke or invoke_into");
            if (meta_ != nullptr && call_name != nullptr)
            {
                const method_meta* m = nullptr;
                void* call_obj = obj;
                detail::resolve_call_on_obj<R>(meta_, obj, call_name, m, call_obj, args...);
                if (m != nullptr && (call_obj != nullptr || m->is_static))
                {
                    return detail::call_method<R>(m, call_obj, std::forward<Args>(args)...);
                }
                if (m != nullptr)
                {
                    detail::report(om_err_null_pointer, name(), call_name);
                }
                else
                {
                    detail::report(om_err_reflect_method_not_found, name(), call_name);
                }
            }
            else
            {
                detail::report(meta_ == nullptr ? om_err_reflect_type_not_found : om_err_reflect_invalid_name);
            }
            return R{};
        }
    }

    // 软失败调用: void -> bool; 引用返回 T& -> T* (nullptr 失败); 值返回 -> std::optional<R>
    template<typename R = void, typename... Args>
    [[nodiscard]] auto try_invoke(void* obj, const char* call_name, Args&&... args) const noexcept
    {
        const method_meta* m = nullptr;
        void* call_obj = obj;
        detail::resolve_call_on_obj<R>(meta_, obj, call_name, m, call_obj, args...);
        const bool bad_obj = (m != nullptr && call_obj == nullptr && !m->is_static);
        if constexpr (std::is_void_v<R>)
        {
            if (m == nullptr || bad_obj) { return false; }
            detail::call_method<void>(m, call_obj, std::forward<Args>(args)...);
            return true;
        }
        else if constexpr (std::is_reference_v<R>)
        {
            using pointee_t = std::remove_reference_t<R>;
            if (m == nullptr || bad_obj) { return static_cast<pointee_t*>(nullptr); }
            return &detail::call_method<R>(m, call_obj, std::forward<Args>(args)...);
        }
        else
        {
            if (m == nullptr || bad_obj) { return std::optional<R>{}; }
            if constexpr (std::is_move_constructible_v<R> || std::is_copy_constructible_v<R>)
            {
                return std::optional<R>(detail::call_method<R>(m, call_obj, std::forward<Args>(args)...));
            }
            else
            {
                return std::optional<R>{};
            }
        }
    }

    // 字段路径访问 ("a.b.c" 嵌套, 支持基类字段, 深度上限 256 防自指栈溢出)
    [[nodiscard]] void* get_by_path(void* obj, const char* path) const noexcept
    {
        return get_by_path_impl(obj, path, 0);
    }

    [[nodiscard]] const void* get_by_path(const void* obj, const char* path) const noexcept
    {
        return get_by_path(const_cast<void*>(obj), path);
    }

    template<typename T>
    [[nodiscard]] T* get_by_path_as(void* obj, const char* path) const noexcept
    {
        int leaf_tid = -1;
        void* p = get_by_path_impl(obj, path, 0, &leaf_tid);
        if (p == nullptr || leaf_tid != type_id::get_type_id<std::remove_cv_t<std::remove_reference_t<T>>>())
        {
            return nullptr;
        }
        return static_cast<T*>(p);
    }

    template<typename T>
    [[nodiscard]] const T* get_by_path_as(const void* obj, const char* path) const noexcept
    {
        return get_by_path_as<T>(const_cast<void*>(obj), path);
    }

private:
    const type_meta* meta_{nullptr};
    const storage* store_{nullptr};

    [[nodiscard]] void* get_by_path_impl(void* obj, const char* path, size_t depth, int* leaf_type = nullptr) const noexcept
    {
        if (!meta_ || !obj || !path || depth >= 256) { return nullptr; }
        const char* dot = std::strchr(path, '.');
        const size_t len = dot ? static_cast<size_t>(dot - path) : std::strlen(path);
        if (len == 0) { return nullptr; }
        std::string_view seg(path, len);
        const char* faddr = nullptr;
        const field_meta* found = detail::find_field_inherited(meta_, seg, store_,
            static_cast<const char*>(obj), 0, &faddr);
        if (!found || faddr == nullptr) { return nullptr; }
        void* next = const_cast<char*>(faddr);
        if (!dot)
        {
            if (leaf_type != nullptr) { *leaf_type = found->type_id; }
            return next;
        }
        const storage* s = detail::query_effective_store(meta_, store_);
        const type_meta* sub = s != nullptr ? s->get_type(found->type_id) : nullptr;
        if (sub == nullptr) { sub = global().get_type(found->type_id); }
        if (!sub) { return nullptr; }
        return query_view(sub, const_cast<storage*>(s)).get_by_path_impl(next, dot + 1, depth + 1, leaf_type);
    }
};

// 软失败全局查询: 按类型 / 按类型名
template<typename T>
[[nodiscard]] query_view try_get() noexcept
{
    return query_view(global().get_type(type_id::get_type_id<T>()));
}

[[nodiscard]] inline query_view try_get_by_name(const char* name) noexcept
{
    return query_view(global().find_type(name));
}

} // namespace reflect

// ============================================================================
// enum_view.hpp - 枚举反射查询接口
// 命名空间: reflect
// ============================================================================

namespace reflect {

class enum_view
{
    const enum_meta* meta_{nullptr};

public:
    enum_view() noexcept = default;
    explicit enum_view(const enum_meta* m) noexcept : meta_(m) {}

    [[nodiscard]] bool valid() const noexcept { return meta_ != nullptr; }
    [[nodiscard]] const char* name() const noexcept { return meta_ ? meta_->name : nullptr; }
    [[nodiscard]] int type_id_value() const noexcept { return meta_ ? meta_->type_id : -1; }
    [[nodiscard]] int underlying_type_id() const noexcept { return meta_ ? meta_->underlying_type_id : -1; }
    [[nodiscard]] size_t value_count() const noexcept { return meta_ ? meta_->values.size() : 0; }

    [[nodiscard]] const char* value_to_name(uint64_t value) const noexcept
    {
        if (!meta_) { return nullptr; }
        const size_t n = meta_->values.size();
        for (size_t i = 0; i < n; ++i)
        {
            if (meta_->values[i].value == value) { return meta_->values[i].name; }
        }
        return nullptr;
    }

    template<typename E>
    [[nodiscard]] const char* value_to_name(E value) const noexcept
    {
        static_assert(std::is_enum_v<E>);
        using UT = std::underlying_type_t<E>;
        return value_to_name(static_cast<uint64_t>(static_cast<UT>(value)));
    }

    [[nodiscard]] bool name_to_value(const char* name, uint64_t& out) const noexcept
    {
        if (!meta_ || !name) { return false; }
        const uint64_t nh = fnv1a_runtime(name);
        const size_t n = meta_->values.size();
        for (size_t i = 0; i < n; ++i)
        {
            if (meta_->values[i].name_hash == nh && meta_->values[i].name != nullptr
                && std::strcmp(meta_->values[i].name, name) == 0)
            {
                out = meta_->values[i].value;
                return true;
            }
        }
        return false;
    }

    template<typename E>
    [[nodiscard]] bool name_to_value(const char* name, E& out) const noexcept
    {
        static_assert(std::is_enum_v<E>);
        uint64_t v = 0;
        if (!name_to_value(name, v)) { return false; }
        using UT = std::underlying_type_t<E>;
        out = static_cast<E>(static_cast<UT>(v));
        return true;
    }

    template<typename F>
    void for_each_value(F&& f) const noexcept
    {
        if (!meta_) { return; }
        const size_t n = meta_->values.size();
        for (size_t i = 0; i < n; ++i)
        {
            f(meta_->values[i].value, meta_->values[i].name);
        }
    }
};

} // namespace reflect
