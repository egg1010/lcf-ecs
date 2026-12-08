#pragma once
#include <cstdint>
#include <functional>

namespace ecs
{

// entity: 64 位句柄, 低 32 位 index, 高 32 位 version
// 单一 handle_ 存储 + 移位/掩码访问: 端序无关, constexpr 安全, 无 union 双关 UB
struct entity
{
    uint64_t handle_;

    constexpr entity() noexcept : handle_(0) {}
    constexpr entity(uint32_t idx, uint32_t v) noexcept
        : handle_(static_cast<uint64_t>(idx) | (static_cast<uint64_t>(v) << 32)) {}

    constexpr uint32_t index() const noexcept { return static_cast<uint32_t>(handle_); }
    constexpr uint32_t version() const noexcept { return static_cast<uint32_t>(handle_ >> 32); }

    constexpr bool operator==(const entity& other) const noexcept { return handle_ == other.handle_; }
    constexpr bool operator!=(const entity& other) const noexcept { return handle_ != other.handle_; }
    constexpr bool is_valid() const noexcept { return handle_ != 0; }
};

static_assert(sizeof(entity) == 8, "entity must be 8 bytes");

} // namespace ecs

namespace std
{
    template<> struct hash<ecs::entity>
    {
        size_t operator()(const ecs::entity& e) const
        {
            return hash<uint64_t>()(e.handle_);
        }
    };
}
