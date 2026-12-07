// test_module_fnv1a.cpp - 模块功能测试: FNV-1a 哈希 (编译期 + 运行时)
#include "test_common.hpp"
#include "include/part/fnv1a.hpp"

#include <cstdint>
#include <cstring>

// consteval 必须在常量表达式中求值: static_assert 证明编译期可算
static_assert(fnv1a_consteval("") == 0xCBF29CE484222325ULL, "FNV-1a 空串偏移基");
static_assert(fnv1a_consteval("a") == 0xAF63DC4C8601EC8CULL, "FNV-1a 'a'");
static_assert(fnv1a_consteval("foobar") == 0x85944171F73967E8ULL, "FNV-1a 'foobar'");

int main()
{
    t_begin("test_module_fnv1a — 模块功能测试: fnv1a");

    t_section(1, "常量与已知向量");
    {
        t_check("偏移基常量", FNV_OFFSET_BASIS_64 == 14695981039346656037ULL);
        t_check("素数常量", FNV_PRIME_64 == 1099511628211ULL);
        t_check("consteval 空串", fnv1a_consteval("") == 0xCBF29CE484222325ULL);
        t_check("consteval a", fnv1a_consteval("a") == 0xAF63DC4C8601EC8CULL);
        t_check("consteval foobar", fnv1a_consteval("foobar") == 0x85944171F73967E8ULL);
        t_check("runtime foobar", fnv1a_runtime("foobar") == 0x85944171F73967E8ULL);
    }

    t_section(2, "编译期与运行时一致");
    {
        t_check("a 编译期==运行时", fnv1a_consteval("a") == fnv1a_runtime("a"));
        t_check("foobar 编译期==运行时", fnv1a_consteval("foobar") == fnv1a_runtime("foobar"));
        t_check("带长==无长", fnv1a_runtime("foobar", 6) == fnv1a_runtime("foobar"));
        t_check("空串带长", fnv1a_runtime("", 0) == FNV_OFFSET_BASIS_64);
    }

    t_section(3, "嵌入 NUL 与带长语义");
    {
        const char embedded[] = {'a', '\0', 'b'};
        t_check("带长处理嵌入 NUL", fnv1a_runtime(embedded, 3) != fnv1a_runtime("a"));
        t_check("带长 3 != 带长 1", fnv1a_runtime(embedded, 3) != fnv1a_runtime(embedded, 1));
        t_check("无长在 NUL 处停止", fnv1a_runtime(embedded) == fnv1a_runtime("a"));
    }

    t_section(4, "fnv1a_mix 组合");
    {
        t_check("mix 字节==runtime", fnv1a_mix(FNV_OFFSET_BASIS_64, "foobar", 6) == fnv1a_runtime("foobar"));
        uint64_t value = 0x0123456789ABCDEFULL;
        t_check("mix u64==mix 字节", fnv1a_mix(FNV_OFFSET_BASIS_64, value)
            == fnv1a_mix(FNV_OFFSET_BASIS_64, &value, sizeof(value)));
        t_check("mix 可链式", fnv1a_mix(fnv1a_mix(FNV_OFFSET_BASIS_64, "foo", 3), "bar", 3)
            == fnv1a_runtime("foobar"));
    }

    return t_end("test_module_fnv1a");
}
