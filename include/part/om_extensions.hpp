#pragma once

// om_extensions.hpp - 首错工具 / 用户自持的诊断辅助
// 错误码目录 (om_error_catalog) 与名称/中文查询 (om_error_name/om_error_desc) 位于 operating_message.hpp

#include <cstddef>
#include <cstdint>
#include <utility>
#include "operating_message.hpp"
#include "ring_buffer.hpp"

// === 首错工具 (仅失败路径调用) ===

[[nodiscard]] inline bool om_write_first_failure(
    operating_message* dst,
    bool failed,
    msg_level level,
    msg::code_tag code,
    std::source_location site) noexcept
{
    if (!failed || dst == nullptr || !static_cast<bool>(*dst))
    {
        return false;
    }
    dst->write_failure(code.code, level, site);
    return true;
}

[[nodiscard]] inline bool om_merge_first_failure(
    operating_message& dst,
    const operating_message& src) noexcept
{
    if (static_cast<bool>(dst) && !static_cast<bool>(src))
    {
        dst = src;
        return true;
    }
    return false;
}

// === 用户自持的环形历史 ===

struct om_record
{
    msg_level level;
    uint32_t code;
};

using om_history = ring_buffer<om_record, 1024>;

inline void om_history_push(om_history& hist, const operating_message& om,
                            msg_level lv = msg_level::info) noexcept
{
    om_record* rec = hist.emplace_overwrite();
    rec->level = lv;
    rec->code = om.code();
}

template<typename Func>
size_t om_history_visit(const om_history& hist, Func&& handler) noexcept
{
    return hist.visit([&](const om_record& rec) {
        handler(rec.level, rec.code);
    });
}

template<typename Func>
size_t om_history_flush(om_history& hist, Func&& handler) noexcept
{
    size_t total = 0;
    om_record* run = nullptr;
    size_t len = 0;
    while (hist.front_run(run, len) > 0)
    {
        for (size_t i = 0; i < len; ++i)
        {
            handler(run[i].level, run[i].code);
        }
        total += hist.pop_run(len);
    }
    return total;
}

[[nodiscard]] inline uint64_t om_history_dropped(const om_history& hist) noexcept
{
    return hist.dropped_count();
}

// === 用户自持的消息记录器 ===

using om_sink_fn = void (*)(msg_level, uint32_t);

class om_logger
{
    operating_message om_;
    om_history* sink_;
    om_sink_fn callback_;

    void publish_(msg_level lv) noexcept
    {
        if (callback_)
        {
            callback_(lv, om_.code());
        }
        if (sink_)
        {
            om_history_push(*sink_, om_, lv);
        }
    }

public:
    om_logger(om_history* sink = nullptr, om_sink_fn cb = nullptr) noexcept
        : sink_(sink), callback_(cb) {}

    operating_message& inner() noexcept { return om_; }

    template<typename... Args>
    void write(msg_level lv, bool sw, Args&&... args) noexcept
    {
        om_.write(sw, msg::level_tag{lv}, std::forward<Args>(args)...);
        publish_(lv);
    }

    [[nodiscard]] operator bool() const noexcept { return static_cast<bool>(om_); }
    [[nodiscard]] uint32_t code() const noexcept { return om_.code(); }
    [[nodiscard]] operating_message take() noexcept { return om_; }
};
