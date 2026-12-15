#pragma once

// payload_codec.hpp - 组件载荷编解码 / 对象与数组归档
// 命名空间: serialize

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "part/codec/archive_codec.hpp"
#include "part/codec/codec_json.hpp"
#include "part/codec/codec_registry.hpp"
#include "part/dense.hpp"
#include "part/operating_message.hpp"
#include "part/safety.hpp"
#include "part/type/type_id.hpp"
#include "ecs/manager.hpp"
#include "reflection/core/query.hpp"
#include "serialization/base/entity_identity.hpp"
#include "serialization/base/model.hpp"
#include "serialization/codec/field_codec.hpp"
#include "serialization/codec/type_registry.hpp"

// object_archive.hpp - 与 ECS 解耦的通用对象序列化 (单对象 / 对象数组)


namespace serialize {

namespace detail {

[[nodiscard]] inline bool valid_json_text(std::string_view text) noexcept
{
    if (text.empty())
    {
        return false;
    }
    json_reader reader(text, true);
    return reader.skip_value() && reader.at_end() && !reader.has_error();
}

[[nodiscard]] inline bool write_file_atomic(const std::string& path,
                                            const std::string& data) noexcept
{
    const std::string temp_path = path + ".tmp";
    std::ofstream file(temp_path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        (void)std::remove(temp_path.c_str());
        return false;
    }
    file.write(data.data(), static_cast<std::streamsize>(data.size()));
    file.close();
    if (!file)
    {
        (void)std::remove(temp_path.c_str());
        return false;
    }
    if (std::rename(temp_path.c_str(), path.c_str()) == 0)
    {
        return true;
    }

    const std::string backup_path = path + ".bak";
    (void)std::remove(backup_path.c_str());
    if (std::rename(path.c_str(), backup_path.c_str()) != 0)
    {
        (void)std::remove(temp_path.c_str());
        return false;
    }
    if (std::rename(temp_path.c_str(), path.c_str()) != 0)
    {
        (void)std::rename(backup_path.c_str(), path.c_str());
        (void)std::remove(temp_path.c_str());
        return false;
    }
    (void)std::remove(backup_path.c_str());
    return true;
}

// 载荷规则与组件一致: 用户 to_json > 反射字段 > 原始字节
template<typename T>
bool write_object_value(archive_writer& w, const T& v) noexcept
{
    if constexpr (field_codec::has_json_serialize<T>)
    {
        std::string j = v.to_json();
        if (!valid_json_text(j))
        {
            return false;
        }
        w.write_raw(j);
        return true;
    }
    else if constexpr (std::is_trivially_copyable_v<T>)
    {
        if (field_codec::is_reflected<T>())
        {
            return field_codec::to_archive(w, v);
        }
        w.write_bytes(&v, sizeof(T));
        return true;
    }
    else
    {
        if (field_codec::is_reflected<T>())
        {
            return field_codec::to_archive(w, v);
        }
        return false;
    }
}

template<typename T>
bool read_object_value(archive_reader& r, T& v) noexcept
{
    if constexpr (field_codec::has_json_deserialize<T>)
    {
        const std::string_view text = r.read_bytes_view(0);
        if (r.has_error() || !valid_json_text(text))
        {
            return false;
        }
        // from_json 返回可转 bool 时检查其结果, 失败可观测
        if constexpr (requires { { v.from_json(text) } -> std::convertible_to<bool>; })
        {
            return static_cast<bool>(v.from_json(text));
        }
        else
        {
            v.from_json(text);
            return true;
        }
    }
    else if constexpr (std::is_trivially_copyable_v<T>)
    {
        if (field_codec::is_reflected<T>())
        {
            return field_codec::from_archive(r, v);
        }
        const std::string_view bytes = r.read_bytes_view(sizeof(T));
        if (bytes.size() != sizeof(T))
        {
            return false;
        }
        std::memcpy(&v, bytes.data(), sizeof(T));
        return true;
    }
    else
    {
        if (field_codec::is_reflected<T>())
        {
            return field_codec::from_archive(r, v);
        }
        r.skip_value();
        return false;
    }
}

} // namespace detail

// 无类型标签: 按调用方模板类型重解释, 类型一致性由调用方保证 (设计取舍)
class object_archive
{
    template<typename T>
    operating_message read_body(archive_reader& r, dense<T>& out) noexcept
    {
        operating_message error;
        if (!r.enter_object())
        {
            if (r.has_error())
            {
                return r.last_error();
            }
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        (void)r.next_key();
        const uint32_t fv = r.read_u32();
        if (fv > format_version)
        {
            error.write_failure(om_err_version_mismatch.code, msg_level::warn, msg::here());
            return error;
        }

        (void)r.next_key();
        if (!r.enter_array())
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        while (r.next_element())
        {
            if (out.size() >= limits.max_array_elements)
            {
                error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
                return error;
            }
            T v{};
            if (!detail::read_object_value<T>(r, v))
            {
                error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
                return error;
            }
            r.end_element();
            out.emplace_back(std::move(v));
        }
        r.leave_array();
        r.leave_object();
        if (r.has_error())
        {
            return r.last_error();
        }
        return error;
    }

    [[nodiscard]] static bool read_all(const std::string& path, std::string& content,
                                       size_t max_file_size) noexcept
    {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f)
        {
            return false;
        }
        const std::streamsize sz = f.tellg();
        if (sz < 0 || static_cast<size_t>(sz) > max_file_size)
        {
            return false;
        }
        f.seekg(0, std::ios::beg);
        content.resize(static_cast<size_t>(sz));
        if (sz > 0)
        {
            f.read(content.data(), sz);
            if (!f || f.gcount() != sz)
            {
                return false;
            }
        }
        return true;
    }

public:
    codec_bridge bridge;
    safety_limits limits;
    uint32_t format_version = 1;

