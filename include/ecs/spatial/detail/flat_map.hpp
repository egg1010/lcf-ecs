// flat_map.hpp - 开放寻址哈希表 key→uint32（线性探测 + 回移删除）
// spatial 内部映射专用；哨兵空键，负载因子 0.75；内部存储全用 dense
#pragma once
#include "config/ecs_config.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include "part/dense.hpp"
#include "part/fnv1a.hpp"

namespace ecs
{
namespace detail
{

// 键 traits：空哨兵 / 判空 / 哈希；真实键不得取哨兵值
template <typename Key>
struct flat_map_key;

// uint64 键（entity handle）：0 为空哨兵（handle 0 非法，正好）
template <>
struct flat_map_key<uint64_t>
{
	static uint64_t empty() noexcept { return 0u; }
	static bool is_empty(uint64_t k) noexcept { return k == 0u; }
	static size_t hash(uint64_t k) noexcept
	{
		uint64_t h = fnv1a_mix(FNV_OFFSET_BASIS_64, k);
		h ^= h >> 33;
		h *= 0xff51afd7ed558ccdULL;
		h ^= h >> 33;
		h *= 0xc4ceb9fe1a85ec53ULL;
		h ^= h >> 33;
		return static_cast<size_t>(h);
	}
};

// cell 坐标键：全 INT64_MIN 为空哨兵（真实坐标钳制到 [INT64_MIN+1, INT64_MAX]）
template <std::size_t Dim>
struct flat_map_key<std::array<int64_t, Dim>>
{
	using key_type = std::array<int64_t, Dim>;

	static key_type empty() noexcept
	{
		key_type k{};
		k.fill(INT64_MIN);
		return k;
	}
	static bool is_empty(const key_type& k) noexcept
	{
		for (std::size_t d = 0; d < Dim; ++d)
		{
			if (k[d] != INT64_MIN)
			{
				return false;
			}
		}
		return true;
	}
	static size_t hash(const key_type& k) noexcept
	{
		uint64_t h = FNV_OFFSET_BASIS_64;
		for (std::size_t d = 0; d < Dim; ++d)
		{
			h = fnv1a_mix(h, static_cast<uint64_t>(k[d]));
		}
		h ^= h >> 33;
		h *= 0xff51afd7ed558ccdULL;
		h ^= h >> 33;
		h *= 0xc4ceb9fe1a85ec53ULL;
		h ^= h >> 33;
		return static_cast<size_t>(h);
	}
};

template <typename Key>
class flat_map
{
public:
	using traits = flat_map_key<Key>;
	static constexpr uint32_t npos = UINT32_MAX;

	flat_map() noexcept = default;

	size_t size() const noexcept { return size_; }
	bool empty() const noexcept { return size_ == 0; }

	uint32_t find(const Key& k) const noexcept
	{
		if (size_ == 0)
		{
			return npos;
		}
		size_t slot = traits::hash(k) & mask_;
		while (!traits::is_empty(keys_[slot]))
		{
			if (keys_[slot] == k)
			{
				return values_[slot];
			}
			slot = (slot + 1) & mask_;
		}
		return npos;
	}

	// 已存在返回 false（不覆盖）
	bool insert(const Key& k, uint32_t v) noexcept
	{
		if ((size_ + 1) * 4 > capacity_ * 3)
		{
			rehash(capacity_ == 0 ? 64 : capacity_ * 2);
		}
		size_t slot = traits::hash(k) & mask_;
		while (!traits::is_empty(keys_[slot]))
		{
			if (keys_[slot] == k)
			{
				return false;
			}
			slot = (slot + 1) & mask_;
		}
		keys_[slot] = k;
		values_[slot] = v;
		++size_;
		return true;
	}

	// 回移删除：保持线性探测链连续
	bool erase(const Key& k) noexcept
	{
		if (size_ == 0)
		{
			return false;
		}
		size_t slot = traits::hash(k) & mask_;
		while (!traits::is_empty(keys_[slot]))
		{
			if (keys_[slot] == k)
			{
				break;
			}
			slot = (slot + 1) & mask_;
		}
		if (traits::is_empty(keys_[slot]))
		{
			return false;
		}
		keys_[slot] = traits::empty();
		--size_;
		size_t hole = slot;
		size_t j = slot;
		for (;;)
		{
			j = (j + 1) & mask_;
			if (traits::is_empty(keys_[j]))
			{
				break;
			}
			const size_t home = traits::hash(keys_[j]) & mask_;
			if (((hole - home) & mask_) < ((j - home) & mask_))
			{
				keys_[hole] = keys_[j];
				values_[hole] = values_[j];
				keys_[j] = traits::empty();
				hole = j;
			}
		}
		return true;
	}

	void reserve(size_t n) noexcept
	{
		size_t need = capacity_ == 0 ? 64 : capacity_;
		while (need * 3 < n * 4)
		{
			need *= 2;
		}
		if (need > capacity_)
		{
			rehash(need);
		}
	}

	void clear() noexcept
	{
		keys_.clear();
		values_.clear();
		size_ = 0;
		capacity_ = 0;
		mask_ = 0;
	}

private:
	void rehash(size_t new_cap) noexcept
	{
		dense<Key> new_keys(new_cap, traits::empty());
		dense<uint32_t> new_values(new_cap, 0u);
		const size_t new_mask = new_cap - 1;
		for (size_t i = 0; i < keys_.size(); ++i)
		{
			const Key& k = keys_[i];
			if (traits::is_empty(k))
			{
				continue;
			}
			size_t slot = traits::hash(k) & new_mask;
			while (!traits::is_empty(new_keys[slot]))
			{
				slot = (slot + 1) & new_mask;
			}
			new_keys[slot] = k;
			new_values[slot] = values_[i];
		}
		keys_ = std::move(new_keys);
		values_ = std::move(new_values);
		capacity_ = new_cap;
		mask_ = new_mask;
	}

	dense<Key> keys_{};
	dense<uint32_t> values_{};
	size_t size_{0};
	size_t capacity_{0};
	size_t mask_{0};
};

} // namespace detail
} // namespace ecs