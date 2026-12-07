// test_module_protobuf_codec.cpp - 模块功能测试: protobuf matches 负例/往返/注册表边界
#include "test_common.hpp"
#include "include/part/codec/codec_protobuf.hpp"
#include "include/part/codec/codec_registry.hpp"
#include <cstdint>
#include <string>
#include <string_view>

namespace
{
// 确定性伪随机字节 (LCG), 用于 matches 负例
std::string random_bytes(std::uint32_t seed, size_t n)
{
    std::string out;
    out.resize(n);
    std::uint32_t state = seed;
    for (size_t i = 0; i < n; ++i)
    {
        state = state * 1664525u + 1013904223u;
        out[i] = static_cast<char>((state >> 16) & 0xFFu);
    }
    return out;
}
}

int main()
{
    t_begin("test_module_protobuf_codec — 模块功能测试: protobuf_codec");

    const protobuf_codec codec;

    t_section(1, "matches 负例: 非 protobuf 数据拒绝 (C4)");
    {
        t_check("json 对象拒绝", !codec.matches(R"({"a":1,"b":2})"));
        t_check("json 数组拒绝", !codec.matches("[1,2,3]"));
        t_check("空输入拒绝", !codec.matches(""));
        const char zero_tag[] = {0};
        t_check("零字段号拒绝", !codec.matches(std::string_view(zero_tag, 1)));
        const char trunc_fixed64[] = {0x09, 0x01, 0x02, 0x03};
        t_check("截断 fixed64 拒绝", !codec.matches(std::string_view(trunc_fixed64, 4)));
        std::string bad_len;
        bad_len.push_back(static_cast<char>(0x0A));
        bad_len.push_back(static_cast<char>(0x7F));
        bad_len.append(10, 'x');
        t_check("长度前缀越界拒绝", !codec.matches(bad_len));
        t_check("随机字节 1 拒绝", !codec.matches(random_bytes(12345u, 64)));
        t_check("随机字节 2 拒绝", !codec.matches(random_bytes(777u, 64)));
        t_check("随机字节 3 拒绝", !codec.matches(random_bytes(20261207u, 128)));
        const char bad_wire[] = {0x0B};  // wire_type=3 非法
        t_check("非法 wire_type 拒绝", !codec.matches(std::string_view(bad_wire, 1)));
    }

    t_section(2, "matches 正例");
    {
        const char varint_field[] = {0x08, static_cast<char>(0x96), 0x01};
        t_check("varint 字段接受", codec.matches(std::string_view(varint_field, 3)));
        const char fixed32_field[] = {0x0D, 0x01, 0x02, 0x03, 0x04};
        t_check("fixed32 字段接受", codec.matches(std::string_view(fixed32_field, 5)));
        const char len_field[] = {0x0A, 0x03, 'a', 'b', 'c'};
        t_check("长度字段接受", codec.matches(std::string_view(len_field, 5)));
    }

    t_section(3, "writer/reader 往返");
    {
        protobuf_archive_writer writer;
        writer.begin_object();
        writer.key("v"); writer.write_u32(1);
        writer.key("items"); writer.write_u32(42);
        writer.end_object();
        const std::string data = writer.take();
        t_check("自产数据 matches", codec.matches(data));
        operating_message verr;
        t_check("自产数据 validate", codec.validate(data, verr));
        operating_message bad_verr;
        t_check("validate 失败码 decode_failed",
                !codec.validate(R"({"a":1})", bad_verr)
                && bad_verr.is_code(om_err_decode_failed));

        archive_reader* reader = codec.create_reader(data);
        t_check("create_reader", reader != nullptr);
        if (reader != nullptr)
        {
            t_check("enter_object", reader->enter_object());
            t_check("键 f1", reader->next_key() == "f1");
            t_check("读 v=1", reader->read_u32() == 1);
            t_check("键 f2", reader->next_key() == "f2");
            t_check("读 items=42", reader->read_u32() == 42);
            t_check("对象结束", reader->next_key().empty());
            t_check("无错误", !reader->has_error());
            codec.destroy_reader(reader);
        }
    }

    t_section(4, "detect_codec 路由与注册表边界 (C14)");
    {
        t_check("json 路由到 json", detect_codec(R"({"a":1})") == get_codec(codec_index::json));
        t_check("随机字节无路由", detect_codec(random_bytes(12345u, 64)) == nullptr);
        const char varint_field[] = {0x08, static_cast<char>(0x96), 0x01};
        t_check("合法 pb 路由", detect_codec(std::string_view(varint_field, 3))
                == get_codec(codec_index::protobuf));

        codec_registry& reg = codec_registry::instance();
        const size_t before = reg.count();
        reg.register_codec(nullptr);
        reg.register_codec(get_codec(codec_index::json));
        reg.register_codec(get_codec(codec_index::json));
        t_check("重复/nullptr 注册幂等", reg.count() == before);
        t_check("越界 get 返回空", reg.get(before + 100) == nullptr);
    }

    return t_end("protobuf_codec ");
}