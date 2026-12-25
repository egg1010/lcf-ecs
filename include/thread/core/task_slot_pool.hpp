#pragma once
// thread 私有块式任务槽池：块大小 256 槽，块内地址稳定，不搬移。

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>

#include "../../part/memory/layered_allocator.hpp"

namespace thread
{
namespace detail
{
template <typename T, std::uint32_t BlockSlots = 256>
class task_slot_pool final
{
public:
    static constexpr std::uint32_t block_slots = BlockSlots;
    static constexpr std::uint32_t block_bytes = BlockSlots * sizeof(T);
    static constexpr std::uint32_t npos = 0xFFFFFFFFu;

    task_slot_pool() noexcept = default;

    ~task_slot_pool() noexcept
    {
        destroy_all();
    }

    task_slot_pool(const task_slot_pool&) = delete;
    task_slot_pool& operator=(const task_slot_pool&) = delete;

    template <typename... Args>
    T* allocate(Args&&... args) noexcept
    {
        if (free_size_ == 0)
        {
            if (!ensure_free(free_size_ + BlockSlots))
            {
                return nullptr;
            }
            block_t* block = new_block();
            if (block == nullptr)
            {
                return nullptr;
            }
            const std::uint32_t base = static_cast<std::uint32_t>((block_count_ - 1) * BlockSlots);
            for (std::uint32_t i = BlockSlots; i > 0; --i)
            {
                free_[free_size_++] = base + (i - 1);
            }
        }
        while (free_size_ > 0)
        {
            if (size_ >= dense_capacity_ && !ensure_dense(size_ + 1))
            {
                return nullptr;
            }
            const std::uint32_t global = free_[--free_size_];
            const std::uint32_t b = global / BlockSlots;
            const std::uint32_t i = global % BlockSlots;
            block_t* block = b < block_count_ ? blocks_[b] : nullptr;
            if (block == nullptr || block->used[i] != 0)
            {
                continue;
            }
            block->used[i] = 1;
            ++block->live_count;
            dense_[size_] = global;
            block->dense_of[i] = size_;
            ++size_;
            T* slot = reinterpret_cast<T*>(block->data) + i;
            return ::new (static_cast<void*>(slot)) T(std::forward<Args>(args)...);
        }
        return nullptr;
    }

    void release(T* pointer) noexcept
    {
        if (pointer == nullptr || range_index_count_ == 0)
        {
            return;
        }
        const std::uintptr_t at_addr = reinterpret_cast<std::uintptr_t>(pointer);
        const std::size_t pos_in_ranges = find_block_entry(at_addr);
        if (pos_in_ranges == range_index_count_)
        {
            return;
        }
        const std::size_t b = range_index_[pos_in_ranges].b;
        block_t* block = blocks_[b];
        if (block == nullptr)
        {
            return;
        }
        char* begin = reinterpret_cast<char*>(block->data);
        char* at = reinterpret_cast<char*>(pointer);
        const std::uint32_t index =
            static_cast<std::uint32_t>(static_cast<std::size_t>(at - begin) / sizeof(T));
        if (block->used[index] == 0)
        {
            return;
        }
        if (free_size_ >= free_capacity_ && !ensure_free(free_size_ + 1))
        {
            return;
        }
        const std::uint32_t global = static_cast<std::uint32_t>(b * BlockSlots) + index;
        std::uint32_t pos = block->dense_of[index];
        if (pos >= size_ || dense_[pos] != global)
        {
            pos = size_;
            for (std::size_t k = 0; k < size_; ++k)
            {
                if (dense_[k] == global)
                {
                    pos = static_cast<std::uint32_t>(k);
                    break;
                }
            }
        }
        pointer->~T();
        block->used[index] = 0;
        --block->live_count;
        if (pos < size_)
        {
            const std::uint32_t last = size_ - 1;
            if (pos != last)
            {
                const std::uint32_t moved = dense_[last];
                dense_[pos] = moved;
                blocks_[moved / BlockSlots]->dense_of[moved % BlockSlots] = pos;
            }
            --size_;
        }
        free_[free_size_++] = global;
    }

    T* get(std::uint32_t index) noexcept
    {
        if (index == npos)
        {
            return nullptr;
        }
        const std::uint32_t b = index / BlockSlots;
        const std::uint32_t s = index % BlockSlots;
        if (b >= block_count_ || blocks_[b] == nullptr || blocks_[b]->used[s] == 0)
        {
            return nullptr;
        }
        return reinterpret_cast<T*>(blocks_[b]->data) + s;
    }

