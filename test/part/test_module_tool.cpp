// test_module_tool.cpp - 模块功能测试: tool (workspace_path + 无宏污染)
// 先包含 tool.hpp: 修复后它不引入 windows.h, far/pascal 仍是普通标识符。
// 若 tool.hpp 仍包含 windows.h, 下面两行声明会因 far/pascal 被定义为宏而编译失败。
#include "include/part/tool.hpp"

static int far = 0;
static int pascal = 0;

static int tool_far_pascal_probe() noexcept
{
    ++far;
    ++pascal;
    return far + pascal;
}

// 之后才引入 test_common (其 windows.h 会把 far/pascal 定义为宏, 但声明已完成)
#include "test_common.hpp"

#include <cstring>
#if !defined(_WIN32)
#include <unistd.h>
#endif

int main()
{
    t_begin("test_module_tool — 模块功能测试: tool");

    t_section(1, "far/pascal 标识符可用");
    {
        t_check("包含 tool.hpp 后 far/pascal 可编译", tool_far_pascal_probe() == 2);
    }

    t_section(2, "workspace_path");
    {
        char* p = workspace_path();
        t_check("非空指针", p != nullptr);
        t_check("非空串", p != nullptr && p[0] != '\0');

        char* q = workspace_path();
        t_check("静态缓冲指针稳定", p == q);

        char ref[4096];
#if defined(_WIN32)
        unsigned long n = GetCurrentDirectoryA(static_cast<unsigned long>(sizeof(ref)), ref);
        t_check("与 GetCurrentDirectoryA 一致", n > 0 && p != nullptr && std::strcmp(p, ref) == 0);
#else
        char* g = getcwd(ref, sizeof(ref));
        t_check("与 getcwd 一致", g != nullptr && p != nullptr && std::strcmp(p, ref) == 0);
#endif
    }

    return t_end("test_module_tool");
}
