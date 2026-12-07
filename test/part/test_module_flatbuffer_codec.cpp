// test_module_flatbuffer_codec.cpp - 模块功能测试: flatbuffer 越界/溢出/深度/magic 负例与往返
#include "test_common.hpp"
#include "include/part/codec/codec_flatbuffer.hpp"
#include <cstdint>
#include <string>
#include <string_view>

namespace
{
void put_u32(std::string& s, size_t at, std::uint32_t v)
{
    for (size_t i = 0; i < 4; ++i)
    {
        s[at + i] = static_cast<char>((v >> (8u * i)) & 0xFFu);
    }
}

std::uint32_t get_u32(const std::string& s, size_t at)
{
    std::uint32_t v = 0;
    for (size_t i = 0; i < 4; ++i)
    {
        v |= static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + i])) << (8u * i);
    }
    return v;
}

std::string make_roundtrip()
{
    flatbuffer_archive_writer w;
    w.begin_object();
    w.key("v"); w.write_u32(1);
    w.key("items"); w.begin_array(2);
    w.write_u32(10);
    w.write_u32(20);
    w.end_array();
    w.end_object();
    return w.take();
}
}

int main()
{
    t_begin("test_module_flatbuffer_codec — 模块功能测试: flatbuffer_codec");

    const flatbuffer_codec codec;
    const std::string valid = make_roundtrip();

    t_section(1, "往返");
    {
        t_check("matches", codec.matches(valid));
        operating_message verr;
        t_check("validate", codec.validate(valid, verr));
        archive_reader* r = codec.create_reader(valid);
        t_check("create_reader", r != nullptr);
        if (r != nullptr)
        {
            t_check("enter_object", r->enter_object());
            t_check("键 f1", r->next_key() == "f1");
            t_check("读 v=1", r->read_u32() == 1);
            t_check("键 f2", r->next_key() == "f2");
            t_check("enter_array", r->enter_array());
            r->set_element_size(4);
            t_check("元素 10", r->next_element() && r->read_u32() == 10);
            r->end_element();
            t_check("元素 20", r->next_element() && r->read_u32() == 20);
            r->end_element();
            t_check("数组结束", !r->next_element());
            r->leave_array();
            t_check("对象结束", r->next_key().empty());
            t_check("无错误", !r->has_error());
            codec.destroy_reader(r);
        }
    }

    t_section(2, "magic/截断/root 负例 (C9)");
    {
        std::string bad_magic = valid;
        bad_magic[4] = 'X';
        t_check("magic 损坏 matches 拒绝", !codec.matches(bad_magic));
        operating_message verr;
        t_check("magic 损坏 validate 拒绝", !codec.validate(bad_magic, verr));
        archive_reader* r1 = codec.create_reader(bad_magic);
        t_check("magic 损坏 reader 置错", r1 != nullptr && r1->has_error());
        codec.destroy_reader(r1);

        t_check("截断 matches 拒绝", !codec.matches(std::string_view(valid.data(), 4)));

        std::string bad_root = valid;
        put_u32(bad_root, 0, static_cast<std::uint32_t>(bad_root.size()));
        t_check("root 越界 matches 拒绝", !codec.matches(bad_root));
        archive_reader* r2 = codec.create_reader(bad_root);
        t_check("root 越界 reader 置错", r2 != nullptr && r2->has_error());
        codec.destroy_reader(r2);
    }

    t_section(3, "混合宽度向量 (C6)");
    {
        flatbuffer_archive_writer w;
        w.begin_object();
        w.key("vec"); w.begin_array(2);
        w.write_u64(0x1122334455667788ull);
        w.write_bool(true);
        w.end_array();
        w.end_object();
        const std::string data = w.take();
        archive_reader* r = codec.create_reader(data);
        bool ok = false;
        if (r != nullptr && r->enter_object() && !r->next_key().empty() && r->enter_array())
        {
            r->set_element_size(8);
            ok = r->next_element() && r->read_u64() == 0x1122334455667788ull;
            r->end_element();
            ok = ok && r->next_element() && r->read_u64() == 1;
            ok = ok && !r->has_error();
        }
        t_check("u64+bool 混合读回", ok);
        codec.destroy_reader(r);

        flatbuffer_archive_writer w2;
        w2.begin_object();
        w2.key("vec"); w2.begin_array(2);
        w2.write_bool(true);
        w2.write_bool(false);
        w2.end_array();
        w2.end_object();
        const std::string data2 = w2.take();
        archive_reader* r2 = codec.create_reader(data2);
        bool ok2 = false;
        if (r2 != nullptr && r2->enter_object() && !r2->next_key().empty() && r2->enter_array())
        {
            r2->set_element_size(1);
            ok2 = r2->next_element() && r2->read_bool();
            r2->end_element();
            ok2 = ok2 && r2->next_element() && !r2->read_bool();
            ok2 = ok2 && !r2->has_error();
        }
        t_check("纯 bool 向量读回", ok2);
        codec.destroy_reader(r2);
    }

    t_section(4, "嵌套深度上限 (C11)");
    {
        flatbuffer_archive_writer w;
        w.begin_object();
        for (int i = 0; i < 70; ++i)
        {
            w.key("n");
            w.begin_object();
        }
        w.write_u32(1);
        for (int i = 0; i < 70; ++i)
        {
            w.end_object();
        }
        w.end_object();
        const std::string data = w.take();
        archive_reader* r = codec.create_reader(data);
        bool rejected = false;
        if (r != nullptr && r->enter_object())
        {
            for (int i = 0; i < 70; ++i)
            {
                if (r->next_key().empty())
                {
                    break;
                }
                if (!r->enter_object())
                {
                    rejected = true;
                    break;
                }
            }
        }
        t_check("70 层对象被深度上限拒绝", rejected && r != nullptr && r->has_error());
        codec.destroy_reader(r);

        flatbuffer_archive_writer w2;
        w2.begin_object();
        w2.key("a");
        for (int i = 0; i < 70; ++i)
        {
            w2.begin_array(1);
        }
        w2.write_u32(1);
        for (int i = 0; i < 70; ++i)
        {
            w2.end_array();
        }
        w2.end_object();
        const std::string data2 = w2.take();
        archive_reader* r2 = codec.create_reader(data2);
        bool rejected2 = false;
        if (r2 != nullptr && r2->enter_object() && !r2->next_key().empty() && r2->enter_array())
        {
            for (int i = 0; i < 70; ++i)
            {
                if (!r2->next_element())
                {
                    break;
                }
                if (!r2->enter_array())
                {
                    rejected2 = true;
                    break;
                }
            }
        }
        t_check("70 层数组被深度上限拒绝", rejected2 && r2 != nullptr && r2->has_error());
        codec.destroy_reader(r2);
    }

    t_section(5, "skip_value 真实跳过 (C8)");
    {
        flatbuffer_archive_writer w;
        w.begin_object();
        w.key("a"); w.write_u32(7);
        w.key("b"); w.begin_object();
        w.key("x"); w.write_u32(9);
        w.end_object();
        w.key("c"); w.write_string("hi");
        w.key("d"); w.begin_array(2);
        w.write_u32(1);
        w.write_u32(2);
        w.end_array();
        w.end_object();
        const std::string data = w.take();
        archive_reader* r = codec.create_reader(data);
        bool ok = false;
        if (r != nullptr && r->enter_object())
        {
            ok = r->next_key() == "f1";
            r->skip_value();
            ok = ok && r->next_key() == "f2";
            r->skip_value();
            ok = ok && r->next_key() == "f3";
            r->skip_value();
            ok = ok && r->next_key() == "f4";
            r->skip_value();
            ok = ok && r->next_key().empty() && !r->has_error();
        }
        t_check("标量/对象/字符串/数组跳过后键序正确", ok);
        codec.destroy_reader(r);

        flatbuffer_archive_writer w2;
        w2.begin_object();
        w2.key("arr"); w2.begin_array(2);
        w2.begin_object();
        w2.key("x"); w2.write_u32(1);
        w2.end_object();
        w2.begin_object();
        w2.key("x"); w2.write_u32(2);
        w2.end_object();
        w2.end_array();
        w2.end_object();
        const std::string data2 = w2.take();
        archive_reader* r2 = codec.create_reader(data2);
        bool ok2 = false;
        if (r2 != nullptr && r2->enter_object() && !r2->next_key().empty() && r2->enter_array())
        {
            ok2 = r2->next_element();
            r2->skip_value();
            ok2 = ok2 && r2->next_element();
            r2->skip_value();
            ok2 = ok2 && !r2->next_element() && !r2->has_error();
        }
        t_check("向量内对象元素跳过", ok2);
        codec.destroy_reader(r2);
    }

    t_section(6, "向量 count 损坏拒绝");
    {
        flatbuffer_archive_writer w;
        w.begin_object();
        w.key("a"); w.begin_array(3);
        w.write_u32(1);
        w.write_u32(2);
        w.write_u32(3);
        w.end_array();
        w.end_object();
        std::string data = w.take();
        std::string pattern;
        for (std::uint32_t v : {3u, 1u, 2u, 3u})
        {
            for (size_t i = 0; i < 4; ++i)
            {
                pattern.push_back(static_cast<char>((v >> (8u * i)) & 0xFFu));
            }
        }
        const size_t vec_pos = data.find(pattern);
        t_check("定位向量头", vec_pos != std::string::npos);
        if (vec_pos != std::string::npos)
        {
            put_u32(data, vec_pos, 0xFFFFFFF0u);
            archive_reader* r = codec.create_reader(data);
            bool rejected = false;
            if (r != nullptr && r->enter_object() && !r->next_key().empty())
            {
                rejected = !r->enter_array();
            }
            t_check("count 越界 enter_array 拒绝", rejected && r != nullptr && r->has_error());
            codec.destroy_reader(r);
        }
    }

    t_section(7, "根表 vtable 损坏拒绝 (C10)");
    {
        std::string data = valid;
        const std::uint32_t root = get_u32(data, 0);
        put_u32(data, root, 0x7FFFFFFFu);
        operating_message verr;
        t_check("vtable 偏移损坏 validate 拒绝", !codec.validate(data, verr));
    }

    return t_end("flatbuffer_codec ");
}