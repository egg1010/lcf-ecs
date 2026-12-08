#pragma once
// resource_cache - 句柄式通用资源缓存 (代际槽位复用, 独立于 ECS)
// 存储 class_pool<T> + dense 代际表 + dense 空闲链; acquire/release/get 均 O(1)
// 无异常: 失败经 operating_message 上报 (可注入外部对象), 返回无效句柄/nullptr/false
#include <cstddef>
#include <cstdint>
#include <utility>

#include "../class_pool.hpp"
#include "../dense.hpp"
#include "../operating_message.hpp"
#include "resource_handle.hpp"

template <typename T>
class resource_cache
{
public:
	using value_type = T;
	using handle_type = resource_handle;

	resource_cache() noexcept = default;

	// 注入外部错误上报对象; 不注入则写入内部对象, 经 message() 读取
	explicit resource_cache(operating_message& message) noexcept
		: external_message_(&message) {}

	// 预留槽位容量 (不改变存活数)
	void reserve(size_t slot_count) noexcept
	{
		storage_.increase_capacity(slot_count);
		generations_.increase_capacity(slot_count);
		free_next_.increase_capacity(slot_count);
	}

	// 槽位总数上限 (含空闲槽); 达到上限且无空闲槽时 acquire 失败
	// 上限只限制新槽开辟, 不影响已有句柄
	void set_slot_limit(size_t limit) noexcept
	{
		slot_limit_ = limit > static_cast<size_t>(resource_handle::invalid_index)
			? static_cast<size_t>(resource_handle::invalid_index) : limit;
	}

	[[nodiscard]] size_t slot_limit() const noexcept { return slot_limit_; }

	// 在空闲槽或新槽构造 T, 返回代际句柄; 失败返回 invalid_resource_handle
	template <typename... Args>
	[[nodiscard]] resource_handle acquire(Args&&... args) noexcept
	{
		uint32_t index = 0;
		if (free_head_ != resource_handle::invalid_index)
		{
			index = free_head_;
			free_head_ = free_next_[index];
		}
		else
		{
			if (slots_used_ >= slot_limit_) [[unlikely]]
			{
				report_(om_err_capacity_exceeded);
				return invalid_resource_handle;
			}
			index = static_cast<uint32_t>(slots_used_);
			generations_.emplace_back(1u);
			free_next_.emplace_back(resource_handle::invalid_index);
			++slots_used_;
		}
		storage_.emplace_at(index, std::forward<Args>(args)...);
		++live_count_;
		return resource_handle{index, generations_[index]};
	}

	// 校验索引界 + 代际匹配 + 槽已构造; 任一不满足返回 nullptr 并上报
	[[nodiscard]] T* get(resource_handle handle) noexcept
	{
		if (!check_(handle)) [[unlikely]] { return nullptr; }
		return storage_.get(handle.index);
	}

	[[nodiscard]] const T* get(resource_handle handle) const noexcept
	{
		if (!check_(handle)) [[unlikely]] { return nullptr; }
		return storage_.get(handle.index);
	}

	// 存活判定 (代际校验), 查询接口不上报错误
	[[nodiscard]] bool contains(resource_handle handle) const noexcept
	{
		return handle.index != resource_handle::invalid_index
			&& handle.index < slots_used_
			&& generations_[handle.index] == handle.generation
			&& storage_.is_constructed_at(handle.index);
	}

	// 析构资源并回收槽位, 代际 +1 使旧句柄立即失效; 无效/陈旧/重复释放返回 false
	[[nodiscard]] bool release(resource_handle handle) noexcept
	{
		if (!check_(handle)) [[unlikely]] { return false; }
		const uint32_t index = handle.index;
		storage_.sparse_erase_at(index);
		bump_generation_(index);
		free_next_[index] = free_head_;
		free_head_ = index;
		--live_count_;
		return true;
	}

