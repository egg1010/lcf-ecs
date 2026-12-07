#pragma once

// tool.hpp - 通用工具函数
// 跨平台 (GCC / MSVC / Clang) 工作区路径获取
// 不包含 windows.h: 避免宏污染 (far/pascal 等标识符被替换) 与预处理膨胀

#include <cstring>
#include <cstdlib>

#if defined(_WIN32)
    // 仅前置声明用到的单个 API; windows.h 已包含 (_WINDOWS_) 时复用其声明
    #if !defined(_WINDOWS_)
    extern "C" __declspec(dllimport) unsigned long __stdcall
    GetCurrentDirectoryA(unsigned long buffer_length, char* buffer);
    #endif
#elif defined(__linux__)
    #include <unistd.h>
    #include <limits.h>
    #include <sys/types.h>
    #include <pwd.h>
#elif defined(__APPLE__)
    #include <unistd.h>
    #include <limits.h>
    #include <mach-o/dyld.h>
#else
    #include <unistd.h>
    #include <limits.h>
#endif

// 返回工作区路径 (UTF-8 编码)
// Windows: 返回当前进程的工作目录
// Linux/macOS: 返回当前进程的工作目录
// 失败时返回 nullptr, 调用方需检查返回值
// 注意: 返回的 char* 指向静态缓冲区, 每次调用会覆盖前一次结果
//       若需保留结果, 调用方应立即复制
[[nodiscard]] inline char* workspace_path() noexcept
{
    static char buffer[4096];

#if defined(_WIN32)
    unsigned long len = ::GetCurrentDirectoryA(static_cast<unsigned long>(sizeof(buffer)), buffer);
    if (len == 0 || len >= sizeof(buffer))
    {
        return nullptr;
    }
    buffer[len] = '\0';
    return buffer;
#else
    if (::getcwd(buffer, sizeof(buffer)) == nullptr)
    {
        return nullptr;
    }
    return buffer;
#endif
}
