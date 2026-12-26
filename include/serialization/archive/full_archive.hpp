#pragma once

// full_archive.hpp - 完整 ECS 存档门面 / schema 导出
// 命名空间: serialize

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>

#include "part/codec/archive_codec.hpp"
#include "part/codec/codec_registry.hpp"
#include "part/codec/json_io.hpp"
#include "part/dense.hpp"
#include "part/fnv1a.hpp"
#include "part/operating_message.hpp"
#include "ecs/manager.hpp"
#include "serialization/archive/payload_codec.hpp"
#include "serialization/base/entity_identity.hpp"
#include "serialization/base/model.hpp"
#include "serialization/codec/field_codec.hpp"
#include "serialization/codec/type_registry.hpp"

// schema_export.hpp - 跨语言 schema 导出: 由稳定类型名 + 反射元数据生成 .proto / .fbs


namespace serialize {

namespace schema_export {

struct component_desc
{
    int     type_id;
    uint8_t has_user_json;
};

namespace detail {

[[nodiscard]] inline std::string sanitize_identifier(std::string_view name) noexcept
{
    std::string out;
    for (char c : name)
    {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                  || (c >= '0' && c <= '9') || c == '_';
        out.push_back(ok ? c : '_');
    }
    if (out.empty())
    {
        out = "unnamed";
    }
    if (out[0] >= '0' && out[0] <= '9')
    {
        out.insert(out.begin(), '_');
    }
    return out;
}

// 字段名清洗后去重: 碰撞追加序号后缀, 保证 schema 字段名互异
inline void sanitized_field_names(const reflect::query_view& qv,
                                  dense<std::string>& names) noexcept
{
    size_t n = qv.field_count();
    for (size_t i = 0; i < n; ++i)
    {
        const std::string base = sanitize_identifier(qv.field(i).name);
        std::string name = base;
        uint32_t suffix = 2;
        bool conflict = true;
        while (conflict)
        {
            conflict = false;
            for (size_t j = 0; j < names.size(); ++j)
            {
                if (names[j] == name)
                {
                    conflict = true;
                    break;
                }
            }
            if (conflict)
            {
                name = base + "_" + std::to_string(suffix);
                ++suffix;
            }
        }
        names.emplace_back(std::move(name));
    }
}

[[nodiscard]] inline std::string type_message_name(int tid) noexcept
{
    std::string_view stable = lookup_type_name(tid);
    if (!stable.empty())
    {
        return sanitize_identifier(stable);
    }
    const reflect::type_meta* m = reflect::global().get_type(tid);
    if (m != nullptr && m->name != nullptr)
    {
        return sanitize_identifier(m->name);
    }
    return "Type";
}

[[nodiscard]] inline std::string type_message_name(int tid, const dense<int>& ids) noexcept
{
    std::string base = type_message_name(tid);
    bool duplicate = false;
    for (size_t i = 0; i < ids.size(); ++i)
    {
        if (ids[i] != tid && type_message_name(ids[i]) == base)
        {
            duplicate = true;
            break;
        }
    }
    if (!duplicate)
    {
        return base;
    }

    // 清洗后重名统一追加稳定类型 ID
    const std::string suffix = "_" + std::to_string(tid);
    std::string out = base + suffix;
    bool conflict = true;
    while (conflict)
    {
        conflict = false;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            if (ids[i] != tid && out == type_message_name(ids[i]))
            {
                conflict = true;
                break;
            }
        }
        if (conflict)
        {
            out += suffix;
        }
    }
    return out;
}

inline bool append_unique(dense<int>& ids, int tid) noexcept
{
    for (size_t i = 0; i < ids.size(); ++i)
    {
        if (ids[i] == tid)
        {
            return false;
        }
    }
    ids.emplace_back(tid);
    return true;
}

inline void collect_reflected_types(int tid, dense<int>& ids) noexcept
{
    if (lookup_enum_underlying(tid) >= 0)
    {
        return;
    }
    if (reflect::global().get_type(tid) == nullptr)
    {
        return;
    }
    if (!append_unique(ids, tid))
    {
        return;
    }
    auto qv = reflect::query_view(reflect::global().get_type(tid));
    size_t n = qv.field_count();
    for (size_t i = 0; i < n; ++i)
    {
        collect_reflected_types(qv.field(i).type_id, ids);
    }
}

[[nodiscard]] inline std::string proto_scalar(int tid) noexcept
{
    if (tid == type_id::get_type_id<int32_t>() || tid == type_id::get_type_id<int8_t>()
        || tid == type_id::get_type_id<int16_t>())
    {
        return "int32";
    }
    if (tid == type_id::get_type_id<uint32_t>() || tid == type_id::get_type_id<uint8_t>()
        || tid == type_id::get_type_id<uint16_t>())
    {
        return "uint32";
    }
    if (tid == type_id::get_type_id<int64_t>())
    {
        return "int64";
    }
    if (tid == type_id::get_type_id<uint64_t>() || tid == type_id::get_type_id<ecs::entity>())
    {
        return "uint64";
    }
    if (tid == type_id::get_type_id<float>())
    {
        return "float";
    }
    if (tid == type_id::get_type_id<double>())
    {
        return "double";
    }
    if (tid == type_id::get_type_id<bool>())
    {
        return "bool";
    }
    if (tid == type_id::get_type_id<std::string>())
    {
        return "string";
    }
    return "bytes";
}

[[nodiscard]] inline std::string proto_type_of(int tid, const dense<int>& ids,
                                               bool& is_message) noexcept
{
    is_message = false;
    int enum_tid = lookup_enum_underlying(tid);
    if (enum_tid >= 0)
    {
        return proto_scalar(enum_tid);
    }
    if (reflect::global().get_type(tid) != nullptr)
    {
        is_message = true;
        return type_message_name(tid, ids);
    }
    return proto_scalar(tid);
}

inline void emit_proto_struct(std::string& out, int tid, const dense<int>& ids) noexcept
{
    auto qv = reflect::query_view(reflect::global().get_type(tid));
    if (!qv.valid())
    {
        return;
    }
    dense<std::string> field_names;
    sanitized_field_names(qv, field_names);
    std::string owner = type_message_name(tid, ids);
    out += "message " + owner + " {\n";
    size_t n = qv.field_count();
    for (size_t i = 0; i < n; ++i)
    {
        const reflect::field_meta& fm = qv.field(i);
        const std::string& fname = field_names[i];
        std::string num = std::to_string(static_cast<uint32_t>(i + 1));
        bool is_message = false;
        std::string ty = proto_type_of(fm.type_id, ids, is_message);
        if (fm.array_rank > 0)
        {
            out += "  " + owner + "_" + fname + "_array " + fname + " = " + num + ";\n";
        }
        else
        {
            out += "  " + ty + " " + fname + " = " + num + ";\n";
        }
    }
    out += "}\n\n";

    for (size_t i = 0; i < n; ++i)
    {
        const reflect::field_meta& fm = qv.field(i);
        if (fm.array_rank == 0)
        {
            continue;
        }
        bool is_message = false;
        std::string ty = proto_type_of(fm.type_id, ids, is_message);
        std::string wrap = owner + "_" + field_names[i] + "_array";
        out += "message " + wrap + " {\n";
        out += "  repeated " + ty + " f1 = 1";
        if (!is_message)
        {
            out += " [packed = false]";
        }
        out += ";\n}\n\n";
    }
}

[[nodiscard]] inline std::string proto_d_type(const component_desc& c,
                                              const dense<int>& ids) noexcept
{
    if (c.has_user_json != 0)
    {
        return "string";
    }
    if (reflect::global().get_type(c.type_id) != nullptr)
    {
        return type_message_name(c.type_id, ids);
    }
    return "bytes";
}

inline void append_proto_component(std::string& entries, std::string& container,
                                   uint32_t& field, const component_desc& c,
                                   const dense<int>& ids) noexcept
{
    std::string mname = type_message_name(c.type_id, ids);
    entries += "message " + mname + "Entry {\n";
    entries += "  uint32 i = 1;\n";
    entries += "  uint32 v = 2;\n";
    entries += "  " + proto_d_type(c, ids) + " d = 3;\n";
    entries += "}\n\n";
    entries += "message " + mname + "Array {\n";
    entries += "  repeated " + mname + "Entry f1 = 1;\n";
    entries += "}\n\n";
    container += "  " + mname + "Array " + mname + " = "
                 + std::to_string(field) + ";\n";
    ++field;
}

[[nodiscard]] inline std::string fbs_scalar(int tid) noexcept
{
    // 窄整型在 wire 上按 32 位写出, schema 保持同一宽度
    if (tid == type_id::get_type_id<int8_t>() || tid == type_id::get_type_id<int16_t>())
    {
        return "int";
    }
    if (tid == type_id::get_type_id<int32_t>())
    {
        return "int";
    }
    if (tid == type_id::get_type_id<uint8_t>()
        || tid == type_id::get_type_id<uint16_t>())
    {
        return "uint";
    }
    if (tid == type_id::get_type_id<uint32_t>())
    {
        return "uint";
    }
    if (tid == type_id::get_type_id<int64_t>())
    {
        return "long";
    }
    if (tid == type_id::get_type_id<uint64_t>() || tid == type_id::get_type_id<ecs::entity>())
    {
        return "ulong";
    }
    if (tid == type_id::get_type_id<float>())
    {
        return "float";
    }
    if (tid == type_id::get_type_id<double>())
    {
        return "double";
    }
    if (tid == type_id::get_type_id<bool>())
    {
        return "bool";
    }
    if (tid == type_id::get_type_id<std::string>())
    {
        return "string";
    }
    // 未知类型显式标记, 不再静默按 uint 导出
    return "unknown";
}

[[nodiscard]] inline std::string fbs_field_type(int tid, const dense<int>& ids,
                                                bool& is_message) noexcept
{
    is_message = false;
    int enum_tid = lookup_enum_underlying(tid);
    if (enum_tid >= 0)
    {
        return fbs_scalar(enum_tid);
    }
    if (reflect::global().get_type(tid) != nullptr)
    {
        is_message = true;
        return type_message_name(tid, ids);
    }
    return fbs_scalar(tid);
}

inline void emit_fbs_struct(std::string& out, int tid, const dense<int>& ids) noexcept
{
    auto qv = reflect::query_view(reflect::global().get_type(tid));
    if (!qv.valid())
    {
        return;
    }
    dense<std::string> field_names;
    sanitized_field_names(qv, field_names);
    out += "table " + type_message_name(tid, ids) + " {\n";
    size_t n = qv.field_count();
    for (size_t i = 0; i < n; ++i)
    {
        const reflect::field_meta& fm = qv.field(i);
        bool is_message = false;
        std::string ty = fbs_field_type(fm.type_id, ids, is_message);
        const std::string& fname = field_names[i];
        if (fm.array_rank > 0)
        {
            out += "  " + fname + ":[" + ty + "];\n";
        }
        else
        {
            out += "  " + fname + ":" + ty + ";\n";
        }
    }
    out += "}\n\n";
}

[[nodiscard]] inline std::string fbs_d_type(const component_desc& c,
                                            const dense<int>& ids) noexcept
{
    if (c.has_user_json != 0)
    {
        return "string";
    }
    if (reflect::global().get_type(c.type_id) != nullptr)
    {
        return type_message_name(c.type_id, ids);
    }
    return "[ubyte]";
}

inline void append_fbs_component(std::string& entries, std::string& container,
                                 const component_desc& c, const dense<int>& ids) noexcept
{
    std::string mname = type_message_name(c.type_id, ids);
    entries += "table " + mname + "Entry {\n";
    entries += "  i:uint;\n";
    entries += "  v:uint;\n";
    entries += "  d:" + fbs_d_type(c, ids) + ";\n";
    entries += "}\n\n";
    container += "  " + mname + ":[" + mname + "Entry];\n";
}

inline void append_component_desc(dense<int>& refl, dense<component_desc>& comps,
                                  int tid, bool user_json) noexcept
{
    collect_reflected_types(tid, refl);
    comps.emplace_back(component_desc{tid, user_json ? static_cast<uint8_t>(1)
                                                  : static_cast<uint8_t>(0)});
}

template<typename T>
inline void append_component_desc(dense<int>& refl, dense<component_desc>& comps) noexcept
{
    append_component_desc(refl, comps, type_id::get_type_id<T>(),
                          field_codec::has_json_serialize<T>);
}

} // namespace detail

[[nodiscard]] inline std::string build_proto(const dense<component_desc>& comps) noexcept
{
    using namespace detail;
    dense<int> refl;
    dense<int> ids;
    for (size_t i = 0; i < comps.size(); ++i)
    {
        collect_reflected_types(comps[i].type_id, refl);
        append_unique(ids, comps[i].type_id);
    }
    for (size_t i = 0; i < refl.size(); ++i)
    {
        append_unique(ids, refl[i]);
    }

    std::string out;
    out += "syntax = \"proto3\";\n\n";
    out += "message EntityData {\n";
    out += "  uint32 i = 1;\n";
    out += "  uint32 v = 2;\n";
    out += "  uint32 f = 3;\n";
    out += "  uint32 t = 4;\n";
    out += "  uint32 l = 5;\n";
    out += "  uint32 g = 6;\n";
    out += "}\n\n";
    out += "message EntitiesContainer {\n";
    out += "  repeated EntityData entity = 1;\n";
    out += "}\n\n";

    for (size_t i = 0; i < refl.size(); ++i)
    {
        emit_proto_struct(out, refl[i], ids);
    }

    std::string entries;
    std::string container;
    uint32_t field = 1;
    for (size_t i = 0; i < comps.size(); ++i)
    {
        append_proto_component(entries, container, field, comps[i], ids);
    }
    out += entries;
    out += "message ComponentsContainer {\n";
    out += container;
    out += "}\n\n";

    out += "message Archive {\n";
    out += "  uint32 version = 1;\n";
    out += "  uint32 engine = 2;\n";
    out += "  string meta = 3;\n";
    out += "  string cv = 4;\n";
    out += "  EntitiesContainer entities = 5;\n";
    out += "  ComponentsContainer components = 6;\n";
    out += "}\n";
    return out;
}

[[nodiscard]] inline std::string build_fbs(const dense<component_desc>& comps) noexcept
{
    using namespace detail;
    dense<int> refl;
    dense<int> ids;
    for (size_t i = 0; i < comps.size(); ++i)
    {
        collect_reflected_types(comps[i].type_id, refl);
        append_unique(ids, comps[i].type_id);
    }
    for (size_t i = 0; i < refl.size(); ++i)
    {
        append_unique(ids, refl[i]);
    }

    std::string out;
    out += "file_identifier \"LCFB\";\n\n";
    out += "table EntityData {\n";
    out += "  i:uint;\n";
    out += "  v:uint;\n";
    out += "  f:uint;\n";
    out += "  t:uint;\n";
    out += "  l:uint;\n";
    out += "  g:uint;\n";
    out += "}\n\n";

    for (size_t i = 0; i < refl.size(); ++i)
    {
        emit_fbs_struct(out, refl[i], ids);
    }

    std::string entries;
    std::string container;
    for (size_t i = 0; i < comps.size(); ++i)
    {
        append_fbs_component(entries, container, comps[i], ids);
    }
    out += entries;
    out += "table ComponentsContainer {\n";
    out += container;
    out += "}\n\n";

    out += "table Archive {\n";
    out += "  version:uint;\n";
    out += "  engine:uint;\n";
    out += "  meta:string;\n";
    out += "  cv:string;\n";
    out += "  entities:[EntityData];\n";
    out += "  components:ComponentsContainer;\n";
    out += "}\n\n";
    out += "root_type Archive;\n";
    return out;
}

template<typename... Ts>
[[nodiscard]] std::string to_proto() noexcept
{
    dense<int> refl;
    dense<component_desc> comps;
    (detail::append_component_desc<Ts>(refl, comps), ...);
    return build_proto(comps);
}

template<typename... Ts>
[[nodiscard]] std::string to_fbs() noexcept
{
    dense<int> refl;
    dense<component_desc> comps;
    (detail::append_component_desc<Ts>(refl, comps), ...);
    return build_fbs(comps);
}

} // namespace schema_export

} // namespace serialize

