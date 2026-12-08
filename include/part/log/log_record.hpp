#pragma once
// log_record: 日志记录 POD + 级别 + 后端 sink (纯记录/诊断, 非异常处理)
// 定长消息缓冲避免每记录堆分配; 截断不切分 UTF-8 序列

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <source_location>
#include <type_traits>

// 含结尾 NUL 的消息容量
inline constexpr size_t log_message_capacity = 256;

enum class log_level : uint8_t
{
	trace = 0,
	debug = 1,
	info  = 2,
	warn  = 3,
	error = 4,
	fatal = 5,
	off   = 6
};

[[nodiscard]] inline const char* log_level_name(log_level lv) noexcept
{
	switch (lv)
	{
		case log_level::trace: return "trace";
		case log_level::debug: return "debug";
		case log_level::info:  return "info";
		case log_level::warn:  return "warn";
		case log_level::error: return "error";
		case log_level::fatal: return "fatal";
		default:               return "off";
	}
}

// 可平凡复制: 直接进 ring_buffer 槽位赋值
struct log_record
{
	uint64_t timestamp_ns;
	std::source_location site;
	uint32_t code;              // 可选 operating_message 错误码, 0=无
	uint16_t message_length;    // 不含 NUL
	log_level level;
	char message[log_message_capacity];
};

static_assert(std::is_trivially_copyable_v<log_record>,
			  "log_record must stay trivially copyable");

// 后端回调: 仿 oom_hook 的函数指针 + ctx; ctx 语义由 sink 自定
using log_sink = void (*)(const log_record& rec, void* ctx) noexcept;

// 默认后端: C stdio 直写 (ctx 为 std::FILE*, 空则 stderr), 不封装 OS 接口
inline void default_log_sink(const log_record& rec, void* ctx) noexcept
{
	std::FILE* out = ctx ? static_cast<std::FILE*>(ctx) : stderr;
	if (rec.code != 0u)
	{
		std::fprintf(out, "[%-5s] %llu ns code=%u %.*s (%s:%u)\n",
					 log_level_name(rec.level),
					 static_cast<unsigned long long>(rec.timestamp_ns),
					 static_cast<unsigned>(rec.code),
					 static_cast<int>(rec.message_length), rec.message,
					 rec.site.file_name(),
					 static_cast<unsigned>(rec.site.line()));
	}
	else
	{
		std::fprintf(out, "[%-5s] %llu ns %.*s (%s:%u)\n",
					 log_level_name(rec.level),
					 static_cast<unsigned long long>(rec.timestamp_ns),
					 static_cast<int>(rec.message_length), rec.message,
					 rec.site.file_name(),
					 static_cast<unsigned>(rec.site.line()));
	}
}

// 截断到 cap 字节且不切分 UTF-8 多字节序列: 切口落在续字节(10xxxxxx)时
// 回退到该字符首字节之前 (合法序列至多 3 个续字节, 回退上限 3)
[[nodiscard]] inline size_t log_utf8_cut(std::string_view text, size_t cap) noexcept
{
	if (text.size() <= cap)
	{
		return text.size();
	}
	size_t n = cap;
	for (int i = 0; i < 3 && n > 0; ++i)
	{
		if ((static_cast<unsigned char>(text[n]) & 0xC0u) != 0x80u)
		{
			break;
		}
		--n;
	}
	return n;
}
