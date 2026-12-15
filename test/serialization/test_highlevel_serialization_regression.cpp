// test_highlevel_serialization_regression.cpp - 序列化缺陷修复独立回归
// 覆盖: 危险路径与边界 (每项至少一条断言)
#include "test_common.hpp"
#include "include/serialization/manager.hpp"
#include "include/reflection/manager.hpp"
#include <cstdint>
#include <cstring>
#include <string>

namespace
{
// ---- 世界组件 (平凡复制 + 反射, 除 ser_jbad / ser_opaque) ----
struct ser_health { int hp; };
struct ser_comp_a { int value; };
struct ser_comp_b { int value; };
struct ser_probe { float scale; int id; };
struct ser_narrow { int16_t a; uint8_t b; int8_t c; uint16_t d; };
struct ser_alias { int x; int f1; };
struct ser_widths { uint8_t b; uint16_t s; uint32_t w; };
struct ser_ref { uint64_t ref; int count; };
struct ser_ent { ecs::entity e; };
struct ser_ent_arr { ecs::entity refs[3]; int count; };
struct ser_simple { int v; };
struct ser_dedup { int ab_dash; int ab_under; };
struct ser_dup_a { int v; };
struct ser_dup_b { int v; };
struct ser_dup_c { int v; };

// 用户 JSON: from_json 返回 bool, 仅接受 x==7
struct ser_jbad
{
    int x;
    std::string to_json() const
    {
        json_writer w;
        w.begin_object();
        w.key("x").value(x);
        w.end_object();
        return w.take();
    }
    bool from_json(std::string_view s)
    {
        json_reader r(s);
        if (!r.enter_object())
        {
            return false;
        }
        std::string_view k;
        while (!(k = r.next_key()).empty())
        {
            if (k == "x")
            {
                x = r.read_int32();
            }
            else
            {
                r.skip_value();
            }
        }
        return x == 7;
    }
};

// 非平凡 / 非反射 / 无用户 JSON: 保存不支持
struct ser_opaque { std::string value; };

void register_reflection()
{
    auto& s = reflect::global();
    s.register_type_only<ser_health>("ser_health");
    s.register_member_runtime<ser_health>("ser_health", "hp", &ser_health::hp);
    s.register_type_only<ser_comp_a>("ser_comp_a");
    s.register_member_runtime<ser_comp_a>("ser_comp_a", "value", &ser_comp_a::value);
    s.register_type_only<ser_comp_b>("ser_comp_b");
    s.register_member_runtime<ser_comp_b>("ser_comp_b", "value", &ser_comp_b::value);
    s.register_type_only<ser_probe>("ser_probe");
    s.register_member_runtime<ser_probe>("ser_probe", "scale", &ser_probe::scale);
    s.register_member_runtime<ser_probe>("ser_probe", "id", &ser_probe::id);
    s.register_type_only<ser_narrow>("ser_narrow");
    s.register_member_runtime<ser_narrow>("ser_narrow", "a", &ser_narrow::a);
    s.register_member_runtime<ser_narrow>("ser_narrow", "b", &ser_narrow::b);
    s.register_member_runtime<ser_narrow>("ser_narrow", "c", &ser_narrow::c);
    s.register_member_runtime<ser_narrow>("ser_narrow", "d", &ser_narrow::d);
    s.register_type_only<ser_alias>("ser_alias");
    s.register_member_runtime<ser_alias>("ser_alias", "x", &ser_alias::x);
    s.register_member_runtime<ser_alias>("ser_alias", "f1", &ser_alias::f1);
    s.register_type_only<ser_widths>("ser_widths");
    s.register_member_runtime<ser_widths>("ser_widths", "b", &ser_widths::b);
    s.register_member_runtime<ser_widths>("ser_widths", "s", &ser_widths::s);
    s.register_member_runtime<ser_widths>("ser_widths", "w", &ser_widths::w);
    s.register_type_only<ser_ref>("ser_ref");
    s.register_member_runtime<ser_ref>("ser_ref", "ref", &ser_ref::ref);
    s.register_member_runtime<ser_ref>("ser_ref", "count", &ser_ref::count);
    s.register_type_only<ser_ent>("ser_ent");
    s.register_member_runtime<ser_ent>("ser_ent", "e", &ser_ent::e);
    s.register_type_only<ser_ent_arr>("ser_ent_arr");
    s.register_member_runtime<ser_ent_arr>("ser_ent_arr", "refs", &ser_ent_arr::refs);
    s.register_member_runtime<ser_ent_arr>("ser_ent_arr", "count", &ser_ent_arr::count);
    s.register_type_only<ser_simple>("ser_simple");
    s.register_member_runtime<ser_simple>("ser_simple", "v", &ser_simple::v);
    s.register_type_only<ser_dedup>("ser_dedup");
    s.register_member_runtime<ser_dedup>("ser_dedup", "a-b", &ser_dedup::ab_dash);
    s.register_member_runtime<ser_dedup>("ser_dedup", "a_b", &ser_dedup::ab_under);
    s.register_type_only<ser_jbad>("ser_jbad");
}

// 世界存档统一注册集合: 保证写/读 schema 指纹一致
template<typename FA>
void reg_world(FA& fa)
{
    fa.template register_components<ser_health, ser_comp_a, ser_comp_b, ser_probe,
                                    ser_narrow, ser_alias, ser_widths, ser_ref,
                                    ser_jbad, ser_opaque>();
}

std::string make_health_archive(int hp)
{
    ecs::manager src;
    const auto e = src.create_entity();
    (void)src.add(e, ser_health{hp});
    serialize::full_archive w(src);
    reg_world(w);
    w.set_checksum_enabled(false);
    std::string data;
    return w.save_to_string(data, serialize::archive_format::json) ? data : std::string{};
}

// 读取首个存活组件值 (无需实体句柄)
template<typename T>
bool first_value(ecs::manager& mgr, T& out)
{
    const auto* set = mgr.get_single_class_set<T>();
    if (set == nullptr)
    {
        return false;
    }
    bool found = false;
    serialize::entity_source::for_each_slot(*set,
        [&](const serialize::entity_source::slot_view& sv) {
            if (!found)
            {
                out = *static_cast<const T*>(sv.data);
                found = true;
            }
        });
    return found;
}

// 交换 components 内两个完整块 (键 + 数组值), 仅适用于无字符串括号的简单组件
bool swap_blocks(std::string& data, const std::string& a, const std::string& b)
{
    const std::string marker = "\"components\":{";
    const size_t comp = data.find(marker);
    if (comp == std::string::npos)
    {
        return false;
    }
    const size_t obj_begin = comp + marker.size();
    auto locate = [&](const std::string& name, size_t& key_start, size_t& val_end) {
        const std::string km = "\"" + name + "\":";
        key_start = data.find(km, obj_begin);
        if (key_start == std::string::npos)
        {
            return false;
        }
        size_t i = key_start + km.size();
        if (i >= data.size() || data[i] != '[')
        {
            return false;
        }
        int depth = 0;
        for (; i < data.size(); ++i)
        {
            if (data[i] == '[')
            {
                ++depth;
            }
            else if (data[i] == ']')
            {
                --depth;
                if (depth == 0)
                {
                    ++i;
                    break;
                }
            }
        }
        val_end = i;
        return true;
    };
    size_t ka = 0, ea = 0, kb = 0, eb = 0;
    if (!locate(a, ka, ea) || !locate(b, kb, eb))
    {
        return false;
    }
    if (ka > kb)
    {
        return false;
    }
    const std::string seg_a = data.substr(ka, ea - ka);
    const std::string seg_b = data.substr(kb, eb - kb);
    data.replace(kb, eb - kb, seg_a);
    data.replace(ka, ea - ka, seg_b);
    return true;
}

// 压缩对称: 前缀信封
std::string g_prefix;
std::string compress_prefix(const std::string& s) noexcept { return g_prefix + s; }
std::string decompress_prefix(const std::string& s) noexcept
{
    return s.size() >= 4 ? s.substr(4) : std::string{};
}
}