// full_archive.hpp - 完整 ECS 存档门面 (运行期枚举, 免 Ts..., 实体索引保序)


namespace serialize {

class full_archive
{
    ecs::manager& mgr_;
    serialize_limits limits_;
    detail::archive_header header_;
    std::shared_ptr<serialize_filter> filter_;
    load_mode load_mode_ = load_mode::replace;
    load_policy load_policy_ = load_policy::strict;
    serialize_stats stats_;
    dense<detail::metadata_entry> metadata_;
    codec_bridge bridge_;
    progress_fn progress_cb_ = nullptr;
    // replace 失败恢复用: 快照恢复自身不再嵌套快照
    bool protect_replace_ = true;

    struct cv_pair
    {
        std::string name;
        uint32_t    version;
    };

    [[nodiscard]] static uint32_t find_cv(const dense<cv_pair>& list, std::string_view name) noexcept
    {
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (list[i].name == name)
            {
                return list[i].version;
            }
        }
        return 0;
    }

    static void mix_schema_u64(uint64_t& hash, uint64_t value) noexcept
    {
        for (size_t i = 0; i < 8; ++i)
        {
            hash ^= value & 0xFFu;
            hash *= FNV_PRIME_64;
            value >>= 8;
        }
    }

    static void mix_schema_text(uint64_t& hash, std::string_view text) noexcept
    {
        hash = fnv1a_mix(hash, text.data(), text.size());
        mix_schema_u64(hash, text.size());
    }

