// test_module_safety.cpp - 模块功能测试: safety (base64 / rle / 尺寸闸门)
#include "test_common.hpp"
#include "include/part/safety.hpp"

#include <cstring>
#include <string>
#include <string_view>

// base64 编解码位于 detail 命名空间 (rle 公开接口在全局)
using detail::base64_encode;
using detail::base64_decode;
using detail::base64_decode_strict;

int main()
{
    t_begin("test_module_safety — 模块功能测试: safety");

    t_section(1, "base64 往返与已知向量");
    {
        t_check("Man → TWFu", base64_encode("Man", 3) == "TWFu");
        t_check("Ma → TWE=", base64_encode("Ma", 2) == "TWE=");
        t_check("M → TQ==", base64_encode("M", 1) == "TQ==");
        t_check("空 → 空", base64_encode("", 0).empty());
        t_check("TWFu → Man", base64_decode("TWFu") == "Man");

        // 全字节二进制往返
        std::string bin;
        for (int i = 0; i < 256; ++i)
        {
            bin.push_back(static_cast<char>(i));
        }
        t_check("二进制往返一致", base64_decode(base64_encode(bin.data(), bin.size())) == bin);

        std::string out;
        t_check("strict 成功返回 true", base64_decode_strict("TWFu", out));
        t_check("strict 成功内容一致", out == "Man");
    }

    t_section(2, "strict 失败清空 out");
    {
        std::string out = "DIRTY";
        t_check("非法字符失败", !base64_decode_strict("A!BC", out));
        t_check("非法字符失败后 out 清空", out.empty());

        out = "DIRTY";
        t_check("填充位置错误失败", !base64_decode_strict("AB=C", out));
        t_check("填充错误后 out 清空", out.empty());

        out = "DIRTY";
        t_check("长度非 4 倍数失败", !base64_decode_strict("ABCDE", out));
        t_check("长度错误后 out 清空", out.empty());

        out = "DIRTY";
        t_check("填充过早失败", !base64_decode_strict("A===", out));
        t_check("填充过早后 out 清空", out.empty());

        out = "DIRTY";
        t_check("strict 成功覆盖脏前缀", base64_decode_strict("TWFu", out) && out == "Man");
    }

    t_section(3, "宽进解码跳过语义");
    {
        t_check("换行被跳过", base64_decode("TWFu\n") == "Man");
        t_check("非法字符被跳过", base64_decode("T!WFu") == "Man");
        t_check("等号被跳过", base64_decode("TWF=") == "Ma");
        t_check("不完整输入返回部分数据", base64_decode("TWF") == "Ma");
    }

    t_section(4, "rle 往返");
    {
        t_check("空串压缩为魔术字", rle_compress("") == "RLE1");
        t_check("魔术字解压为空", rle_decompress("RLE1").empty());

        std::string long_run(1000, 'A');
        t_check("长重复往返", rle_decompress(rle_compress(long_run)) == long_run);

        std::string nuls(5, '\0');
        t_check("含 NUL 往返", rle_decompress(rle_compress(nuls)) == nuls);

        std::string bin;
        for (int i = 0; i < 256; ++i)
        {
            bin.push_back(static_cast<char>(i));
        }
        t_check("二进制往返", rle_decompress(rle_compress(bin)) == bin);

        std::string mixed = "aaabbbcccdde";
        t_check("混合往返", rle_decompress(rle_compress(mixed)) == mixed);
    }

    t_section(5, "rle 解压炸弹与上限");
    {
        // "RLE1" + 1024 个 [0xFF|'A'] 对 → 展开 262144 字节 (输入仅 2052 字节)
        std::string bomb = "RLE1";
        for (int i = 0; i < 1024; ++i)
        {
            bomb.push_back(static_cast<char>(0xFF));
            bomb.push_back('A');
        }
        t_check("炸弹输入尺寸 2052", bomb.size() == 2052);
        t_check("默认上限放行 262144", rle_decompress(bomb).size() == 262144);
        t_check("小上限拦下炸弹", rle_decompress(bomb, 1024).empty());
        t_check("上限边界含等号放行", rle_decompress(bomb, 262144).size() == 262144);
        t_check("上限差一拒绝", rle_decompress(bomb, 262143).empty());
    }

    t_section(6, "rle 奇数尾 / passthrough / 判别");
    {
        std::string odd = rle_compress("aaa");
        odd.push_back('X'); // 追加半个 [count|byte] 对 → 奇数尾
        t_check("奇数尾拒绝", rle_decompress(odd).empty());

        t_check("未压缩原样返回", rle_decompress("hello") == "hello");
        t_check("passthrough 不判压缩", !rle_is_compressed("hello"));
        t_check("压缩流判压缩", rle_is_compressed(rle_compress("aaa")));
        t_check("魔术字判压缩", rle_is_compressed("RLE1"));
    }

    t_section(7, "尺寸闸门 (noexcept 取舍)");
    {
        const size_t over = safety_limits{}.max_string_length + 1;
        t_check("encode 超限返回空 (闸门先于解引用)", base64_encode(nullptr, over).empty());

        std::string huge(over, 'x');
        t_check("decode 超限返回空", base64_decode(huge).empty());
        std::string out = "DIRTY";
        t_check("strict 超限失败", !base64_decode_strict(huge, out));
        t_check("strict 超限 out 清空", out.empty());
        t_check("rle_compress 超限返回空", rle_compress(huge).empty());
        t_check("rle_decompress 超限返回空", rle_decompress(huge).empty());

        t_check("默认解压上限 256MB", safety_limits{}.max_decompressed_size == 256ull * 1024 * 1024);
        t_check("字符串上限 16MB", safety_limits{}.max_string_length == 16ull * 1024 * 1024);
    }

    t_section(8, "函数指针兼容 (decompress_fn)");
    {
        // 单参重载须可转换为 std::string(*)(const std::string&) noexcept
        using decompress_fn_t = std::string (*)(const std::string&) noexcept;
        decompress_fn_t fp = rle_decompress;
        t_check("函数指针可调用", fp("RLE1").empty());
        t_check("函数指针 passthrough", fp("hello") == "hello");
    }

    return t_end("test_module_safety");
}
