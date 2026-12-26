#pragma once
// logger: 单线程缓冲日志 (part 条1: 模块本身单线程)
// "异步"=缓冲解耦: record 入 ring_buffer, flush 排空到 sink;
// 真异步由 thread 模块 worker 周期调 flush, 本组件不内置后台线程。
// 禁异常: 缓冲满丢弃/覆盖并经 operating_message 上报, 绝不抛/绝不崩。

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <source_location>
#include "../ring_buffer.hpp"
#include "../operating_message.hpp"
#include "../force_inline.hpp"
#include "../time/timer.hpp"
#include "log_record.hpp"

// 缓冲满策略: 丢新记录(默认) 或 覆盖最旧
enum class log_overflow_policy : uint8_t
{
	drop_new         = 0,
	overwrite_oldest = 1
};

template <size_t Capacity = 1024>
class logger
{
	ring_buffer<log_record, Capacity> buffer_;
	operating_message internal_om_{};
	operating_message* om_;
	log_level level_{log_level::info};
	log_overflow_policy policy_{log_overflow_policy::drop_new};
	log_sink sink_{&default_log_sink};
	void* sink_ctx_{nullptr};
	uint64_t dropped_{0};

public:
	// 默认构造: OOM 经统一漏斗上报 out_of_memory 并通知钩子, 不终止, 内部缓冲保持空
	logger() noexcept
		: buffer_()
		, om_(&internal_om_)
	{}

	// 可恢复构造: OOM 经 om 上报 out_of_memory, 缓冲保持空, 对象安全可用
	explicit logger(operating_message& error,
					std::source_location site = std::source_location::current()) noexcept
		: buffer_(error, site)
		, om_(&error)
	{}

	// sink ctx 可能指向外部对象, 移动语义易悬空, 一律禁止
	logger(const logger&) = delete;
	logger& operator=(const logger&) = delete;
	logger(logger&&) = delete;
	logger& operator=(logger&&) = delete;

	// 兜底: 析构前排空残留记录
	~logger() noexcept
	{
		(void)flush();
	}

	[[nodiscard]] static constexpr size_t capacity() noexcept
	{
		return ring_buffer<log_record, Capacity>::capacity();
	}

	void set_level(log_level lv) noexcept { level_ = lv; }
	[[nodiscard]] log_level level() const noexcept { return level_; }

	// fn 为空恢复默认 sink (stderr)
	void set_sink(log_sink fn, void* ctx = nullptr) noexcept
	{
		sink_ = fn ? fn : &default_log_sink;
		sink_ctx_ = fn ? ctx : nullptr;
	}

	void set_overflow_policy(log_overflow_policy p) noexcept { policy_ = p; }
	[[nodiscard]] log_overflow_policy overflow_policy() const noexcept { return policy_; }

	// 错误通道: 首个失败粘滞, 用户可 reset 后继续
	[[nodiscard]] operating_message& status() noexcept { return *om_; }

	[[nodiscard]] uint64_t dropped_count() const noexcept
	{
		return dropped_ + buffer_.dropped_count();
	}
	[[nodiscard]] size_t pending_count() const noexcept { return buffer_.size(); }

	// 丢弃待排空记录 (不计入 dropped_count)
	void clear() noexcept { buffer_.clear(); }

	[[nodiscard]] bool record(log_level lv, std::string_view text,
							  uint32_t code = 0,
							  std::source_location site = std::source_location::current()) noexcept
	{
		if (static_cast<uint8_t>(lv) < static_cast<uint8_t>(level_) || lv == log_level::off)
		{
			return false;
		}
		log_record rec;
		rec.timestamp_ns = monotonic_now_ns();
		rec.site = site;
		rec.code = code;
		rec.level = lv;
		const size_t n = log_utf8_cut(text, log_message_capacity - 1);
		if (n > 0)
		{
			std::memcpy(rec.message, text.data(), n);
		}
		rec.message[n] = '\0';
		rec.message_length = static_cast<uint16_t>(n);

		if (buffer_.try_push(rec))
		{
			return true;
		}
		// 满且允许覆盖: 淘汰最旧 (淘汰数由 ring_buffer 统计)
		if (policy_ == log_overflow_policy::overwrite_oldest && buffer_.size() == capacity())
		{
			(void)buffer_.push_overwrite(rec);
			return true;
		}
		++dropped_;
		// 空缓冲拒绝=构造期 OOM; 否则=容量满
		om_->write_failure(buffer_.size() == capacity()
							   ? om_err_capacity_exceeded.code
							   : om_err_out_of_memory.code,
						   msg_level::warn, site);
		return false;
	}

	// 裸指针重载: nullptr 记为空消息, 不崩
	[[nodiscard]] bool record(log_level lv, const char* text,
							  uint32_t code = 0,
							  std::source_location site = std::source_location::current()) noexcept
	{
		return record(lv, text ? std::string_view(text) : std::string_view(), code, site);
	}

	bool trace(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::trace, text, 0, site);
	}
	bool debug(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::debug, text, 0, site);
	}
	bool info(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::info, text, 0, site);
	}
	bool warn(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::warn, text, 0, site);
	}
	bool error(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::error, text, 0, site);
	}
	bool fatal(const char* text, std::source_location site = std::source_location::current()) noexcept
	{
		return record(log_level::fatal, text, 0, site);
	}

	// 排空到 sink, 返回排出条数; sink 内不得回写本 logger (会本轮继续排空)
	size_t flush() noexcept
	{
		const log_sink fn = sink_;
		void* const ctx = sink_ctx_;
		return buffer_.drain([fn, ctx](log_record& rec) noexcept { fn(rec, ctx); });
	}

	// 限量排空: 供 thread worker 分片消费
	size_t flush(size_t max_records) noexcept
	{
		const log_sink fn = sink_;
		void* const ctx = sink_ctx_;
		return buffer_.drain_with_budget(max_records,
										 [fn, ctx](log_record& rec) noexcept { fn(rec, ctx); });
	}
};