    [[nodiscard]] static uint32_t schema_fingerprint() noexcept
    {
        uint64_t hash = FNV_OFFSET_BASIS_64;
        entity_source::for_each_registered_type([&](const detail::type_factory_entry& entry) {
            if (entry.archive_load_fn == nullptr)
            {
                return;
            }
            mix_schema_text(hash, entry.name);
            mix_schema_u64(hash, entry.type_size);
            mix_schema_u64(hash, entry.has_user_json ? 1u : 0u);
            mix_schema_u64(hash, entry.is_trivially_copyable ? 1u : 0u);
            const reflect::type_meta* meta = reflect::global().get_type(entry.type_id);
            if (meta == nullptr)
            {
                return;
            }
            auto view = reflect::query_view(meta);
            for (size_t i = 0; i < view.field_count(); ++i)
            {
                const reflect::field_meta& field = view.field(i);
                mix_schema_text(hash, field.name);
                mix_schema_text(hash, schema_export::detail::type_message_name(field.type_id));
                const int enum_tid = lookup_enum_underlying(field.type_id);
                mix_schema_text(hash, schema_export::detail::proto_scalar(
                    enum_tid >= 0 ? enum_tid : field.type_id));
                mix_schema_u64(hash, static_cast<uint64_t>(field.offset));
                mix_schema_u64(hash, field.array_rank);
                mix_schema_u64(hash, static_cast<uint64_t>(field.total_elements));
                mix_schema_u64(hash, static_cast<uint64_t>(field.element_stride));
            }
        });
        entity_source::for_each_def_type([&](int tid) {
            const type_def* def = type_id::get_type_def(tid);
            if (def == nullptr)
            {
                return;
            }
            mix_schema_text(hash, type_id::get_def_type_name(tid));
            mix_schema_u64(hash, def->size);
            mix_schema_u64(hash, def->alignment);
            mix_schema_u64(hash, def->trivially_copyable ? 1u : 0u);
        });
        const uint32_t folded = static_cast<uint32_t>(hash ^ (hash >> 32));
        return folded == 0 ? 1u : folded;
    }

public:
    explicit full_archive(ecs::manager& m) noexcept : mgr_(m) {}

