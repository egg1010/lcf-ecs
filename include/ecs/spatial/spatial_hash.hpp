// spatial_hash.hpp - 均匀网格空间哈希（碰撞 broadphase），按 entity 键控，独立于 storage
// insert/update/remove O(1)；查询先 cell 粗筛再精确过滤；单线程组件
// cell 坐标为有符号整数并钳制，负/极大坐标安全；错误经 operating_message 上报
#pragma once
#include "config/ecs_config.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>
#include "part/dense.hpp"
#include "part/operating_message.hpp"
#include "ecs/entity/entity.hpp"
#include "ecs/spatial/detail/flat_map.hpp"

namespace ecs
{

template <typename Coord = float, std::size_t Dim = 2>
class spatial_hash
{
	static_assert(Dim >= 1 && Dim <= 4, "spatial_hash: Dim must be within [1,4]");
	static_assert(std::is_floating_point_v<Coord>, "spatial_hash: Coord must be floating point");

public:
	using position_type = std::array<Coord, Dim>;
	using cell_coord_type = std::array<int64_t, Dim>;
	static constexpr uint32_t npos = UINT32_MAX;

	spatial_hash() noexcept : spatial_hash(Coord(1), nullptr) {}

	// cell_size 非正/非有限：上报 invalid_argument 并兜底 1
	explicit spatial_hash(Coord cell_size, operating_message* om = nullptr) noexcept
		: external_om_(om)
	{
		if (!(cell_size > Coord(0)) || !std::isfinite(cell_size))
		{
			report_(om_err_invalid_argument);
			cell_size = Coord(1);
		}
		cell_size_ = cell_size;
		inv_cell_size_ = 1.0L / static_cast<long double>(cell_size);
	}

	spatial_hash(Coord cell_size, operating_message& om) noexcept
		: spatial_hash(cell_size, &om) {}

	// ---- 修改 ----

	bool insert(entity e, const position_type& p) noexcept
	{
		if (!e.is_valid())
		{
			report_(om_err_invalid_entity);
			return false;
		}
		if (!position_finite_(p))
		{
			report_(om_err_invalid_argument);
			return false;
		}
		if (entity_map_.find(e.handle()) != npos)
		{
			report_(om_err_already_exists);
			return false;
		}
		if (active_size_ >= static_cast<size_t>(npos))
		{
			report_(om_err_capacity_exceeded);
			return false;
		}
		const uint32_t ni = alloc_node_();
		if (ni == npos)
		{
			report_(om_err_capacity_exceeded);
			return false;
		}
		const uint32_t bi = ensure_bucket_(cell_of_(p));
		if (bi == npos)
		{
			nodes_[ni].next = free_node_head_;
			free_node_head_ = ni;
			report_(om_err_capacity_exceeded);
			return false;
		}
		node_& n = nodes_[ni];
		n.ent = e;
		n.pos = p;
		link_node_(ni, bi);
		entity_map_.insert(e.handle(), ni);
		++active_size_;
		return true;
	}

	bool update(entity e, const position_type& p) noexcept
	{
		if (!e.is_valid())
		{
			report_(om_err_invalid_entity);
			return false;
		}
		if (!position_finite_(p))
		{
			report_(om_err_invalid_argument);
			return false;
		}
		const uint32_t ni = entity_map_.find(e.handle());
		if (ni == npos)
		{
			report_(om_err_not_found);
			return false;
		}
		node_& n = nodes_[ni];
		const cell_coord_type c = cell_of_(p);
		if (buckets_[n.bucket].coord == c)
		{
			n.pos = p;
			return true;
		}
		// 先确保新桶再摘旧桶：容量失败时旧状态完整保留
		const uint32_t bi = ensure_bucket_(c);
		if (bi == npos)
		{
			report_(om_err_capacity_exceeded);
			return false;
		}
		unlink_node_(ni);
		n.pos = p;
		link_node_(ni, bi);
		return true;
	}

