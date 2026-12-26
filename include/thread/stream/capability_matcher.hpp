#pragma once
// 能力匹配器：计算任务执行时的有效能力位掩码与位检查。

#include "../base/thread_types.hpp"

namespace thread
{
namespace detail
{
class capability_matcher
{
public:
    [[nodiscard]] static tag_capability merge(tag_capability a, tag_capability b) noexcept
    {
        return static_cast<tag_capability>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
    }

    [[nodiscard]] static tag_capability merge3(tag_capability a, tag_capability b, tag_capability c) noexcept
    {
        return merge(merge(a, b), c);
    }

    [[nodiscard]] static tag_capability merge4(tag_capability a, tag_capability b, tag_capability c, tag_capability d) noexcept
    {
        return merge(merge3(a, b, c), d);
    }

    [[nodiscard]] static bool has_all(tag_capability mask, tag_capability req) noexcept
    {
        return (static_cast<std::uint32_t>(mask) & static_cast<std::uint32_t>(req)) == static_cast<std::uint32_t>(req);
    }

    [[nodiscard]] static bool has(tag_capability caps, tag_capability bit) noexcept
    {
        return (static_cast<std::uint32_t>(caps) & static_cast<std::uint32_t>(bit)) != 0u;
    }
};
} // namespace detail
} // namespace thread
