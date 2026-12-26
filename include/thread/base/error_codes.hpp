#pragma once
// thread 模块错误码定义：默认给出兜底结果的同时通过 operating_message 准确上报错误原因。

#include "../../part/operating_message.hpp"

namespace thread
{
[[nodiscard]] inline operating_message make_om(std::uint32_t code, msg_level level = msg_level::error) noexcept
{
    operating_message message;
    message.write_failure(code, level);
    return message;
}


inline constexpr msg::code_tag om_err_busy = msg::code_tag{om_error_code("thread_busy")};

using ::om_err_not_found;
using ::om_err_already_exists;
using ::om_err_invalid_argument;
using ::om_err_out_of_range;
using ::om_err_capacity_exceeded;
using ::om_err_out_of_memory;
using ::om_err_unsupported_operation;
using ::om_err_shutting_down;
using ::om_err_timeout;
using ::om_err_cancelled;

[[nodiscard]] inline operating_message ok_message() noexcept
{
    return operating_message{};
}

[[nodiscard]] inline operating_message err_message(msg::code_tag code) noexcept
{
    return make_om(code.code, msg_level::error);
}
} // namespace thread
