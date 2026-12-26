#pragma once
#include <cstddef>
#include <cstdint>
#include <new>
#include <memory>
#include <utility>
#include "memory_common.hpp"
#include "oom_handler.hpp"
#include "../force_inline.hpp"

// STL Allocator 适配器: 内部映射到 acquire / soft_delete / dispose,
// 不向标准库暴露硬删除

namespace memory
{

template <typename T, typename Pool>
class stl_allocator
{
private:
    Pool* pool_;

public:
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using propagate_on_container_move_assignment = std::true_type;
    // 跨池 swap/拷贝赋值时同步分配器, 避免记账与释放归属错位
    using propagate_on_container_copy_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;
    using is_always_equal = std::false_type;

    constexpr stl_allocator() noexcept : pool_(nullptr) {}

    explicit stl_allocator(Pool& pool) noexcept : pool_(&pool) {}

    template <typename U>
    stl_allocator(const stl_allocator<U, Pool>& other) noexcept
        : pool_(other.pool_)
    {}

    // M12: 溢出检查在乘法前; 空池 (默认构造) 直接 OOM 诊断
    [[nodiscard]] T* allocate(size_t n) noexcept
    {
        if (n == 0) [[unlikely]]
        {
            return nullptr;
        }
        if (n > static_cast<size_t>(-1) / sizeof(T)) [[unlikely]]
        {
            handle_oom(n, "stl_allocator::allocate(overflow)");
            return nullptr;
        }
        if (!pool_) [[unlikely]]
        {
            handle_oom(n * sizeof(T), "stl_allocator::allocate(null pool)");
            return nullptr;
        }
        size_t bytes = n * sizeof(T);
        void* p = nullptr;
        if constexpr (alignof(T) > base_alignment)
        {
            p = pool_->acquire_aligned(bytes, alignof(T));
        }
        else
        {
            p = pool_->acquire(bytes);
        }
        if (!p) [[unlikely]]
        {
            handle_oom(bytes, "stl_allocator::allocate");
            return nullptr;
        }
        return static_cast<T*>(p);
    }

    void deallocate(T* p, size_t /*n*/) noexcept
    {
        if (!p || !pool_) [[unlikely]]
        {
            return;
        }
        pool_->soft_delete(p);
    }

    [[nodiscard]] constexpr Pool* pool() const noexcept { return pool_; }

    template <typename U>
    struct rebind
    {
        using other = stl_allocator<U, Pool>;
    };

    [[nodiscard]] T* address(T& x) const noexcept
    {
        return std::addressof(x);
    }

    [[nodiscard]] const T* address(const T& x) const noexcept
    {
        return std::addressof(x);
    }

    [[nodiscard]] constexpr size_t max_size() const noexcept
    {
        return static_cast<size_t>(-1) / sizeof(T);
    }

    template <typename U, typename... Args>
    void construct(U* p, Args&&... args) noexcept
    {
        new (p) U(std::forward<Args>(args)...);
    }

    template <typename U>
    void destroy(U* p) noexcept
    {
        p->~U();
    }
};

template <typename T, typename U, typename P>
[[nodiscard]] constexpr bool operator==(
    const stl_allocator<T, P>& a, const stl_allocator<U, P>& b) noexcept
{
    return a.pool() == b.pool();
}

template <typename T, typename U, typename P>
[[nodiscard]] constexpr bool operator!=(
    const stl_allocator<T, P>& a, const stl_allocator<U, P>& b) noexcept
{
    return a.pool() != b.pool();
}

} // namespace memory