    template<typename... Ts>
    full_archive& register_components() noexcept
    {
        serialize::register_components<Ts...>();
        return *this;
    }

    void set_archive_version(uint32_t v) noexcept { header_.archive_version = v; }
    void set_engine_version(uint32_t v) noexcept { header_.engine_version = v; }
    [[nodiscard]] uint32_t archive_version() const noexcept { return header_.archive_version; }
    [[nodiscard]] uint32_t engine_version() const noexcept { return header_.engine_version; }

    operating_message set_metadata(const std::string& key, const std::string& value) noexcept
    {
        // 空键拒绝: 读回时与对象结束不可区分
        if (key.empty())
        {
            operating_message e;
            e.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return e;
        }
        for (size_t i = 0; i < metadata_.size(); ++i)
        {
            if (metadata_[i].key == key)
            {
                metadata_[i].value = value;
                return operating_message{};
            }
        }
        metadata_.emplace_back(detail::metadata_entry{key, value});
        return operating_message{};
    }

    [[nodiscard]] const std::string* get_metadata(const std::string& key) const noexcept
    {
        for (size_t i = 0; i < metadata_.size(); ++i)
        {
            if (metadata_[i].key == key)
            {
                return &metadata_[i].value;
            }
        }
        return nullptr;
    }

    [[nodiscard]] const dense<detail::metadata_entry>& all_metadata() const noexcept
    {
        return metadata_;
    }