    const T* get(std::uint32_t index) const noexcept
    {
        return const_cast<task_slot_pool*>(this)->get(index);
    }

    std::uint32_t index_of(const T* pointer) const noexcept
    {
        if (pointer == nullptr || range_index_count_ == 0)
        {
            return npos;
        }
        const std::uintptr_t at_addr = reinterpret_cast<std::uintptr_t>(pointer);
        const std::size_t pos_in_ranges = find_block_entry(at_addr);
        if (pos_in_ranges == range_index_count_)
        {
            return npos;
        }
        const std::size_t b = range_index_[pos_in_ranges].b;
        const block_t* block = blocks_[b];
        if (block == nullptr)
        {
            return npos;
        }
        const std::uintptr_t begin_addr = reinterpret_cast<std::uintptr_t>(block->data);
        return static_cast<std::uint32_t>(b * BlockSlots + (at_addr - begin_addr) / sizeof(T));
    }

    std::uint32_t size() const noexcept { return size_; }
    T* operator[](std::size_t nth) noexcept
    {
        if (nth >= size_)
        {
            return nullptr;
        }
        return get(dense_[nth]);
    }
    const T* operator[](std::size_t nth) const noexcept
    {
        return const_cast<task_slot_pool*>(this)->operator[](nth);
    }
    void shrink_to_fit() noexcept { (void)release_empty_blocks(); }
    std::uint32_t capacity() const noexcept
    {
        return static_cast<std::uint32_t>(block_count_ * BlockSlots);
    }
    std::uint32_t block_count() const noexcept { return static_cast<std::uint32_t>(block_count_); }

    std::uint32_t release_empty_blocks() noexcept
    {
        std::uint32_t released = 0;
        for (std::size_t b = 0; b < block_count_; ++b)
        {
            block_t* block = blocks_[b];
            if (block != nullptr && block->live_count == 0)
            {
                block->~block_t();
                allocator_.hard_delete(block);
                blocks_[b] = nullptr;
                ++released;
            }
        }
        if (released != 0)
        {
            std::size_t write_ranges = 0;
            for (std::size_t r = 0; r < range_index_count_; ++r)
            {
                const std::size_t b = range_index_[r].b;
                if (b < block_count_ && blocks_[b] != nullptr)
                {
                    range_index_[write_ranges++] = range_index_[r];
                }
            }
            range_index_count_ = write_ranges;

            std::size_t write_free = 0;
            for (std::size_t k = 0; k < free_size_; ++k)
            {
                const std::uint32_t global = free_[k];
                const std::size_t b = global / BlockSlots;
                if (b < block_count_ && blocks_[b] != nullptr)
                {
                    free_[write_free++] = global;
                }
            }
            free_size_ = write_free;
        }
        return released;
    }

    void destroy_all() noexcept
    {
        for (std::size_t b = 0; b < block_count_; ++b)
        {
            block_t* block = blocks_[b];
            if (block == nullptr)
            {
                continue;
            }
            for (std::uint32_t i = 0; i < BlockSlots; ++i)
            {
                if (block->used[i] != 0)
                {
                    (reinterpret_cast<T*>(block->data) + i)->~T();
                }
            }
            block->~block_t();
            allocator_.hard_delete(block);
        }
        std::free(blocks_);
        blocks_ = nullptr;
        std::free(dense_);
        dense_ = nullptr;
        std::free(free_);
        free_ = nullptr;
        free_size_ = 0;
        free_capacity_ = 0;
        std::free(range_index_);
        range_index_ = nullptr;
        range_index_count_ = 0;
        range_index_capacity_ = 0;
        block_count_ = 0;
        dense_capacity_ = 0;
        size_ = 0;
        allocator_.release_all();
    }

    template <typename Fn>
    void for_each_live(Fn&& fn) noexcept
    {
        for (std::size_t b = 0; b < block_count_; ++b)
        {
            block_t* block = blocks_[b];
            if (block == nullptr)
            {
                continue;
            }
            for (std::uint32_t i = 0; i < BlockSlots; ++i)
            {
                if (block->used[i] != 0)
                {
                    fn(reinterpret_cast<T*>(block->data) + i);
                }
            }
        }
    }

private:
    struct range_entry
    {
        std::uintptr_t begin = 0;
        std::size_t b = 0;
    };