    template<typename T>
    operating_message save_array(std::string& out, archive_format fmt,
                                 const T* items, size_t count) noexcept
    {
        operating_message error;
        if (items == nullptr && count != 0)
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return error;
        }
        const archive_codec* codec = codec_bridge::pick(fmt);
        if (codec == nullptr)
        {
            error.write_failure(om_err_not_found.code, msg_level::warn, msg::here());
            return error;
        }
        archive_writer* w = codec->create_writer();
        if (w == nullptr)
        {
            error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return error;
        }
        w->begin_object();
        w->key("v"); w->write_u32(format_version);
        w->key("items"); w->begin_array(count);
        bool ok = true;
        for (size_t i = 0; i < count; ++i)
        {
            if (!detail::write_object_value<T>(*w, items[i]))
            {
                ok = false;
            }
        }
        w->end_array();
        w->end_object();

        out = w->take();
        codec->destroy_writer(w);
        if (!ok)
        {
            out.clear();
            error.write_failure(om_err_unsupported_operation.code, msg_level::warn, msg::here());
            return error;
        }
        error = bridge.wrap_save(out);
        return error;
    }

    template<typename T>
    operating_message load_array(std::string_view data, dense<T>& out) noexcept
    {
        operating_message error;
        // 入口尺寸门, 与 load_from_file 一致
        if (data.size() > limits.max_file_size)
        {
            error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return error;
        }
        std::string content(data);
        error = bridge.unwrap_load(content, limits.max_file_size);
        if (!error)
        {
            return error;
        }
        if (content.size() > limits.max_file_size)
        {
            error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return error;
        }
        const archive_codec* codec = detect_codec(content);
        if (codec == nullptr)
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        // 加载前深度结构校验, 拒绝损坏/伪装数据
        operating_message verr;
        if (!codec->validate(content, verr))
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        archive_reader* r = codec->create_reader(content);
        if (r == nullptr || r->has_error())
        {
            if (r != nullptr)
            {
                codec->destroy_reader(r);
            }
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        dense<T> loaded;
        operating_message body_error = read_body<T>(*r, loaded);
        if (body_error && !r->at_end())
        {
            body_error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
        }
        codec->destroy_reader(r);
        if (body_error)
        {
            out = std::move(loaded);
        }
        return body_error;
    }

    template<typename T>
    operating_message save_object(std::string& out, archive_format fmt, const T& obj) noexcept
    {
        return save_array(out, fmt, &obj, 1);
    }

    template<typename T>
    operating_message load_object(std::string_view data, T& obj) noexcept
    {
        dense<T> items;
        operating_message error = load_array(data, items);
        if (!error)
        {
            return error;
        }
        if (items.size() != 1)
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return error;
        }
        obj = std::move(items[0]);
        return error;
    }