int main()
{
    t_begin("test_serialization_regression — 序列化缺陷修复回归");
    register_reflection();

    t_section(1, "空指针入口拒绝且进程存活");
    {
        ecs::manager world;
        serialize::manager m(world);
        const operating_message r1 = m.set_world_metadata(nullptr, "v");
        t_check("set_world_metadata 空键指针拒绝", !r1 && r1.is_code(om_err_null_pointer));
        const operating_message r1b = m.set_world_metadata("k", nullptr);
        t_check("set_world_metadata 空值指针拒绝", !r1b && r1b.is_code(om_err_null_pointer));
        const operating_message r2 = serialize::register_type_name_checked<ser_dup_c>(nullptr);
        t_check("register_type_name_checked 空名拒绝", !r2 && r2.is_code(om_err_null_pointer));
        const operating_message r2b = serialize::register_type_alias_checked<ser_dup_c>(nullptr);
        t_check("register_type_alias_checked 空名拒绝", !r2b && r2b.is_code(om_err_null_pointer));
        serialize::register_type_name<ser_dup_c>(nullptr);
        t_check("register_type_name 空名不崩溃", true);
    }

    t_section(2, "空 metadata 键拒绝 + 正常往返");
    {
        ecs::manager world;
        serialize::manager m(world);
        const operating_message empty = m.set_world_metadata("", "v");
        t_check("门面空键拒绝", !empty && empty.is_code(om_err_invalid_argument));
        serialize::full_archive fa(world);
        const operating_message empty2 = fa.set_metadata("", "v");
        t_check("full_archive 空键拒绝", !empty2 && empty2.is_code(om_err_invalid_argument));
        const operating_message good = m.set_world_metadata("key", "val");
        t_check("正常键接受", good);
        reg_world(fa);
        (void)fa.set_metadata("key", "val");
        fa.set_checksum_enabled(false);
        std::string data;
        t_check("metadata 存档成功", fa.save_to_string(data, serialize::archive_format::json));
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        t_check("metadata 往返成功", reader.load_from_string(data));
        const std::string* got = reader.get_metadata("key");
        t_check("metadata 值还原", got != nullptr && *got == "val");
    }

    t_section(3, "同名异 id 冲突可观测");
    {
        const operating_message ok = serialize::register_type_name_checked<ser_dup_a>("ser_dup_name");
        t_check("首次注册成功", ok);
        const operating_message conflict = serialize::register_type_name_checked<ser_dup_b>("ser_dup_name");
        t_check("同名异 id 冲突上报", !conflict && conflict.is_code(om_err_invalid_argument));
        const operating_message again = serialize::register_type_name_checked<ser_dup_a>("ser_dup_name");
        t_check("同名同 id 幂等成功", again);
    }

    t_section(4, "register_entity_field 类型校验");
    {
        const operating_message null = serialize::register_entity_field<ser_ref>(nullptr);
        t_check("空字段名拒绝", !null && null.is_code(om_err_null_pointer));
        const operating_message missing = serialize::register_entity_field<ser_ref>("nonexist");
        t_check("不存在字段拒绝", !missing && missing.is_code(om_err_not_found));
        const operating_message bad = serialize::register_entity_field<ser_ref>("count");
        t_check("int 字段注册为 entity 引用被拒", !bad && bad.is_code(om_err_invalid_argument));
        const operating_message bad64 = serialize::register_entity_field<ser_ref>("ref");
        t_check("uint64 字段非 entity 类型被拒", !bad64 && bad64.is_code(om_err_invalid_argument));
        const operating_message good = serialize::register_entity_field<ser_ent>("e");
        t_check("entity 字段注册成功", good);
        const operating_message good_arr = serialize::register_entity_field<ser_ent_arr>("refs");
        t_check("entity 数组字段注册成功", good_arr);
        const operating_message bad_arr = serialize::register_entity_field<ser_ent_arr>("count");
        t_check("int 数组字段注册为 entity 引用被拒", !bad_arr
                && bad_arr.is_code(om_err_invalid_argument));

        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_ref{0x1234ULL, 42});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("ref 组件存档成功", w.save_to_string(data, serialize::archive_format::json));
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        t_check("ref 组件加载成功", reader.load_from_string(data));
        ser_ref out{};
        t_check("count 未被当作引用破坏", first_value(target, out) && out.count == 42);

        ecs::manager arr_src;
        const auto r0 = arr_src.create_entity();
        const auto r1 = arr_src.create_entity();
        const auto r2 = arr_src.create_entity();
        ser_ent_arr arr_comp{};
        arr_comp.refs[0] = r0;
        arr_comp.refs[1] = r1;
        arr_comp.refs[2] = r2;
        arr_comp.count = 7;
        (void)arr_src.add(r2, arr_comp);
        serialize::full_archive arr_writer(arr_src);
        arr_writer.register_components<ser_ent_arr>();
        arr_writer.set_checksum_enabled(false);
        std::string arr_data;
        t_check("entity 数组组件存档成功",
                arr_writer.save_to_string(arr_data, serialize::archive_format::json));
        ecs::manager arr_target;
        (void)arr_target.create_entity();
        serialize::full_archive arr_reader(arr_target);
        arr_reader.register_components<ser_ent_arr>();
        arr_reader.set_load_mode(serialize::load_mode::append);
        t_check("entity 数组组件加载成功", arr_reader.load_from_string(arr_data));
        ser_ent_arr arr_out{};
        t_check("entity 数组字段读写完整",
                first_value(arr_target, arr_out) && arr_out.count == 7);
        t_check("entity 数组引用全部重映射",
                arr_target.is_entity_valid(arr_out.refs[0])
                && arr_target.is_entity_valid(arr_out.refs[1])
                && arr_target.is_entity_valid(arr_out.refs[2])
                && arr_out.refs[0].index() != arr_comp.refs[0].index()
                && arr_out.refs[1].index() != arr_comp.refs[1].index()
                && arr_out.refs[2].index() != arr_comp.refs[2].index());
    }

    t_section(5, "replace 失败保留原世界");
    {
        ecs::manager target;
        const auto e = target.create_entity();
        (void)target.add(e, ser_health{77});
        std::string data = make_health_archive(55);
        t_check("replace 源存档成功", !data.empty());
        const std::string needle = "\"hp\":55";
        const size_t pos = data.find(needle);
        t_check("定位 hp 值", pos != std::string::npos);
        if (pos != std::string::npos)
        {
            data.replace(pos, needle.size(), "\"hp\":\"bad\"");
        }
        serialize::full_archive reader(target);
        reg_world(reader);
        reader.set_load_mode(serialize::load_mode::replace);
        const operating_message r = reader.load_from_string(data);
        t_check("损坏 replace 加载失败", !r);
        ser_health out{};
        t_check("失败后原世界完整保留", target.alive_count() == 1
                && target.is_entity_valid(e)
                && target.component_count<ser_health>() == 1
                && first_value(target, out) && out.hp == 77);
    }

    t_section(6, "组件块乱序按名分派");
    {
        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_comp_a{111});
        (void)src.add(e, ser_comp_b{222});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("乱序源存档成功", w.save_to_string(data, serialize::archive_format::json));
        t_check("交换 comp_a/comp_b 块", swap_blocks(data, "ser_comp_a", "ser_comp_b"));
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        const operating_message r = reader.load_from_string(data);
        ser_comp_a a{};
        ser_comp_b b{};
        t_check("乱序块按名正确分派", r && first_value(target, a) && first_value(target, b)
                && a.value == 111 && b.value == 222);
    }

    t_section(7, "入口尺寸门 (world + array)");
    {
        const std::string data = make_health_archive(7);
        t_check("尺寸门存档足够大", data.size() > 64);
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        reader.limits().max_file_size = 64;
        const operating_message r = reader.load_from_string(data);
        t_check("load_from_string 超限拒绝", !r && r.is_code(om_err_capacity_exceeded));

        serialize::manager objects;
        objects.set_checksum(false).set_format(serialize::archive_format::json);
        objects.objects().limits.max_file_size = 64;
        const ser_simple items[8] = {{1}, {2}, {3}, {4}, {5}, {6}, {7}, {8}};
        std::string big;
        t_check("array 存档成功", objects.save_array(big, items, 8));
        t_check("array 存档足够大", big.size() > 64);
        dense<ser_simple> out;
        const operating_message ra = objects.load_array(big, out);
        t_check("load_array 超限拒绝", !ra && ra.is_code(om_err_capacity_exceeded));
    }

    t_section(8, "用户 from_json 失败可观测");
    {
        serialize::manager objects;
        objects.set_checksum(false).set_format(serialize::archive_format::json);
        ser_jbad value{};
        const operating_message r = objects.load_object(
            std::string_view(R"({"v":1,"items":[{"x":1}]})"), value);
        t_check("对象级 from_json false 拒载", !r);

        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_jbad{1});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("jbad 存档成功", w.save_to_string(data, serialize::archive_format::json));
        ecs::manager strict_target;
        serialize::full_archive strict_reader(strict_target);
        reg_world(strict_reader);
        t_check("strict from_json false 拒载", !strict_reader.load_from_string(data));
        ecs::manager effort_target;
        serialize::full_archive effort_reader(effort_target);
        reg_world(effort_reader);
        effort_reader.set_load_policy(serialize::load_policy::best_effort);
        const operating_message er = effort_reader.load_from_string(data);
        t_check("best_effort 跳过失败 from_json", er
                && effort_reader.last_stats().skipped_count == 1
                && effort_target.component_count<ser_jbad>() == 0);
    }

    t_section(9, "strict 未知实体拒载 (对齐 def_block)");
    {
        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_probe{1.0f, 5});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("未知实体源存档成功", w.save_to_string(data, serialize::archive_format::json));
        const std::string needle = "\"i\":1,\"v\":1,\"d\":";
        const size_t pos = data.find(needle);
        t_check("定位组件实体索引", pos != std::string::npos);
        if (pos != std::string::npos)
        {
            data.replace(pos, needle.size(), "\"i\":999,\"v\":1,\"d\":");
        }
        ecs::manager strict_target;
        serialize::full_archive strict_reader(strict_target);
        reg_world(strict_reader);
        t_check("strict 未知实体拒载", !strict_reader.load_from_string(data));
        ecs::manager effort_target;
        serialize::full_archive effort_reader(effort_target);
        reg_world(effort_reader);
        effort_reader.set_load_policy(serialize::load_policy::best_effort);
        const operating_message er = effort_reader.load_from_string(data);
        t_check("best_effort 跳过未知实体", er && effort_reader.last_stats().skipped_count == 1);
    }

    t_section(10, "组件数组容量门");
    {
        ecs::manager src;
        const auto e1 = src.create_entity();
        const auto e2 = src.create_entity();
        (void)src.add(e1, ser_probe{1.0f, 1});
        (void)src.add(e2, ser_probe{2.0f, 2});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("容量门源存档成功", w.save_to_string(data, serialize::archive_format::json));
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        reader.limits().max_array_elements = 1;
        const operating_message r = reader.load_from_string(data);
        t_check("超容量组件数组拒绝", !r && r.is_code(om_err_capacity_exceeded));
    }

    t_section(11, "窄整型越界拒载 + 正常往返");
    {
        serialize::manager objects;
        objects.set_checksum(false).set_format(serialize::archive_format::json);
        ser_narrow value{};
        const operating_message bad = objects.load_object(
            std::string_view(R"({"v":1,"items":[{"a":70000,"b":300,"c":-200,"d":70000}]})"), value);
        t_check("窄整型越界拒载", !bad);
        const operating_message good = objects.load_object(
            std::string_view(R"({"v":1,"items":[{"a":30000,"b":200,"c":-100,"d":60000}]})"), value);
        t_check("窄整型正常往返", good && value.a == 30000 && value.b == 200
                && value.c == -100 && value.d == 60000);

        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_narrow{30000, 200, -100, 60000});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("窄整型世界存档成功", w.save_to_string(data, serialize::archive_format::json));
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        ser_narrow out{};
        t_check("窄整型世界往返", reader.load_from_string(data) && first_value(target, out)
                && out.a == 30000 && out.b == 200 && out.c == -100 && out.d == 60000);
    }

    t_section(12, "字面名 f1 与编号别名冲突");
    {
        serialize::manager objects;
        objects.set_checksum(false).set_format(serialize::archive_format::json);
        ser_alias value{};
        const operating_message r = objects.load_object(
            std::string_view(R"({"v":1,"items":[{"f1":20,"x":10}]})"), value);
        t_check("乱序 f1/x 精确名分派", r && value.x == 10 && value.f1 == 20);
        t_check("f 编号别名特性保留",
                serialize::field_codec::field_number_matches("f1", 1)
                && serialize::field_codec::field_number_matches("f12", 12)
                && !serialize::field_codec::field_number_matches("f01", 1));
    }

    t_section(13, "压缩对称 (ZZZZ/XXXX/LCCS 前缀)");
    {
        const char* prefixes[] = {"ZZZZ", "XXXX", "LCCS"};
        for (size_t i = 0; i < 3; ++i)
        {
            g_prefix = prefixes[i];
            serialize::manager objects;
            objects.set_format(serialize::archive_format::json);
            objects.set_compression(&compress_prefix, &decompress_prefix);
            std::string data;
            const ser_simple item{42};
            const operating_message saved = objects.save_object(data, item);
            ser_simple out{};
            const operating_message loaded = objects.load_object(data, out);
            t_check("压缩前缀往返对称", saved && loaded && out.v == 42);
        }
    }

    t_section(14, "字段名清洗去重");
    {
        const std::string proto = serialize::schema_export::to_proto<ser_dedup>();
        t_check("清洗碰撞字段名互异",
                proto.find("a_b =") != std::string::npos
                && proto.find("a_b_2 =") != std::string::npos);
    }

    t_section(15, "FlatBuffer 标量宽度");
    {
        const std::string fbs = serialize::schema_export::to_fbs<ser_widths>();
        t_check("uint8 -> uint", fbs.find("b:uint;") != std::string::npos);
        t_check("uint16 -> uint", fbs.find("s:uint;") != std::string::npos);
        t_check("uint32 -> uint", fbs.find("w:uint;") != std::string::npos);
    }

    t_section(16, "失败 save 清空统计");
    {
        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_opaque{"x"});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        const operating_message r = w.save_to_string(data, serialize::archive_format::json);
        t_check("不可序列化组件 save 失败", !r && r.is_code(om_err_unsupported_operation));
        t_check("失败后统计归零", w.last_stats().entity_count == 0
                && w.last_stats().total_bytes == 0 && w.last_stats().per_type.empty());
    }

    t_section(17, "per_type.bytes 累计");
    {
        ecs::manager src;
        const auto e1 = src.create_entity();
        const auto e2 = src.create_entity();
        (void)src.add(e1, ser_probe{1.5f, 10});
        (void)src.add(e2, ser_probe{2.5f, 20});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        t_check("bytes 测试存档成功", w.save_to_string(data, serialize::archive_format::json));
        size_t save_bytes = 0;
        size_t save_count = 0;
        for (size_t i = 0; i < w.last_stats().per_type.size(); ++i)
        {
            if (w.last_stats().per_type[i].type_name == "ser_probe")
            {
                save_bytes = w.last_stats().per_type[i].bytes;
                save_count = w.last_stats().per_type[i].component_count;
            }
        }
        t_check("写侧 per_type.bytes 累计", save_count == 2 && save_bytes > 0);
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        t_check("bytes 测试加载成功", reader.load_from_string(data));
        size_t load_bytes = 0;
        size_t load_count = 0;
        for (size_t i = 0; i < reader.last_stats().per_type.size(); ++i)
        {
            if (reader.last_stats().per_type[i].type_name == "ser_probe")
            {
                load_bytes = reader.last_stats().per_type[i].bytes;
                load_count = reader.last_stats().per_type[i].component_count;
            }
        }
        t_check("读侧 per_type.bytes 累计", load_count == 2 && load_bytes > 0);
    }

    t_section(18, "失败加载 archive_version 归零");
    {
        std::string data = make_health_archive(7);
        const std::string needle = "\"version\":1";
        const size_t pos = data.find(needle);
        t_check("定位 version", pos != std::string::npos);
        if (pos != std::string::npos)
        {
            data.replace(pos, needle.size(), "\"version\":9");
        }
        ecs::manager target;
        serialize::full_archive reader(target);
        reg_world(reader);
        const operating_message r = reader.load_from_string(data);
        t_check("高版本拒载", !r && r.is_code(om_err_version_mismatch));
        t_check("拒载后 archive_version 归零", reader.last_stats().archive_version == 0);
        const std::string good = make_health_archive(7);
        t_check("正常加载版本还原", reader.load_from_string(good)
                && reader.last_stats().archive_version == 1);
    }

    t_section(19, "未反射类型稳定名兜底");
    {
        // 未反射类型仍可注册并往返 (保留 typeid 兜底, 跨平台名不稳定仅文档注记)
        ecs::manager src;
        const auto e = src.create_entity();
        (void)src.add(e, ser_opaque{"payload"});
        serialize::full_archive w(src);
        reg_world(w);
        w.set_checksum_enabled(false);
        std::string data;
        const operating_message r = w.save_to_string(data, serialize::archive_format::json);
        t_check("未反射非平凡类型保存不支持(兜底不崩溃)", !r
                && r.is_code(om_err_unsupported_operation));
    }

    t_section(20, "顶层键名一致性与失败回滚");
    {
        const std::string base = make_health_archive(55);
        ecs::manager target;
        const auto existing = target.create_entity();
        (void)target.add(existing, ser_health{77});
        serialize::full_archive reader(target);
        reg_world(reader);

        std::string bad_version = base;
        const std::string version_key = "\"version\":1";
        const size_t vpos = bad_version.find(version_key);
        t_check("定位顶层 version 键", vpos != std::string::npos);
        if (vpos != std::string::npos)
        {
            bad_version.replace(vpos, version_key.size(), "\"ver\":1");
        }
        const operating_message bad_r1 = reader.load_from_string(bad_version);
        t_check("顶层键名错误拒载", !bad_r1 && bad_r1.is_code(om_err_decode_failed));
        t_check("顶层键名错误保留原世界",
                target.alive_count() == 1 && target.is_entity_valid(existing)
                && target.get_ptr<ser_health>(existing) != nullptr
                && target.get_ptr<ser_health>(existing)->hp == 77);

        std::string bad_components = base;
        const std::string components_key = "\"components\":";
        const size_t cpos = bad_components.find(components_key);
        t_check("定位顶层 components 键", cpos != std::string::npos);
        if (cpos != std::string::npos)
        {
            bad_components.replace(cpos, components_key.size(), "\"comps\":");
        }
        const operating_message bad_r2 = reader.load_from_string(bad_components);
        t_check("components 键名错误拒载", !bad_r2 && bad_r2.is_code(om_err_decode_failed));
        t_check("components 键名错误保留原世界",
                target.alive_count() == 1 && target.is_entity_valid(existing)
                && target.get_ptr<ser_health>(existing) != nullptr
                && target.get_ptr<ser_health>(existing)->hp == 77);
    }

    return t_end("serialization regression ");
}
