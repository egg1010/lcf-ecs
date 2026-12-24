#pragma once
#include "config/ecs_config.hpp"
#include <cstdint>
#include <functional>

namespace ecs
{

// entity: 生成式索引, 两个成员 index_ (槽位) + version_ (代际)
// 直接成员存储, 无 union 双关; handle() 按需打包成 64 位键 (index 低 32 | version 高 32)
struct entity
{
    uint32_t index_;
    uint32_t version_;

    constexpr entity() noexcept : index_(0), version_(0) {}
    constexpr entity(uint32_t idx, uint32_t v) noexcept : index_(idx), version_(v) {}

    constexpr uint32_t index() const noexcept { return index_; }
    constexpr uint32_t version() const noexcept { return version_; }
    constexpr uint64_t handle() const noexcept
    {
        return static_cast<uint64_t>(index_) | (static_cast<uint64_t>(version_) << 32);
    }

    constexpr bool operator==(const entity& other) const noexcept { return index_ == other.index_ && version_ == other.version_; }
    constexpr bool operator!=(const entity& other) const noexcept { return !(*this == other); }
    constexpr bool is_valid() const noexcept { return index_ != 0 || version_ != 0; }
};

static_assert(sizeof(entity) == 8, "entity must be 8 bytes");

} // namespace ecs

namespace std
{
    template<> struct hash<ecs::entity>
    {
        size_t operator()(const ecs::entity& e) const
        {
            return hash<uint64_t>()(e.handle());
        }
    };
}