    template<typename T>
    operating_message save_array_to_file(const std::string& path, archive_format fmt,
                                         const T* items, size_t count) noexcept
    {
        std::string data;
        operating_message error = save_array(data, fmt, items, count);
        if (!error)
        {
            return error;
        }
        if (!detail::write_file_atomic(path, data))
        {
            error.write_failure(om_err_io_failed.code, msg_level::warn, msg::here());
        }
        return error;
    }

    template<typename T>
    operating_message load_array_from_file(const std::string& path, dense<T>& out) noexcept
    {
        operating_message error;
        std::string content;
        if (!read_all(path, content, limits.max_file_size))
        {
            error.write_failure(om_err_io_failed.code, msg_level::warn, msg::here());
            return error;
        }
        return load_array(content, out);
    }

    template<typename T>
    operating_message save_object_to_file(const std::string& path, archive_format fmt,
                                          const T& obj) noexcept
    {
        return save_array_to_file(path, fmt, &obj, 1);
    }

    template<typename T>
    operating_message load_object_from_file(const std::string& path, T& obj) noexcept
    {
        operating_message error;
        std::string content;
        if (!read_all(path, content, limits.max_file_size))
        {
            error.write_failure(om_err_io_failed.code, msg_level::warn, msg::here());
            return error;
        }
        return load_object(content, obj);
    }
};

} // namespace serialize

// payload_codec.hpp - 组件载荷编解码 (反射字段 / 用户 JSON / 原始字节) + 类型化加载


namespace serialize {

// 加载上下文: 取代 serialization* 的类型擦除参数载体
struct load_context
{
    ecs::manager* mgr = nullptr;
    const detail::entity_remap* remap = nullptr;
    load_policy policy = load_policy::strict;
    serialize_stats* stats = nullptr;
    const serialize_limits* limits = nullptr;   // 组件数组容量门
    operating_message failure;                  // 特定错误码回传, 缺省 decode_failed