	// 清空存活资源; 保留槽位容量与代际历史, 旧句柄全部失效
	void clear() noexcept
	{
		for (size_t i = 0; i < slots_used_; ++i)
		{
			if (storage_.is_constructed_at(i))
			{
				bump_generation_(i);
			}
		}
		storage_.clear();
		for (size_t i = 0; i < slots_used_; ++i)
		{
			free_next_[i] = (i + 1 < slots_used_)
				? static_cast<uint32_t>(i + 1) : resource_handle::invalid_index;
		}
		free_head_ = slots_used_ > 0 ? 0u : resource_handle::invalid_index;
		live_count_ = 0;
	}

	[[nodiscard]] size_t size() const noexcept { return live_count_; }
	[[nodiscard]] bool empty() const noexcept { return live_count_ == 0; }
	[[nodiscard]] size_t capacity() const noexcept { return storage_.capacity(); }
	// 已开辟槽位高水位 (含空闲槽)
	[[nodiscard]] size_t slot_count() const noexcept { return slots_used_; }

	template <typename Fn>
	void for_each(Fn&& f) noexcept { storage_.for_each(std::forward<Fn>(f)); }
	template <typename Fn>
	void for_each(Fn&& f) const noexcept { storage_.for_each(std::forward<Fn>(f)); }

	// 带句柄遍历: f(resource_handle, T&); 按真实槽位索引 (跳过空洞)
	template <typename Fn>
	void for_each_with_handle(Fn&& f) noexcept
	{
		for (size_t i = 0; i < slots_used_; ++i)
		{
			if (storage_.is_constructed_at(i))
			{
				f(resource_handle{static_cast<uint32_t>(i), generations_[i]}, *storage_.get(i));
			}
		}
	}
	template <typename Fn>
	void for_each_with_handle(Fn&& f) const noexcept
	{
		for (size_t i = 0; i < slots_used_; ++i)
		{
			if (storage_.is_constructed_at(i))
			{
				f(resource_handle{static_cast<uint32_t>(i), generations_[i]}, *storage_.get(i));
			}
		}
	}

	// 当前错误上报对象 (注入的外部对象或内部对象)
	[[nodiscard]] operating_message& message() noexcept
	{
		return external_message_ != nullptr ? *external_message_ : internal_message_;
	}
	[[nodiscard]] const operating_message& message() const noexcept
	{
		return external_message_ != nullptr ? *external_message_ : internal_message_;
	}

private:
	// 句柄三重校验并上报具体错误码; 成功路径零写入
	[[nodiscard]] bool check_(resource_handle handle) const noexcept
	{
		if (handle.index == resource_handle::invalid_index) [[unlikely]]
		{
			report_(om_err_invalid_argument);
			return false;
		}
		if (handle.index >= slots_used_) [[unlikely]]
		{
			report_(om_err_out_of_range);
			return false;
		}
		if (generations_[handle.index] != handle.generation) [[unlikely]]
		{
			report_(om_err_version_mismatch);
			return false;
		}
		if (!storage_.is_constructed_at(handle.index)) [[unlikely]]
		{
			report_(om_err_not_found);
			return false;
		}
		return true;
	}

	// 代际递增; 回绕跳过 0 (0 不作为有效代际发放)
	void bump_generation_(size_t index) noexcept
	{
		uint32_t next = generations_[index] + 1u;
		if (next == 0u) [[unlikely]] { next = 1u; }
		generations_[index] = next;
	}

	void report_(msg::code_tag code) const noexcept
	{
		operating_message& target = external_message_ != nullptr
			? *external_message_ : internal_message_;
		target.write_failure(code.code, msg_level::error);
	}

	class_pool<T> storage_;
	dense<uint32_t> generations_;   // 每槽代际, size == slots_used_
	dense<uint32_t> free_next_;     // 空闲链 next 指针, 仅空闲槽有效
	uint32_t free_head_{resource_handle::invalid_index};
	size_t slots_used_{0};
	size_t live_count_{0};
	size_t slot_limit_{static_cast<size_t>(resource_handle::invalid_index)};
	mutable operating_message internal_message_{};
	operating_message* external_message_{nullptr};
};
