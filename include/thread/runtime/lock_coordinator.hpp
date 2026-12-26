#pragma once
// 锁协调器：统一根锁入口，减少跨核心类死锁与重复加锁。

#include <mutex>

namespace thread
{
namespace detail
{
class lock_coordinator
{
public:
    [[nodiscard]] std::recursive_mutex& root() const noexcept { return mutex_; }

private:
    mutable std::recursive_mutex mutex_;
};
} // namespace detail
} // namespace thread