    [[nodiscard]] bool skip_errors() const noexcept
    {
        return policy == load_policy::best_effort;
    }
};

namespace payload_codec {

using field_codec::has_json_serialize;
using field_codec::has_json_deserialize;
using field_codec::is_reflected;

template<typename T>
void remap_component_refs(T& comp, const detail::entity_remap& remap) noexcept
{
    int tid = type_id::get_type_id<T>();
    const dense<detail::entity_field_info>* fields = detail::entity_field_registry().find(tid);
    if (fields == nullptr)
    {
        return;
    }
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"   // 按反射偏移把组件内字段重解释为 entity, gcc 误报越界
#endif
    char* base = reinterpret_cast<char*>(static_cast<void*>(&comp));
    for (size_t i = 0; i < fields->size(); ++i)
    {
        const auto& info = (*fields)[i];
        const uint32_t count = info.total_elements != 0 ? info.total_elements : 1u;
        const uint32_t stride = info.total_elements != 0 ? info.element_stride
                                                         : static_cast<uint32_t>(sizeof(ecs::entity));
        for (uint32_t k = 0; k < count; ++k)
        {
            ecs::entity* ref = reinterpret_cast<ecs::entity*>(base + info.offset + k * stride);
            if (!ref->is_valid())
            {
                continue;
            }
            ecs::entity mapped{};
            if (remap.find(ref->index(), mapped))
            {
                *ref = mapped;
            }
            else
            {
                *ref = ecs::entity{};
            }
        }
    }
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
}

inline bool write_payload(archive_writer& w, const detail::type_factory_entry& entry,
                          const void* data) noexcept
{
    if (entry.has_user_json && entry.json_to_fn != nullptr)
    {
        std::string j = entry.json_to_fn(data);
        // "null" 曾被加载侧静默跳过导致数据丢失; 空串/裸 null 一律视为非法载荷
        if (!detail::valid_json_text(j) || j.empty() || j == "null")
        {
            return false;
        }
        w.write_raw(j);
        return true;
    }
    const reflect::type_meta* m = reflect::global().get_type(entry.type_id);
    if (m != nullptr)
    {
        reflect::query_view qv(m);
        const char* base = static_cast<const char*>(data);
        bool ok = true;
        w.begin_object();
        size_t n = qv.field_count();
        for (size_t i = 0; i < n; ++i)
        {
            const reflect::field_meta& fm = qv.field(i);
            if (!field_codec::write_field_meta(w, fm.name, base, fm))
            {
                ok = false;
            }
        }
        w.end_object();
        return ok;
    }
    if (entry.is_trivially_copyable)
    {
        w.write_bytes(data, entry.type_size);
        return true;
    }
    return false;
}

inline void write_raw_payload(archive_writer& w, const void* data, size_t size) noexcept
{
    w.write_bytes(data, size);
}

template<typename T>
bool construct_component(load_context& ctx, ecs::entity e, std::string_view data_str) noexcept
{
    if constexpr (has_json_deserialize<T>)
    {
        if (!detail::valid_json_text(data_str))
        {
            return false;
        }
        T comp{};
        // from_json 返回可转 bool 时检查其结果, 失败按 strict/best_effort 处置
        if constexpr (requires { { comp.from_json(data_str) } -> std::convertible_to<bool>; })
        {
            if (!static_cast<bool>(comp.from_json(data_str)))
            {
                return false;
            }
        }
        else
        {
            comp.from_json(data_str);
        }
        remap_component_refs<T>(comp, *ctx.remap);
        operating_message error;
        if (!ctx.mgr->add_impl<T>(e, std::move(comp), error))
        {
            return false;
        }
        return true;
    }
    else if constexpr (std::is_trivially_copyable_v<T>)
    {
        if (is_reflected<T>())
        {
            T comp{};
            json_archive_reader sub(data_str);
            field_codec::from_archive(sub, comp);
            if (sub.has_error())
            {
                return false;
            }
            remap_component_refs<T>(comp, *ctx.remap);
            operating_message error;
            if (!ctx.mgr->add_impl<T>(e, std::move(comp), error))
            {
                return false;
            }
            return true;
        }
        else
        {
            std::string decoded;
            if (!::detail::base64_decode_strict(data_str, decoded))
            {
                return false;
            }
            if (decoded.size() != sizeof(T))
            {
                return false;
            }
            T comp{};
            std::memcpy(&comp, decoded.data(), sizeof(T));
            remap_component_refs<T>(comp, *ctx.remap);
            operating_message error;
            if (!ctx.mgr->add_impl<T>(e, std::move(comp), error))
            {
                return false;
            }
            return true;
        }
    }
    else
    {
        if (is_reflected<T>())
        {
            T comp{};
            json_archive_reader sub(data_str);
            field_codec::from_archive(sub, comp);
            if (sub.has_error())
            {
                return false;
            }
            remap_component_refs<T>(comp, *ctx.remap);
            operating_message error;
            if (!ctx.mgr->add_impl<T>(e, std::move(comp), error))
            {
                return false;
            }
            return true;
        }
        return false;
    }
}

template<typename T>
bool load_typed_component(archive_reader& r, load_context& ctx, ecs::entity e) noexcept
{
    T comp{};
    if (!field_codec::from_archive(r, comp))
    {
        return false;
    }
    remap_component_refs<T>(comp, *ctx.remap);
    operating_message error;
    return ctx.mgr->add_impl<T>(e, std::move(comp), error);
}

template<typename T>
bool load_one_type(load_context& ctx, archive_reader& r) noexcept
{
    // 块键名由调用方按名分派时消费
    if (!r.enter_array())
    {
        return false;
    }

    const detail::entity_remap& remap = *ctx.remap;
    size_t comp_count = 0;
    size_t json_bytes = 0;
    size_t elem_count = 0;

    while (r.next_element())
    {
        // 组件数组容量门
        if (ctx.limits != nullptr && elem_count >= ctx.limits->max_array_elements)
        {
            ctx.failure.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return false;
        }
        ++elem_count;
        if (!r.enter_object())
        {
            break;
        }
        (void)r.next_key();
        const uint32_t idx = r.read_u32();
        (void)r.next_key();
        (void)r.read_u32();
        (void)r.next_key();

        ecs::entity e{};
        if (!remap.find(idx, e) || !e.is_valid())
        {
            // strict 未知实体拒载, 与 load_def_block 对齐
            if (!ctx.skip_errors())
            {
                return false;
            }
            if (ctx.stats != nullptr)
            {
                ++ctx.stats->skipped_count;
            }
            r.skip_value();
            r.leave_object();
            r.end_element();
            continue;
        }

        // 仅当 to_json/from_json 成对存在时才走用户 JSON 路径,
        // 否则读侧无法还原, 必须与写侧口径一致地走反射/原始字节路径。
        if constexpr (has_json_serialize<T> && has_json_deserialize<T>)
        {
            std::string_view raw = r.read_bytes_view(0);
            std::string data_str(raw);
            json_bytes += raw.size();
            if (!construct_component<T>(ctx, e, data_str))
            {
                if (!ctx.skip_errors())
                {
                    return false;
                }
                if (ctx.stats != nullptr)
                {
                    ++ctx.stats->skipped_count;
                }
                r.clear_error();
            }
            else
            {
                ++comp_count;
            }
        }
        else if constexpr (std::is_trivially_copyable_v<T>)
        {
            if (is_reflected<T>())
            {
                if (!load_typed_component<T>(r, ctx, e))
                {
                    if (!ctx.skip_errors())
                    {
                        return false;
                    }
                    if (ctx.stats != nullptr)
                    {
                        ++ctx.stats->skipped_count;
                    }
                    r.clear_error();
                }
                else
                {
                    ++comp_count;
                }
            }
            else
            {
                std::string_view bytes = r.read_bytes_view(sizeof(T));
                if (bytes.size() != sizeof(T))
                {
                    if (!ctx.skip_errors())
                    {
                        return false;
                    }
                    if (ctx.stats != nullptr)
                    {
                        ++ctx.stats->skipped_count;
                    }
                    r.clear_error();
                }
                else
                {
                    T comp{};
                    std::memcpy(&comp, bytes.data(), sizeof(T));
                    remap_component_refs<T>(comp, remap);
                    operating_message error;
                    if (!ctx.mgr->add_impl<T>(e, std::move(comp), error))
                    {
                        if (!ctx.skip_errors())
                        {
                            return false;
                        }
                        if (ctx.stats != nullptr)
                        {
                            ++ctx.stats->skipped_count;
                        }
                    }
                    else
                    {
                        ++comp_count;
                    }
                }
            }
        }
        else
        {
            if (is_reflected<T>())
            {
                if (!load_typed_component<T>(r, ctx, e))
                {
                    if (!ctx.skip_errors())
                    {
                        return false;
                    }
                    if (ctx.stats != nullptr)
                    {
                        ++ctx.stats->skipped_count;
                    }
                    r.clear_error();
                }
                else
                {
                    ++comp_count;
                }
            }
            else
            {
                r.skip_value();
            }
        }
        r.leave_object();
        r.end_element();
    }
    r.leave_array();

    if (ctx.stats != nullptr)
    {
        // 载荷字节: json 按文本累计, 其余按组件数据尺寸
        size_t type_bytes = json_bytes;
        if constexpr (!(has_json_serialize<T> && has_json_deserialize<T>))
        {
            type_bytes = comp_count * sizeof(T);
        }
        ctx.stats->per_type.emplace_back(serialize_stats::type_stats{std::string(get_type_name<T>()), comp_count, type_bytes});
    }
    return !r.has_error();
}

template<typename T>
std::string user_json_trampoline(const void* p) noexcept
{
    if constexpr (has_json_serialize<T>)
    {
        return static_cast<const T*>(p)->to_json();
    }
    return {};
}

template<typename T>
bool load_trampoline(load_context& ctx, archive_reader& r) noexcept
{
    return load_one_type<T>(ctx, r);
}

template<typename T>
void register_component() noexcept
{
    int tid = type_id::get_type_id<T>();
    std::string_view name = detail::stable_type_name(tid);
    if (name.empty())
    {
        // 未反射类型回退 typeid 名: 跨平台不稳定, 仅兜底; 建议注册稳定名
        static std::string fallback = typeid(T).name();
        name = fallback;
    }
    type_id::bind_def_name(name, tid);

    (void)detail::ensure_factory_entry(tid, name, sizeof(T), std::is_trivially_copyable_v<T>);
    detail::type_factory_entry* entry = detail::type_factory_registry().find(tid);
    if (entry == nullptr)
    {
        return;
    }
    entry->name = name;
    entry->archive_load_fn = &load_trampoline<T>;
    entry->has_user_json = has_json_serialize<T> && has_json_deserialize<T>;
    entry->json_to_fn = &user_json_trampoline<T>;
}

[[nodiscard]] inline bool slot_selected(const entity_source::slot_view& sv, ecs::manager& mgr,
                                        const serialize_filter* filter) noexcept
{
    if (filter == nullptr)
    {
        return true;
    }
    return filter->matches_entity(sv.entity_index, mgr.get_entity_state_by_index(sv.entity_index));
}

[[nodiscard]] inline size_t count_slots(const ecs::single_class_set& set, ecs::manager& mgr,
                                        const serialize_filter* filter) noexcept
{
    size_t c = 0;
    entity_source::for_each_slot(set, [&](const entity_source::slot_view& sv) {
        if (slot_selected(sv, mgr, filter))
        {
            ++c;
        }
    });
    return c;
}

inline bool write_components(archive_writer& w, ecs::manager& mgr,
                             const serialize_filter* filter, serialize_stats& stats) noexcept
{
    bool ok = true;
    entity_source::for_each_registered_type([&](const detail::type_factory_entry& entry) {
        if (entry.archive_load_fn == nullptr)
        {
            return;
        }
        w.key(entry.name);
        const ecs::single_class_set* set = entity_source::active_set(mgr, entry.type_id);
        w.begin_array(set == nullptr ? 0 : count_slots(*set, mgr, filter));
        size_t count = 0;
        size_t type_bytes = 0;
        if (set != nullptr)
        {
            entity_source::for_each_slot(*set, [&](const entity_source::slot_view& sv) {
                if (!slot_selected(sv, mgr, filter))
                {
                    return;
                }
                w.begin_object();
                w.key("i"); w.write_u32(sv.entity_index);
                w.key("v"); w.write_u32(sv.entity_version);
                w.key("d");
                // 载荷字节按写出前后尺寸差累计
                const size_t payload_before = w.size();
                if (!write_payload(w, entry, sv.data))
                {
                    ok = false;
                }
                type_bytes += w.size() - payload_before;
                w.end_object();
                ++count;
            });
        }
        w.end_array();
        stats.per_type.emplace_back(serialize_stats::type_stats{std::string(entry.name), count, type_bytes});
    });

    entity_source::for_each_def_type([&](int tid) {
        const type_def* def = type_id::get_type_def(tid);
        if (def != nullptr && !def->trivially_copyable)
        {
            ok = false;
            return;
        }
        std::string_view nm = type_id::get_def_type_name(tid);
        w.key(nm);
        const ecs::single_class_set* set = entity_source::active_set(mgr, tid);
        w.begin_array(set == nullptr ? 0 : count_slots(*set, mgr, filter));
        size_t count = 0;
        size_t type_bytes = 0;
        if (set != nullptr)
        {
            const size_t size = set->get_component_size();
            entity_source::for_each_slot(*set, [&](const entity_source::slot_view& sv) {
                if (!slot_selected(sv, mgr, filter))
                {
                    return;
                }
                w.begin_object();
                w.key("i"); w.write_u32(sv.entity_index);
                w.key("v"); w.write_u32(sv.entity_version);
                w.key("d");
                // 载荷字节按写出前后尺寸差累计
                const size_t payload_before = w.size();
                write_raw_payload(w, sv.data, size);
                type_bytes += w.size() - payload_before;
                w.end_object();
                ++count;
            });
        }
        w.end_array();
        stats.per_type.emplace_back(serialize_stats::type_stats{std::string(nm), count, type_bytes});
    });
    return ok;
}

inline bool load_def_block(archive_reader& r, ecs::manager& mgr, int tid,
                           const detail::entity_remap& remap,
                           load_policy policy = load_policy::strict,
                           serialize_stats* stats = nullptr,
                           const serialize_limits* limits = nullptr,
                           operating_message* error_out = nullptr) noexcept
{
    // 块键名由调用方按名分派时消费
    if (!r.enter_array())
    {
        return false;
    }
    const type_def* d = type_id::get_type_def(tid);
    if (d == nullptr || d->size == 0 || !d->trivially_copyable)
    {
        return false;
    }
    size_t elem_count = 0;
    while (r.next_element())
    {
        // 组件数组容量门
        if (limits != nullptr && elem_count >= limits->max_array_elements)
        {
            if (error_out != nullptr)
            {
                error_out->write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            }
            return false;
        }
        ++elem_count;
        if (!r.enter_object())
        {
            return false;
        }
        (void)r.next_key();
        const uint32_t idx = r.read_u32();
        (void)r.next_key();
        (void)r.read_u32();
        (void)r.next_key();
        std::string_view bytes = r.read_bytes_view(d->size);
        r.leave_object();
        r.end_element();
        if (r.has_error())
        {
            return false;
        }
        if (bytes.size() != d->size)
        {
            if (policy == load_policy::strict)
            {
                return false;
            }
            if (stats != nullptr)
            {
                ++stats->skipped_count;
            }
            continue;
        }
        ecs::entity e{};
        if (!remap.find(idx, e) || !e.is_valid())
        {
            if (policy == load_policy::strict)
            {
                return false;
            }
            if (stats != nullptr)
            {
                ++stats->skipped_count;
            }
            continue;
        }
        operating_message error;
        if (!mgr.add_def_impl(e, tid, bytes.data(), error))
        {
            if (policy == load_policy::strict)
            {
                return false;
            }
            if (stats != nullptr)
            {
                ++stats->skipped_count;
            }
            r.clear_error();
        }
    }
    r.leave_array();
    return !r.has_error();
}

} // namespace payload_codec

template<typename... Ts>
void register_components() noexcept
{
    (payload_codec::register_component<Ts>(), ...);
}

} // namespace serialize