	bool remove(entity e) noexcept
	{
		if (!e.is_valid())
		{
			report_(om_err_invalid_entity);
			return false;
		}
		const uint32_t ni = entity_map_.find(e.handle());
		if (ni == npos)
		{
			report_(om_err_not_found);
			return false;
		}
		unlink_node_(ni);
		entity_map_.erase(e.handle());
		nodes_[ni].ent = entity{};
		nodes_[ni].next = free_node_head_;
		free_node_head_ = ni;
		--active_size_;
		return true;
	}

	void clear() noexcept
	{
		nodes_.clear();
		buckets_.clear();
		entity_map_.clear();
		cells_.clear();
		free_node_head_ = npos;
		free_bucket_head_ = npos;
		active_size_ = 0;
	}

	// 预留容量（节点与 entity 映射）
	void reserve(size_t n) noexcept
	{
		if (n == 0)
		{
			return;
		}
		if (n > static_cast<size_t>(npos))
		{
			n = static_cast<size_t>(npos);
		}
		nodes_.increase_capacity(n);
		entity_map_.reserve(n);
	}

	// ---- 查询（回调版）----

	// AABB 精确过滤（含边界）；min>max 静默返回 0
	template <typename Fn>
	size_t query_aabb(const position_type& min, const position_type& max, Fn&& fn) const noexcept
	{
		if (!position_finite_(min) || !position_finite_(max))
		{
			report_(om_err_invalid_argument);
			return 0;
		}
		for (std::size_t d = 0; d < Dim; ++d)
		{
			if (min[d] > max[d])
			{
				return 0;
			}
		}
		if (active_size_ == 0)
		{
			return 0;
		}
		const cell_coord_type lo = cell_of_(min);
		const cell_coord_type hi = cell_of_(max);
		size_t count = 0;
		for_each_in_cell_range_(lo, hi, [&](const node_& n)
		{
			for (std::size_t d = 0; d < Dim; ++d)
			{
				if (n.pos[d] < min[d] || n.pos[d] > max[d])
				{
					return;
				}
			}
			fn(n.ent);
			++count;
		});
		return count;
	}

	// 半径精确过滤：long double 距离平方 <= r^2；cell 覆盖外扩一格防浮点边界漏检
	template <typename Fn>
	size_t query_radius(const position_type& center, Coord r, Fn&& fn) const noexcept
	{
		if (!position_finite_(center) || !std::isfinite(r) || r < Coord(0))
		{
			report_(om_err_invalid_argument);
			return 0;
		}
		if (active_size_ == 0)
		{
			return 0;
		}
		cell_coord_type lo{};
		cell_coord_type hi{};
		const long double r_ld = static_cast<long double>(r);
		for (std::size_t d = 0; d < Dim; ++d)
		{
			const long double c = static_cast<long double>(center[d]);
			lo[d] = sat_dec_cell_(coord_to_cell_((c - r_ld) * inv_cell_size_));
			hi[d] = sat_inc_cell_(coord_to_cell_((c + r_ld) * inv_cell_size_));
		}
		const long double r2 = r_ld * r_ld;
		size_t count = 0;
		for_each_in_cell_range_(lo, hi, [&](const node_& n)
		{
			long double dist2 = 0.0L;
			for (std::size_t d = 0; d < Dim; ++d)
			{
				const long double diff =
					static_cast<long double>(n.pos[d]) - static_cast<long double>(center[d]);
				dist2 += diff * diff;
			}
			if (dist2 <= r2)
			{
				fn(n.ent);
				++count;
			}
		});
		return count;
	}