    void set_checksum_enabled(bool e) noexcept { bridge_.enable_checksum = e; }
    [[nodiscard]] bool is_checksum_enabled() const noexcept { return bridge_.enable_checksum; }
    void set_checksum_required(bool required) noexcept { bridge_.require_checksum = required; }
    [[nodiscard]] bool is_checksum_required() const noexcept { return bridge_.require_checksum; }

    full_archive& set_filter(const serialize_filter* f) noexcept
    {
        filter_ = f != nullptr ? std::make_shared<serialize_filter>(*f) : nullptr;
        return *this;
    }
    [[nodiscard]] const serialize_filter* filter() const noexcept { return filter_.get(); }

    full_archive& set_load_mode(load_mode m) noexcept { load_mode_ = m; return *this; }
    [[nodiscard]] load_mode get_load_mode() const noexcept { return load_mode_; }

    full_archive& set_load_policy(load_policy p) noexcept { load_policy_ = p; return *this; }
    [[nodiscard]] load_policy get_load_policy() const noexcept { return load_policy_; }

    void set_progress_callback(progress_fn cb) noexcept { progress_cb_ = cb; }
    void on_save(transform_fn cb) noexcept { bridge_.on_save_cb = cb; }
    void on_load(transform_fn cb) noexcept { bridge_.on_load_cb = cb; }

    void set_compression(compress_fn c, decompress_fn d) noexcept
    {
        bridge_.compress_cb = c;
        bridge_.decompress_cb = d;
    }

    void set_encryption(encrypt_fn e, decrypt_fn d) noexcept
    {
        bridge_.encrypt_cb = e;
        bridge_.decrypt_cb = d;
    }

    [[nodiscard]] serialize_limits& limits() noexcept { return limits_; }
    [[nodiscard]] const serialize_limits& limits() const noexcept { return limits_; }
    [[nodiscard]] const serialize_stats& last_stats() const noexcept { return stats_; }

    [[nodiscard]] dense<schema_export::component_desc> component_schema() const noexcept
    {
        dense<schema_export::component_desc> comps;
        entity_source::for_each_registered_type([&](const detail::type_factory_entry& entry) {
            if (entry.archive_load_fn == nullptr)
            {
                return;
            }
            comps.emplace_back(schema_export::component_desc{
                entry.type_id, entry.has_user_json ? static_cast<uint8_t>(1)
                                                   : static_cast<uint8_t>(0)});
        });
        entity_source::for_each_def_type([&](int tid) {
            comps.emplace_back(schema_export::component_desc{tid, 0});
        });
        return comps;
    }

    [[nodiscard]] std::string schema_proto() const noexcept
    {
        return schema_export::build_proto(component_schema());
    }

    [[nodiscard]] std::string schema_fbs() const noexcept
    {
        return schema_export::build_fbs(component_schema());
    }

    operating_message save_to_string(std::string& out, archive_format fmt) noexcept
    {
        operating_message error;
        stats_.reset();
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
        w->key("version"); w->write_u32(header_.archive_version);
        w->key("engine");  w->write_u32(header_.engine_version);
        w->key("meta");    w->write_raw(meta_json());
        w->key("cv");      w->write_raw(cv_json());
        w->key("entities"); w->begin_array(entity_source::count_selected_entities(mgr_, filter_.get()));
        entity_source::write_entities(*w, mgr_, filter_.get(), stats_.entity_count);
        w->end_array();
        w->key("components"); w->begin_object();
        const bool components_ok = payload_codec::write_components(*w, mgr_, filter_.get(), stats_);
        w->end_object();
        w->end_object();

        out = w->take();
        codec->destroy_writer(w);
        if (!components_ok)
        {
            out.clear();
            stats_.reset();
            error.write_failure(om_err_unsupported_operation.code, msg_level::warn, msg::here());
            return error;
        }
        error = bridge_.wrap_save(out);
        if (!error)
        {
            stats_.reset();
            return error;
        }
        stats_.total_bytes = out.size();
        stats_.archive_version = header_.archive_version;
        return error;
    }