    bool ensure_dense(std::size_t need) noexcept
    {
        if (need <= dense_capacity_)
        {
            return true;
        }
        std::size_t capacity = dense_capacity_ == 0 ? BlockSlots : dense_capacity_ * 2;
        while (capacity < need)
        {
            capacity *= 2;
        }
        std::uint32_t* next = static_cast<std::uint32_t*>(std::realloc(dense_, capacity * sizeof(std::uint32_t)));
        if (next == nullptr)
        {
            return false;
        }
        dense_ = next;
        dense_capacity_ = capacity;
        return true;
    }

    bool ensure_free(std::size_t need) noexcept
    {
        if (need <= free_capacity_)
        {
            return true;
        }
        std::size_t capacity = free_capacity_ == 0 ? BlockSlots : free_capacity_ * 2;
        while (capacity < need)
        {
            capacity *= 2;
        }
        std::uint32_t* next = static_cast<std::uint32_t*>(std::realloc(free_, capacity * sizeof(std::uint32_t)));
        if (next == nullptr)
        {
            return false;
        }
        free_ = next;
        free_capacity_ = capacity;
        return true;
    }

    std::size_t find_block_entry(std::uintptr_t at_addr) const noexcept
    {
        std::size_t lo = 0;
        std::size_t hi = range_index_count_;
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (range_index_[mid].begin <= at_addr)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (lo == 0)
        {
            return range_index_count_;
        }
        const std::size_t pos = lo - 1;
        if (at_addr - range_index_[pos].begin >= block_bytes)
        {
            return range_index_count_;
        }
        return pos;
    }

    struct block_t
    {
        alignas(alignof(T) > 64 ? alignof(T) : 64) unsigned char data[block_bytes];
        std::uint32_t used[BlockSlots]{};
        std::uint32_t dense_of[BlockSlots]{};
        std::uint32_t live_count = 0;
    };

    block_t* new_block() noexcept
    {
        block_t* block = allocator_.create<block_t>();
        if (block == nullptr)
        {
            return nullptr;
        }
        if (range_index_count_ >= range_index_capacity_)
        {
            const std::size_t next_capacity = range_index_capacity_ == 0 ? 8 : range_index_capacity_ * 2;
            range_entry* next_ranges = static_cast<range_entry*>(std::realloc(range_index_, next_capacity * sizeof(range_entry)));
            if (next_ranges == nullptr)
            {
                block->~block_t();
                allocator_.hard_delete(block);
                return nullptr;
            }
            range_index_ = next_ranges;
            range_index_capacity_ = next_capacity;
        }
        if (block_count_ == block_capacity_)
        {
            const std::size_t next_capacity = block_capacity_ == 0 ? 8 : block_capacity_ * 2;
            block_t** next = static_cast<block_t**>(std::realloc(blocks_, next_capacity * sizeof(block_t*)));
            if (next == nullptr)
            {
                block->~block_t();
                allocator_.hard_delete(block);
                return nullptr;
            }
            blocks_ = next;
            block_capacity_ = next_capacity;
        }
        const std::size_t b = block_count_;
        blocks_[block_count_++] = block;

        const std::uintptr_t addr = reinterpret_cast<std::uintptr_t>(block->data);
        std::size_t insert_pos = range_index_count_;
        if (range_index_count_ != 0 && range_index_[range_index_count_ - 1].begin >= addr)
        {
            insert_pos = 0;
            while (insert_pos < range_index_count_ && range_index_[insert_pos].begin < addr)
            {
                ++insert_pos;
            }
            std::memmove(range_index_ + insert_pos + 1, range_index_ + insert_pos,
                         (range_index_count_ - insert_pos) * sizeof(range_entry));
        }
        range_index_[insert_pos].begin = addr;
        range_index_[insert_pos].b = b;
        ++range_index_count_;
        return block;
    }

    block_t** blocks_ = nullptr;
    std::size_t block_count_ = 0;
    std::size_t block_capacity_ = 0;
    std::uint32_t size_ = 0;
    std::uint32_t* dense_ = nullptr;
    std::size_t dense_capacity_ = 0;
    std::uint32_t* free_ = nullptr;
    std::size_t free_size_ = 0;
    std::size_t free_capacity_ = 0;
    range_entry* range_index_ = nullptr;
    std::size_t range_index_count_ = 0;
    std::size_t range_index_capacity_ = 0;
    ::memory::layered_allocator allocator_;
};
} // namespace detail
} // namespace thread