	// e 的半径邻居（排除自身）
	template <typename Fn>
	size_t for_each_neighbor(entity e, Coord r, Fn&& fn) const noexcept
	{
		if (!e.is_valid())
		{
			report_(om_err_invalid_entity);
			return 0;
		}
		if (!std::isfinite(r) || r < Coord(0))
		{
			report_(om_err_invalid_argument);
			return 0;
		}
		const uint32_t ni = entity_map_.find(e.handle());
		if (ni == npos)
		{
			report_(om_err_not_found);
			return 0;
		}
		const position_type center = nodes_[ni].pos;
		const size_t total = query_radius(center, r, [&](entity other)
		{
			if (other != e)
			{
				fn(other);
			}
		});
		return total - 1; // 自身距离 0 必被计入
	}

	// broadphase 候选对：同 cell 或相邻 cell（Chebyshev 距离 <= 1），每无序对恰一次
	template <typename Fn>
	size_t query_pairs(Fn&& fn) const noexcept
	{
		if (active_size_ < 2)
		{
			return 0;
		}
		size_t count = 0;
		for (size_t bi = 0; bi < buckets_.size(); ++bi)
		{
			const bucket_& bk = buckets_[bi];
			if (!bk.used)
			{
				continue;
			}
			for (uint32_t i = bk.head; i != npos; i = nodes_[i].next)
			{
				for (uint32_t j = nodes_[i].next; j != npos; j = nodes_[j].next)
				{
					fn(nodes_[i].ent, nodes_[j].ent);
					++count;
				}
			}
			for (const auto& off : forward_offsets_)
			{
				cell_coord_type nc{};
				bool in_range = true;
				for (std::size_t d = 0; d < Dim; ++d)
				{
					const int64_t v = bk.coord[d];
					if ((off[d] > 0 && v == INT64_MAX) ||
						(off[d] < 0 && v == INT64_MIN + 1))
					{
						in_range = false;
						break;
					}
					nc[d] = v + off[d];
				}
				if (!in_range)
				{
					continue;
				}
				const uint32_t bj = cells_.find(nc);
				if (bj == npos)
				{
					continue;
				}
				for (uint32_t i = bk.head; i != npos; i = nodes_[i].next)
				{
					for (uint32_t j = buckets_[bj].head; j != npos; j = nodes_[j].next)
					{
						fn(nodes_[i].ent, nodes_[j].ent);
						++count;
					}
				}
			}
		}
		return count;
	}

	// ---- 查询（std::vector 输出版，追加不清空）----

	size_t query_aabb(const position_type& min, const position_type& max,
					  std::vector<entity>& out) const noexcept
	{
		return query_aabb(min, max, [&out](entity e) { out.push_back(e); });
	}

	size_t query_radius(const position_type& center, Coord r,
						std::vector<entity>& out) const noexcept
	{
		return query_radius(center, r, [&out](entity e) { out.push_back(e); });
	}

	size_t query_pairs(std::vector<std::pair<entity, entity>>& out) const noexcept
	{
		return query_pairs([&out](entity a, entity b) { out.emplace_back(a, b); });
	}

	// ---- 观察 ----

	size_t size() const noexcept { return active_size_; }
	bool empty() const noexcept { return active_size_ == 0; }
	size_t cell_count() const noexcept { return cells_.size(); }
	Coord cell_size() const noexcept { return cell_size_; }

	bool contains(entity e) const noexcept
	{
		return e.is_valid() && entity_map_.find(e.handle()) != npos;
	}

	const position_type* position_of(entity e) const noexcept
	{
		if (!e.is_valid())
		{
			return nullptr;
		}
		const uint32_t ni = entity_map_.find(e.handle());
		return ni == npos ? nullptr : &nodes_[ni].pos;
	}

	operating_message& message() noexcept { return om_(); }
	const operating_message& message() const noexcept { return om_(); }

private:
	struct node_
	{
		entity ent{};
		position_type pos{};
		uint32_t bucket{npos};
		uint32_t next{npos};
		uint32_t prev{npos};
	};

	struct bucket_
	{
		cell_coord_type coord{};
		uint32_t head{npos};
		uint32_t count{0};
		uint32_t next_free{npos};
		bool used{false};
	};

	// ---- 坐标换算 ----

