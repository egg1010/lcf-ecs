#pragma once
// resource_handle - 代际资源句柄 (平凡聚合, 8 字节)
// index 定位槽位, generation 区分槽位的历次占用; 无效句柄 index == invalid_index
#include <cstdint>
#include <type_traits>

struct resource_handle
{
	static constexpr uint32_t invalid_index = UINT32_MAX;

	uint32_t index;
	uint32_t generation;

	// 仅检查哨兵索引; 句柄是否仍指向存活资源由 resource_cache::contains 判定
	[[nodiscard]] constexpr bool valid() const noexcept { return index != invalid_index; }

	friend constexpr bool operator==(resource_handle a, resource_handle b) noexcept
	{
		return a.index == b.index && a.generation == b.generation;
	}
	friend constexpr bool operator!=(resource_handle a, resource_handle b) noexcept
	{
		return !(a == b);
	}
};

inline constexpr resource_handle invalid_resource_handle{resource_handle::invalid_index, 0u};

static_assert(std::is_trivially_copyable_v<resource_handle>);
static_assert(std::is_aggregate_v<resource_handle>);
static_assert(sizeof(resource_handle) == 8);
