#pragma once
// 公开轻量线程句柄：非拥有型视图，内部指向 manager 的 stream_registry 工作记录。

#include "thread_types.hpp"

#include <cstdint>
#include <string_view>

namespace thread
{
namespace detail
{
struct core;
} // namespace detail

class basic_thread
{
public:
    basic_thread() noexcept = default;

    [[nodiscard]] bool valid() const noexcept { return owner_ != nullptr && generation_ != 0; }
    [[nodiscard]] thread_identity identity() const noexcept;
    [[nodiscard]] std::string_view name() const noexcept;
    operating_message request_stop() noexcept;
    operating_message join() noexcept;

    [[nodiscard]] std::uint32_t index_in_registry() const noexcept { return index_; }
    [[nodiscard]] std::uint32_t generation_in_registry() const noexcept { return generation_; }

private:
    friend struct detail::core;
    friend class manager;
    friend basic_thread make_basic_thread_handle(detail::core* owner, std::uint32_t index, std::uint32_t generation) noexcept;

    detail::core* owner_ = nullptr;
    std::uint32_t index_ = 0;
    std::uint32_t generation_ = 0;
};
inline basic_thread make_basic_thread_handle(detail::core* owner, std::uint32_t index, std::uint32_t generation) noexcept;

} // namespace thread