	// 钳制到 [INT64_MIN+1, INT64_MAX]（INT64_MIN 保留为哈希空哨兵），无溢出 UB
	static int64_t coord_to_cell_(long double q) noexcept
	{
		if (std::isnan(q))
		{
			return 0;
		}
		if (q >= 9223372036854775808.0L) // 2^63
		{
			return INT64_MAX;
		}
		if (q < -9223372036854775807.0L) // -(2^63-1)
		{
			return INT64_MIN + 1;
		}
		return static_cast<int64_t>(std::floor(q));
	}

	cell_coord_type cell_of_(const position_type& p) const noexcept
	{
		cell_coord_type c{};
		for (std::size_t d = 0; d < Dim; ++d)
		{
			c[d] = coord_to_cell_(static_cast<long double>(p[d]) * inv_cell_size_);
		}
		return c;
	}

	static int64_t sat_inc_cell_(int64_t v) noexcept
	{
		return v == INT64_MAX ? v : v + 1;
	}
	static int64_t sat_dec_cell_(int64_t v) noexcept
	{
		return v == INT64_MIN + 1 ? v : v - 1;
	}

	static bool position_finite_(const position_type& p) noexcept
	{
		for (std::size_t d = 0; d < Dim; ++d)
		{
			if (!std::isfinite(p[d]))
			{
				return false;
			}
		}
		return true;
	}

	// ---- 节点 / 桶管理 ----

	uint32_t alloc_node_() noexcept
	{
		if (free_node_head_ != npos)
		{
			const uint32_t ni = free_node_head_;
			free_node_head_ = nodes_[ni].next;
			return ni;
		}
		if (nodes_.size() >= static_cast<size_t>(npos))
		{
			return npos;
		}
		const uint32_t ni = static_cast<uint32_t>(nodes_.size());
		nodes_.emplace_back(node_{});
		return ni;
	}

	uint32_t ensure_bucket_(const cell_coord_type& c) noexcept
	{
		const uint32_t existing = cells_.find(c);
		if (existing != npos)
		{
			return existing;
		}
		uint32_t bi;
		if (free_bucket_head_ != npos)
		{
			bi = free_bucket_head_;
			free_bucket_head_ = buckets_[bi].next_free;
		}
		else
		{
			if (buckets_.size() >= static_cast<size_t>(npos))
			{
				return npos;
			}
			bi = static_cast<uint32_t>(buckets_.size());
			buckets_.emplace_back(bucket_{});
		}
		bucket_& bk = buckets_[bi];
		bk.coord = c;
		bk.head = npos;
		bk.count = 0;
		bk.used = true;
		cells_.insert(c, bi);
		return bi;
	}

	void link_node_(uint32_t ni, uint32_t bi) noexcept
	{
		node_& n = nodes_[ni];
		bucket_& bk = buckets_[bi];
		n.bucket = bi;
		n.prev = npos;
		n.next = bk.head;
		if (bk.head != npos)
		{
			nodes_[bk.head].prev = ni;
		}
		bk.head = ni;
		++bk.count;
	}

	void unlink_node_(uint32_t ni) noexcept
	{
		node_& n = nodes_[ni];
		bucket_& bk = buckets_[n.bucket];
		if (n.prev != npos)
		{
			nodes_[n.prev].next = n.next;
		}
		else
		{
			bk.head = n.next;
		}
		if (n.next != npos)
		{
			nodes_[n.next].prev = n.prev;
		}
		--bk.count;
		if (bk.count == 0)
		{
			cells_.erase(bk.coord);
			bk.used = false;
			bk.next_free = free_bucket_head_;
			free_bucket_head_ = n.bucket;
		}
	}

	// ---- 范围遍历：小范围逐 cell 查表，大范围扫桶（防极大坐标范围遍历爆炸）----

