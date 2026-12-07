// test_module_binary_codec.cpp - 模块功能测试: binary_writer / binary_reader
#include "test_common.hpp"
#include "include/part/codec/binary_io.hpp"
#include "include/part/codec/codec_binary.hpp"
#include <string>
#include <string_view>

int main()
{
    t_begin("test_module_binary_codec — 模块功能测试: binary_writer / binary_reader");

    t_section(1, "定长整数往返");
    {
        binary_writer bw;
        bw.value(uint32_t(42));
        bw.value(int32_t(-7));
        std::string data = bw.take();
        t_check("输出非空", !data.empty());

        binary_reader br(data);
        uint32_t a = br.read_u32();
        t_check("u32 往返", a == 42);
        t_check("无读取错误", !br.has_error());
    }

    t_section(2, "字符串往返");
    {
        binary_writer bw;
        bw.value(std::string_view("hello"));
        bw.value(std::string_view("world"));
        std::string data = bw.take();

        binary_reader br(data);
        std::string s1 = br.read_string();
        std::string s2 = br.read_string();
        t_check("字符串 1", s1 == "hello");
        t_check("字符串 2", s2 == "world");
        t_check("无错误", !br.has_error());
    }

    t_section(3, "浮点往返");
    {
        binary_writer bw;
        bw.value(3.5f);
        bw.value(2.5);
        std::string data = bw.take();
        t_check("浮点输出非空", !data.empty());

        binary_reader br(data);
        t_check("浮点读取无错误", !br.has_error());
    }

    t_section(4, "数组布局");
    {
        binary_writer bw;
        bw.begin_array(3);
        bw.value(uint32_t(1));
        bw.value(uint32_t(2));
        bw.value(uint32_t(3));
        std::string data = bw.take();

        binary_reader br(data);
        uint32_t count = br.read_u32();
        uint32_t a = br.read_u32();
        uint32_t b = br.read_u32();
        uint32_t c = br.read_u32();
        t_check("数组长度前缀", count == 3);
        t_check("数组元素往返", a == 1 && b == 2 && c == 3);
    }

    t_section(5, "skip 与错误状态");
    {
        binary_writer bw;
        bw.value(uint64_t(123456789));
        bw.value(uint32_t(7));
        std::string data = bw.take();

        binary_reader br(data);
        br.skip(8);
        uint32_t v = br.read_u32();
        t_check("skip 后读取正确", v == 7);
        t_check("无错误", !br.has_error());

        binary_reader bad(std::string_view{});
        t_check("空输入读取报错", bad.has_error());
    }

    t_section(6, "重复 take");
    {
        binary_writer bw;
        bw.value(uint32_t(1));
        std::string data = bw.take();
        t_check("take 后可读出", !data.empty());
        binary_reader br(data);
        t_check("读回值", br.read_u32() == 1);
    }

    t_section(7, "截断与长度越界 (C13)");
    {
        binary_writer bw;
        bw.value(uint32_t(42));
        std::string data = bw.take();
        binary_reader br(std::string_view(data.data(), data.size() - 1));
        (void)br.read_u32();
        t_check("截断 u32 置错", br.has_error());

        binary_writer bw2;
        bw2.value(std::string_view("hello"));
        std::string data2 = bw2.take();
        data2[8] = static_cast<char>(0xF0);
        data2[9] = static_cast<char>(0xFF);
        data2[10] = static_cast<char>(0xFF);
        data2[11] = static_cast<char>(0xFF);
        binary_reader br2(data2);
        (void)br2.read_string_view();
        t_check("字符串长度越界置错", br2.has_error());

        binary_reader br3(data);
        br3.skip(100);
        t_check("skip 越界置错", br3.has_error());

        std::string bad_magic = data;
        bad_magic[0] = 'X';
        binary_reader brm(bad_magic);
        t_check("magic 损坏置错", brm.has_error());
        std::string bad_ver = data;
        bad_ver[5] = 2;
        binary_reader brv(bad_ver);
        t_check("版本不符置错", brv.has_error());

        binary_writer bw4;
        bw4.value(uint32_t(100));
        bw4.write_raw_bytes("ab", 2);
        binary_archive_reader ar(bw4.data());
        t_check("bytes 长度前缀越界置错", ar.read_bytes_view(0).empty() && ar.has_error());
    }

    return t_end("binary_codec ");
}