    operating_message save_to_file(const std::string& path, archive_format fmt) noexcept
    {
        std::string data;
        operating_message error = save_to_string(data, fmt);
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

    operating_message load_from_string(std::string_view data) noexcept
    {
        stats_.reset();
        operating_message error;
        // 入口尺寸门: 与 load_from_file 一致, 构造字符串前拒绝超限输入
        if (data.size() > limits_.max_file_size)
        {
            error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return error;
        }
        std::string content(data);
        error = bridge_.unwrap_load(content, limits_.max_file_size);
        if (!error)
        {
            return error;
        }
        const archive_codec* codec = detect_codec(content);
        if (codec == nullptr)
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        // best_effort 依赖 reader 的 skip/recover 能力; 仅 JSON 完整支持,
        // 其他格式在入口明确拒绝, 避免中途才因粘性错误整体失败。
        if (load_policy_ == load_policy::best_effort
            && codec != get_codec(codec_index::json))
        {
            error.write_failure(om_err_unsupported_operation.code, msg_level::warn, msg::here());
            return error;
        }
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
        operating_message body_error = load_body(*r);
        if (body_error && !r->at_end())
        {
            body_error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
        }
        codec->destroy_reader(r);
        if (!body_error)
        {
            stats_.reset();
        }
        else
        {
            // 统计口径与保存侧一致: 最终落盘/输入字节 (含外层信封)
            stats_.total_bytes = data.size();
        }
        return body_error;
    }

    operating_message load_from_file(const std::string& path) noexcept
    {
        stats_.reset();
        operating_message error;
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f)
        {
            error.write_failure(om_err_io_failed.code, msg_level::warn, msg::here());
            return error;
        }
        std::streamsize sz = f.tellg();
        if (sz < 0 || static_cast<size_t>(sz) > limits_.max_file_size)
        {
            error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
            return error;
        }
        f.seekg(0, std::ios::beg);
        std::string content;
        content.resize(static_cast<size_t>(sz));
        if (sz > 0)
        {
            f.read(content.data(), sz);
            if (!f || f.gcount() != sz)
            {
                error.write_failure(om_err_io_failed.code, msg_level::warn, msg::here());
                return error;
            }
        }
        return load_from_string(content);
    }

private:
    [[nodiscard]] std::string meta_json() const noexcept
    {
        json_writer jw;
        jw.begin_object();
        for (size_t i = 0; i < metadata_.size(); ++i)
        {
            jw.key(metadata_[i].key).value(metadata_[i].value);
        }
        jw.end_object();
        return jw.take();
    }

    [[nodiscard]] std::string cv_json() const noexcept
    {
        json_writer jw;
        jw.begin_object();
        jw.key("@schema").value(schema_fingerprint());
        entity_source::for_each_registered_type([&](const detail::type_factory_entry& entry) {
            if (entry.archive_load_fn == nullptr)
            {
                return;
            }
            const uint32_t cv = lookup_component_version(entry.type_id);
            if (cv > 0)
            {
                jw.key(std::string(entry.name)).value(cv);
            }
        });
        entity_source::for_each_def_type([&](int tid) {
            const uint32_t cv = lookup_component_version(tid);
            if (cv == 0)
            {
                return;
            }
            std::string_view nm = type_id::get_def_type_name(tid);
            if (!nm.empty())
            {
                jw.key(std::string(nm)).value(cv);
            }
        });
        jw.end_object();
        return jw.take();
    }

private:
    // replace 失败保护: 校验世界全部组件可序列化, 不可序列化则前置拒绝
    [[nodiscard]] bool world_serializable() const noexcept
    {
        bool all_ok = true;
        entity_source::for_each_alive_entity(mgr_, [&](uint32_t idx, uint32_t, const auto&) {
            if (!all_ok)
            {
                return;
            }
            mgr_.get_entity_manager().for_each_set_bit(idx, [&](uint32_t block, uint32_t offset) {
                const int tid = type_id::mask_type_of(block, offset);
                const detail::type_factory_entry* entry = detail::find_factory_by_id(tid);
                if (entry != nullptr && entry->archive_load_fn != nullptr)
                {
                    return;
                }
                const type_def* def = type_id::get_type_def(tid);
                if (def != nullptr && def->trivially_copyable)
                {
                    return;
                }
                all_ok = false;
            });
        });
        return all_ok;
    }