	template <typename Fn>
	void for_each_in_cell_range_(const cell_coord_type& lo, const cell_coord_type& hi,
								 Fn&& fn) const noexcept
	{
		uint64_t volume = 1;
		bool huge = false;
		for (std::size_t d = 0; d < Dim; ++d)
		{
			const uint64_t span =
				static_cast<uint64_t>(hi[d]) - static_cast<uint64_t>(lo[d]) + 1u;
			if (volume > UINT64_MAX / span)
			{
				huge = true;
				break;
			}
			volume *= span;
		}
		if (!huge && volume <= static_cast<uint64_t>(cells_.size()) * 2u + 16u)
		{
			cell_coord_type cur = lo;
			for (;;)
			{
				const uint32_t bi = cells_.find(cur);
				if (bi != npos)
				{
					for (uint32_t ni = buckets_[bi].head; ni != npos; ni = nodes_[ni].next)
					{
						fn(nodes_[ni]);
					}
				}
				std::size_t d = 0;
				for (; d < Dim; ++d)
				{
					if (cur[d] < hi[d])
					{
						++cur[d];
						break;
					}
					cur[d] = lo[d];
				}
				if (d == Dim)
				{
					break;
				}
			}
		}
		else
		{
			for (size_t bi = 0; bi < buckets_.size(); ++bi)
			{
				const bucket_& bk = buckets_[bi];
				if (!bk.used)
				{
					continue;
				}
				bool inside = true;
				for (std::size_t d = 0; d < Dim; ++d)
				{
					if (bk.coord[d] < lo[d] || bk.coord[d] > hi[d])
					{
						inside = false;
						break;
					}
				}
				if (!inside)
				{
					continue;
				}
				for (uint32_t ni = bk.head; ni != npos; ni = nodes_[ni].next)
				{
					fn(nodes_[ni]);
				}
			}
		}
	}

	// ---- 前向邻 cell 偏移：[-1,1]^Dim 中字典序正的一半，编译期生成 ----

	static constexpr size_t pow3_(size_t n) noexcept
	{
		size_t r = 1;
		for (size_t i = 0; i < n; ++i)
		{
			r *= 3;
		}
		return r;
	}
	static constexpr size_t forward_offset_count_ = (pow3_(Dim) - 1) / 2;

	static constexpr auto make_forward_offsets_() noexcept
	{
		std::array<std::array<int8_t, Dim>, forward_offset_count_> out{};
		size_t n = 0;
		for (size_t t = 0; t < pow3_(Dim); ++t)
		{
			std::array<int8_t, Dim> off{};
			size_t x = t;
			bool positive = false;
			bool decided = false;
			for (std::size_t d = 0; d < Dim; ++d)
			{
				const int digit = static_cast<int>(x % 3) - 1;
				x /= 3;
				off[d] = static_cast<int8_t>(digit);
				if (!decided && digit != 0)
				{
					decided = true;
					positive = digit > 0;
				}
			}
			if (positive)
			{
				out[n] = off;
				++n;
			}
		}
		return out;
	}
	static constexpr std::array<std::array<int8_t, Dim>, forward_offset_count_>
		forward_offsets_ = make_forward_offsets_();

	// ---- 错误上报 ----

	operating_message& om_() const noexcept
	{
		return external_om_ != nullptr ? *external_om_ : fallback_om_;
	}
	void report_(const msg::code_tag& tag) const noexcept
	{
		om_().write_failure(tag.code, msg_level::warn, msg::here());
	}

	Coord cell_size_{1};
	long double inv_cell_size_{1.0L};
	dense<node_> nodes_{};
	dense<bucket_> buckets_{};
	detail::flat_map<uint64_t> entity_map_{};      // handle → 节点下标
	detail::flat_map<cell_coord_type> cells_{};    // cell 坐标 → 桶下标
	uint32_t free_node_head_{npos};
	uint32_t free_bucket_head_{npos};
	size_t active_size_{0};
	mutable operating_message fallback_om_{};
	operating_message* external_om_{nullptr};
};

} // namespace ecs