    // replace 失败后从快照恢复原世界
    [[nodiscard]] operating_message restore_replace(const std::string& snapshot) noexcept
    {
        full_archive helper(mgr_);
        helper.bridge_ = bridge_;
        helper.limits_ = limits_;
        // 恢复内部快照: 放宽容量门, 不受入站存档限制约束
        helper.limits_.max_file_size = safety_limits{}.max_file_size;
        helper.limits_.max_array_elements = safety_limits{}.max_array_elements;
        helper.limits_.max_entity_count = serialize_limits{}.max_entity_count;
        helper.header_ = header_;
        helper.protect_replace_ = false;
        helper.set_load_mode(load_mode::replace);
        helper.set_load_policy(load_policy::strict);
        return helper.load_from_string(snapshot);
    }

    operating_message load_body(archive_reader& r) noexcept
    {
        operating_message error;
        const auto decode_error = [&]() noexcept {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        };
        const auto key_ok = [&](std::string_view name, size_t slot) noexcept {
            const std::string_view key = r.next_key();
            if (r.has_error() || key.empty())
            {
                return false;
            }
            if (r.uses_field_number_keys())
            {
                return field_codec::field_number_matches(key, slot);
            }
            return key == name;
        };
        if (!r.enter_object())
        {
            if (r.has_error())
            {
                return r.last_error();
            }
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        if (!key_ok("version", 1))
        {
            return decode_error();
        }
        const uint32_t archive_ver = r.read_u32();
        if (r.has_error())
        {
            return decode_error();
        }
        stats_.archive_version = archive_ver;
        if (archive_ver > header_.archive_version)
        {
            error.write_failure(om_err_version_mismatch.code, msg_level::warn, msg::here());
            return error;
        }
        if (!key_ok("engine", 2))
        {
            return decode_error();
        }
        const uint32_t engine_ver = r.read_u32();
        if (r.has_error())
        {
            return decode_error();
        }
        if (engine_ver > header_.engine_version)
        {
            error.write_failure(om_err_version_mismatch.code, msg_level::warn, msg::here());
            return error;
        }

        if (!key_ok("meta", 3))
        {
            return decode_error();
        }
        std::string meta_json(r.read_string_view());
        if (r.has_error())
        {
            return decode_error();
        }
        dense<detail::metadata_entry> loaded_metadata;
        json_reader mr(meta_json, true);
        if (!mr.enter_object())
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        // json_reader 空键不消费 '}', 提前停且 !at_end() 即拒非法空键存档
        std::string_view mk;
        while (!(mk = mr.next_key()).empty())
        {
            loaded_metadata.emplace_back(
                detail::metadata_entry{std::string(mk), mr.read_string()});
        }
        if (mr.has_error() || !mr.at_end())
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        if (!key_ok("cv", 4))
        {
            return decode_error();
        }
        dense<cv_pair> cv_list;
        std::string cv_json(r.read_string_view());
        if (r.has_error())
        {
            return decode_error();
        }
        json_reader cr(cv_json, true);
        if (!cr.enter_object())
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        std::string_view ck;
        while (!(ck = cr.next_key()).empty())
        {
            cv_list.emplace_back(cv_pair{std::string(ck), cr.read_uint32()});
        }
        if (cr.has_error() || !cr.at_end())
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }
        const uint32_t saved_schema = find_cv(cv_list, "@schema");
        if (saved_schema != 0 && saved_schema != schema_fingerprint())
        {
            error.write_failure(om_err_version_mismatch.code, msg_level::warn, msg::here());
            return error;
        }

        if (!key_ok("entities", 5))
        {
            return decode_error();
        }
        entity_identity::saved_entity_set saved;
        if (!entity_identity::read_entities(r, limits_.max_entity_count, saved))
        {
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        detail::entity_remap remap;
        std::string replace_snapshot;
        bool have_snapshot = false;
        if (load_mode_ == load_mode::replace)
        {
            // 两阶段提交: clear 前快照原世界, 失败可恢复
            if (protect_replace_)
            {
                if (!world_serializable())
                {
                    error.write_failure(om_err_unsupported_operation.code, msg_level::warn, msg::here());
                    return error;
                }
                full_archive helper(mgr_);
                helper.bridge_ = bridge_;
                helper.limits_ = limits_;
                helper.header_ = header_;
                helper.protect_replace_ = false;
                const operating_message snap = helper.save_to_string(replace_snapshot, archive_format::json);
                if (!snap)
                {
                    error.write_failure(om_err_unsupported_operation.code, msg_level::warn, msg::here());
                    return error;
                }
                have_snapshot = true;
            }
            mgr_.clear();
            entity_identity::rebuild_entities(mgr_, saved, remap);
        }
        else
        {
            entity_identity::append_entities(mgr_, saved, remap);
        }
        stats_.entity_count = saved.entries.size();

        if (!key_ok("components", 6))
        {
            if (load_mode_ != load_mode::replace)
            {
                entity_identity::rollback_appended_entities(mgr_, remap);
            }
            else if (have_snapshot)
            {
                const operating_message restore = restore_replace(replace_snapshot);
                if (!restore)
                {
                    return restore;
                }
            }
            return decode_error();
        }
        if (!r.enter_object())
        {
            if (load_mode_ != load_mode::replace)
            {
                entity_identity::rollback_appended_entities(mgr_, remap);
            }
            else if (have_snapshot)
            {
                const operating_message restore = restore_replace(replace_snapshot);
                if (!restore)
                {
                    return restore;
                }
            }
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        load_context ctx;
        ctx.mgr = &mgr_;
        ctx.remap = &remap;
        ctx.policy = load_policy_;
        ctx.stats = &stats_;
        ctx.limits = &limits_;

        // 分派目标按写出序构建: 注册类型(有加载器) 然后 def 类型
        struct block_target
        {
            const detail::type_factory_entry* entry;
            int def_tid;
        };
        dense<block_target> targets;
        entity_source::for_each_registered_type([&](const detail::type_factory_entry& reg) {
            if (reg.archive_load_fn != nullptr)
            {
                targets.emplace_back(block_target{detail::find_factory_by_id(reg.type_id), -1});
            }
        });
        entity_source::for_each_def_type([&](int tid) {
            targets.emplace_back(block_target{nullptr, tid});
        });
        const size_t total = targets.size();

        // 组件块按键名查注册表分派, 未知/重复键按策略处置
        bool ok = true;
        size_t processed = 0;
        dense<std::string> seen_blocks;
        const bool can_detect_end = r.has_object_end();
        const bool wire_keys = r.uses_field_number_keys();
        while (can_detect_end || processed < total)
        {
            const std::string_view block_key = r.next_key();
            if (block_key.empty())
            {
                if (r.has_error())
                {
                    ok = false;
                }
                break;
            }
            bool duplicate = false;
            for (size_t i = 0; i < seen_blocks.size(); ++i)
            {
                if (seen_blocks[i] == block_key)
                {
                    duplicate = true;
                    break;
                }
            }
            const detail::type_factory_entry* entry = nullptr;
            bool registered = false;
            int def_tid = -1;
            bool known = false;
            if (wire_keys)
            {
                // 线格式组件键必须按写出序 f1..fN 连续出现
                if (processed >= total
                    || !field_codec::field_number_matches(block_key, processed + 1))
                {
                    ok = false;
                    break;
                }
                const block_target& t = targets[processed];
                entry = t.entry;
                registered = entry != nullptr;
                def_tid = t.def_tid;
                known = registered || (def_tid > 0 && type_id::get_type_def(def_tid) != nullptr);
            }
            else
            {
                entry = detail::find_factory_by_name(block_key);
                registered = entry != nullptr && entry->archive_load_fn != nullptr;
                def_tid = registered ? -1 : type_id::get_def_type_id(block_key);
                known = registered || (def_tid > 0 && type_id::get_type_def(def_tid) != nullptr);
            }
            if (duplicate || !known)
            {
                if (!ctx.skip_errors() || wire_keys)
                {
                    ok = false;
                    break;
                }
                if (ctx.stats != nullptr)
                {
                    ++ctx.stats->skipped_count;
                }
                r.skip_value();
                if (r.has_error())
                {
                    ok = false;
                    break;
                }
                ++processed;
                if (progress_cb_ != nullptr)
                {
                    progress_cb_(processed, total);
                }
                continue;
            }
            seen_blocks.emplace_back(std::string(block_key));
            bool block_ok = false;
            if (registered)
            {
                block_ok = entry->archive_load_fn(ctx, r);
            }
            else
            {
                block_ok = payload_codec::load_def_block(r, mgr_, def_tid, remap,
                                                         load_policy_, &stats_, &limits_, &ctx.failure);
            }
            if (!block_ok)
            {
                ok = false;
                break;
            }
            ++processed;
            if (progress_cb_ != nullptr)
            {
                progress_cb_(processed, total);
            }
        }
        r.leave_object();
        if (wire_keys && processed != total)
        {
            ok = false;
        }
        const std::string_view trailing = r.next_key();
        if (!trailing.empty() || r.has_error())
        {
            ok = false;
        }

        if (!ok || r.has_error())
        {
            if (load_mode_ != load_mode::replace)
            {
                entity_identity::rollback_appended_entities(mgr_, remap);
            }
            else if (have_snapshot)
            {
                const operating_message restore = restore_replace(replace_snapshot);
                if (!restore)
                {
                    return restore;
                }
            }
            // 优先回传特定错误码: failure 非 ok 即已记录特定错误
            if (!ctx.failure)
            {
                return ctx.failure;
            }
            error.write_failure(om_err_decode_failed.code, msg_level::warn, msg::here());
            return error;
        }

        r.leave_object();
        if (load_mode_ == load_mode::replace)
        {
            metadata_.clear();
        }
        for (size_t i = 0; i < loaded_metadata.size(); ++i)
        {
            set_metadata(loaded_metadata[i].key, loaded_metadata[i].value);
        }
        return error;
    }
};

} // namespace serialize
